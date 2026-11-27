// SPDX-License-Identifier: GPL-3.0-only
// Exercise the real asynchronous manager with a deterministic transfer source.
#include "map_downloader/map_manager.hpp"
#include "map_downloader/map_downloader.hpp"
#include "map_downloader/collections_documents.hpp"
#include "map_downloader/p2p/seeding.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;
namespace Maps = Chimera::Maps;
using namespace std::chrono_literals;

namespace {
    std::mutex fixture_mutex;
    std::vector<std::string> starts;
    std::vector<std::pair<std::string, std::string>> source_starts;
    std::set<std::string> released;
    std::string fail_once;
    fs::path test_root;
    constexpr std::array names{"one", "two", "three", "four", "five"};
    constexpr std::size_t fixture_size = 0x2000;
    constexpr std::uint32_t fixture_crc = 0x1234abcd;
    bool collections_fixture = false;
    bool sharing_fixture = false;
    std::atomic_bool hold_catalog{false};
    std::shared_ptr<const ChimeraP2P::Catalog> sharing_catalog;
    std::set<std::string> offered_files;
    std::atomic_uint observed_limit{0};

    unsigned fixture_scenario(std::string_view name) {
        return name == "single_campaign" || name == "single_firefight" ? 0 : 1;
    }

    void require(bool result, std::string_view message) {
        if (!result) throw std::runtime_error(std::string(message));
    }

    template<class Predicate> void wait_for(Predicate predicate, std::string_view description) {
        const auto until = std::chrono::steady_clock::now() + 8s;
        do {
            if (predicate()) return;
            std::this_thread::sleep_for(15ms);
        } while (std::chrono::steady_clock::now() < until);
        throw std::runtime_error("Timed out: " + std::string(description));
    }

    void release(std::string name) {
        std::lock_guard lock(fixture_mutex);
        released.insert(std::move(name));
    }

    // Same minimal native CE layout as the installed-map verification fixtures.
    std::string map_bytes(std::string_view name, std::uint32_t crc = fixture_crc, char variant = 0) {
        std::string data(fixture_size, '\0');
        const auto put32 = [&](std::size_t at, std::uint32_t value) {
            for (unsigned i = 0; i < 4; ++i) data[at+i] = static_cast<char>(value >> (i*8));
        };
        put32(0,0x68656164); put32(4,0x261); put32(8,fixture_size);
        put32(0x10,0x800); put32(0x14,0x1000); put32(0x64,crc); put32(0x7fc,0x666f6f74);
        put32(0x800,0x40440040); put32(0x80c,1); put32(0x814,0x1900);
        put32(0x820,0x100); put32(0x824,0x74616773);
        put32(0x840,0x73636e72); put32(0x854,0x40440100);
        put32(0x900+0x5a4,1); put32(0x900+0x5a8,0x40440700);
        put32(0xf00,0x1800); put32(0xf04,0x100);
        std::copy(name.begin(),name.end(),data.begin()+0x20);
        data[0x60] = static_cast<char>(fixture_scenario(name));
        data.back() = variant;
        return data;
    }

    void write_fixture(const fs::path &path, std::string_view data) {
        std::ofstream output(path, std::ios::binary);
        output.write(data.data(), data.size());
        output.close();
        require(static_cast<bool>(output), "write synthetic fixture");
    }

    std::string read_fixture(const fs::path &path) {
        std::ifstream input(path, std::ios::binary);
        require(static_cast<bool>(input), "read synthetic fixture");
        return std::string(std::istreambuf_iterator<char>(input), {});
    }

    std::string member_definition(std::string_view name) {
        return "{\"name\":\"" + std::string(name) + "\",\"blake2b\":\"" +
            ChimeraP2P::blake2b256_hex(map_bytes(name)) + "\"}";
    }

