// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "payload.hpp"
#include <atomic>
#include <cstdint>
#include <functional>
#include <filesystem>
#include <string>
#include <vector>
namespace ChimeraFallback {
struct Request {
    std::string map;
    std::string game = "halom";
    std::vector<std::string> primary_urls;
    std::string output_path;
    std::string config_directory;
    std::function<void(const std::filesystem::path &)> verify_candidate;
    ScenarioPolicy scenario = ScenarioPolicy::multiplayer;
    std::vector<std::uint32_t> halomaps_ids;
};
struct Progress {
    std::uint64_t downloaded = 0, total = 0;
    double bytes_per_second = 0;
    std::string source, message;
    std::uint64_t uploaded = 0;
    double upload_bytes_per_second = 0;
    unsigned peers = 0, seeds = 0;
};
struct Result {
    bool success = false;
    std::string error;
};
using ProgressCallback = std::function<void(const Progress &)>;
// Blocking worker API. Never invokes Halo functions or installs the final map.
// output_path is a NEW, validated map file on success; removed on failure.
Result run(const Request &, std::atomic_bool &cancel, const ProgressCallback &);
// Local bounded log only; respects map_fallback.ini logging. No network work.
void log_install_result(const std::string &config_directory,const std::string &map,
                        bool success,const std::string &reason) noexcept;
} // namespace ChimeraFallback
