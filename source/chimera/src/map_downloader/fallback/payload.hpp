// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace ChimeraFallback {
using CancelCheck = std::function<bool()>;
enum class ScenarioPolicy { multiplayer, campaign_or_multiplayer };

struct Limits {
    std::uint64_t max_download_bytes = 512ULL * 1024 * 1024;
    std::uint64_t max_map_bytes = 512ULL * 1024 * 1024;
    std::uint32_t max_entries = 4096;
    std::uint32_t max_ratio = 200;
};

// Throws std::runtime_error for unsafe names. Returned names are lowercase ASCII.
std::string normalize_map_name(const std::string &name);

// Structural validation, including the complete zstd stream if compressed.
// game_engine is Chimera's "halom", "halor" or "halod".
// Does not certify tag payloads or assert a server CRC match.
void validate_map(const std::filesystem::path &path, const std::string &requested,
                  const std::string &game_engine = "halom", const Limits &limits = {},
                  const CancelCheck &canceled = {},
                  ScenarioPolicy scenario = ScenarioPolicy::multiplayer);

// Accepts raw .map, strict ZIP, RAR/RAR5 or 7z. Writes only an exact map match
// to a NEW output path. Encrypted, linked, sparse and unsafe entries are rejected.
// Input and output must be different. Output is removed if validation fails.
// Never extracts archive filenames as filesystem paths or executes archive files.
void prepare_payload(const std::filesystem::path &input, const std::filesystem::path &output,
                     const std::string &requested, const std::string &game_engine = "halom",
                     const Limits &limits = {}, const CancelCheck &canceled = {},
                     ScenarioPolicy scenario = ScenarioPolicy::multiplayer);

// Atomic, no replacement. temp and destination must be on the same filesystem.
// Throws on an existing destination (valid or invalid), cross-filesystem use,
// filesystem errors or non-regular/symlink temp files.
void install_no_replace(const std::filesystem::path &temp,
                        const std::filesystem::path &destination);
} // namespace ChimeraFallback
