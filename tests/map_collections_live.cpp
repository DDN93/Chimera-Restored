// SPDX-License-Identifier: GPL-3.0-only
// Optional live HTTP exercise. Run only on a backed-up Halo test copy.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "map_downloader/map_manager.hpp"
#include "map_downloader/p2p/provider.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace fs = std::filesystem;
namespace Maps = Chimera::Maps;
using namespace std::chrono_literals;

namespace {
    using State = Maps::CollectionMemberState;
    struct ExpectedMap {
        std::string_view name, title, blake2b;
        std::uint64_t bytes;
        std::uint32_t checksum;
    };
    constexpr std::array battlecity{
        ExpectedMap{"battlecity_lvl1", "BattleCity 1", "2f2afcf0604bde9fff674484fe89913ce895cef82d8f07f00e0858e636a4e58e", 9384192, 0x544faaa5},
        ExpectedMap{"battlecity_lvl9", "BattleCity 9", "ea8b4d8f9ac74a86d53c7852da6bdb31a1374aae3d89c180a4a5ed2688ae1b2a", 9405160, 0x0a207e98},
        ExpectedMap{"battlecity_lvl22", "BattleCity 22", "e88f3e48c13da8d17c7b5db0ccf5b8ac6d45a169de5b68ad44377a26b582ad9d", 9403743, 0x7282d825},
    };

    void require(bool result, std::string_view reason) {
        if (!result) throw std::runtime_error(std::string(reason));
    }

    fs::path checked_directory(const fs::path &path) {
        require(path.is_absolute() && path.root_name() == L"C:", "Use an absolute local C: directory");
        auto prefix = path.root_path();
        for (const auto &part : path.relative_path()) {
            require(part != L".." && part != L"." && !part.empty() &&
                part.native().find_first_of(L":*?") == std::wstring::npos,
                "Unsafe directory path component");
            prefix /= part;
            const auto attributes = GetFileAttributesW(prefix.c_str());
            require(attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !(attributes & FILE_ATTRIBUTE_REPARSE_POINT), "Directory must already exist and cannot be a reparse point");
        }
        return fs::canonical(path);
    }

    bool child_of(const fs::path &path, const fs::path &parent) {
        const auto relative = path.lexically_relative(parent);
        return !relative.empty() && relative != L"." && *relative.begin() != L".." && !relative.is_absolute();
    }

    bool plain_file(const fs::path &path) {
        const auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            require(GetLastError() == ERROR_FILE_NOT_FOUND, "Cannot inspect expected file");
            return false;
        }
        require(!(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                "Expected a plain file, without redirection");
        return true;
    }

    template<class Predicate>
    std::shared_ptr<const Maps::Snapshot> wait_for(Predicate predicate, std::chrono::seconds timeout,
                                                    std::string_view stage) {
        const auto until = std::chrono::steady_clock::now() + timeout;
        do {
            auto view = Maps::snapshot();
            if (view && predicate(*view)) return view;
            std::this_thread::sleep_for(50ms);
        } while (std::chrono::steady_clock::now() < until);
        const auto last = Maps::snapshot();
        throw std::runtime_error("Timed out waiting for " + std::string(stage) + (last ?
            " (" + last->collections_message + " / " + last->message + ")" : ""));
    }

    const Maps::Collection *find(const Maps::Snapshot &view, std::string_view id) {
        const auto &groups = view.collections();
        const auto found = std::find_if(groups.begin(), groups.end(), [&](const auto &group) { return group.id == id; });
        return found == groups.end() ? nullptr : &*found;
    }

    void require_members(const Maps::Snapshot &view, std::string_view id, Maps::CollectionKind kind,
                         std::initializer_list<std::string_view> expected) {
        const auto *group = find(view, id);
        require(group && group->kind == kind && group->members.size() == expected.size(),
                "Unexpected collection identity, kind or count: " + std::string(id));
        auto expected_member = expected.begin();
        for (const auto &member : group->members) {
            require(member.map_name == *expected_member++ && member.bytes != 0,
                    "Unresolved map or changed member order in " + std::string(id));
        }
    }

    void verify(const ChimeraP2P::Catalog &catalog, const ExpectedMap &expected, const fs::path &file) {
        std::string error;
        const auto *source = catalog.find(std::string(expected.name) + ".map", expected.checksum, error);
        require(source && source->byte_size == expected.bytes && source->blake2b == expected.blake2b,
                "Signed index version changed for " + std::string(expected.name));
        require(plain_file(file), "Map missing: " + std::string(expected.name));
        ChimeraP2P::verify_file_identity(*source, file, std::atomic_bool{false});
        std::cout << "VERIFIED " << expected.name << " bytes=" << expected.bytes
                  << " blake2b256=" << expected.blake2b << '\n';
    }

    struct ManagerScope {
        ~ManagerScope() { Maps::shutdown(); }
    };
}

