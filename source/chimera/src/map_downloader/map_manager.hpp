// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Chimera::Maps {
    struct Entry {
        std::string id, title, map_name, kind, source, summary;
        std::uint64_t bytes = 0;
        bool installed = false, downloadable = false;
    };

    struct Job {
        std::string id, title, status, error;
        std::uint64_t downloaded = 0, total = 0;
        bool active = false, cancelable = false, retryable = false;
        bool pauseable = false, paused = false, resumable = false;
        int priority = 1;
        std::uint64_t uploaded = 0, download_speed = 0, upload_speed = 0;
        unsigned peers = 0, seeds = 0;
    };

    struct InstalledEntry {
        std::string id, title, map_name, kind, status;
        std::uint64_t bytes = 0;
        bool verified = false, verifying = false, shareable = false, sharing_allowed = false;
        bool sharing_active = false, can_remove = false;
        std::optional<std::uint32_t> checksum;
        bool duplicate = false;
        bool verification_failed = false;
    };

    enum class CollectionKind { campaign, firefight, multiplayer };
    enum class CollectionMemberState { missing, installed, verifying, conflict, queued, unavailable };

    struct CollectionMember {
        std::string title, map_name;
        std::uint64_t bytes = 0;
        CollectionMemberState state = CollectionMemberState::unavailable;
    };

    struct Collection {
        std::string id, title;
        CollectionKind kind;
        std::vector<CollectionMember> members;
    };

    enum class VerificationStage { idle, scanning, checking, complete, canceled };
    struct VerificationProgress {
        VerificationStage stage = VerificationStage::idle;
        std::size_t total = 0, processed = 0, failed = 0, skipped = 0;
        bool active() const noexcept {
            return stage == VerificationStage::scanning || stage == VerificationStage::checking;
        }
    };

    struct Snapshot {
        std::uint64_t generation = 0;
        std::uint64_t catalog_revision = 0;
        std::uint64_t installed_revision = 0;
        std::uint64_t installed_total_bytes = 0;
        std::shared_ptr<const std::vector<Entry>> catalog_rows;
        std::shared_ptr<const std::vector<InstalledEntry>> installed_rows;
        VerificationProgress verification;
        std::uint64_t collection_revision = 0;
        std::shared_ptr<const std::vector<Collection>> collection_rows;
        std::shared_ptr<const std::string> signed_local_catalog;
        std::uint64_t signed_collection_serial = 0;
        std::vector<Job> jobs;
        bool refreshing = false;
        bool collections_refreshing = false;
        std::string message;
        std::string collections_message;

        const std::vector<Entry> &catalog() const noexcept {
            static const std::vector<Entry> empty;
            return catalog_rows ? *catalog_rows : empty;
        }
        const std::vector<InstalledEntry> &installed() const noexcept {
            static const std::vector<InstalledEntry> empty;
            return installed_rows ? *installed_rows : empty;
        }
        const std::vector<Collection> &collections() const noexcept {
            static const std::vector<Collection> empty;
            return collection_rows ? *collection_rows : empty;
        }
    };

    struct SharingPolicy {
        bool share_all = true;
        unsigned idle_kib = 2048, multiplayer_kib = 1024;
    };
    inline constexpr unsigned min_upload_kib = 8, max_upload_kib = 16384;
    void initialize(const std::filesystem::path &download_root, const std::filesystem::path &config_directory,
                    std::string url_template, bool enabled = true,
                    const std::filesystem::path &map_root = {}, bool sharing = true,
                    const std::filesystem::path &collections_file = {}, SharingPolicy policy = {},
                    std::string collections_feed_url = {});
    std::shared_ptr<const Snapshot> snapshot() noexcept;
    bool refresh_catalog(std::string &status) noexcept;
    bool refresh_collections(std::string &status) noexcept;
    bool enqueue_collection(std::string_view id, std::string &status) noexcept;
    bool enqueue(std::string_view entry_id, std::string &status) noexcept;
    bool cancel(std::string_view job_id, std::string &status) noexcept;
    bool retry(std::string_view job_id, std::string &status) noexcept;
    bool pause(std::string_view job_id, std::string &status) noexcept;
    bool resume(std::string_view job_id, std::string &status) noexcept;
    bool set_priority(std::string_view job_id, int priority, std::string &status) noexcept;
    bool p2p_enabled(bool configured_default = true) noexcept;
    bool set_p2p_enabled(bool enabled, std::string &status) noexcept;
    bool sharing_enabled(bool configured_default = true) noexcept;
    bool set_sharing_enabled(bool enabled, std::string &status) noexcept;
    SharingPolicy sharing_policy() noexcept;
    bool set_sharing_policy(SharingPolicy policy, std::string &status) noexcept;
    bool scan_installed(std::string &status) noexcept;
    bool verify_installed(std::string_view id, std::string &status) noexcept;
    bool verify_all_installed(std::string &status) noexcept;
    bool cancel_verify_all(std::string &status) noexcept;
    bool remove_installed(const std::vector<std::string> &ids, std::uint64_t revision,
                          std::string &status) noexcept;
    bool set_map_sharing(std::string_view id, bool enabled, std::string &status) noexcept;
    void set_game_activity(bool playing) noexcept;
    void set_multiplayer_activity(bool multiplayer) noexcept;
    void set_cached_maps(std::vector<std::string> names);
    struct InstalledMap { std::string name; bool multiplayer; };
    std::vector<InstalledMap> take_installed();
    std::vector<std::string> take_removed();
    void shutdown() noexcept;
}
