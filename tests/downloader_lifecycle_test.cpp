// SPDX-License-Identifier: GPL-3.0-only
// Lifecycle-only unit test: controlled native engine stub, no live network/game.
#include "map_downloader.hpp"
#include "fallback/engine.hpp"
#include <cassert>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
using namespace std::chrono_literals;
static std::atomic_int mode{0};
static std::mutex captured_mutex;
static ChimeraFallback::Request captured;
static std::mutex gate_mutex;
static std::condition_variable gate_cv;
static bool gate_entered = false, gate_release = false;
namespace ChimeraFallback {
Result run(const Request &r, std::atomic_bool &cancel, const ProgressCallback &cb) {
    {
        std::lock_guard<std::mutex> g(captured_mutex);
        captured = r;
    }
    const auto current_mode = mode.load();
    if (current_mode == 4) {
        // Deliberately keep the worker alive even after cancellation. This proves
        // cancel() itself does not join; no scheduler timing assumption is needed.
        std::unique_lock<std::mutex> lock(gate_mutex);
        gate_entered = true;
        gate_cv.notify_all();
        gate_cv.wait(lock, [] { return gate_release; });
        return {false, cancel.load() ? "Canceled" : "Gate released"};
    }
    for (int i = 0; i < (current_mode == 1 ? 500 : 15); i++) {
        if (cancel.load())
            return {false, "Canceled"};
        cb({static_cast<std::uint64_t>(i), 100, 1000, "test-provider", "test-progress"});
        std::this_thread::sleep_for(2ms);
    }
    if (current_mode == 2)
        return {false, "synthetic transport failure"};
    if (current_mode == 3)
        throw std::runtime_error("synthetic engine exception");
    if (std::filesystem::exists(r.output_path))
        return {false, "Refusing to overwrite existing output"};
    std::ofstream(r.output_path) << "stub payload; not a real map";
    return {true, {}};
}
} // namespace ChimeraFallback
static std::string read_file(const std::filesystem::path &path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
static void wait_for(MapDownloader &d) {
    const auto until = std::chrono::steady_clock::now() + 3s;
    while (!d.is_finished() && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(2ms);
    assert(d.is_finished());
}
int main() {
    const auto dir = std::filesystem::temp_directory_path() / "cmf-lifecycle-tests";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directory(dir);
    auto path = (dir / "output.map").string();
    {
        MapDownloader never_started("https://example.invalid/{map}");
        never_started.cancel();
    }
    {
        MapDownloader d("https://maps{mirror<2,1>}.example.invalid/"
                        "{map}?game={game}&server={server}&password={password}");
        d.set_server_info("example.invalid:2302", "p& word");
        d.set_config_directory(dir);
        d.download("MiXeD_Map", path.c_str(), "halom");
        bool rejected = false;
        try {
            d.download("other", path.c_str(), "halom");
        } catch (const std::logic_error &) {
            rejected = true;
        }
        assert(rejected);
        std::atomic_bool poll{true};
        std::thread reader([&] {
            while (poll) {
                d.get_status();
                d.get_source();
                d.get_message();
                d.get_downloaded_size();
                d.get_total_size();
                d.get_download_speed();
            }
        });
        wait_for(d);
        poll = false;
        reader.join();
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_COMPLETE);
        assert(d.get_map() == "mixed_map");
        {
            std::lock_guard<std::mutex> g(captured_mutex);
            assert(captured.primary_urls.size() == 2);
            assert(captured.primary_urls[0] ==
                   "https://maps2.example.invalid/"
                   "mixed_map?game=halom&server=example.invalid%3A2302&password=p%26%20word");
            assert(captured.primary_urls[1].find("maps1.") != std::string::npos);
        }
        d.cancel();
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_CANCELED);
    }
    std::filesystem::remove(path);
    mode = 1;
    {
        MapDownloader d("https://example.invalid/{map}");
        d.download("cancel", path.c_str(), "halom");
        std::this_thread::sleep_for(10ms);
        auto t = std::chrono::steady_clock::now();
        d.cancel();
        assert(std::chrono::steady_clock::now() - t < 100ms);
        wait_for(d);
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_CANCELED);
        assert(!std::filesystem::exists(path));
    }
    {
        auto t = std::chrono::steady_clock::now();
        {
            MapDownloader d("https://example.invalid/{map}");
            d.download("exit", path.c_str(), "halom");
            std::this_thread::sleep_for(10ms);
        }
        assert(std::chrono::steady_clock::now() - t < 500ms);
        assert(!std::filesystem::exists(path));
    }
    for (int failure : {2, 3}) {
        mode = failure;
        MapDownloader d("https://example.invalid/{map}");
        d.download("failed", path.c_str(), "halom");
        wait_for(d);
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_FAILED);
        assert(!std::filesystem::exists(path));
        assert(!d.get_message().empty());
        mode = 0;
        d.download("retry", path.c_str(), "halom");
        wait_for(d);
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_COMPLETE);
        std::filesystem::remove(path);
    }
    for (bool existing : {false, true}) {
        mode = 4;
        const std::string original = "existing caller file: preserve byte-for-byte\n";
        if (existing)
            std::ofstream(path, std::ios::binary) << original;
        {
            std::lock_guard<std::mutex> lock(gate_mutex);
            gate_entered = false;
            gate_release = false;
        }
        MapDownloader d("https://example.invalid/{map}");
        d.download("held", path.c_str(), "halom");
        {
            std::unique_lock<std::mutex> lock(gate_mutex);
            assert(gate_cv.wait_for(lock, 3s, [] { return gate_entered; }));
        }
        auto t = std::chrono::steady_clock::now();
        d.cancel();
        d.cancel();
        assert(std::chrono::steady_clock::now() - t < 100ms);
        assert(!d.is_finished());
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_CANCELING);
        bool rejected = false;
        try {
            d.set_server_info("other", "");
        } catch (const std::logic_error &) {
            rejected = true;
        }
        assert(rejected);
        rejected = false;
        try {
            d.set_config_directory(dir / "other");
        } catch (const std::logic_error &) {
            rejected = true;
        }
        assert(rejected);
        rejected = false;
        try {
            d.download("other", path.c_str(), "halom");
        } catch (const std::logic_error &) {
            rejected = true;
        }
        assert(rejected);
        if (existing)
            assert(read_file(path) == original);
        else
            assert(!std::filesystem::exists(path));
        {
            std::lock_guard<std::mutex> lock(gate_mutex);
            gate_release = true;
        }
        gate_cv.notify_all();
        wait_for(d);
        assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_CANCELED);
        if (existing)
            assert(read_file(path) == original);
        else
            assert(!std::filesystem::exists(path));
        std::filesystem::remove(path);
    }
    {
        const std::string original =
            "preexisting map must survive exceptions and failed transfers\n";
        std::ofstream(path, std::ios::binary) << original;
        for (int failure : {0, 2, 3}) {
            mode = failure;
            MapDownloader d("https://example.invalid/{map}");
            d.download("existing", path.c_str(), "halom");
            wait_for(d);
            assert(d.get_status() == MapDownloader::DOWNLOAD_STAGE_FAILED);
            assert(read_file(path) == original);
        }
        // This throws before entering the engine; cleanup must not touch output.
        MapDownloader malformed("https://{mirror<invalid.example/{map}");
        malformed.download("existing", path.c_str(), "halom");
        wait_for(malformed);
        assert(malformed.get_status() == MapDownloader::DOWNLOAD_STAGE_FAILED);
        assert(malformed.get_message() == "Invalid mirror template");
        assert(read_file(path) == original);
        std::filesystem::remove(path);
    }
    {
        MapDownloader d("https://example.invalid/{map}");
        bool rejected = false;
        try {
            d.download("../unsafe", path.c_str(), "halom");
        } catch (const std::exception &) {
            rejected = true;
        }
        assert(rejected);
    }
    std::filesystem::remove_all(dir);
    std::cout << "PASS: lifecycle construction, primary mirrors/encoding, concurrent telemetry, "
                 "overlapping request rejection, nonblocking cancellation, cancel-after-complete, "
                 "destructor cleanup, failure, exception, reuse, unsafe map names, deterministic "
                 "held-worker cancellation, active setter rejection, preexisting-output "
                 "preservation on cancel/failure/exception/malformed template\n";
}
