// SPDX-License-Identifier: GPL-3.0-only
#include "map_manager.hpp"
#include "map_downloader.hpp"
#include "installed_maps.hpp"
#include "collections_catalog.hpp"
#include "collections_documents.hpp"
#include "signed_collections.hpp"
#include "catalog_http.hpp"
#include "fallback/payload.hpp"
#include "p2p/provider.hpp"
#include "p2p/seeding.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <map>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace Chimera::Maps {
    namespace {
        using namespace std::chrono_literals;
        namespace fs = std::filesystem;
        constexpr std::size_t job_limit = 32;
        constexpr std::size_t transfer_slots = 2;
        constexpr char default_url[] =
            "http://maps.halonet.net/halonet/locator.php?format=inv&map={map}&type={game}";
        constexpr std::string_view legacy_collections =
#include "collections_defaults.inc"
        ;

        struct Transfer {
            std::string name;
            std::shared_ptr<const ChimeraP2P::Entry> entry;
            std::optional<CollectionKind> collection_kind;
            Job view;
            enum class Stop { none, cancel, pause } stop = Stop::none;
            bool queued = false;
        };

        struct LocalMap {
            ChimeraInstalled::Record record;
            ChimeraInstalled::Verification verified;
            std::string result;
            bool examining = false, consent = false, seeding = false;
        };

        struct LocalAction {
            std::string id;
            bool remove;
            ChimeraInstalled::FileIdentity identity;
        };

        struct ResolvedMember {
            CollectionMember view;
            std::shared_ptr<const ChimeraP2P::Entry> download;
        };

        struct ResolvedCollection {
            std::string id, title;
            CollectionKind kind;
            std::vector<ResolvedMember> members;
        };

        using CollectionChecks = std::map<fs::path, ChimeraInstalled::Verification>;

        struct Manager {
            std::mutex mutex;
            std::mutex map_operation;
            std::condition_variable wake;
            std::thread worker;
            std::thread seed_worker;
            std::thread collections_worker;
            std::array<std::thread, transfer_slots> transfer_workers;
            bool initialized = false, dirty = false, refresh = false, refreshing = false;
            bool scan_pending = false, installed_dirty = false;
            bool collections_reload = false, collections_refreshing = false;
            bool check_feed = false, checking_feed = false;
            std::string collections_feed_url;
            std::string feed_message;
            std::shared_ptr<const ChimeraCollections::Signed::Snapshot> signed_collections;
            bool collection_jobs_dirty = false;
            std::atomic_bool stopping{false}, p2p{false}, sharing{false}, playing{true}, seed_cancel{true};
            SharingPolicy policy;
            bool multiplayer = false;
            std::atomic<std::uint32_t> seed_budget{2048U * 1024U};
            fs::path download_root, config_directory, map_root;
            fs::path collections_file;
            std::string url_template, message;
            std::string collections_message;
            std::uint64_t generation = 0, next_job = 0, catalog_revision = 0;
            std::uint64_t installed_revision = 0;
            std::uint64_t installed_total_bytes = 0;
            std::uint64_t seed_revision = 0;
            std::uint64_t collection_revision = 0;
            std::shared_ptr<const std::vector<Entry>> entries;
            std::shared_ptr<const ChimeraP2P::Catalog> catalog;
            std::vector<InstalledMap> installed;
            std::vector<std::string> removed, cached_maps;
            std::map<std::string, LocalMap, std::less<>> local_maps;
            std::deque<LocalAction> local_actions;
            std::shared_ptr<const std::vector<InstalledEntry>> local_view;
            VerificationProgress verification;
            std::vector<LocalAction> verification_files;
            std::shared_ptr<const ChimeraP2P::Catalog> verification_catalog;
            std::atomic_bool verification_cancel{false};
            bool verification_adds_seeds = false;
            std::chrono::steady_clock::time_point next_verification_update;
            ChimeraCollections::Catalog collection_index;
            CollectionChecks collection_checks;
            CollectionChecks seed_checks; // Used only by the inventory worker.
            std::shared_ptr<const ChimeraP2P::Catalog> seed_checks_catalog;
            std::vector<ResolvedCollection> resolved_collections;
            std::shared_ptr<const std::vector<Collection>> collection_view;
            std::deque<std::shared_ptr<Transfer>> requests;
            std::vector<std::shared_ptr<Transfer>> jobs;
            std::shared_ptr<const Snapshot> view = std::make_shared<Snapshot>();
        };

        Manager *instance = nullptr; // Explicit shutdown from Halo's game-exit event.

        Manager &manager() {
            // The game thread is the sole creator; workers own a reference once started.
            if (!instance) instance = new Manager;
            return *instance;
        }

        fs::path resolve_portable_path(const fs::path &working_directory, const fs::path &path) {
            if (path.empty() || path.is_absolute()) return path;
            if (path.has_root_name() || path.has_root_directory())
                throw std::invalid_argument("Ambiguous Map Manager path");
            return working_directory / path;
        }

        bool file_exists(const fs::path &path) {
            std::error_code error;
            return fs::is_regular_file(fs::symlink_status(path, error));
        }

        std::vector<Entry> make_entries(const ChimeraP2P::Catalog &, const fs::path &, const fs::path &,
                                        const ChimeraInstalled::Inventory * = nullptr);

        void restart_seeding(Manager &m) noexcept {
            ++m.seed_revision;
            m.seed_cancel.store(true);
            m.wake.notify_all();
        }

        void update_budget(Manager &m) noexcept {
            m.seed_budget.store((m.multiplayer ? m.policy.multiplayer_kib : m.policy.idle_kib) * 1024U);
        }

        bool shareable(const Manager &m, const LocalMap &map) {
            return map.verified.eligible_for_sharing && !map.record.protected_file && !map.record.reparse &&
                !map.record.compressed && map.record.duplicate_paths.empty() &&
                std::find(m.cached_maps.begin(), m.cached_maps.end(), map.record.internal_name) == m.cached_maps.end();
        }

        bool selected(const Manager &m, const LocalMap &map) {
            return (m.policy.share_all || map.consent) && !map.examining && shareable(m, map);
        }

        bool verification_passed(const LocalMap &map) noexcept {
            return map.verified.structural && map.verified.identity == map.record.identity && !map.verified.signed_mismatch;
        }

        void apply_verification(LocalMap &map, ChimeraInstalled::Verification verified) {
            map.verified = std::move(verified);
            if (verification_passed(map)) {
                map.result = map.verified.signed_identity ? "Verified against signed catalog" : "Structure verified; no signed map identity";
            } else {
                map.result = map.verified.error.empty() ? "Map verification failed" : map.verified.error;
            }
            if (!map.verified.eligible_for_sharing) map.consent = false;
        }

        void start_sharing(Manager &m) {
            if (m.p2p.load() && m.sharing.load()) {
                if (!m.catalog && !m.refreshing) m.refresh = true;
                m.scan_pending = true;
            }
            restart_seeding(m);
        }

        bool pending(const Transfer &job) noexcept {
            return job.queued || job.view.active || job.view.paused;
        }

        const Transfer *active_map(const Manager &m, std::string_view name) {
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) {
                return job->name == name && pending(*job);
            });
            return found == m.jobs.end() ? nullptr : found->get();
        }

        void publish_collection_rows(Manager &m) {
            if (!m.collection_jobs_dirty) return;
            auto view = std::make_shared<std::vector<Collection>>();
            view->reserve(m.resolved_collections.size());
            for (const auto &collection : m.resolved_collections) {
                Collection row{collection.id, collection.title, collection.kind, {}};
                row.members.reserve(collection.members.size());
                for (const auto &member : collection.members) {
                    auto item = member.view;
                    if (item.state == CollectionMemberState::missing) {
                        if (const auto *job = active_map(m, item.map_name)) {
                            item.state = job->entry->info_hash == member.download->info_hash ?
                                CollectionMemberState::queued : CollectionMemberState::conflict;
                        }
                    }
                    row.members.push_back(std::move(item));
                }
                view->push_back(std::move(row));
            }
            ++m.collection_revision;
            m.collection_view = std::move(view);
            m.collection_jobs_dirty = false;
        }

        void publish(Manager &m) {
            publish_collection_rows(m);
            auto next = std::make_shared<Snapshot>();
            next->generation = ++m.generation;
            next->catalog_revision = m.catalog_revision;
            next->catalog_rows = m.entries;
            next->installed_revision = m.installed_revision;
            next->installed_total_bytes = m.installed_total_bytes;
            next->installed_rows = m.local_view;
            next->verification = m.verification;
            next->collection_revision = m.collection_revision;
            next->collection_rows = m.collection_view;
            next->collections_refreshing = m.collections_refreshing;
            next->collections_message = m.collections_message.empty() ? m.feed_message : m.collections_message;
            if (m.signed_collections) {
                next->signed_collection_serial = m.signed_collections->serial;
                next->signed_local_catalog = {m.signed_collections, &m.signed_collections->local_document};
            }
            next->refreshing = m.refreshing;
            next->message = m.message;
            for (const auto &job : m.jobs) next->jobs.push_back(job->view);
            m.dirty = false;
            m.view = std::move(next);
        }

        std::string utf8(const fs::path &path) {
            const auto encoded = path.u8string();
            return {reinterpret_cast<const char *>(encoded.data()), encoded.size()};
        }

        const char *map_kind(ChimeraInstalled::Kind kind) {
            switch (kind) {
                case ChimeraInstalled::Kind::multiplayer: return "Multiplayer";
                case ChimeraInstalled::Kind::single_player: return "Single player";
                case ChimeraInstalled::Kind::user_interface: return "UI";
                case ChimeraInstalled::Kind::resource: return "Resource";
                default: return "Unknown";
            }
        }

        ChimeraInstalled::Policy local_policy(const Manager &m) {
            ChimeraInstalled::Policy policy;
            policy.roots = {m.map_root, m.download_root};
            policy.playing_or_connecting = m.playing.load();
            policy.loaded_map_known = true;
            for (const auto &name : m.cached_maps) {
                policy.active_paths.push_back(m.map_root / (name + ".map"));
                if (m.download_root != m.map_root) policy.active_paths.push_back(m.download_root / (name + ".map"));
            }
            return policy;
        }

        bool removable(const Manager &m, const LocalMap &map) {
            const auto &record = map.record;
            return !m.playing.load() && !record.protected_file && !record.reparse && !map.examining &&
                   !map.seeding && !(m.p2p.load() && m.sharing.load() && selected(m, map)) && record.duplicate_paths.empty() &&
                   std::find(m.cached_maps.begin(), m.cached_maps.end(), record.internal_name) == m.cached_maps.end();
        }

        CollectionKind collection_kind(ChimeraCollections::Kind kind) noexcept {
            if (kind == ChimeraCollections::Kind::campaign) return CollectionKind::campaign;
            if (kind == ChimeraCollections::Kind::firefight) return CollectionKind::firefight;
            return CollectionKind::multiplayer;
        }

        bool matches_collection_kind(CollectionKind kind, bool multiplayer) noexcept {
            return kind == CollectionKind::firefight || (kind == CollectionKind::multiplayer) == multiplayer;
        }

        std::string read_collections(const fs::path &path, const std::shared_ptr<const ChimeraCollections::Signed::Snapshot> &feed) {
            std::error_code error;
            auto state = fs::symlink_status(path, error);
            if (state.type() == fs::file_type::not_found &&
                (!error || error == std::errc::no_such_file_or_directory))
                return feed ? feed->document : std::string(ChimeraCollections::FeedConfig::collections_document);
            const auto attributes = GetFileAttributesW(path.c_str());
            if (error || !fs::is_regular_file(state) || attributes == INVALID_FILE_ATTRIBUTES ||
                (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                throw std::runtime_error("Cannot read a plain local collections manifest");
            }
            std::ifstream input(path, std::ios::binary);
            std::string text(ChimeraCollections::max_document_bytes + 1, '\0');
            input.read(text.data(), text.size());
            if (!input.eof() || input.bad() || std::size_t(input.gcount()) > ChimeraCollections::max_document_bytes)
                throw std::runtime_error("Collections manifest is unreadable or exceeds its size limit");
            text.resize(static_cast<std::size_t>(input.gcount()));
            if (feed && (ChimeraCollections::same_document(text, legacy_collections) ||
                         ChimeraCollections::same_document(text, ChimeraCollections::FeedConfig::collections_document)))
                return feed->document;
            return text;
        }

        std::shared_ptr<const ChimeraP2P::Entry> find_collection_source(
            const std::shared_ptr<const ChimeraP2P::Catalog> &catalog,
            const ChimeraCollections::Member &member) {
            if (!catalog) return {};
            const ChimeraP2P::Entry *match = nullptr;
            const auto filename = member.name + ".map";
            for (const auto &entry : catalog->entries) {
                if (entry.blake2b != member.blake2b || entry.family != ChimeraP2P::Family::custom_edition ||
                    !entry.byte_size || entry.byte_size > ChimeraFallback::Limits{}.max_map_bytes ||
                    (member.checksum && entry.version != *member.checksum) ||
                    _stricmp(entry.filename.c_str(), filename.c_str()) != 0) continue;
                if (match) return {}; // Ambiguous transport entry.
                match = &entry;
            }
            return match ? std::shared_ptr<const ChimeraP2P::Entry>(catalog, match) : nullptr;
        }

        std::vector<ResolvedCollection> resolve_collections(
            const ChimeraCollections::Catalog &definitions, const std::shared_ptr<const ChimeraP2P::Catalog> &catalog,
            const ChimeraInstalled::Inventory &inventory, const ChimeraInstalled::Policy &policy,
            const CollectionChecks &previous, CollectionChecks &checks, const std::atomic_bool &stopping) {
            if (definitions.collections.empty()) return {};
            std::unordered_multimap<std::wstring, const ChimeraInstalled::Record *> existing;
            for (const auto &entry : inventory.records) {
                auto name = entry.path.filename().wstring();
                for (auto &ch : name) if (ch >= L'A' && ch <= L'Z') ch += L'a' - L'A';
                existing.emplace(std::move(name), &entry);
            }
            std::vector<ResolvedCollection> result;
            for (const auto &def : definitions.collections) {
                ResolvedCollection collection{def.id, def.title, collection_kind(def.kind), {}};
                for (const auto &spec : def.members) {
                    if (stopping.load()) return {};
                    ResolvedMember row;
                    row.view.title = spec.title;
                    row.view.map_name = spec.name;
                    row.download = find_collection_source(catalog, spec);
                    if (row.download) row.view.bytes = row.download->byte_size;
                    const auto name = fs::path(spec.name + ".map").wstring();
                    const auto [first, last] = existing.equal_range(name);
                    if (first == last) {
                        row.view.state = row.download ? CollectionMemberState::missing : CollectionMemberState::unavailable;
                    } else {
                        row.view.state = CollectionMemberState::conflict;
                        const auto &record = *first->second;
                        const bool playable = record.kind == ChimeraInstalled::Kind::single_player ||
                                              record.kind == ChimeraInstalled::Kind::multiplayer;
                        if (std::next(first) == last && playable && !record.reparse &&
                            matches_collection_kind(collection.kind, record.kind == ChimeraInstalled::Kind::multiplayer) &&
                            (!spec.checksum || *spec.checksum == record.version) &&
                            (!row.download || row.download->byte_size == record.physical_size)) {
                            auto [checked, inserted] = checks.try_emplace(record.path);
                            if (inserted) {
                                const auto prior = previous.find(record.path);
                                if (prior != previous.end() && prior->second.identity == record.identity) {
                                    checked->second = prior->second;
                                } else {
                                    checked->second = ChimeraInstalled::verify(record, policy, nullptr,
                                        [&] { return stopping.load(); });
                                }
                            }
                            const auto &verified = checked->second;
                            if (verified.structural && verified.identity == record.identity && verified.blake2b == spec.blake2b) {
                                row.view.state = CollectionMemberState::installed;
                                row.view.bytes = record.physical_size;
                            }
                        }
                    }
                    collection.members.push_back(std::move(row));
                }
                result.push_back(std::move(collection));
            }
            return result;
        }

        void publish_installed(Manager &m) {
            auto next = std::make_shared<std::vector<InstalledEntry>>();
            next->reserve(m.local_maps.size());
            for (const auto &[id, map] : m.local_maps) {
                const auto &record = map.record;
                std::string status = map.result.empty() ? record.reason : map.result;
                if (!record.duplicate_paths.empty()) status = "A map with this name exists in another folder";
                if (status.empty()) status = "Not verified";
                const bool passed = verification_passed(map);
                next->push_back({id, record.name, record.internal_name, map_kind(record.kind), std::move(status),
                                 record.physical_size, passed, map.examining,
                                 shareable(m, map), selected(m, map), map.seeding, removable(m, map),
                                 record.version ? std::optional{record.version} : std::nullopt,
                                 !record.duplicate_paths.empty(), !passed && !map.verified.error.empty()});
            }
            m.local_view = std::move(next);
            ++m.installed_revision;
            m.installed_dirty = false;
            publish(m);
        }

        void scan_inventory(Manager &m, std::unique_lock<std::mutex> &lock) {
            const auto policy = local_policy(m);
            const auto catalog = m.catalog;
            const auto &collections = m.collection_index;
            const auto &previous = m.collection_checks;
            const bool auto_verify = m.p2p.load() && m.sharing.load() && m.policy.share_all && catalog;
            m.scan_pending = false;
            if (!collections.collections.empty()) {
                m.collections_refreshing = true;
                publish(m);
            }
            lock.unlock();
            auto inventory = ChimeraInstalled::scan(policy, [&] { return m.stopping.load(); });
            auto refreshed = catalog ? std::make_shared<const std::vector<Entry>>(
                make_entries(*catalog, m.download_root, m.map_root, &inventory)) : nullptr;
            CollectionChecks checks;
            CollectionChecks seed_checks;
            auto resolved = resolve_collections(collections, catalog, inventory, policy, previous, checks, m.stopping);
            std::map<std::string, LocalMap, std::less<>> next;
            for (auto &row : inventory.records) {
                auto id = utf8(row.path);
                LocalMap map;
                map.record = std::move(row);
                const auto &record = map.record;
                if (auto_verify && !record.protected_file && !record.reparse && !record.compressed &&
                    record.duplicate_paths.empty()) {
                    const auto prior = m.seed_checks.find(record.path);
                    if (catalog == m.seed_checks_catalog && prior != m.seed_checks.end() &&
                        prior->second.identity == record.identity) {
                        seed_checks.emplace(record.path, prior->second);
                    } else {
                        std::string error;
                        const auto *entry = catalog->find(record.name, record.version, error);
                        if (entry && entry->family == ChimeraP2P::Family::custom_edition &&
                            entry->byte_size == record.physical_size && m.sharing.load() && m.p2p.load()) {
                            seed_checks.emplace(record.path, ChimeraInstalled::verify(record, policy, catalog.get(),
                                [&] { return m.stopping.load() || !m.sharing.load() || !m.p2p.load(); }));
                        }
                    }
                }
                next.emplace(std::move(id), std::move(map));
            }
            lock.lock();
            if (inventory.canceled || m.stopping.load()) return;
            bool changed = false;
            for (auto &[id, map] : next) {
                auto prev = m.local_maps.find(id);
                if (prev != m.local_maps.end() && prev->second.record.identity == map.record.identity) {
                    map.verified = prev->second.verified;
                    map.result = prev->second.result;
                    map.examining = prev->second.examining;
                    map.consent = prev->second.consent && map.verified.eligible_for_sharing &&
                                  !map.record.protected_file && map.record.duplicate_paths.empty();
                    map.seeding = prev->second.seeding;
                }
                if (auto_verify) {
                    auto checked = seed_checks.find(map.record.path);
                    if (checked != seed_checks.end()) {
                        apply_verification(map, checked->second);
                    } else {
                        map.verified.eligible_for_sharing = false;
                    }
                }
                if (!selected(m, map)) map.seeding = false;
                if (selected(m, map) && (prev == m.local_maps.end() || !selected(m, prev->second) ||
                    prev->second.record.identity != map.record.identity)) changed = true;
            }
            for (const auto &[id, map] : m.local_maps) {
                auto row = next.find(id);
                if (selected(m, map) && (row == next.end() || !selected(m, row->second))) changed = true;
            }
            m.local_maps = std::move(next);
            m.collection_checks = std::move(checks);
            if (auto_verify) {
                m.seed_checks = std::move(seed_checks);
                m.seed_checks_catalog = catalog;
            }
            m.resolved_collections = std::move(resolved);
            m.collection_jobs_dirty = true;
            m.collections_refreshing = false;
            m.installed_total_bytes = inventory.total_bytes;
            if (changed) restart_seeding(m);
            if (refreshed) {
                m.entries = std::move(refreshed);
                ++m.catalog_revision;
            }
            if (!inventory.diagnostics.empty()) m.message = inventory.diagnostics.front();
            publish_installed(m);
        }

        void run_local_action(Manager &m, std::unique_lock<std::mutex> &lock) {
            const auto request = std::move(m.local_actions.front());
            m.local_actions.pop_front();
            const auto found = m.local_maps.find(request.id);
            if (found == m.local_maps.end()) return;
            const auto record = found->second.record;
            if (!(record.identity == request.identity)) {
                m.message = "Map changed; select it again";
                m.dirty = true;
                return;
            }
            auto policy = local_policy(m);
            policy.commit_guard = [&m, &record](const fs::path &, std::string &error) {
                std::lock_guard guard(m.mutex);
                if (!m.playing.load() &&
                    std::find(m.cached_maps.begin(), m.cached_maps.end(), record.internal_name) == m.cached_maps.end()) return true;
                error = "The game is using this map";
                return false;
            };
            lock.unlock();
            std::unique_lock operation(m.map_operation, std::defer_lock);
            ChimeraInstalled::Verification verified;
            std::string status;
            bool removed = false;
            try {
                if (request.remove) {
                    operation.lock();
                    ChimeraInstalled::Receipt receipt;
                    removed = ChimeraInstalled::quarantine(record, policy, true, receipt, status);
                    if (removed) status = "Moved to " + utf8(receipt.quarantined);
                } else {
                    auto catalog = ChimeraP2P::current_catalog();
                    if (!catalog) {
                        try { catalog = ChimeraP2P::refresh_catalog(m.stopping); } catch (const std::exception &) {}
                    }
                    verified = ChimeraInstalled::verify(record, policy, catalog.get(), [&] { return m.stopping.load(); });
                }
            } catch (const std::exception &error) {
                status = error.what();
                if (!request.remove) verified.error = status;
            }
            lock.lock();
            if (removed) {
                try {
                    m.removed.push_back(ChimeraFallback::normalize_map_name(utf8(record.path.stem())));
                } catch (const std::runtime_error &) {
                    // This filename could not have been registered in classic Halo.
                }
                m.local_maps.erase(found);
                m.installed_total_bytes -= std::min(record.physical_size, m.installed_total_bytes);
                m.scan_pending = true;
            } else {
                auto &map = found->second;
                map.examining = false;
                if (!request.remove) {
                    apply_verification(map, std::move(verified));
                    status = map.result;
                    if (m.policy.share_all) restart_seeding(m);
                } else {
                    map.result = status;
                }
            }
            m.message = std::move(status);
            publish_installed(m);
        }

        void finish_verification(Manager &m, VerificationStage stage) {
            m.verification.stage = stage;
            m.verification_files.clear();
            m.verification_catalog.reset();
            if (m.verification_adds_seeds && m.p2p.load() && m.sharing.load()) restart_seeding(m);
            m.verification_adds_seeds = false;
            m.installed_dirty = true;
        }

        void run_verification(Manager &m, std::unique_lock<std::mutex> &lock) {
            if (m.verification_cancel.load()) {
                finish_verification(m, VerificationStage::canceled);
                return;
            }
            auto &progress = m.verification;
            if (progress.stage == VerificationStage::scanning) {
                // Capture a bounded inventory and the catalog used for the entire pass.
                m.verification_files.reserve(m.local_maps.size());
                for (const auto &[id, map] : m.local_maps)
                    m.verification_files.push_back({id, false, map.record.identity});
                m.verification_catalog = m.catalog;
                progress.total = m.verification_files.size();
                progress.stage = VerificationStage::checking;
                m.next_verification_update = std::chrono::steady_clock::now();
                publish(m);
            }
            if (progress.processed == progress.total) {
                finish_verification(m, VerificationStage::complete);
                return;
            }

            const auto &request = m.verification_files[progress.processed];
            const auto found = m.local_maps.find(request.id);
            using Kind = ChimeraInstalled::Kind;
            if (found == m.local_maps.end() || !(found->second.record.identity == request.identity) ||
                found->second.record.reparse || found->second.record.kind == Kind::resource ||
                found->second.record.kind == Kind::user_interface || found->second.examining) {
                ++progress.skipped;
            } else {
                auto &map = found->second;
                if (map.seeding || (m.p2p.load() && m.sharing.load() && selected(m, map))) {
                    // A seeder already proved this exact on-disk identity. Do not interrupt upload.
                    if (!verification_passed(map) || !map.verified.signed_identity) ++progress.skipped;
                } else {
                    const auto record = map.record;
                    const auto policy = local_policy(m);
                    map.examining = true;
                    lock.unlock();
                    auto verified = ChimeraInstalled::verify(record, policy, m.verification_catalog.get(),
                        [&] { return m.stopping.load() || m.verification_cancel.load(); });
                    lock.lock();
                    map.examining = false;
                    if (m.stopping.load() || m.verification_cancel.load()) {
                        finish_verification(m, VerificationStage::canceled);
                        return;
                    }
                    apply_verification(map, std::move(verified));
                    if (!verification_passed(map)) ++progress.failed;
                    if (selected(m, map)) m.verification_adds_seeds = true;
                }
            }
            ++progress.processed;
            if (progress.processed == progress.total) {
                finish_verification(m, VerificationStage::complete);
            } else if (std::chrono::steady_clock::now() >= m.next_verification_update) {
                // Publish periodically instead of copying the installed inventory for every file.
                m.next_verification_update = std::chrono::steady_clock::now() + 250ms;
                m.installed_dirty = true;
            }
        }

        void seed_worker(Manager &m) noexcept {
            try {
                std::unique_lock lock(m.mutex);
                std::uint64_t revision = 0;
                while (!m.stopping.load()) {
                    m.wake.wait(lock, [&] { return m.stopping.load() || revision != m.seed_revision; });
                    if (m.stopping.load()) break;
                    revision = m.seed_revision;
                    if (!m.sharing.load() || !m.p2p.load()) continue;
                    std::vector<ChimeraP2P::SeedFile> files;
                    for (const auto &[id, map] : m.local_maps) {
                        if (!selected(m, map)) continue;
                        const auto &record = map.record;
                        files.push_back({record.path, record.root, utf8(record.path.filename()), record.version, true});
                    }
                    auto catalog = ChimeraP2P::current_catalog();
                    if (files.empty() || !catalog) continue;
                    m.seed_cancel.store(false);
                    lock.unlock();
                    try {
                        ChimeraP2P::SeedOptions options;
                        options.user_opt_in = true;
                        options.live_upload_limit = &m.seed_budget;
                        ChimeraP2P::run_seeding(catalog, files, options, m.seed_cancel,
                            [&](const ChimeraP2P::SeedProgress &progress) {
                                std::lock_guard guard(m.mutex);
                                const auto it = m.local_maps.find(utf8(progress.path));
                                if (it == m.local_maps.end()) return;
                                auto &map = it->second;
                                const bool active = progress.active && selected(m, map) && !m.seed_cancel.load();
                                if (map.seeding != active || progress.state == ChimeraP2P::SeedState::rejected) {
                                    map.seeding = active;
                                    if (progress.state == ChimeraP2P::SeedState::rejected) map.result = progress.message;
                                    m.installed_dirty = true;
                                    m.wake.notify_all();
                                }
                            });
                    } catch (const std::exception &error) {
                        std::lock_guard guard(m.mutex);
                        m.message = error.what();
                        m.dirty = true;
                        m.wake.notify_all();
                    }
                    lock.lock();
                }
            } catch (...) {
                m.seed_cancel.store(true);
            }
        }

        std::vector<Entry> make_entries(const ChimeraP2P::Catalog &catalog, const fs::path &root,
                                        const fs::path &map_root, const ChimeraInstalled::Inventory *inventory) {
            // Periodic inventory already enumerated both roots. Avoid another two
            // filesystem queries per signed catalog entry on every background scan.
            std::unordered_set<std::string> installed_names;
            if (inventory) {
                for (const auto &record : inventory->records) {
                    if (record.reparse) continue;
                    try {
                        installed_names.insert(ChimeraFallback::normalize_map_name(utf8(record.path.stem())));
                    } catch (const std::runtime_error &) {}
                }
            }
            std::vector<Entry> result;
            result.reserve(catalog.entries.size());
            for (const auto &record : catalog.entries) {
                if (record.family != ChimeraP2P::Family::custom_edition ||
                    record.blake2b.size() != 64 || record.byte_size > ChimeraFallback::Limits{}.max_map_bytes) continue;
                try {
                    const auto name = ChimeraFallback::normalize_map_name(fs::path(record.filename).stem().string());
                    const auto filename = name + ".map";
                    const bool existing = inventory ? installed_names.contains(name) :
                        (file_exists(root / filename) || (map_root != root && file_exists(map_root / filename)));
                    const bool listed_http = !record.halonet_zip.empty() || record.halomaps_id != 0;
                    Entry entry{record.info_hash, record.filename, name, "Custom",
                                listed_http ? "BitTorrent / HTTP" : "BitTorrent", {}, record.byte_size,
                                existing, !existing};
                    if (existing) entry.summary = "A file with this name exists. Version not verified.";
                    result.push_back(std::move(entry));
                } catch (const std::runtime_error &) {
                    // Catalog permits filenames that classic Halo cannot represent as map names.
                }
            }
            std::sort(result.begin(), result.end(), [](const Entry &a, const Entry &b) {
                return a.map_name == b.map_name ? a.id < b.id : a.map_name < b.map_name;
            });
            return result;
        }

        struct Stage {
            fs::path path;
            ~Stage() {
                std::error_code error;
                fs::remove_all(path, error);
            }
        };

        fs::path create_stage(const fs::path &root) {
            fs::create_directories(root);
            for (unsigned attempt = 0; attempt < 64; ++attempt) {
                auto name = ".map-manager-" + std::to_string(GetCurrentProcessId()) + "-" +
                            std::to_string(GetTickCount64()) + "-" + std::to_string(attempt);
                auto path = root / name;
                if (fs::create_directory(path)) return path;
            }
            throw std::runtime_error("Could not create a private map staging directory");
        }

        void run_transfer(Manager &m, Transfer &job) {
            const auto download_destination = m.download_root / (job.name + ".map");
            const auto primary_destination = m.map_root / download_destination.filename();
            const auto name_exists = [&] {
                return fs::exists(download_destination) ||
                    (primary_destination != download_destination && fs::exists(primary_destination));
            };
            if (name_exists()) {
                throw std::runtime_error("A local map with this name already exists");
            }
            Stage stage{create_stage(m.download_root)};
            const auto output = stage.path / "verified.map";
            MapDownloader downloader(m.url_template);
            downloader.set_config_directory(m.config_directory);
            downloader.set_p2p(m.p2p.load(), true, job.entry, m.download_root / ".chimera-p2p");
            downloader.download(job.name.c_str(), output.string().c_str(), "halom");
            while (!downloader.is_finished()) {
                std::unique_lock lock(m.mutex);
                if (job.stop != Transfer::Stop::none || m.stopping.load()) downloader.cancel();
                const auto stats = downloader.statistics();
                job.view.downloaded = stats.downloaded;
                job.view.total = stats.total ? stats.total : job.entry->byte_size;
                job.view.uploaded = stats.uploaded;
                job.view.download_speed = stats.download_speed;
                job.view.upload_speed = stats.upload_speed;
                job.view.peers = stats.peers;
                job.view.seeds = stats.seeds;
                if (job.stop == Transfer::Stop::none) {
                    job.view.status = stats.source.empty() ? "Starting" : stats.source;
                    job.view.error = stats.message;
                }
                publish(m);
                m.wake.wait_for(lock, 250ms);
            }
            std::unique_lock lock(m.mutex);
            if (job.stop != Transfer::Stop::none || m.stopping.load()) {
                job.view.status = job.stop == Transfer::Stop::pause ? "Paused" : "Canceled";
                job.view.error.clear();
                return;
            }
            if (downloader.get_status() != MapDownloader::DOWNLOAD_STAGE_COMPLETE) {
                throw std::runtime_error(downloader.get_message());
            }
            job.view.cancelable = job.view.pauseable = false;
            lock.unlock();
            std::ifstream header(output, std::ios::binary);
            header.seekg(0x60);
            const auto scenario = header.get();
            if ((scenario != 0 && scenario != 1) || header.get() != 0) {
                throw std::runtime_error("Verified map header could not be read for registration");
            }
            if (job.collection_kind && !matches_collection_kind(*job.collection_kind, scenario == 1)) {
                throw std::runtime_error("Map scenario does not match the collection type");
            }
            header.close();
            if (name_exists()) throw std::runtime_error("A local map was installed during download");
            const bool multiplayer = scenario == 1;
            if (multiplayer) {
                ChimeraFallback::install_no_replace(output, download_destination);
            } else if (!ChimeraInstalled::install_campaign(output, m.map_root, job.name)) {
                // The native map_name command checks the primary map directory.
                // Keep the final rename atomic even when that is on another disk.
                Stage local_stage{create_stage(m.map_root)};
                const auto local_output = local_stage.path / output.filename();
                fs::copy_file(output, local_output);
                ChimeraP2P::verify_file_identity(*job.entry, local_output, m.stopping);
                if (name_exists()) throw std::runtime_error("A local map was installed during download");
                if (!ChimeraInstalled::install_campaign(local_output, m.map_root, job.name))
                    throw std::runtime_error("Primary map volume changed during installation");
            }
            ChimeraFallback::log_install_result(m.config_directory.string(), job.name, true,
                multiplayer ? "Map Manager installed in downloads" : "Map Manager installed in primary maps");
            lock.lock();
            job.view.downloaded = job.view.total = job.entry->byte_size;
            job.view.status = "Installed";
            job.view.error.clear();
            m.installed.push_back({job.name, multiplayer});
            m.scan_pending = true;
            m.wake.notify_all();
        }

        void transfer_worker(Manager &m) noexcept {
            try {
                std::unique_lock lock(m.mutex);
                while (!m.stopping.load()) {
                    m.wake.wait(lock, [&] { return m.stopping.load() || !m.requests.empty(); });
                    if (m.stopping.load()) break;
                    const auto next = std::max_element(m.requests.begin(), m.requests.end(), [](const auto &a, const auto &b) {
                        return a->view.priority < b->view.priority;
                    });
                    auto job = std::move(*next);
                    m.requests.erase(next);
                    job->queued = false;
                    job->view.active = true;
                    job->view.status = "Starting";
                    publish(m);
                    lock.unlock();
                    std::string error;
                    try {
                        run_transfer(m, *job);
                    } catch (const std::exception &e) {
                        error = e.what();
                        ChimeraFallback::log_install_result(m.config_directory.string(), job->name, false, error);
                    }
                    lock.lock();
                    job->view.active = job->view.pauseable = false;
                    job->view.download_speed = job->view.upload_speed = 0;
                    job->view.peers = job->view.seeds = 0;
                    job->view.paused = job->view.resumable = job->stop == Transfer::Stop::pause;
                    job->view.cancelable = job->view.paused;
                    if (!error.empty()) {
                        job->view.status = "Failed";
                        job->view.error = std::move(error);
                    }
                    job->view.retryable = job->view.status != "Installed" && !job->view.paused;
                    m.collection_jobs_dirty = true;
                    publish(m);
                }
            } catch (...) {
                m.stopping.store(true);
                m.seed_cancel.store(true);
                m.wake.notify_all();
            }
        }

        std::string feed_url(const Manager &m) {
            if (!m.collections_feed_url.empty()) return m.collections_feed_url;
            const auto file = m.collections_file.parent_path() / "collections-feed.url";
            const auto attributes = GetFileAttributesW(file.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES) {
                if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)
                    return std::string(ChimeraCollections::FeedConfig::endpoint);
                throw std::runtime_error("Cannot read collections-feed.url");
            }
            if (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))
                throw std::runtime_error("Expected a regular collections-feed.url");
            std::ifstream stream(file, std::ios::binary);
            std::array<char, 2054> bytes{};
            stream.read(bytes.data(), bytes.size());
            if (!stream.eof() || stream.bad()) throw std::runtime_error("Invalid collections-feed.url");
            std::string_view value(bytes.data(), static_cast<std::size_t>(stream.gcount()));
            if (value.substr(0,3) == "\xef\xbb\xbf") value.remove_prefix(3);
            const auto first = value.find_first_not_of(" \r\n\t");
            if (first == value.npos) throw std::runtime_error("Empty collections-feed.url");
            return std::string(value.substr(first, value.find_last_not_of(" \r\n\t") - first + 1));
        }

        void record_feed(const Manager &m, std::string_view message) {
            const auto path = m.config_directory / "map_collections_update.log";
            const auto attr = GetFileAttributesW(path.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && (attr & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) return;
            std::error_code ec;
            const bool rotate = attr != INVALID_FILE_ATTRIBUTES && fs::file_size(path, ec) >= 128 * 1024 && !ec;
            std::ofstream out(path, rotate ? std::ios::trunc : std::ios::app);
            if (out) out << std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()).count() << ' ' << message << '\n';
        }

        // The feed has its own timer and cancellation; a slow publisher cannot
        // hold up a Local scan, a map transfer, startup or the game thread.
        void feed_worker(Manager &m) noexcept {
            namespace Signed = ChimeraCollections::Signed;
            namespace Config = ChimeraCollections::FeedConfig;
            try {
                const auto cache = m.config_directory / "map_collections.signed";
                std::unique_lock lock(m.mutex);
                auto install = [&](Signed::Snapshot candidate) {
                    if (m.signed_collections && m.signed_collections->serial == candidate.serial) return false;
                    m.signed_collections = std::make_shared<const Signed::Snapshot>(std::move(candidate));
                    m.collections_reload = true;
                    m.dirty = true;
                    m.wake.notify_all();
                    return true;
                };
                lock.unlock();
                Signed::Snapshot cached;
                std::string error;
                const bool cache_ok = Signed::read_cache(cache, Config::public_key, Config::min_serial, cached, error);
                if (cache_ok) record_feed(m, "cache accepted serial=" + std::to_string(cached.serial));
                else if (GetFileAttributesW(cache.c_str()) != INVALID_FILE_ATTRIBUTES) record_feed(m, "cache rejected: " + error);
                lock.lock();
                if (cache_ok) install(std::move(cached));
                auto check_at = std::chrono::steady_clock::now();
                while (!m.stopping.load()) {
                    m.wake.wait_until(lock, check_at, [&]{ return m.stopping.load() || m.check_feed; });
                    if (m.stopping.load()) break;
                    m.check_feed = false;
                    m.checking_feed = true;
                    auto previous = m.signed_collections;
                    lock.unlock();
                    bool accepted = false;
                    bool configured = true;
                    Signed::Snapshot incoming;
                    error.clear();
                    try {
                        const auto url = feed_url(m);
                        configured = !url.empty();
                        if (configured) {
                            const auto bundle = ChimeraCatalogHttp::fetch(url, Signed::max_bundle_bytes, m.stopping, true);
                            if (previous) incoming = *previous;
                            accepted = Signed::accept(cache, bundle, Config::public_key, Config::min_serial, incoming, error);
                        }
                    } catch (const std::exception &e) { error = e.what(); }
                    bool newer_cache = false;
                    if (configured && !m.stopping.load()) {
                        if (accepted) record_feed(m, "feed verified serial=" + std::to_string(incoming.serial));
                        else {
                            // A different client may already have installed a newer signed
                            // publication in the same profile. Compare it to our RAM copy.
                            const auto previous_serial = previous ? previous->serial : 0;
                            if (previous) incoming = *previous;
                            std::string cache_error;
                            newer_cache = Signed::read_cache(cache, Config::public_key, Config::min_serial,
                                                             incoming, cache_error) && incoming.serial > previous_serial;
                            const auto retained = newer_cache ? "adopted verified shared cache serial=" + std::to_string(incoming.serial) :
                                                                "retained serial=" + std::to_string(previous_serial);
                            record_feed(m, "feed unavailable or rejected: " + error + "; " + retained);
                        }
                    }
                    lock.lock();
                    m.checking_feed = false;
                    if (m.stopping.load()) break;
                    if ((accepted || newer_cache) && install(std::move(incoming)) && m.catalog) m.refresh = true;
                    m.feed_message = configured && !accepted ? error : std::string{};
                    m.dirty = true;
                    m.wake.notify_all();
                    check_at = std::chrono::steady_clock::now() + (accepted || !configured ? 6h : 5min);
                }
            } catch (const std::exception &e) {
                // Failure of this optional service must leave the local browser and transfer workers running.
                try { record_feed(m, std::string("collections update worker stopped: ") + e.what()); } catch (...) {}
            }
        }

        void worker(Manager &m) noexcept {
            try {
                std::unique_lock lock(m.mutex);
                auto next_scan = std::chrono::steady_clock::now() + 2min;
                auto next_catalog = std::chrono::steady_clock::now() + 6h;
                while (!m.stopping.load()) {
                    auto has_work = [&] {
                        return m.stopping.load() || m.refresh || m.dirty ||
                            m.installed_dirty || m.scan_pending || m.collections_reload || !m.local_actions.empty() ||
                            m.verification.active();
                    };
                    if (m.p2p.load() && m.sharing.load() && m.policy.share_all) {
                        if (!m.wake.wait_until(lock, std::min(next_scan, next_catalog), has_work)) {
                            const auto now = std::chrono::steady_clock::now();
                            m.scan_pending = now >= next_scan;
                            m.refresh = now >= next_catalog;
                        }
                    } else {
                        m.wake.wait(lock, has_work);
                    }
                    if (m.stopping.load()) break;
                    if (m.dirty) publish(m);
                    if (m.collections_reload) {
                        m.collections_reload = false;
                        const auto feed = m.signed_collections;
                        lock.unlock();
                        ChimeraCollections::Catalog next;
                        std::string error;
                        try {
                            if (!ChimeraCollections::parse_catalog(read_collections(m.collections_file, feed), next, error)) {
                                next = {};
                            }
                        } catch (const std::exception &e) {
                            error = e.what();
                        }
                        lock.lock();
                        m.collection_index = std::move(next);
                        m.collections_message = std::move(error);
                        m.scan_pending = true;
                    }
                    if (m.refresh) {
                        m.refresh = false;
                        m.refreshing = true;
                        m.message = "Verifying signed catalog";
                        publish(m);
                        lock.unlock();
                        std::shared_ptr<const ChimeraP2P::Catalog> new_catalog;
                        std::shared_ptr<const std::vector<Entry>> entries;
                        std::string result;
                        try {
                            new_catalog = ChimeraP2P::refresh_catalog(m.stopping);
                            entries = std::make_shared<const std::vector<Entry>>(
                                make_entries(*new_catalog, m.download_root, m.map_root));
                            result = std::to_string(entries->size()) + " compatible catalog filenames";
                        } catch (const std::exception &e) {
                            result = e.what();
                            new_catalog.reset();
                        }
                        lock.lock();
                        if (new_catalog) {
                            const bool changed = new_catalog != m.catalog;
                            m.catalog = std::move(new_catalog);
                            m.entries = std::move(entries);
                            ++m.catalog_revision;
                            if (changed) restart_seeding(m);
                            if (changed || !m.collection_index.collections.empty()) m.scan_pending = true;
                            next_catalog = std::chrono::steady_clock::now() + 6h;
                        } else {
                            if (m.collections_refreshing && m.collections_message.empty()) m.collections_message = result;
                            next_catalog = std::chrono::steady_clock::now() + 5min;
                        }
                        m.message = std::move(result);
                        m.refreshing = false;
                        publish(m);
                    }
                    if (m.scan_pending) {
                        scan_inventory(m, lock);
                        next_scan = std::chrono::steady_clock::now() + 2min;
                    }
                    if (!m.stopping.load() && !m.local_actions.empty()) run_local_action(m, lock);
                    if (!m.stopping.load() && m.verification.active()) run_verification(m, lock);
                    if (m.installed_dirty) publish_installed(m);
                }
            } catch (...) {
                m.stopping.store(true);
                m.seed_cancel.store(true);
                m.wake.notify_all();
            }
        }

        bool ready(const Manager &m, std::string &status) {
            if (m.initialized && !m.stopping.load()) return true;
            status = "Map Manager is unavailable";
            return false;
        }

        bool same(std::string_view id, const std::shared_ptr<Transfer> &job) {
            return job->view.id == id;
        }

        void schedule(Manager &m, const std::shared_ptr<Transfer> &job) {
            m.requests.push_back(job);
            job->queued = true;
            job->stop = Transfer::Stop::none;
            job->view.status = "Queued";
            job->view.error.clear();
            job->view.cancelable = true;
            job->view.pauseable = true;
            job->view.paused = job->view.resumable = false;
            job->view.retryable = false;
            job->view.downloaded = 0;
            m.collection_jobs_dirty = true;
            m.dirty = true;
            m.wake.notify_all();
        }

        bool enqueue_download(Manager &m, const std::string &name, const std::string &title,
                              std::shared_ptr<const ChimeraP2P::Entry> entry,
                              std::optional<CollectionKind> kind, std::string &status) {
            if (active_map(m, name)) {
                status = "A transfer for this map is already queued";
                return false;
            }
            if (m.jobs.size() >= job_limit) {
                const auto finished = std::find_if(m.jobs.begin(), m.jobs.end(), [](const auto &job) {
                    return !pending(*job);
                });
                if (finished == m.jobs.end()) {
                    status = "Download queue is full";
                    return false;
                }
                m.jobs.erase(finished);
            }
            auto job = std::make_shared<Transfer>();
            job->name = name;
            job->entry = std::move(entry);
            job->collection_kind = kind;
            job->view.id = std::to_string(++m.next_job);
            job->view.title = title;
            job->view.total = job->entry->byte_size;
            m.jobs.push_back(job);
            schedule(m, job);
            return true;
        }
    }

    void initialize(const fs::path &root, const fs::path &config, std::string url, bool enabled,
                    const fs::path &map_root, bool sharing, const fs::path &collections_file, SharingPolicy policy,
                    std::string collections_feed_url) {
        auto &m = manager();
        std::unique_lock lock(m.mutex);
        if (m.initialized || m.stopping.load()) return;
        try {
            // Resolve portable paths on the game thread before any worker uses
            // them. Inventory still verifies each on-disk ancestor separately.
            const auto working_directory = fs::current_path();
            m.download_root = resolve_portable_path(working_directory, root);
            m.map_root = map_root.empty() ? m.download_root : resolve_portable_path(working_directory, map_root);
            m.config_directory = resolve_portable_path(working_directory, config);
            m.collections_file = resolve_portable_path(working_directory, collections_file.empty() ?
                config / ChimeraCollections::catalog_filename : collections_file);
            m.collections_feed_url = std::move(collections_feed_url);
            m.collections_reload = true;
            m.url_template = url.empty() ? default_url : std::move(url);
            m.p2p.store(enabled);
            m.sharing.store(sharing);
            policy.idle_kib = std::clamp(policy.idle_kib, min_upload_kib, max_upload_kib);
            policy.multiplayer_kib = std::clamp(policy.multiplayer_kib, min_upload_kib, max_upload_kib);
            m.policy = policy;
            update_budget(m);
            if (enabled && sharing && policy.share_all) {
                m.refresh = true;
                m.scan_pending = true;
            }
            m.worker = std::thread(worker, std::ref(m));
            m.collections_worker = std::thread(feed_worker, std::ref(m));
            for (auto &slot : m.transfer_workers) slot = std::thread(transfer_worker, std::ref(m));
            m.seed_worker = std::thread(seed_worker, std::ref(m));
            m.initialized = true;
        } catch (...) {
            lock.unlock();
            shutdown();
        }
    }

    std::shared_ptr<const Snapshot> snapshot() noexcept {
        if (!instance) return {};
        std::lock_guard lock(instance->mutex);
        return instance->view;
    }

    bool refresh_catalog(std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (m.refresh || m.refreshing) {
                status = "Catalog refresh is already running";
                return false;
            }
            m.refresh = true;
            m.wake.notify_all();
            status = "Catalog refresh queued";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool refresh_collections(std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (!m.checking_feed) m.check_feed = true;
            m.wake.notify_all();
            if (m.collections_refreshing) {
                status = "Collections refresh is already running";
                return true;
            }
            m.collections_reload = true;
            m.collections_refreshing = true;
            m.collections_message.clear();
            if (!m.refreshing) m.refresh = true;
            m.dirty = true;
            m.wake.notify_all();
            status = "Collections refresh queued";
            return true;
        } catch (...) { return false; }
    }

    bool enqueue_collection(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (m.collections_refreshing || m.scan_pending) {
                status = "Wait for collection verification";
                return false;
            }
            const auto group = std::find_if(m.resolved_collections.begin(), m.resolved_collections.end(),
                [&](const auto &collection) { return collection.id == id; });
            if (group == m.resolved_collections.end()) {
                status = "Collection is unavailable";
                return false;
            }
            std::size_t missing = 0, queued = 0;
            for (const auto &member : group->members) {
                if (member.view.state != CollectionMemberState::missing || !member.download ||
                    active_map(m, member.view.map_name)) continue;
                ++missing;
                if (enqueue_download(m, member.view.map_name, member.view.title, member.download, group->kind, status)) ++queued;
            }
            if (!queued) {
                if (!missing) status = "No missing maps with an exact verified source";
                return false;
            }
            status = "Collection downloads queued: " + std::to_string(queued) + "/" + std::to_string(missing);
            return true;
        } catch (...) { return false; }
    }

    bool enqueue(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status) || !m.catalog) return false;
            const auto &published = m.view->catalog();
            const auto chosen = std::find_if(published.begin(), published.end(), [&](const Entry &e) { return e.id == id; });
            if (chosen == published.end() || !chosen->downloadable) {
                status = "This entry is unavailable for download";
                return false;
            }
            const auto &index = m.catalog->entries;
            const auto selected = std::find_if(index.begin(), index.end(), [&](const auto &e) { return e.info_hash == id; });
            if (selected == index.end()) return false;
            if (!enqueue_download(m, chosen->map_name, chosen->title,
                std::shared_ptr<const ChimeraP2P::Entry>(m.catalog, &*selected), std::nullopt, status)) return false;
            status = "Map download queued";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool cancel(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) { return same(id, job); });
            if (found == m.jobs.end() || !(*found)->view.cancelable) return false;
            auto &job = **found;
            job.stop = Transfer::Stop::cancel;
            job.view.cancelable = false;
            job.view.pauseable = job.view.paused = job.view.resumable = false;
            if (!job.view.active) {
                m.requests.erase(std::remove(m.requests.begin(), m.requests.end(), *found), m.requests.end());
                job.queued = false;
                job.view.status = "Canceled";
                job.view.retryable = true;
            }
            m.collection_jobs_dirty = true;
            m.dirty = true;
            m.wake.notify_all();
            status = "Cancellation requested";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool retry(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) { return same(id, job); });
            if (found == m.jobs.end() || !(*found)->view.retryable) return false;
            for (const auto &job : m.jobs) {
                if (job->name == (*found)->name && (job->view.cancelable || job->view.active)) return false;
            }
            schedule(m, *found);
            status = "Map download queued again";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool pause(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) { return same(id, job); });
            if (found == m.jobs.end() || !(*found)->view.pauseable) return false;
            auto &job = **found;
            job.stop = Transfer::Stop::pause;
            job.view.pauseable = false;
            job.view.status = job.view.active ? "Pausing" : "Paused";
            job.view.error.clear();
            job.view.cancelable = !job.view.active;
            job.view.resumable = job.view.paused = !job.view.active;
            if (job.queued) {
                m.requests.erase(std::remove(m.requests.begin(), m.requests.end(), *found), m.requests.end());
                job.queued = false;
            }
            m.dirty = true;
            m.wake.notify_all();
            status = job.view.status;
            return true;
        } catch (...) {
            return false;
        }
    }

    bool resume(std::string_view id, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) { return same(id, job); });
            if (found == m.jobs.end() || !(*found)->view.resumable) return false;
            schedule(m, *found);
            status = "Resumed map download";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool set_priority(std::string_view id, int priority, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status) || priority < 0 || priority > 2) return false;
            const auto found = std::find_if(m.jobs.begin(), m.jobs.end(), [&](const auto &job) { return same(id, job); });
            if (found == m.jobs.end() || (!(*found)->queued && !(*found)->view.paused)) return false;
            (*found)->view.priority = priority;
            m.dirty = true;
            m.wake.notify_all();
            status = "Queue priority updated";
            return true;
        } catch (...) {
            return false;
        }
    }

    bool p2p_enabled(bool configured_default) noexcept {
        return instance && instance->initialized ? instance->p2p.load() : configured_default;
    }

    bool set_p2p_enabled(bool enabled, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (m.p2p.exchange(enabled) != enabled) start_sharing(m);
            m.installed_dirty = true;
            status = enabled ? "BitTorrent enabled for new downloads" : "BitTorrent disabled for new downloads";
            return true;
        } catch (...) {
            return false;
        }
    }

    std::vector<InstalledMap> take_installed() {
        if (!instance) return {};
        std::lock_guard lock(instance->mutex);
        std::vector<InstalledMap> installed;
        installed.swap(instance->installed);
        return installed;
    }

    bool sharing_enabled(bool configured_default) noexcept {
        return instance && instance->initialized ? instance->sharing.load() : configured_default;
    }

    bool set_sharing_enabled(bool enabled, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (m.sharing.exchange(enabled) != enabled) start_sharing(m);
            m.installed_dirty = true;
            status = enabled ? "Sharing enabled" : "Sharing disabled";
            return true;
        } catch (...) { return false; }
    }

    SharingPolicy sharing_policy() noexcept {
        if (!instance) return {};
        std::lock_guard lock(instance->mutex);
        return instance->policy;
    }

    bool set_sharing_policy(SharingPolicy policy, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (policy.idle_kib < min_upload_kib || policy.idle_kib > max_upload_kib ||
                policy.multiplayer_kib < min_upload_kib || policy.multiplayer_kib > max_upload_kib) {
                status = "Upload limits must be 8–16384 KiB/s";
                return false;
            }
            const bool changed_scope = m.policy.share_all != policy.share_all;
            m.policy = policy;
            update_budget(m);
            if (changed_scope) {
                m.installed_dirty = true;
                start_sharing(m);
            }
            status = "Sharing settings updated";
            return true;
        } catch (...) { return false; }
    }

    bool scan_installed(std::string &status) noexcept {
        try {
            if (!instance) {
                status = "Map Manager is unavailable";
                return false;
            }
            auto &m = *instance;
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            m.scan_pending = true;
            m.wake.notify_all();
            status = "Installed map scan queued";
            return true;
        } catch (...) { return false; }
    }

    bool verify_installed(std::string_view id, std::string &status) noexcept {
        try {
        auto &m = manager();
        std::lock_guard lock(m.mutex);
        if (!ready(m, status)) return false;
        const auto row = m.local_maps.find(id);
        if (row == m.local_maps.end()) {
            status = "Map inventory changed; select the map again";
            return false;
        }
        auto &map = row->second;
        if (map.examining || map.seeding || (m.p2p.load() && m.sharing.load() && selected(m, map))) {
            status = "This map is in use, protected or being shared";
            return false;
        }
        m.local_actions.push_back({row->first, false, map.record.identity});
        map.examining = true;
        m.installed_dirty = true;
        m.wake.notify_all();
        status = "Map verification queued";
        return true;
        } catch (...) { return false; }
    }

    bool verify_all_installed(std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (m.verification.active()) {
                status = "Installed map verification is already running";
                return false;
            }
            m.verification = {VerificationStage::scanning};
            m.verification_cancel.store(false);
            m.scan_pending = true;
            m.dirty = true;
            m.wake.notify_all();
            status = "Installed map verification queued";
            return true;
        } catch (...) { return false; }
    }

    bool cancel_verify_all(std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status) || !m.verification.active()) return false;
            m.verification_cancel.store(true);
            m.wake.notify_all();
            status = "Stopping installed map verification";
            return true;
        } catch (...) { return false; }
    }

    bool remove_installed(const std::vector<std::string> &ids, std::uint64_t revision,
                          std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            if (ids.empty() || ids.size() > 16 || revision != m.installed_revision) {
                status = "Inventory changed; confirm the selection again";
                return false;
            }
            auto next = m.local_actions;
            std::unordered_set<std::string_view> unique;
            for (const auto &id : ids) {
                const auto row = m.local_maps.find(id);
                if (!unique.insert(id).second || row == m.local_maps.end() || !removable(m, row->second)) {
                    status = "A selected map is in use, protected or being shared";
                    return false;
                }
                next.push_back({id, true, row->second.record.identity});
            }
            m.local_actions.swap(next);
            for (const auto &id : ids) m.local_maps.at(id).examining = true;
            m.installed_dirty = true;
            m.wake.notify_all();
            status = "Map removal queued";
            return true;
        } catch (...) { return false; }
    }

    bool set_map_sharing(std::string_view id, bool enabled, std::string &status) noexcept {
        try {
            auto &m = manager();
            std::lock_guard lock(m.mutex);
            if (!ready(m, status)) return false;
            const auto row = m.local_maps.find(id);
            if (row == m.local_maps.end()) return false;
            auto &map = row->second;
            if (m.policy.share_all) {
                status = "Switch sharing to Selected to choose individual maps";
                return false;
            }
            if (enabled && !map.consent) {
                if (map.examining || !shareable(m, map)) {
                    status = "This map does not have a verified shareable identity";
                    return false;
                }
            }
            if (map.consent != enabled) {
                map.consent = enabled;
                if (!enabled) map.seeding = false;
                m.installed_dirty = true;
                restart_seeding(m);
            }
            status = enabled ? "Map selected for sharing this session" : "Map sharing revoked";
            return true;
        } catch (...) { return false; }
    }

    void set_game_activity(bool playing) noexcept {
        if (!instance || instance->playing.load() == playing) return;
        std::lock_guard operation(instance->map_operation);
        std::lock_guard lock(instance->mutex);
        if (instance->playing.exchange(playing) == playing) return;
        instance->installed_dirty = true;
        instance->wake.notify_all();
    }

    void set_multiplayer_activity(bool multiplayer) noexcept {
        if (!instance || instance->multiplayer == multiplayer) return; // Single game-thread writer.
        std::lock_guard lock(instance->mutex);
        instance->multiplayer = multiplayer;
        update_budget(*instance);
    }

    void set_cached_maps(std::vector<std::string> names) {
        if (!instance) return;
        std::lock_guard lock(instance->mutex);
        if (instance->cached_maps == names) return;
        const bool seed_set_changed = std::any_of(instance->local_maps.begin(), instance->local_maps.end(), [&](const auto &entry) {
            const auto &map = entry.second;
            if ((!instance->policy.share_all && !map.consent) || !map.verified.eligible_for_sharing) return false;
            const auto &name = map.record.internal_name;
            const auto &old = instance->cached_maps;
            return (std::find(old.begin(), old.end(), name) != old.end()) !=
                   (std::find(names.begin(), names.end(), name) != names.end());
        });
        instance->cached_maps = std::move(names);
        instance->installed_dirty = true;
        if (instance->sharing.load() && instance->p2p.load()) {
            instance->scan_pending = true;
            if (seed_set_changed) restart_seeding(*instance);
        }
        instance->wake.notify_all();
    }

    std::vector<std::string> take_removed() {
        if (!instance) return {};
        std::lock_guard lock(instance->mutex);
        std::vector<std::string> removed;
        removed.swap(instance->removed);
        return removed;
    }

    void shutdown() noexcept {
        if (!instance) return;
        {
            std::lock_guard lock(instance->mutex);
            instance->stopping.store(true);
            instance->seed_cancel.store(true);
        }
        instance->wake.notify_all();
        if (instance->worker.joinable()) instance->worker.join();
        if (instance->collections_worker.joinable()) instance->collections_worker.join();
        for (auto &slot : instance->transfer_workers) if (slot.joinable()) slot.join();
        if (instance->seed_worker.joinable()) instance->seed_worker.join();
        delete instance;
        instance = nullptr;
    }
}