    void test_verify_all(const fs::path &root) {
        using Stage = Maps::VerificationStage;
        const auto primary = root/"maps";
        const auto downloads = root/"downloads";
        fs::create_directories(primary);
        fs::create_directories(downloads);
        auto interface_map = map_bytes("ui");
        interface_map[0x60] = 2;
        const std::vector<std::pair<fs::path, std::string>> files = {
            {primary/"bloodgulch.map", map_bytes("bloodgulch")},
            {primary/"ui.map", interface_map},
            {primary/"bitmaps.map", "shared resource fixture"},
            {primary/"corrupt.map", "incomplete map"},
            {downloads/"a_conflict.map", map_bytes("a_conflict", fixture_crc, 1)},
            {downloads/"z_installed.map", map_bytes("z_installed")},
            {downloads/"unlisted.map", map_bytes("unlisted")}
        };
        for (const auto &[path, bytes] : files) write_fixture(path, bytes);

        collections_fixture = true;
        Maps::initialize(downloads, root, {}, false, primary, false);
        std::string status;
        // Hold the catalog worker so the cancellation and duplicate request
        // checks are deterministic even with very small synthetic map files.
        hold_catalog.store(true);
        require(Maps::refresh_catalog(status), status);
        wait_for([] { return Maps::snapshot()->refreshing; }, "catalog worker held before inventory");
        require(Maps::verify_all_installed(status), status);
        require(!Maps::verify_all_installed(status), "refuse a duplicate verification pass");
        require(Maps::cancel_verify_all(status), status);
        hold_catalog.store(false);
        wait_for([] { return Maps::snapshot()->verification.stage == Stage::canceled; }, "cancel pending verification");
        require(Maps::snapshot()->verification.processed == 0, "canceled pass did not check files");

        require(Maps::verify_all_installed(status), status);
        wait_for([] { return Maps::snapshot()->verification.stage == Stage::complete; }, "verify across both map roots");
        const auto view = Maps::snapshot();
        const auto &result = view->verification;
        require(result.processed == files.size() && result.total == files.size() && result.failed == 2 && result.skipped == 2,
                "count two unsupported assets and two map failures including a signed mismatch");
        auto installed = [&](std::string_view name) -> const Maps::InstalledEntry & {
            const auto row = std::find_if(view->installed().begin(), view->installed().end(),
                [&](const auto &entry) { return entry.title == name; });
            require(row != view->installed().end(), "verification result identifies a real installed file");
            return *row;
        };
        require(installed("z_installed.map").verified && installed("z_installed.map").shareable &&
                !installed("z_installed.map").sharing_active, "exact map identity can be verified without turning on sharing");
        require(installed("bloodgulch.map").verified && !installed("bloodgulch.map").shareable &&
                installed("unlisted.map").verified && !installed("unlisted.map").shareable,
                "stock and uncataloged maps retain structural checks without signed authorization");
        require(installed("a_conflict.map").verification_failed && !installed("a_conflict.map").verified &&
                installed("corrupt.map").verification_failed, "a changed digest or invalid structure is not shown as verified");
        for (const auto &[path, bytes] : files) require(read_fixture(path) == bytes, "verification never modifies a file");
        require(Maps::take_removed().empty(), "no removal notifications after verification");
        Maps::shutdown();
        collections_fixture = false;
        std::cout << "PASS batch Verify all, both roots, cancel, restart, exact and structural results, protected assets and unchanged file bytes\n";
    }

