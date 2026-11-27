// SPDX-License-Identifier: GPL-3.0-only
// Native fallback integration for Halo Custom Edition Restored.
#include "map_downloader.hpp"
#include "fallback/engine.hpp"
#include "fallback/payload.hpp"
#include "p2p/provider.hpp"
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace {
// URL encoding implemented locally: no cURL handle is touched on the game thread.
std::string encode(const std::string &value) {
    const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~')
            out += c;
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}
void replace_all(std::string &text, const std::string &from, const std::string &to) {
    std::size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }
}
std::vector<std::string> expand_template(std::string value, const std::string &map,
                                         const std::string &game, const std::string &server,
                                         const std::string &password) {
    if (value.size() > 8192)
        throw std::runtime_error("Download template exceeds limit");
    replace_all(value, "{map}", encode(map));
    replace_all(value, "{game}", encode(game));
    replace_all(value, "{server}", encode(server));
    replace_all(value, "{password}", encode(password));
    const auto start = value.find("{mirror<");
    if (start == std::string::npos)
        return {value};
    const auto end = value.find(">}", start + 8);
    if (end == std::string::npos)
        throw std::runtime_error("Invalid mirror template");
    const auto mirrors = value.substr(start + 8, end - start - 8);
    const auto token = value.substr(start, end + 2 - start);
    std::vector<std::string> urls;
    std::size_t pos = 0;
    do {
        const auto comma = mirrors.find(',', pos);
        std::string url = value;
        replace_all(url, token,
                    mirrors.substr(pos, comma == std::string::npos ? comma : comma - pos));
        if (url.find("{mirror<") != std::string::npos)
            throw std::runtime_error("Nested mirror template");
        urls.push_back(std::move(url));
        if (urls.size() > 8)
            throw std::runtime_error("Too many download mirrors");
        if (comma == std::string::npos)
            break;
        pos = comma + 1;
    } while (true);
    return urls;
}
} // namespace

