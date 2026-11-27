// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Chimera::CustomContent {
    enum class Kind { Campaign, Firefight, Other };
    struct Level {
        std::string code,title,group_id,group_title;
        Kind kind=Kind::Other;
        unsigned mission_order=0;
        bool available=true, verified_stock=false;
        std::filesystem::path path;
        std::uint64_t header_fingerprint=0;
        std::uintmax_t physical_size=0;
    };
    struct Definition {std::string id,title;Kind kind=Kind::Campaign;std::vector<Level> missions;};
    struct ScanResult {std::vector<Level> levels;std::vector<std::string> diagnostics;bool catalog_present=false,catalog_valid=true,budget_exhausted=false;};
    inline constexpr std::size_t max_catalog_bytes=1024*1024,max_groups=128,max_missions=512,max_directory_entries=8192;
    bool valid_code(std::string_view code) noexcept;
    std::string lower_code(std::string value);
    bool parse_catalog(std::string_view json,std::vector<Definition> &groups,std::string &error) noexcept;
    bool inspect_header(const std::array<unsigned char,2048> &header,std::string_view filename,
                        std::uintmax_t physical_size,Level &level,std::string &reason) noexcept;
    bool verified_stock_header(std::string_view code,std::uint64_t fingerprint) noexcept;
    ScanResult scan(const std::vector<std::filesystem::path> &directories,std::string_view catalog_json,
                    bool catalog_present,const std::map<std::string,std::string> &stock_titles={});
    // Optional engine directories are ordered primary first, download fallback last.
    // The first existing code.map must be the selected source, even if it is invalid.
    bool revalidate(const Level &level,std::string &reason,
                    const std::vector<std::filesystem::path> &engine_directories={}) noexcept;
}