    void test_sharing(const fs::path &root) {
        const auto primary=root/"maps";
        const auto downloads=root/"My Games"/"Halo CE"/"chimera"/"maps";
        fs::create_directories(primary);
        fs::create_directories(downloads);
        write_fixture(primary/"single_campaign.map",map_bytes("single_campaign"));
        write_fixture(downloads/"z_installed.map",map_bytes("z_installed"));
        write_fixture(downloads/"a_conflict.map",map_bytes("a_conflict",fixture_crc,1));
        write_fixture(downloads/"unlisted.map",map_bytes("unlisted"));
        write_fixture(primary/"bloodgulch.map",map_bytes("bloodgulch"));
        sharing_fixture=true;
        Maps::initialize(downloads,root,{},true,primary);
        const auto wait_limit=[](unsigned kib) {
            wait_for([&]{return observed_limit.load()==kib*1024U;}, "aggregate upload policy");
        };
        wait_limit(2048);
        {
            std::lock_guard guard(fixture_mutex);
            require(offered_files==std::set<std::string>{"single_campaign.map","z_installed.map"},
                    "startup automatically offers only exact catalog matches across both roots");
        }
        Maps::set_game_activity(true); // Campaign uses the normal upload profile.
        wait_limit(2048);
        Maps::set_multiplayer_activity(true);
        wait_limit(1024);
        std::string status;
        auto policy=Maps::sharing_policy();
        policy.idle_kib=3072;
        policy.multiplayer_kib=512;
        require(Maps::set_sharing_policy(policy,status),status);
        wait_limit(512);
        Maps::set_multiplayer_activity(false);
        wait_limit(3072);
        require(Maps::set_sharing_enabled(false,status),status);
        wait_limit(0);
        require(Maps::p2p_enabled(),"stopping upload preserves download setting");
        Maps::shutdown();
        sharing_fixture=false;
        std::cout<<"PASS automatic startup without opening panel, signed MP/campaign offers, exclusions, live 2048/1024 and 3072/512 KiB/s, explicit upload OFF\n";
    }

