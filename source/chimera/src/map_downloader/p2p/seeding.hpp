// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "provider.hpp"
#include <chrono>

namespace ChimeraP2P {
    struct SeedFile {
        std::filesystem::path path, maps_root;
        std::string filename;
        std::optional<std::uint32_t> checksum;
        bool file_consent = false;
    };
    struct SeedOptions {
        bool user_opt_in = false;
        std::uint32_t upload_limit = 2U * 1024U * 1024U; // aggregate bytes/s
        unsigned peer_limit = 8;                 // bounded 4..16 globally
        bool loopback_only = false;             // development-only routing
        const std::atomic<std::uint32_t> *live_upload_limit = nullptr;
        // Accelerates the scheduling clock in isolated loopback integration tests.
        std::chrono::milliseconds loopback_rotation{0};
    };
    enum class SeedState { verifying, checking, seeding, rejected, stopped };
    struct SeedProgress {
        std::string id;
        std::filesystem::path path;
        SeedState state = SeedState::verifying;
        std::string message;
        bool active = false;
        std::uint64_t uploaded = 0;
        double upload_bytes_per_second = 0;
        unsigned peers = 0, seeds = 0;
        std::uint16_t port = 0;
    };
    using SeedProgressCallback = std::function<void(const SeedProgress &)>;
    // Blocking worker API, never call from render/DllMain. Cancel+join the old
    // call before changing selection. Up to four files rotate through active slots.
    // Production catalogs must be the provider's current authenticated object.
    void run_seeding(std::shared_ptr<const Catalog> authenticated_catalog,
                     const std::vector<SeedFile> &selected, const SeedOptions &,
                     std::atomic_bool &cancel, const SeedProgressCallback & = {});
    // Test-only trust injection: accepted by run_seeding ONLY with loopback_only
    // routing. It verifies a real Ed25519 signature; production keys are intact.
    std::shared_ptr<const Catalog> authenticate_loopback_seed_catalog(
        std::string_view document, std::string_view signature, const PublicKey &);
}
