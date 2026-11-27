// SPDX-License-Identifier: GPL-3.0-only
// Native fallback integration for Halo Custom Edition Restored.
#ifndef MAP_DOWNLOADER_HPP
#define MAP_DOWNLOADER_HPP

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <memory>

namespace ChimeraP2P { struct Entry; }

class MapDownloader {
  public:
    enum DownloadStage {
        DOWNLOAD_STAGE_NOT_STARTED,
        DOWNLOAD_STAGE_STARTING,
        DOWNLOAD_STAGE_DOWNLOADING,
        DOWNLOAD_STAGE_COMPLETE,
        DOWNLOAD_STAGE_FAILED,
        DOWNLOAD_STAGE_CANCELING,
        DOWNLOAD_STAGE_CANCELED
    };
    void download(const char *map, const char *output_file, const char *game_engine);
    // Nonblocking: the game polls is_finished(). No worker join on a frame.
    void cancel() noexcept;
    DownloadStage get_status() noexcept;
    std::size_t get_downloaded_size() noexcept;
    std::size_t get_total_size() noexcept;
    bool is_finished() noexcept;
    std::size_t get_download_speed() noexcept;
    const std::string &get_map() const noexcept;
    std::string get_source();
    std::string get_message();
    struct Statistics {
        std::uint64_t downloaded = 0, total = 0, uploaded = 0, download_speed = 0, upload_speed = 0;
        unsigned peers = 0, seeds = 0;
        std::string source, message;
    };
    Statistics statistics();
    void set_server_info(const std::string &server, const std::string &password);
    void set_config_directory(const std::filesystem::path &directory);
    void set_p2p(bool enabled, bool http_fallback = true,
                 std::shared_ptr<const ChimeraP2P::Entry> entry = {},
                 const std::filesystem::path &resume_root = {});
    explicit MapDownloader(const std::string &url_template);
    // Join only after completion or in the game's explicit exit callback.
    ~MapDownloader();
    MapDownloader(const MapDownloader &) = delete;
    MapDownloader &operator=(const MapDownloader &) = delete;

  private:
    std::mutex mutex;
    std::string url_template, map, server, password, game_engine;
    std::filesystem::path output_file, config_directory, resume_directory;
    std::string source, message;
    std::size_t downloaded_size = 0, total_size = 0, speed_kb = 0;
    std::uint64_t uploaded = 0, download_speed = 0, upload_speed = 0;
    unsigned peers = 0, seeds = 0;
    DownloadStage status = DOWNLOAD_STAGE_NOT_STARTED;
    std::atomic_bool cancel_requested{false};
    bool p2p_enabled = false;
    bool allow_http_fallback = true;
    std::shared_ptr<const ChimeraP2P::Entry> selected_entry;
    std::thread dispatch_thread;
    bool finished_no_lock() const noexcept;
    void run() noexcept;
};
#endif