int main(int argc, char **argv) {
    try {
        require(argc == 6 && std::string_view(argv[1]) == "--test-copy",
                "Usage: map_collections_live --test-copy <copy> <download maps> <empty log dir> <primary maps>");
        const auto game = checked_directory(L"C:\\HaloCE-Dev\\game");
        const auto copy = checked_directory(argv[2]);
        const auto download = checked_directory(argv[3]);
        const auto config = checked_directory(argv[4]);
        const auto primary = checked_directory(argv[5]);
        require(copy.parent_path() == game && copy.filename().native().starts_with(L"test_") &&
            copy.filename().native().size() > 5 && plain_file(copy / "haloce.exe"), "Expected a named Halo test copy");
        require(child_of(download, copy) && child_of(primary, copy) && child_of(config, copy) &&
            download.filename() == L"maps" && primary.filename() == L"maps" &&
            config != download && config != primary && fs::is_empty(config),
            "All roots must be within that test copy, with an empty isolated log directory");

        auto path = [](const fs::path &root, const ExpectedMap &map) {
            return root / (std::string(map.name) + ".map");
        };
        const bool present_primary = plain_file(path(primary, battlecity[0]));
        const bool present_download = primary != download && plain_file(path(download, battlecity[0]));
        require(present_primary != present_download, "Prepare exactly one copy of BattleCity level 1");
        for (std::size_t i = 1; i < battlecity.size(); ++i) {
            require(!plain_file(path(primary, battlecity[i])) && !plain_file(path(download, battlecity[i])),
                    "BattleCity levels 9 and 22 must initially be absent in both roots");
        }

        ManagerScope scope;
        Maps::initialize(download, config, {}, false, primary, false);
        std::string status;
        if (!Maps::refresh_collections(status)) throw std::runtime_error(status);
        const auto initial = wait_for([](const Maps::Snapshot &view) {
            return !view.collections_refreshing && !view.refreshing && !view.collections().empty();
        }, 45s, "the signed catalog and collections inventory");
        require_members(*initial, "lumoria", Maps::CollectionKind::campaign,
                        {"lumoria_a", "lumoria_b", "lumoria_c", "lumoria_d"});
        require_members(*initial, "firefight-descent", Maps::CollectionKind::firefight, {"firefight-descent"});
        require_members(*initial, "battlecity", Maps::CollectionKind::multiplayer,
                        {battlecity[0].name, battlecity[1].name, battlecity[2].name});
        const auto &members = find(*initial, "battlecity")->members;
        require(members[0].state == State::installed && members[1].state == State::missing &&
            members[2].state == State::missing && initial->jobs.empty(), "Expected an exact local level 1 and two missing members");
        const auto catalog = ChimeraP2P::current_catalog();
        require(bool(catalog), "No authenticated catalog loaded");
        std::cout << "SIGNED CATALOG serial=" << catalog->serial << " entries=" << catalog->entries.size() << '\n';
        const auto existing = path(present_primary ? primary : download, battlecity[0]);
        verify(*catalog, battlecity[0], existing);
        const auto existing_time = fs::last_write_time(existing);

        if (!Maps::enqueue_collection("battlecity", status)) throw std::runtime_error(status);
        std::cout << status << '\n';
        const auto complete = wait_for([](const Maps::Snapshot &view) {
            for (const auto &job : view.jobs) {
                if (job.status == "Failed") throw std::runtime_error(job.title + " failed: " + job.error);
            }
            const auto *group = find(view, "battlecity");
            return !view.collections_refreshing && group && group->members.size() == battlecity.size() &&
                std::all_of(group->members.begin(), group->members.end(),
                            [](const auto &member) { return member.state == State::installed; });
        }, 140s, "both downloads to install and the collection to rescan");
        require(complete->jobs.size() == 2, "Only two missing members may enter the queue");
        for (std::size_t i = 0; i < complete->jobs.size(); ++i) {
            const auto &job = complete->jobs[i];
            const auto &expected = battlecity[i + 1];
            require(job.title == expected.title && job.total == expected.bytes && job.status == "Installed",
                    "Unexpected job identity, order, size or status");
            verify(*catalog, expected, path(download, expected));
        }
        require(fs::last_write_time(existing) == existing_time, "The already installed map was replaced or written");
        verify(*catalog, battlecity[0], existing);
        const auto installs = Maps::take_installed();
        require(installs.size() == 2 && std::all_of(installs.begin(), installs.end(), [](const auto &item) {
            return item.multiplayer && (item.name == battlecity[1].name || item.name == battlecity[2].name);
        }) && installs[0].name != installs[1].name, "Expected exactly two different multiplayer registrations");
        require(!Maps::enqueue_collection("battlecity", status), "A complete collection must queue zero maps");
        require(Maps::snapshot()->jobs.size() == 2, "Repeating enqueue added an unexpected job");
        std::cout << "PASS 3 ordered collection types, 1 exact skip, 2 ordered downloads, 3 verified maps, 0 on retry\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
