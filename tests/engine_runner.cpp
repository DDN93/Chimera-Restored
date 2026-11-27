// SPDX-License-Identifier: GPL-3.0-only
// Test executable only; not part of the game runtime.
#include "../source/chimera/src/map_downloader/fallback/engine.hpp"
#include "../source/chimera/src/map_downloader/p2p/provider.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>
#include <cstdlib>
#include <string_view>
int main(int argc, char **argv) {
    if (argc < 6)
        return 64;
    ChimeraFallback::Request r;
    r.config_directory = argv[1];
    r.output_path = argv[2];
    r.map = argv[3];
    int cancel_ms = std::stoi(argv[4]);
    for (int i = 5; i < argc; ++i)
        r.primary_urls.push_back(argv[i]);
    std::atomic_bool cancel{false};
    if (const auto *expected = std::getenv("CMF_VERIFY_CATALOG_VERSION"); expected && *expected == '1') {
        try {
            const auto catalog = ChimeraP2P::refresh_catalog(cancel);
            std::string error;
            const auto *selected = catalog->find(r.map + ".map", std::nullopt, error);
            if (!selected) throw std::runtime_error(error.empty() ? "Map is absent from the signed catalog" : error);
            r.scenario = ChimeraFallback::ScenarioPolicy::campaign_or_multiplayer;
            std::cerr << "Signed version selected: " << selected->info_hash << "\n";
            if (const auto *via = std::getenv("CMF_VERIFY_PUBLIC_BITTORRENT"); via && std::string_view(via) == "1") {
                ChimeraP2P::download_map(*selected, r.output_path, {}, cancel, [](const auto &progress) {
                    std::cerr << progress.source << ": " << progress.message << " "
                              << progress.downloaded << "/" << progress.total << "\n";
                }, r.scenario);
                std::cout << "SUCCESS: signed BitTorrent download verified\n";
                return 0;
            }
            r.verify_candidate = [entry = *selected, &cancel](const auto &path) {
                ChimeraP2P::verify_file_identity(entry, path, cancel);
            };
        } catch (const std::exception &error) {
            std::cerr << error.what() << "\n";
            return 65;
        }
    }
    std::atomic_bool done{false};
    std::thread canceler;
    if (cancel_ms >= 0)
        canceler = std::thread([&] {
            auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(cancel_ms);
            while (!done && std::chrono::steady_clock::now() < end)
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            if (!done)
                cancel = true;
        });
    auto result = ChimeraFallback::run(r, cancel, [](const auto &p) {
        std::cerr << p.source << ": " << p.message << " " << p.downloaded << "/" << p.total << "\n";
    });
    done = true;
    if (canceler.joinable())
        canceler.join();
    std::cout << (result.success ? "SUCCESS" : "FAILURE") << ": " << result.error << "\n";
    return result.success ? 0 : 1;
}