MapDownloader::MapDownloader(const std::string &url) : url_template(url) {}
MapDownloader::~MapDownloader() {
    cancel();
    if (dispatch_thread.joinable())
        dispatch_thread.join();
}
bool MapDownloader::finished_no_lock() const noexcept {
    return status == DOWNLOAD_STAGE_NOT_STARTED || status == DOWNLOAD_STAGE_COMPLETE ||
           status == DOWNLOAD_STAGE_FAILED || status == DOWNLOAD_STAGE_CANCELED;
}
void MapDownloader::cancel() noexcept {
    cancel_requested.store(true, std::memory_order_relaxed);
    std::lock_guard<std::mutex> guard(mutex);
    if (!finished_no_lock())
        status = DOWNLOAD_STAGE_CANCELING;
    else if (status == DOWNLOAD_STAGE_COMPLETE)
        status = DOWNLOAD_STAGE_CANCELED;
}
void MapDownloader::set_server_info(const std::string &address, const std::string &secret) {
    std::lock_guard<std::mutex> guard(mutex);
    if (!finished_no_lock())
        throw std::logic_error("Downloader already running");
    server = address;
    password = secret;
}
void MapDownloader::set_config_directory(const std::filesystem::path &directory) {
    std::lock_guard<std::mutex> guard(mutex);
    if (!finished_no_lock())
        throw std::logic_error("Downloader already running");
    config_directory = directory;
}
void MapDownloader::set_p2p(bool enabled, bool http_fallback,
                            std::shared_ptr<const ChimeraP2P::Entry> entry,
                            const std::filesystem::path &resume_root) {
    std::lock_guard<std::mutex> guard(mutex);
    if (!finished_no_lock()) throw std::logic_error("Downloader already running");
    p2p_enabled = enabled;
    allow_http_fallback = http_fallback;
    selected_entry = std::move(entry);
    resume_directory = resume_root;
}
void MapDownloader::download(const char *name, const char *output, const char *engine) {
    // Called by a single owner (the game thread); active requests cannot be replaced.
    {
        std::lock_guard<std::mutex> guard(mutex);
        if (!finished_no_lock())
            throw std::logic_error("Downloader already running");
    }
    if (dispatch_thread.joinable())
        dispatch_thread.join();
    const auto canonical = ChimeraFallback::normalize_map_name(name ? name : "");
    if (!output || !engine)
        throw std::invalid_argument("Missing download parameter");
    std::lock_guard<std::mutex> guard(mutex);
    map = canonical;
    output_file = output;
    game_engine = engine;
    if (config_directory.empty())
        config_directory = output_file.parent_path();
    downloaded_size = total_size = speed_kb = 0;
    uploaded = download_speed = upload_speed = 0;
    peers = seeds = 0;
    source.clear();
    message.clear();
    cancel_requested.store(false, std::memory_order_relaxed);
    status = DOWNLOAD_STAGE_STARTING;
    try {
        dispatch_thread = std::thread(&MapDownloader::run, this);
    } catch (...) {
        status = DOWNLOAD_STAGE_FAILED;
        throw;
    }
}
void MapDownloader::run() noexcept {
    try {
        ChimeraFallback::Request request;
        request.map = map;
        request.game = game_engine;
        request.primary_urls = expand_template(url_template, map, game_engine, server, password);
        request.output_path = output_file.string();
        request.config_directory = config_directory.string();
        if (selected_entry) request.scenario = ChimeraFallback::ScenarioPolicy::campaign_or_multiplayer;
        const auto progress = [this](const ChimeraFallback::Progress &p) {
                std::lock_guard<std::mutex> guard(mutex);
                downloaded_size = static_cast<std::size_t>(p.downloaded);
                total_size = static_cast<std::size_t>(p.total);
                speed_kb = static_cast<std::size_t>(std::max(0.0, p.bytes_per_second) / 1000.0);
                download_speed = static_cast<std::uint64_t>(std::max(0.0, p.bytes_per_second));
                upload_speed = static_cast<std::uint64_t>(std::max(0.0, p.upload_bytes_per_second));
                uploaded = p.uploaded;
                peers = p.peers;
                seeds = p.seeds;
                source = p.source;
                message = p.message;
                if (!cancel_requested.load(std::memory_order_relaxed))
                    status = p.downloaded ? DOWNLOAD_STAGE_DOWNLOADING : DOWNLOAD_STAGE_STARTING;
            };
        ChimeraFallback::Result result;
        auto entry = selected_entry;
        if (p2p_enabled && game_engine == "halom") {
            try {
                if (!entry) {
                    auto index = ChimeraP2P::current_catalog();
                    if (!index) index = ChimeraP2P::refresh_catalog(cancel_requested);
                    std::string error;
                    if (const auto *match = index->find(map + ".map", std::nullopt, error)) {
                        entry = std::shared_ptr<const ChimeraP2P::Entry>(index, match);
                    } else {
                        throw std::runtime_error(error.empty() ? "Map is absent from the signed catalog" : error);
                    }
                }
                ChimeraP2P::download_map(*entry, output_file, resume_directory, cancel_requested, progress,
                                         request.scenario);
                result.success = true;
            } catch (const std::exception &e) {
                result.error = e.what();
                progress({0, 0, 0.0, "BitTorrent", result.error});
            }
        }
        if (!result.success && (!p2p_enabled || allow_http_fallback || game_engine != "halom") &&
            !cancel_requested.load(std::memory_order_relaxed)) {
            if (entry) {
                request.halomaps_ids = entry->halomaps_ids;
                for (const auto &archive : entry->halonet_zips) {
                    request.primary_urls.emplace_back("https://maps.halonet.net/maps/" + encode(archive));
                }
                request.verify_candidate = [this, entry](const std::filesystem::path &path) {
                    ChimeraP2P::verify_file_identity(*entry, path, cancel_requested);
                };
            }
            result = ChimeraFallback::run(request, cancel_requested, progress);
        }
        std::lock_guard<std::mutex> guard(mutex);
        if (cancel_requested.load(std::memory_order_relaxed)) {
            if (result.success) {
                std::error_code ec;
                std::filesystem::remove(output_file, ec);
            }
            status = DOWNLOAD_STAGE_CANCELED;
        } else {
            if (!result.success)
                message = result.error;
            status = result.success ? DOWNLOAD_STAGE_COMPLETE : DOWNLOAD_STAGE_FAILED;
        }
    } catch (const std::exception &e) {
        // The engine owns temporary output cleanup; never delete a caller's existing file.
        std::lock_guard<std::mutex> guard(mutex);
        message = e.what();
        status = cancel_requested.load() ? DOWNLOAD_STAGE_CANCELED : DOWNLOAD_STAGE_FAILED;
    } catch (...) {
        // The engine owns temporary output cleanup; never delete a caller's existing file.
        std::lock_guard<std::mutex> guard(mutex);
        message = "Unexpected downloader error";
        status = cancel_requested.load() ? DOWNLOAD_STAGE_CANCELED : DOWNLOAD_STAGE_FAILED;
    }
}
MapDownloader::DownloadStage MapDownloader::get_status() noexcept {
    std::lock_guard<std::mutex> g(mutex);
    return status;
}
std::size_t MapDownloader::get_downloaded_size() noexcept {
    std::lock_guard<std::mutex> g(mutex);
    return downloaded_size;
}
std::size_t MapDownloader::get_total_size() noexcept {
    std::lock_guard<std::mutex> g(mutex);
    return total_size;
}
std::size_t MapDownloader::get_download_speed() noexcept {
    std::lock_guard<std::mutex> g(mutex);
    return speed_kb;
}
bool MapDownloader::is_finished() noexcept {
    std::lock_guard<std::mutex> g(mutex);
    return finished_no_lock();
}
const std::string &MapDownloader::get_map() const noexcept { return map; }
std::string MapDownloader::get_source() {
    std::lock_guard<std::mutex> g(mutex);
    return source;
}
std::string MapDownloader::get_message() {
    std::lock_guard<std::mutex> g(mutex);
    return message;
}
MapDownloader::Statistics MapDownloader::statistics() {
    std::lock_guard<std::mutex> g(mutex);
    return {downloaded_size, total_size, uploaded, download_speed, upload_speed, peers, seeds, source, message};
}