    void test_collections(const fs::path &root) {
        using State = Maps::CollectionMemberState;
        using Kind = Maps::CollectionKind;
        require(fs::create_directory(root), "new collections test root");
        const auto relative_config = fs::path("My Games")/"Halo CE"/"chimera";
        const auto relative_downloads = relative_config/"maps";
        const auto downloads = root/relative_downloads;
        const auto primary = root/"maps";
        require(fs::create_directories(downloads) && fs::create_directory(primary), "portable map roots");
        const auto exact = map_bytes("z_installed");
        const auto conflict = map_bytes("a_conflict", fixture_crc, 1);
        write_fixture(downloads/"z_installed.map", exact);
        write_fixture(primary/"a_conflict.map", conflict);
        write_fixture(root/"map_collections.json",
            R"({"schema_version":1,"collections":[{"id":"arenas","title":"Arenas","kind":"multiplayer","maps":[)" +
            member_definition("z_installed") + "," + member_definition("a_conflict") + "," +
            member_definition("unknown_source") + "," + member_definition("y_first_download") + "," +
            member_definition("b_second_download") +
            R"(]},{"id":"waves","title":"Waves","kind":"firefight","maps":[)" + member_definition("z_installed") +
            R"(]},{"id":"campaign","title":"Campaign","kind":"campaign","maps":[)" +
            member_definition("wrong_scenario") +
            R"(]},{"id":"single_campaign","title":"Single-player campaign","kind":"campaign","maps":[)" +
            member_definition("single_campaign") +
            R"(]},{"id":"single_firefight","title":"Single-player Firefight","kind":"firefight","maps":[)" +
            member_definition("single_firefight") + "]}]}");
        collections_fixture = true;
        const auto original_directory = fs::current_path();
        fs::current_path(root);
        Maps::initialize(relative_downloads, relative_config, {}, true, "maps", false, "map_collections.json");
        fs::current_path(original_directory);
        std::string status;
        require(Maps::refresh_collections(status), "refresh synthetic collection catalog");
        wait_for([] {
            const auto view = Maps::snapshot();
            return view && !view->collections_refreshing && view->collections().size() == 5;
        }, "collections parser, catalog and exact local hashes");
        const auto view = Maps::snapshot();
        const auto &groups = view->collections();
        require(groups[0].kind == Kind::multiplayer && groups[1].kind == Kind::firefight && groups[2].kind == Kind::campaign &&
            groups[3].kind == Kind::campaign && groups[4].kind == Kind::firefight,
            "collection type and group order follow curated metadata");
        const auto &members = groups[0].members;
        require(members.size() == 5 && members[0].map_name == "z_installed" && members[1].map_name == "a_conflict" &&
            members[2].map_name == "unknown_source" && members[3].map_name == "y_first_download" &&
            members[4].map_name == "b_second_download", "map order follows manifest, including already present or unavailable rows");
        require(members[0].state == State::installed && members[1].state == State::conflict &&
            members[2].state == State::unavailable && members[3].state == State::missing && members[4].state == State::missing,
            "only exact installed hash is counted even when an on-disk conflict shares CRC and file length");
        require(groups[1].members.front().state == State::installed, "Firefight collection can reference a multiplayer map");
        require(groups[3].members.front().state == State::missing && groups[4].members.front().state == State::missing,
            "exact single-player campaign and Firefight fixtures start missing");
        require(view->installed().size() == 2, "relative portable roots both contribute to installed inventory");
        require(Maps::enqueue_collection("arenas", status), "enqueue only resolvable missing maps");
        wait_for([] { return Maps::snapshot()->jobs.size() == 2; }, "two collection transfers");
        const auto queued = Maps::snapshot();
        require(queued->jobs[0].title == "y_first_download" && queued->jobs[1].title == "b_second_download",
            "queue records missing maps in collection order");
        require(!Maps::enqueue_collection("arenas", status), "repeat action cannot double-enqueue");
        release("y_first_download");
        release("b_second_download");
        wait_for([] {
            const auto view = Maps::snapshot();
            return !view->collections_refreshing && view->collections().size() == 5 &&
                view->collections()[0].members[3].state == State::installed &&
                view->collections()[0].members[4].state == State::installed;
        }, "completed transfers appear installed after exact verification");
        {
            std::lock_guard lock(fixture_mutex);
            require(std::find(source_starts.begin(), source_starts.end(), std::make_pair(std::string("y_first_download"),
                std::string(40,'a'))) != source_starts.end(), "correct digest chose exact torrent over earlier same-name alternative");
            require(std::none_of(source_starts.begin(), source_starts.end(), [](const auto &row) {
                return row.first == "z_installed" || row.first == "a_conflict" || row.first == "unknown_source";
            }), "installed, conflict and unavailable maps never enter transport");
        }
        require(read_fixture(downloads/"z_installed.map") == exact && read_fixture(primary/"a_conflict.map") == conflict,
            "existing maps remain byte-identical");
        require(!fs::exists(downloads/"unknown_source.map"), "no unverified substitute was installed");
        require(read_fixture(downloads/"y_first_download.map") == map_bytes("y_first_download") &&
            read_fixture(downloads/"b_second_download.map") == map_bytes("b_second_download") &&
            !fs::exists(primary/"y_first_download.map") && !fs::exists(primary/"b_second_download.map"),
            "verified multiplayer downloads retain their configured download-root placement");
        require(Maps::enqueue_collection("campaign", status), "queued exact source for scenario check");
        release("wrong_scenario");
        wait_for([] {
            const auto view = Maps::snapshot();
            return view->jobs.size() == 3 && view->jobs.back().status == "Failed";
        }, "campaign rejects a multiplayer scenario at install");
        require(Maps::snapshot()->jobs.back().error.find("scenario") != std::string::npos &&
            !fs::exists(downloads/"wrong_scenario.map") && !fs::exists(primary/"wrong_scenario.map"),
            "scenario mismatch reports error without installing in either root");
        require(Maps::enqueue_collection("single_campaign", status), "queue valid native single-player campaign");
        require(Maps::enqueue_collection("single_firefight", status), "queue valid native single-player Firefight");
        release("single_campaign");
        release("single_firefight");
        wait_for([] {
            const auto view = Maps::snapshot();
            return view->jobs.size() == 5 && view->jobs[3].status == "Installed" &&
                view->jobs[4].status == "Installed" && !view->collections_refreshing &&
                view->collections().size() == 5 &&
                view->collections()[3].members.front().state == State::installed &&
                view->collections()[4].members.front().state == State::installed &&
                view->installed().size() == 6;
        }, "verified native SP campaign and Firefight install in the primary map root");
        for (const auto *name : {"single_campaign", "single_firefight"}) {
            require(read_fixture(primary/(std::string(name)+".map")) == map_bytes(name) &&
                !fs::exists(downloads/(std::string(name)+".map")),
                "scenario-zero map exists only in the configured primary root with exact fixture bytes");
        }
        const auto completed = Maps::snapshot();
        require(completed->installed_total_bytes == 6*fixture_size, "installed byte total includes both SP primary files");
        const auto installed_count = [&](std::size_t group) {
            const auto &rows = completed->collections()[group].members;
            return std::count_if(rows.begin(), rows.end(), [](const auto &row) {return row.state == State::installed;});
        };
        require(installed_count(0) == 3 && installed_count(1) == 1 && installed_count(2) == 0 &&
            installed_count(3) == 1 && installed_count(4) == 1,
            "collection installed counters count exact MP and SP identities without counting conflicts or wrong scenarios");
        require(read_fixture(primary/"a_conflict.map") == conflict && !fs::exists(downloads/"a_conflict.map"),
            "primary collision remains unchanged after SP placement changes");
        Maps::shutdown();
        for (const auto *ambiguous : {L"C:maps", L"\\maps"}) {
            Maps::initialize(ambiguous, root, {}, false);
            require(!Maps::refresh_collections(status), "ambiguous drive-relative or root-relative map path is rejected");
            Maps::shutdown();
        }
        std::cout << "PASS portable relative roots, curated campaign/Firefight/multiplayer labels, ordered exact collection queue, MP download-root and SP primary-root placement, exact installed counters, hash conflicts, scenario and no replacement\n";
    }
}

