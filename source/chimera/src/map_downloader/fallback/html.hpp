// SPDX-License-Identifier: GPL-3.0-only
// Discovery behavior adapted from Chimera Hybrid Map Downloader, Mark and Dark (MIT).
#ifndef CHIMERA_FALLBACK_HTML_HPP
#define CHIMERA_FALLBACK_HTML_HPP
#include <string>
#include <utility>
#include <vector>
namespace ChimeraFallback {
namespace Html {
struct Link {
    std::string url, label;
};
struct Action {
    std::string method, url;
    std::vector<std::pair<std::string, std::string>> fields;
};
std::string visible_text(const std::string &html);
std::string normalized_key(const std::string &name);
std::string absolute_url(const std::string &base, const std::string &href);
std::string host(const std::string &url);
std::vector<Link> links(const std::string &base, const std::string &html);
std::vector<Action> download_actions(const std::string &base, const std::string &html);
bool ce3_matches(const std::string &map, const std::string &html, const std::string &title);
std::vector<Link> ce3_downloads(const std::string &base, const std::string &html,
                                const std::string &map);
std::vector<Link> halomaps_entries(const std::string &base, const std::string &html);
} // namespace Html
} // namespace ChimeraFallback
#endif
