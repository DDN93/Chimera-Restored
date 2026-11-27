// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "catalog.hpp"
#include "../fallback/engine.hpp"
#include <filesystem>
#include <memory>
#include "transport/torrent.h"

namespace ChimeraP2P {
    std::shared_ptr<const Catalog> current_catalog();
    std::shared_ptr<const Catalog> refresh_catalog(const std::atomic_bool &cancel);
    void verify_file_identity(const Entry &entry, const std::filesystem::path &path,
                              const std::atomic_bool &cancel);
    void download_map(const Entry &entry, const std::filesystem::path &output,
                      const std::filesystem::path &resume_root, std::atomic_bool &cancel,
                      const ChimeraFallback::ProgressCallback &progress, ChimeraFallback::ScenarioPolicy policy,
                      std::uint16_t loopback_peer_port = 0);

    namespace detail {
        inline constexpr std::uint32_t minimum_upload = 8U * 1024U;
        inline constexpr std::uint32_t maximum_upload = 16U * 1024U * 1024U;
        // Worker-owned lease for one native handle. All leases share one native
        // session; releasing a transfer never cancels another transfer/seed.
        class SessionHandle {
        public:
            SessionHandle(bool loopback_only, bool seed,
                          std::uint32_t upload_limit = 2U * 1024U * 1024U,
                          unsigned peer_limit = 8);
            ~SessionHandle();
            SessionHandle(const SessionHandle &) = delete;
            SessionHandle &operator=(const SessionHandle &) = delete;
            void add(const Entry &, const std::filesystem::path &);
            void set_upload_limit(std::uint32_t bytes_per_second);
            torrent_status status() const;
            void add_loopback_peer(std::uint16_t port);
            std::uint16_t port() const;
        private:
            int handle_ = -1;
            bool seed_ = false, active_ = false;
        };
    }
}
