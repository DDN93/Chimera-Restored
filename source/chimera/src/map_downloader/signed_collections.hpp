// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "collections_catalog.hpp"
#include "p2p/catalog.hpp"
#include <filesystem>

namespace ChimeraCollections::Signed {
    using PublicKey = ChimeraP2P::PublicKey;
    inline constexpr std::string_view context = "chimera-restored-collections 1\n";
    inline constexpr std::size_t max_bundle_bytes = context.size() + 128 + 1 + 16 + 1 + max_document_bytes;

    struct Snapshot {
        std::uint64_t serial = 0;
        std::string document;
        Catalog catalog;
        std::string local_document;
    };

    // Wire/cache format: context, 128 hex signature digits, LF, canonical
    // decimal serial, LF, exact JSON bytes. The signature omits its own line.
    // All three functions preserve out on failure. The caller supplies the
    // pinned collections key and the release's minimum serial.
    bool verify(std::string_view bundle, const PublicKey &key, std::uint64_t floor,
                Snapshot &out, std::string &error);
    bool read_cache(const std::filesystem::path &file, const PublicKey &key, std::uint64_t floor,
                    Snapshot &out, std::string &error);
    // The cache directory must already exist. Cross-process writers compare
    // against the authenticated on-disk serial while holding a filesystem lock.
    bool accept(const std::filesystem::path &file, std::string_view bundle, const PublicKey &key,
                std::uint64_t floor, Snapshot &out, std::string &error);
}
