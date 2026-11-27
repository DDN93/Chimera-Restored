// SPDX-License-Identifier: GPL-3.0-only

#ifndef CHIMERA_MAP_LOADING_HPP
#define CHIMERA_MAP_LOADING_HPP

#include <cstdint>
#include <cstddef>
#include <optional>
#include <filesystem>

namespace Chimera {
    struct LoadedMap {
        std::string name;
        std::filesystem::path path;
        std::optional<std::uint32_t> tmp_file;
        std::optional<std::byte *> memory_location;
        std::size_t buffer_size;
        std::size_t decompressed_size;
        std::size_t loaded_size;
        std::size_t file_size;
        std::filesystem::file_time_type timestamp; // time it was modified
        // Keep the immutable input identity separate from path, which becomes
        // a decompressed temporary file for compressed maps without RAM cache.
        std::filesystem::path source_path;
        std::size_t source_size=0;
        std::filesystem::file_time_type source_timestamp{};
        std::uint64_t source_header_fingerprint=0;
    };

    struct CachedMapSource {
        std::filesystem::path source_path;
        std::size_t source_size=0;
        std::filesystem::file_time_type source_timestamp{};
        std::uint64_t source_header_fingerprint=0;
        bool is_current=false;
        bool identity_valid=false;
    };
    // No loading, unloading, rescanning or filesystem mutation. A present but
    // invalid identity must be treated as a refusal, not as an absent cache.
    std::optional<CachedMapSource> get_cached_map_source(const char *name) noexcept;

    /**
     * Get the loaded map
     * @param  name name of map
     * @return      reference to map if found, or nullptr
     */
    LoadedMap *get_loaded_map(const char *name) noexcept;

    /**
     * Set up loading maps outside of the maps directory
     */
    void set_up_map_loading();
    void initialize_client_map_manager();

    /**
     * Load the map
     * @param map_name map to load
     * @return         loaded map
     */
    LoadedMap *load_map(const char *map_name);

    /**
     * Check whether a map name in a valid win32 ASCII file name
     */
    bool map_name_is_valid(const char *map) noexcept;
}
#endif
