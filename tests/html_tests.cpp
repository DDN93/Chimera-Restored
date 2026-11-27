#include "../source/chimera/src/map_downloader/fallback/html.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <random>
#include <fstream>
#include <iterator>
#include "../source/chimera/src/map_downloader/fallback/index.hpp"
using namespace ChimeraFallback::Html;
int main(int argc, char **argv) {
    bool external=false;
    const auto embedded=ChimeraFallback::halonet_index("",external);
    assert(!external && embedded["index"].size()==7123);
    assert(embedded["index"]["(h3)-battle_field"][0]=="(H3)-Battle_field");
    for(const auto *bad:{"{","[]","null","{\"format_version\":2,\"index\":{}}","{\"format_version\":1,\"index\":[]}"}) {
        const auto fallback=ChimeraFallback::halonet_index(bad,external);
        assert(!external && fallback==embedded);
    }
    auto updated=ChimeraFallback::halonet_index(R"({"format_version":1,"index":{"new_map":["New_Map"],"(h3)-battle_field":["(H3)-Battle_FIELD"],"bad":42}})",external);
    assert(external && updated["index"]["new_map"][0]=="new_map" && updated["index"]["new_map"][1]=="New_Map");
    assert(updated["index"]["(h3)-battle_field"][0]=="(H3)-Battle_field");
    assert(updated["index"]["(h3)-battle_field"][1]=="(H3)-Battle_FIELD");
    assert(!updated["index"].contains("bad"));
    assert(ChimeraFallback::halonet_index(std::string(4*1024*1024+1,'x'),external)==embedded && !external);
    std::cout<<"Embedded HaloNet: absent/invalid/oversized/update/retained names passed\n";
    assert(normalized_key("Sidewinder_2.0") == "sidewinder20");
    assert(absolute_url("https://haloce3.com/downloads/a/", "../../dl/a.zip") ==
           "https://haloce3.com/dl/a.zip");
    assert(absolute_url("https://haloce3.com/downloads/a/", "//cdn.example/a.zip") ==
           "https://cdn.example/a.zip");
    assert(absolute_url("https://haloce3.com/a", "javascript:alert(1)").empty());
    assert(absolute_url("https://haloce3.com/a", "file:///a").empty());
    assert(absolute_url("https://haloce3.com/a", "https://user@host/a").empty());
    assert(absolute_url("https://haloce3.com/a", "https://host\\evil/a").empty());
    assert(host("HTTPS://Example.COM:443/a") == "example.com");
    assert(
        visible_text("<p>Hello&nbsp;<b>world</b>!</p><script>evil()</script><style>bad</style>") ==
        "Hello world!");
    auto l = links("https://example.com/a/b",
                   "<a href='../d.zip?a=1&amp;b=2'><b>Down</b>load &#x41;&#65;</a><script><a "
                   "href='bad'>bad</a></script><a href=//cdn.example/e.map>Raw</a>");
    assert(l.size() == 2 && l[0].url == "https://example.com/d.zip?a=1&b=2" &&
           l[0].label == "Download AA");
    assert(l[1].url == "https://cdn.example/e.map");
    auto actions = download_actions(
        "https://www.halomaps.org/hce/detail.cfm?fid=12",
        "<form action=dl.cfm method=post><input type=hidden name=fid value='12'><input type=submit "
        "name=B1 value='Download'></form><form action='search.cfm'><input name=search "
        "value=x></form><a href='a.zip'>Zip</a>");
    assert(actions.size() == 2 && actions[0].method == "GET" && actions[1].method == "POST");
    assert(actions[1].url == "https://www.halomaps.org/hce/dl.cfm" &&
           actions[1].fields.size() == 2);
    auto buttons = download_actions(
        "https://www.halomaps.org/hce/a",
        "<form><input name=fid value=1><button name=go>Download now</button></form>");
    assert(buttons.size() == 1 && buttons[0].fields[1].second == "Download now");
    assert(
        ce3_matches("test_map", "<b>Map Name:</b> Test_Map.map <b>Size:</b> 10MB", "Other title"));
    assert(ce3_matches("second", "Map Name: first.map, second.map Size: 1", "Wrong"));
    assert(!ce3_matches("test_map", "Map Name: wrong.map Size: 1", "test_map"));
    assert(ce3_matches("test_map", "No metadata", "Test Map"));
    assert(!ce3_matches("", "No metadata", ""));
    auto downloads = ce3_downloads(
        "https://haloce3.com/downloads/test/",
        "<a href='/downloads/test/'>Download</a><a href='https://cdn.example/test.zip'>Download "
        "Test</a><a href='/unrelated.zip'>Other</a>",
        "test");
    assert(downloads.size() == 2 && downloads[0].url == "https://cdn.example/test.zip");
    auto ce3_nav = ce3_downloads(
        "https://haloce3.com/downloads/test/",
        "<a href='/ce/'>Map Downloads</a><a href='/category/downloads/'>CE Downloads</a><a "
        "href='?share=twitter'>Share</a><a href='/downloads/another/'>Another map</a><a "
        "href='/ccount/click.php?id=215'>Download</a>",
        "test");
    assert(ce3_nav.size() == 1 && ce3_nav[0].url == "https://haloce3.com/ccount/click.php?id=215");
    auto hostile = download_actions(
        "https://www.halomaps.org/hce/a",
        "<form action='javascript:alert(1)'><input name=fid "
        "value=1><button>Download</button></form><form action='/dl.cfm' method=POST><input "
        "name=fid value='1&amp;admin=1'><input name=submit value='Download'></form>");
    assert(hostile.size() == 1 && hostile[0].fields[0].second == "1&admin=1");
    assert(
        download_actions("https://example.com/a",
                         "<form action='https://user@evil/dl.cfm'><input name=fid value=1></form>")
            .empty());
    auto entries = halomaps_entries(
        "https://www.halomaps.org/hce/index.cfm",
        "<a href='detail.cfm?fid=123'><img src=x></a><a href='detail.cfm?fid=123'><strong>Test "
        "Map</strong></a><a href='https://evil.example/detail.cfm?fid=9'>Evil</a><a "
        "href='index.cfm?fid=99'>Second</a>");
    assert(entries.size() == 2 && entries[0].label == "Test Map" &&
           entries[1].url == "https://www.halomaps.org/hce/detail.cfm?fid=99");
    bool threw = false;
    try {
        visible_text(std::string(4 * 1024 * 1024 + 1, 'x'));
    } catch (const std::runtime_error &) {
        threw = true;
    }
    assert(threw);
    // Exactly-at-limit entity-free hostile text must remain linear-time.
    const std::string ampersands(4 * 1024 * 1024, '&');
    assert(visible_text(ampersands) == ampersands);
    // Optional captured live pages; no network access is used by these tests.
    if (argc > 1) {
        std::ifstream file(argv[1]);
        assert(file);
        std::string html((std::istreambuf_iterator<char>(file)), {});
        auto live = halomaps_entries("https://www.halomaps.org/hce/index.cfm", html);
        bool matched = false;
        for (const auto &entry : live)
            if (entry.label == "Hugeass" &&
                entry.url == "https://www.halomaps.org/hce/detail.cfm?fid=1196")
                matched = true;
        assert(matched);
    }
    if (argc > 2) {
        std::ifstream file(argv[2]);
        assert(file);
        std::string html((std::istreambuf_iterator<char>(file)), {});
        assert(ce3_matches("[h3]new_mombasa", html, "[H3]New_Mombasa"));
        auto live = ce3_downloads(
            "https://haloce3.com/downloads/multiplayer/modified-multiplayer/h3new_mombasa/", html,
            "[h3]new_mombasa");
        assert(!live.empty() && live[0].url == "https://haloce3.com/ccount/click.php?id=215");
    }
    // Deterministic malformed-input corpus: no recursion, crashes, or sanitizer faults.
    std::mt19937 random(11092026);
    const std::string chars = "<>/\\\"'=&;# abcdef0123456789\n\t";
    for (int i = 0; i < 2000; ++i) {
        std::string malformed;
        for (unsigned n = 0, size = random() % 2048; n < size; ++n)
            malformed += chars[random() % chars.size()];
        try {
            visible_text(malformed);
            links("https://example.com/a", malformed);
            download_actions("https://example.com/a", malformed);
            ce3_matches("test", malformed, "Other");
        } catch (const std::runtime_error &) {
        }
    }
    std::cout << "HTML helper assertions and 2000 malformed-input cases passed\n";
}
