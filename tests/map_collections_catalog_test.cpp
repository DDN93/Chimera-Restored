// SPDX-License-Identifier: GPL-3.0-only
#include "map_downloader/collections_catalog.hpp"

#include <iostream>
#include <stdexcept>

namespace {
    using namespace ChimeraCollections;
    constexpr char hash[] = "f26d55f8379dd1218818175ad22be611a6c20741bd0ca68978feac926ea6ac78";
    constexpr char other_hash[] = "F26D55F8379DD1218818175AD22BE611A6C20741BD0CA68978FEAC926EA6AC79";
    unsigned checks = 0;

    void require(bool value, const char *description) {
        ++checks;
        if (!value) throw std::runtime_error(description);
    }

    std::string map(std::string_view name, std::string_view digest = hash, std::string_view extra = {}) {
        return "{\"name\":\"" + std::string(name) + "\",\"blake2b\":\"" + std::string(digest) + "\"" + std::string(extra) + "}";
    }

    std::string group(std::string_view id, std::string_view kind, std::string_view maps) {
        return "{\"id\":\"" + std::string(id) + "\",\"title\":\"Collection\",\"kind\":\"" + std::string(kind) +
            "\",\"maps\":[" + std::string(maps) + "]}";
    }

    std::string document(std::string_view collections) {
        return "{\"schema_version\":1,\"collections\":[" + std::string(collections) + "]}";
    }

    std::string one_map(std::string_view member) { return document(group("fixture", "campaign", member)); }

    std::string numbered(unsigned count, const auto &make) {
        std::string result;
        for (unsigned i = 0; i < count; ++i) {
            if (i) result += ',';
            result += make(i);
        }
        return result;
    }

    void rejected(std::string_view input, const char *description) {
        Catalog catalog{{Collection{"keep", "Keep", Kind::campaign, {{"keep_map", "Original title", hash, 0}}}}};
        std::string error;
        require(!parse_catalog(input, catalog, error), description);
        require(!error.empty(), "failure reports a reason");
        require(catalog.collections.size() == 1 && catalog.collections[0].id == "keep" &&
            catalog.collections[0].members.size() == 1 && catalog.collections[0].members[0].name == "keep_map",
            "failure preserves the last valid catalog");
    }
}

