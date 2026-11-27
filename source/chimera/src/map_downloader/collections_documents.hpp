// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "collections_feed_config.hpp"
#include <string_view>

namespace ChimeraCollections {
    // Recognize the distributed manifests across line endings and indentation,
    // preserving whitespace and escapes inside titles and scenario names.
    inline bool same_document(std::string_view a, std::string_view b) noexcept {
        bool quoted = false, escaped = false;
        const auto trim = [](std::string_view &text) {
            const auto next = text.find_first_not_of(" \t\r\n");
            text.remove_prefix(next == text.npos ? text.size() : next);
        };
        for (;;) {
            if (!quoted) { trim(a); trim(b); }
            if (a.empty() || b.empty()) return a.empty() && b.empty();
            const char c = a.front();
            if (b.front() != c) return false;
            a.remove_prefix(1);
            b.remove_prefix(1);
            if (escaped) escaped = false;
            else if (quoted && c == '\\') escaped = true;
            else if (c == '"') quoted = !quoted;
        }
    }

    inline constexpr std::string_view legacy_local_document = R"json({"schema_version":1,"groups":[
        {"id":"lumoria","title":"Project Lumoria","kind":"campaign","missions":[
        {"code":"lumoria_a","title":"Lumoria A"},{"code":"lumoria_b","title":"Lumoria B"},
        {"code":"lumoria_c","title":"Lumoria C"},{"code":"lumoria_d","title":"Lumoria D"}]},
        {"id":"firefight-descent","title":"Firefight Descent","kind":"firefight","missions":[
        {"code":"firefight-descent","title":"Descent"}]}]})json";

    inline bool use_distributed_local(bool present, std::string_view local, bool signed_available) noexcept {
        return !present || (signed_available && (same_document(local, FeedConfig::local_document) ||
                                                 same_document(local, legacy_local_document)));
    }
}