namespace ChimeraP2P {
    void verify_file_identity(const Entry &entry, const fs::path &path, const std::atomic_bool &cancel) {
        require(!cancel.load(), "fixture identity check canceled");
        require(fs::file_size(path) == entry.byte_size && entry.byte_size == fixture_size,
            "fixture identity has exact signed size");
        require(blake2b256_hex(read_fixture(path)) == entry.blake2b,
            "fixture identity has exact signed BLAKE2b digest");
    }
    std::shared_ptr<const Catalog> current_catalog() {
        std::lock_guard guard(fixture_mutex);
        return sharing_fixture ? sharing_catalog : nullptr;
    }
    std::shared_ptr<const Catalog> refresh_catalog(const std::atomic_bool &cancel) {
        while (hold_catalog.load() && !cancel.load()) std::this_thread::sleep_for(5ms);
        auto catalog = std::make_shared<Catalog>();
        if (collections_fixture) {
            auto add = [&](const char *name, char torrent, std::uint32_t crc, char variant = 0) {
                Entry entry;
                entry.filename = std::string(name)+".map";
                entry.info_hash.assign(40,torrent);
                entry.blake2b = blake2b256_hex(map_bytes(name,crc,variant));
                entry.byte_size = fixture_size;
                entry.version = crc;
                catalog->entries.push_back(std::move(entry));
            };
            add("y_first_download",'f',0x01234567,1);
            add("y_first_download",'a',fixture_crc);
            add("b_second_download",'b',fixture_crc);
            add("a_conflict",'c',fixture_crc);
            add("z_installed",'d',fixture_crc);
            add("unknown_source",'e',0x01234567,1);
            add("wrong_scenario",'9',fixture_crc);
            add("single_campaign",'7',fixture_crc);
            add("single_firefight",'8',fixture_crc);
            if(sharing_fixture) {
                std::lock_guard guard(fixture_mutex);
                sharing_catalog=catalog;
            }
            return catalog;
        }
        for (std::size_t n = 0; n < names.size(); ++n) {
            Entry entry;
            entry.filename = std::string(names[n]) + ".map";
            entry.family = Family::custom_edition;
            entry.info_hash = std::string(40, static_cast<char>('1' + n));
            entry.blake2b = std::string(64, 'a');
            entry.byte_size = fixture_size;
            catalog->entries.push_back(std::move(entry));
        }
        return catalog;
    }
    void run_seeding(std::shared_ptr<const Catalog>, const std::vector<SeedFile> &files,
                     const SeedOptions &options, std::atomic_bool &cancel, const SeedProgressCallback &) {
        if(!sharing_fixture)return;
        require(options.live_upload_limit && options.user_opt_in,"manager supplied an active budget and enabled sharing");
        {
            std::lock_guard guard(fixture_mutex);
            offered_files.clear();
            for(const auto &file:files)offered_files.insert(file.filename);
        }
        while(!cancel.load()) {
            observed_limit.store(options.live_upload_limit->load());
            std::this_thread::sleep_for(5ms);
        }
        observed_limit.store(0);
    }
}