int main() {
    try {
        Catalog catalog;
        std::string error = "previous error";
        const auto example = document(
            group("Story", "campaign", map("z_intro", hash, R"(,"title":"\u65e5\u672c\u8a9e","checksum":"00000000")") +
                "," + map("A_Finale", other_hash, R"(,"checksum":"90AbcDEF")")) + "," +
            group("waves", "firefight", map("z_intro")) + "," +
            group("Arena", "multiplayer", map("z_intro", other_hash) + "," + map("multi-map one")));
        const auto parsed = parse_catalog(example, catalog, error);
        if (!parsed) std::cerr << error << '\n';
        require(parsed, "three collection kinds parsed");
        require(error.empty() && catalog.collections.size() == 3, "valid result replaces stale result");
        require(catalog.collections[0].id == "story" && catalog.collections[0].kind == Kind::campaign &&
            catalog.collections[1].id == "waves" && catalog.collections[1].kind == Kind::firefight &&
            catalog.collections[2].id == "arena" && catalog.collections[2].kind == Kind::multiplayer,
            "collection order, default folding and kinds preserved");
        const auto &missions = catalog.collections[0].members;
        require(missions.size() == 2 && missions[0].name == "z_intro" && missions[1].name == "a_finale",
            "mission order follows list");
        require(missions[0].title == "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e" && missions[1].title == "a_finale",
            "display titles preserve Unicode and default to basename");
        require(missions[0].checksum == 0 && missions[1].checksum == 0x90abcdef,
            "header checksum preserves explicit zero and uppercase hex");
        require(!catalog.collections[1].members[0].checksum, "missing header checksum is distinct from zero");
        require(missions[1].blake2b == "f26d55f8379dd1218818175ad22be611a6c20741bd0ca68978feac926ea6ac79",
            "expected file hash canonicalized");
        require(catalog.collections[1].members[0].blake2b == missions[0].blake2b &&
            catalog.collections[2].members[0].blake2b != missions[0].blake2b,
            "identical and versioned maps may be referenced in separate collections");
        require(catalog.collections[2].members[1].name == "multi-map one", "playable ASCII names with spaces");
        require(parse_catalog(document(""), catalog, error) && catalog.collections.empty(), "valid empty catalog clears snapshot");

        rejected("", "empty input rejected");
        rejected("[]", "root must be an object");
        rejected(R"({"schema_version":2,"collections":[]})", "unsupported version rejected");
        rejected(R"({"schema_version":1.0,"collections":[]})", "nonintegral schema value rejected");
        rejected(R"({"schema_version":"1","collections":[]})", "schema is numeric");
        rejected(R"({"schema_version":1,"collections":null})", "collections must be an array");
        rejected(R"({"schema_version":1,"collections":[],"collections":[]})", "duplicate object field rejected");
        rejected(R"({"schema_version":1,"collections":[],"url":"https://example.test/untrusted"})", "untrusted source field rejected");
        rejected(document(group("fixture", "other", map("test_map"))), "unknown kind rejected");
        rejected(document(group("fixture", "campaign", "")), "empty group rejected");
        rejected(document(group("Halo-Original", "campaign", map("test_map"))), "reserved original group ID rejected");
        rejected(document(group("two groups", "campaign", map("test_map"))), "group ID with whitespace rejected");
        rejected(document(group("same", "campaign", map("test_map")) + "," + group("SAME", "firefight", map("different"))),
            "case-insensitive duplicate group ID rejected");
        rejected(one_map(map("same") + "," + map("SAME", other_hash)), "two versions of one name in a group fail");
        rejected(one_map(R"({"name":"test_map"})"), "missing strong map identity rejected");
        rejected(one_map(map("test_map", "1234")), "short map hash rejected");
        rejected(one_map(map("test_map", std::string(64, '0'))), "all-zero map hash rejected");
        rejected(one_map(map("test_map", std::string(64, 'x'))), "non-hexadecimal map hash rejected");
        rejected(one_map(map("test_map", hash, R"(,"checksum":"0x000010")")), "noncanonical checksum rejected");
        rejected(one_map(map("test_map", hash, R"(,"checksum":12345678)")), "checksum field must be an eight-digit hex string");
        rejected(one_map(map("test_map", hash, R"(,"path":"test_map.map")")), "no path field");
        rejected(one_map(map("test_map", hash, R"(,"command":"map_name evil")")), "no command field");
        rejected(one_map(map("test_map", hash, R"(,"\u006eame":"other")")), "escaped duplicate map field rejected");
        rejected(one_map(map("test_map", hash, R"(,"title":"bad\nline")")), "line break in display text rejected");
        rejected(one_map(map("test_map", hash, R"(,"title":"bad\u0000tail")")), "NUL in display text rejected");
        rejected(one_map(map("test_map", hash, ",\"title\":\"" + std::string(1, char(0xc0)) + "\"")), "invalid UTF-8 rejected");
        for (const auto *name : {"../map", "volume:map", "test_map.map", ".hidden", "CON", "LPT5", "ui", "bitmaps",
                                  "sounds", "loc", "custom_bitmaps", "temp ", " trailing", "map."})
            rejected(one_map(map(name)), "unplayable or unsafe map basename rejected");
        rejected(document(group("fixture", "campaign", map("test_map"))) + "true", "trailing JSON rejected");
        rejected(document("") + std::string("\0tail", 5), "literal NUL cannot conceal trailing non-JSON bytes");
        rejected(std::string(max_document_bytes + 1, ' '), "byte limit enforced");
        rejected(std::string(1000, '[') + std::string(1000, ']'), "JSON nesting bounded during parse");
        rejected(R"({"schema_version":1,"collections":[)" + numbered(17000, [](unsigned) { return "0"; }) + "]}",
            "JSON event budget enforced");

        const auto large_group = numbered(max_collection_maps, [](unsigned i) { return map("map-" + std::to_string(i)); });
        require(parse_catalog(one_map(large_group), catalog, error), "collection at map limit accepted");
        rejected(one_map(large_group + "," + map("one_more")), "per-collection limit enforced");
        const auto many_groups = numbered(max_collections, [](unsigned i) { return group("group-" + std::to_string(i), "campaign", map("one")); });
        require(parse_catalog(document(many_groups), catalog, error), "catalog at group limit accepted");
        rejected(document(many_groups + "," + group("one-more", "campaign", map("one"))), "group limit enforced");
        const auto many_maps = numbered(max_total_maps / max_collection_maps, [&](unsigned i) {
            return group("group-" + std::to_string(i), "multiplayer", large_group);
        });
        require(parse_catalog(document(many_maps), catalog, error), "catalog at total map limit accepted");
        rejected(document(many_maps + "," + group("one-more", "campaign", map("one"))), "total map limit enforced");
        std::cout << checks << " collections schema checks passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
