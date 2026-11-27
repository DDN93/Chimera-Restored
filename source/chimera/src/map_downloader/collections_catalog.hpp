// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ChimeraCollections {
    inline constexpr char catalog_filename[] = "map_collections.json";
    inline constexpr std::size_t max_document_bytes = 1024 * 1024;
    inline constexpr std::size_t max_collections = 128;
    inline constexpr std::size_t max_collection_maps = 128;
    inline constexpr std::size_t max_total_maps = 1024;

    enum class Kind { campaign, firefight, multiplayer };

    struct Member {
        std::string name;   // Canonical Halo CE basename without .map.
        std::string title;  // Optional display title. Defaults to name.
        std::string blake2b; // BLAKE2b-256, canonical lowercase hexadecimal.
        std::optional<std::uint32_t> checksum;
    };

    struct Collection {
        std::string id, title;
        Kind kind;
        std::vector<Member> members;
    };

    struct Catalog {
        std::vector<Collection> collections;
    };

    // Schema 1, curated data only. Transport sources come from the separate
    // authenticated P2P index. A failure leaves out unchanged.
    bool parse_catalog(std::string_view document, Catalog &out, std::string &error);
}