MapDownloader::MapDownloader(const std::string &) {}
MapDownloader::~MapDownloader() { if (dispatch_thread.joinable()) dispatch_thread.join(); }
void MapDownloader::set_config_directory(const fs::path &) {}
void MapDownloader::set_p2p(bool, bool, std::shared_ptr<const ChimeraP2P::Entry> entry, const fs::path &) {
    selected_entry = std::move(entry);
}
void MapDownloader::cancel() noexcept { cancel_requested.store(true); }
MapDownloader::DownloadStage MapDownloader::get_status() noexcept { std::lock_guard lock(mutex); return status; }
bool MapDownloader::is_finished() noexcept { return get_status() >= DOWNLOAD_STAGE_COMPLETE; }
std::string MapDownloader::get_message() { return "Fixture failed once"; }
MapDownloader::Statistics MapDownloader::statistics() {
    Statistics value;
    value.source = "Fixture";
    value.total = fixture_size;
    value.downloaded = 50;
    value.download_speed = 5000;
    return value;
}
void MapDownloader::download(const char *name, const char *path, const char *) {
    map = name;
    output_file = path;
    status = DOWNLOAD_STAGE_DOWNLOADING;
    dispatch_thread = std::thread([this] {
        bool fail = false;
        {
            std::lock_guard lock(fixture_mutex);
            starts.push_back(map);
            if (selected_entry) source_starts.emplace_back(map,selected_entry->info_hash);
            if (fail_once == map) { fail_once.clear(); fail = true; }
        }
        while (!fail && !cancel_requested.load()) {
            {
                std::lock_guard lock(fixture_mutex);
                if (released.contains(map)) break;
            }
            std::this_thread::sleep_for(10ms);
        }
        std::lock_guard lock(mutex);
        if (cancel_requested.load()) status = DOWNLOAD_STAGE_CANCELED;
        else if (fail) status = DOWNLOAD_STAGE_FAILED;
        else {
            const auto bytes = map_bytes(map);
            std::ofstream output(output_file, std::ios::binary);
            output.write(bytes.data(), bytes.size());
            output.close();
            status = output ? DOWNLOAD_STAGE_COMPLETE : DOWNLOAD_STAGE_FAILED;
        }
    });
}

#include "collections_feed/worker_checks.inc"

