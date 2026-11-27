// SPDX-License-Identifier: GPL-3.0-only
#include "catalog_http.hpp"
#ifndef CURL_STATICLIB
#define CURL_STATICLIB
#endif
#include <curl/curl.h>
#include <cstdlib>
#include <memory>
#include <stdexcept>

namespace ChimeraCatalogHttp {
    namespace {
        struct Response {
            std::string bytes;
            std::size_t limit;
        };

        std::size_t append_response(char *bytes, std::size_t width, std::size_t count, void *target) noexcept {
            auto &response = *static_cast<Response *>(target);
            if (width && count > (response.limit - response.bytes.size()) / width) return 0;
            try {
                response.bytes.append(bytes, width * count);
                return width * count;
            } catch (...) {
                return 0;
            }
        }

        int cancel_curl(void *arg, curl_off_t, curl_off_t, curl_off_t, curl_off_t) noexcept {
            return static_cast<const std::atomic_bool *>(arg)->load(std::memory_order_relaxed);
        }

    }

    std::string fetch(const std::string &url, std::size_t limit, const std::atomic_bool &cancel, bool use_loopback_ca) {
        if (cancel.load()) throw std::runtime_error("Canceled");
        // Same statically linked cURL and certificate validation as the HTTP downloader.
        static const auto init = curl_global_init(CURL_GLOBAL_DEFAULT);
        if (init != CURLE_OK) throw std::runtime_error("Could not initialize catalog HTTP client");
        std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy(curl_easy_init(), curl_easy_cleanup);
        if (!easy) throw std::runtime_error("Could not allocate catalog HTTP client");
        if (url.size() > 2048 || url.find_first_of("\r\n\t ") != std::string::npos ||
            url.find('\0') != std::string::npos) throw std::runtime_error("Invalid catalog URL");
        std::unique_ptr<CURLU, decltype(&curl_url_cleanup)> parsed(curl_url(), curl_url_cleanup);
        if (!parsed || curl_url_set(parsed.get(), CURLUPART_URL, url.c_str(), CURLU_DISALLOW_USER) != CURLUE_OK)
            throw std::runtime_error("Invalid catalog URL");
        const auto part = [&](CURLUPart id) {
            char *raw = nullptr;
            if (curl_url_get(parsed.get(), id, &raw, 0) != CURLUE_OK) return std::string{};
            std::unique_ptr<char, decltype(&curl_free)> value(raw,curl_free);
            return std::string(raw);
        };
        if (part(CURLUPART_SCHEME) != "https" || part(CURLUPART_HOST).empty() || !part(CURLUPART_FRAGMENT).empty())
            throw std::runtime_error("Expected HTTPS catalog URL");
        Response response{{}, limit};
        auto *handle = easy.get();
        curl_easy_setopt(handle, CURLOPT_CURLU, parsed.get());
        if (use_loopback_ca) {
            const auto host = part(CURLUPART_HOST);
            if (host == "localhost" || host == "127.0.0.1") {
                if (const char *ca = std::getenv("CHIMERA_COLLECTIONS_LOOPBACK_CA"); ca && *ca) {
                    curl_easy_setopt(handle, CURLOPT_CAINFO, ca);
                    curl_easy_setopt(handle, CURLOPT_NOPROXY, "*");
                }
            }
        }
        curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, "https");
        curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(handle, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT_MS, 3500L);
        curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, 12000L);
        curl_easy_setopt(handle, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(limit));
        curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, append_response);
        curl_easy_setopt(handle, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(handle, CURLOPT_XFERINFOFUNCTION, cancel_curl);
        curl_easy_setopt(handle, CURLOPT_XFERINFODATA, &cancel);
        curl_easy_setopt(handle, CURLOPT_NOPROGRESS, 0L);
        const auto code = curl_easy_perform(handle);
        if (cancel.load()) throw std::runtime_error("Canceled");
        long status = 0;
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status);
        if (code != CURLE_OK || status != 200) {
            throw std::runtime_error("Signed catalog request failed (HTTP " + std::to_string(status) +
                                     ", " + curl_easy_strerror(code) + ")");
        }
        return std::move(response.bytes);
    }

}
