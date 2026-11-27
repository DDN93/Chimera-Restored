// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <atomic>
#include <cstddef>
#include <string>
namespace ChimeraCatalogHttp {
    std::string fetch(const std::string &url, std::size_t limit, const std::atomic_bool &cancel,
                      bool use_loopback_ca = false);
}