int main(int argc, char **argv) {
    try {
        if (argc == 5 && std::string_view(argv[1]) == "--receive-shared-feed") {
            receive_shared_feed(fs::absolute(argv[2]), fs::absolute(argv[3]), argv[4]);
            return 0;
        }
        if (argc == 6 && std::string_view(argv[1]) == "--signed-feed") {
            test_signed_feed(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5]);
            return 0;
        }
        require(argc == 2, "Provide one unused test directory");
        test_root = fs::absolute(argv[1]);
        require(fs::create_directory(test_root), "Existing test directory");
        std::string status;
        require(!Maps::scan_installed(status) && Maps::p2p_enabled(true),
                "join notification before opening the panel preserves configured P2P");
        Maps::initialize(test_root, test_root, {}, false);
        require(Maps::refresh_catalog(status), status);
        wait_for([] { return Maps::snapshot()->catalog().size() == names.size(); }, "fixture catalog");
        auto view = Maps::snapshot();
        auto entry_id = [&](std::string_view name) {
            const auto entry = std::find_if(view->catalog().begin(),view->catalog().end(),
                [&](const auto &row) {return row.map_name==name;});
            require(entry!=view->catalog().end(),"Expected map in catalog");
            return entry->id;
        };
        auto add = [&](std::string_view name) {
            require(Maps::enqueue(entry_id(name), status), status);
        };
        auto job = [](std::string_view id) {
            const auto view = Maps::snapshot();
            for (const auto &row : view->jobs) if (row.id == id) return row;
            return Maps::Job{};
        };
        add("one");add("two");
        wait_for([&]{return job("1").active && job("2").active;}, "two simultaneous transfer slots");
        add("three");add("four");add("five");
        require(!Maps::enqueue(entry_id("one"),status), "Same map cannot enter twice");
        require(Maps::set_priority("5",2,status), status);
        require(Maps::pause("4",status),status);
        wait_for([&]{return job("4").paused && job("4").resumable;}, "queued pause observed");
        require(Maps::pause("1",status),status);
        wait_for([&]{return job("1").paused && job("5").active;}, "active pause frees next slot for highest priority");
        require(!job("3").active && !job("4").active, "lower priority and paused requests wait");
        require(Maps::cancel("3",status),status);
        require(Maps::resume("1",status),status);
        release("two");
        wait_for([&]{return job("2").status=="Installed" && job("1").active;}, "resume starts a new worker");
        release("five");
        release("one");
        wait_for([&]{return job("1").status=="Installed" && job("5").status=="Installed";}, "resumed and priority jobs install");
        {
            std::lock_guard lock(fixture_mutex);
            require(std::find(starts.begin(),starts.end(),"three")==starts.end(),"canceled queued request never started");
            fail_once="three";
        }
        require(Maps::retry("3",status),status);
        wait_for([&]{return job("3").status=="Failed" && job("3").retryable;}, "failed request permits retry");
        require(Maps::retry("3",status),status);
        release("three");
        wait_for([&]{return job("3").status=="Installed";}, "retry installs");
        require(Maps::resume("4",status),status);
        wait_for([&]{return job("4").active && job("4").download_speed>0;}, "paused queued request resumes and reports telemetry");
        Maps::set_game_activity(false);
        require(Maps::scan_installed(status),status);
        wait_for([]{
            const auto view=Maps::snapshot();
            return view->installed().size()==4 &&
                std::all_of(view->installed().begin(),view->installed().end(),[](const auto &row){return row.can_remove;});
        },"installed inventory sees four removable maps");
        const auto local=Maps::snapshot();
        const auto &first=local->installed()[0],&second=local->installed()[1];
        require(local->installed_total_bytes==4*fixture_size && first.checksum==0x1234abcd,"inventory size and checksum");
        require(!Maps::remove_installed({first.id,second.id},local->installed_revision-1,status),"stale batch is refused");
        require(!Maps::remove_installed({first.id,first.id},local->installed_revision,status),"duplicate selection is refused");
        require(Maps::remove_installed({first.id,second.id},local->installed_revision,status),status);
        wait_for([]{return Maps::snapshot()->installed().size()==2;},"confirmed batch moved out of inventory");
        const auto removed=Maps::take_removed();
        require(removed.size()==2,"engine receives both removal notifications");
        require(!fs::exists(test_root/fs::path(first.title))&&!fs::exists(test_root/fs::path(second.title)),"both files quarantined");
        Maps::shutdown();
        require(!fs::exists(test_root/"four.map"),"shutdown never installs a canceled transfer");
        for (const auto &file : fs::directory_iterator(test_root)) {
            require(!file.path().filename().string().starts_with(".map-manager-"),"staging directory cleaned");
        }
        std::cout << "PASS two slots, FIFO/priority, queued/active pause, resume, cancel, retry, telemetry, inventory revisions, batch quarantine and cleanup\n";
        test_collections(test_root/"collections");
        test_sharing(test_root/"sharing");
        test_verify_all(test_root/"verify-all");
        return 0;
    } catch (const std::exception &error) {
        Maps::shutdown();
        std::cerr << error.what() << '\n';
        return 1;
    }
}
