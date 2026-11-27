// SPDX-License-Identifier: GPL-3.0-only
// A real HTTPS fixture serves the release-signed public document supplied by the caller.
namespace {
    void receive_shared_feed(const fs::path &root, const fs::path &profile, const std::string &url) {
        require(fs::create_directory(root), "new directory for the second client");
        Maps::initialize(root, profile, {}, false, root, false, root/"map_collections.json", {}, url);
        wait_for([] { return Maps::snapshot()->signed_collection_serial > 0; }, "second client received signed release");
        Maps::shutdown();
        std::cout<<"PASS second client published signed cache\n";
    }

    void test_signed_feed(const fs::path &root, const fs::path &release, const fs::path &web_file,
                          const std::string &https) {
        namespace C = ChimeraCollections;
        require(fs::create_directory(root), "new isolated client directory");
        require(!fs::exists(web_file), "new HTTPS resource for this test");
        const auto config = root / "profile";
        const auto maps = root / "maps";
        fs::create_directory(config);
        fs::create_directory(maps);
        const auto local = root / "map_collections.json";
        const auto cache = config / "map_collections.signed";
        const auto log = config / "map_collections_update.log";
        const auto bundle = read_fixture(release);
        const std::string legacy =
#include "map_downloader/collections_defaults.inc"
        ;
        write_fixture(local, legacy);
        write_fixture(root / "collections-feed.url", https + "\r\n");
        auto boot = [&] { Maps::initialize(maps,config,{},false,maps,false,local); };
        auto seen = [&](std::string_view part) {
            return fs::exists(log) && read_fixture(log).find(part) != std::string::npos;
        };
        auto live = [&](std::size_t count) {
            const auto s=Maps::snapshot();
            return s && !s->collections_refreshing && s->collections().size()==count;
        };
        boot();
        wait_for([&]{return live(3) && seen("HTTP 503");}, "legacy startup during publisher outage");
        require(!Maps::p2p_enabled() && !Maps::sharing_enabled(), "both torrent switches disabled");
        write_fixture(root/"first-client-offline", "ready");
        wait_for([&]{return fs::exists(root/"second-client-finished");}, "independent client updates shared profile");
        require(live(3) && !Maps::snapshot()->signed_collection_serial && read_fixture(cache)==bundle,
                "older live client and newer disk cache before Refresh");
        std::string status;
        require(Maps::refresh_collections(status),"refresh while remote publisher is unavailable");
        wait_for([&]{return live(20) && Maps::snapshot()->signed_collection_serial>0 &&
                            seen("adopted verified shared cache serial=");}, "live client adopts other client's cache after HTTP 503");
        require(read_fixture(local)==legacy,"adoption leaves user's file intact");
        std::cout<<"PASS same live process adopted a second client's signed cache while publisher returned 503\n";
        Maps::shutdown();
        fs::remove(cache); // Begin the independent cold-start case with an empty, disposable profile cache.

        write_fixture(web_file,bundle);
        boot(); // No request from the UI: first-launch update must run on its own.
        wait_for([&]{return live(20) && Maps::snapshot()->signed_collection_serial>0;}, "automatic feed while sharing and P2P are disabled");
        const auto updated=Maps::snapshot();
        require(updated->signed_local_catalog && updated->signed_local_catalog->find("firefight-airlock")!=std::string::npos,
                "published playable levels available to Local from the same feed");
        require(read_fixture(local)==legacy && read_fixture(cache)==bundle,"legacy file preserved, verified envelope persisted");
        require(C::use_distributed_local(false,{},false) && C::use_distributed_local(true,C::legacy_local_document,true) &&
                C::use_distributed_local(true,C::FeedConfig::local_document,true) &&
                !C::use_distributed_local(true,C::legacy_local_document,false) &&
                !C::use_distributed_local(true,"{\"schema_version\":1,\"groups\":[]}",true),
                "legacy/current, custom and missing Local precedence");
        std::string invalid=bundle;
        invalid.back()^=1;
        write_fixture(web_file,invalid);
        require(Maps::refresh_collections(status), "manual refresh request");
        wait_for([&]{return seen("retained serial="+std::to_string(updated->signed_collection_serial)) &&
                            Maps::snapshot()->signed_collection_serial==updated->signed_collection_serial;},
                 "invalid signed update was refused");
        require(read_fixture(cache)==bundle,"invalid remote leaves last good cache");
        Maps::shutdown();
        fs::remove(web_file);
        const auto before_log=fs::file_size(log);
        boot();
        wait_for([&]{return live(20) && fs::file_size(log)>before_log && seen("cache accepted serial=");},
                 "restart offline with last verified cache");
        Maps::shutdown();
        write_fixture(local,R"json({"schema_version":1,"collections":[{"id":"mine","title":"My collection","kind":"firefight","maps":[{"name":"first","blake2b":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"}]}]})json");
        boot();
        wait_for([&]{return live(1) && Maps::snapshot()->signed_collection_serial==updated->signed_collection_serial;},
                 "custom Collections overrides authenticated release");
        require(Maps::snapshot()->collections()[0].id=="mine","custom collection shown");
        Maps::shutdown();
        std::cout<<"PASS automatic HTTPS feed with both P2P switches off, legacy 3 to 20, Local view, local overrides, invalid update and offline restart\n";
    }
}
