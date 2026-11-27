// SPDX-License-Identifier: GPL-3.0-only
// Authenticated adapter for the published Fractum map-torrent text format.
// Independently implemented; this is not OpenCE's game/catalog implementation.
// Protocol reference: FractumSeraph/OpenCE docs/map_torrents.md and its public
// key data at commit 294f0b7e965e8f5a8b89f6a182e4f014626bc8cb.
#ifndef CHIMERA_P2P_CATALOG_HPP
#define CHIMERA_P2P_CATALOG_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ChimeraP2P {
    using PublicKey = std::array<std::uint8_t,32>;
    inline constexpr std::string_view CATALOG_CONTEXT = "fractum-halo-map-index 1\n";
    inline constexpr std::size_t MAX_CATALOG_BYTES = 16U * 1024U * 1024U;
    inline constexpr std::size_t MAX_CATALOG_ENTRIES = 20000;
    inline constexpr PublicKey FRACTUM_RELEASE_KEY = {
        0xc1,0x20,0x6c,0xa2,0xbe,0xca,0x78,0xe1,0x1c,0xb1,0x05,0x30,0xdd,0x6e,0x73,0x3c,
        0x45,0x61,0xa6,0xf1,0x76,0x2d,0x49,0x5d,0xb1,0xa6,0x62,0x53,0xf3,0x5a,0x24,0x3e
    };
    inline constexpr PublicKey FRACTUM_RECOVERY_KEY = {
        0xbb,0x14,0x21,0xe0,0x14,0x7f,0x12,0x10,0xa8,0x44,0x65,0x32,0xf6,0x70,0x96,0xfc,
        0xe8,0x87,0xc7,0xb5,0x97,0x87,0x5c,0x55,0x27,0x12,0x98,0xe4,0x71,0x88,0xf8,0xd3
    };
    std::vector<PublicKey> default_fractum_keys();

    enum class Family { custom_edition, resource };
    struct Entry {
        std::string filename;
        std::string info_hash;   // SHA-1 of canonical v1 torrent info, 40 lowercase hex.
        std::string blake2b;     // BLAKE2b-256 of the exact complete file, 64 hex.
        std::string share_hash;  // OpenCE map-sharing identity, distinct from info_hash.
        std::uint64_t byte_size = 0;
        std::uint32_t piece_length = 0;
        std::uint32_t version = 0; // Header checksum; NOT a chronological version.
        Family family = Family::custom_edition;
        std::string halonet_zip;  // Basename only; caller uses a fixed provider origin.
        std::uint32_t halomaps_id = 0;
        // Several different archives may contain the same exact map. Preserve
        // all advertised sources; the singular fields above alias the first.
        std::vector<std::string> halonet_zips;
        std::vector<std::uint32_t> halomaps_ids;
    };

    struct Catalog {
        std::uint64_t serial = 0;
        unsigned trusted_key_index = 0;
        std::vector<Entry> entries;
        // No name-only guessing when several versions have the same filename.
        // A specified checksum is matched exactly, including an explicit zero.
        const Entry *find(std::string_view filename, std::optional<std::uint32_t> version,
                          std::string &error) const noexcept;
    };

    // Verifies Ed25519(context || exact raw document) BEFORE parsing any fields.
    // Signature is exactly 128 hex digits, optionally surrounded by ASCII whitespace.
    // All failures leave `out` unchanged. Serial >= minimum_serial is accepted.
    // This authenticates catalog identity; it does not certify map-engine safety,
    // distribution rights, or authorize sharing proprietary/resource files.
    bool verify_catalog(std::string_view document, std::string_view signature,
                        const std::vector<PublicKey> &trusted_keys,
                        std::uint64_t minimum_serial, Catalog &out,
                        std::string &error) noexcept;

    // BLAKE2b-256, not the first half of a BLAKE2b-512 digest.
    // For files use crypto/monocypher.h: init(ctx,32), update(), final().
    std::string blake2b256_hex(std::string_view bytes);
}
#endif
