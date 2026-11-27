// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_DOWNLOAD_OVERLAY_LAYOUT_HPP
#define CHIMERA_DOWNLOAD_OVERLAY_LAYOUT_HPP

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace Chimera::DownloadOverlay {
    // Halo's native join title/status occupy the bottom of its 480-high
    // coordinate system. The added provider line used to be placed at 432,
    // directly over a native status line. Keep the custom block above that
    // whole band, with an additional eight-unit margin for rounding/shadows.
    inline constexpr int native_footer_top = 400;
    inline constexpr int custom_bottom = native_footer_top - 8;
    inline constexpr int custom_top = 24;

    struct Layout {
        int left = -300; // Relative to the viewport centre, not desktop pixels.
        int width = 600;
        int line_height = 0;
        int gap = 0;
        unsigned rows = 0;
        bool metrics_fallback = false;
        std::array<int, 3> top{}; // Absolute 480-high coordinates.
    };

    inline Layout make_layout(int measured_line_height) noexcept {
        Layout out;
        out.metrics_fallback = measured_line_height <= 0;
        const int measured = out.metrics_fallback ? 14 : measured_line_height;
        // Do not silently shrink a real font or claim that clipped metrics fit.
        if(measured > custom_bottom - custom_top - 2) return out;
        out.line_height = measured + 2;
        out.gap = std::max(4, (out.line_height + 3) / 4);
        for(unsigned count = 3; count > 0; --count) {
            const int total = static_cast<int>(count) * out.line_height +
                              static_cast<int>(count - 1) * out.gap;
            if(total > custom_bottom - custom_top) continue;
            out.rows = count;
            const int first = custom_bottom - total;
            for(unsigned i = 0; i < count; ++i)
                out.top[i] = first + static_cast<int>(i) * (out.line_height + out.gap);
            break;
        }
        return out;
    }

    struct ProgressText {
        std::string amounts;
        std::string rate;
        std::string percent;
    };

    inline ProgressText format_progress(std::string_view label, std::uint64_t now,
                                       std::uint64_t total, std::uint64_t speed_kb) {
        ProgressText out;
        char text[256];
        const auto label_count = static_cast<int>(std::min<std::size_t>(label.size(), 120));
        std::snprintf(text, sizeof(text), "%.*s %.02f / %.02f MiB", label_count, label.empty() ? "" : label.data(),
                      now / 1048576.0, total / 1048576.0);
        out.amounts = text;
        if(total) std::snprintf(text, sizeof(text), "%.02f %%", 100.0 * now / total);
        else std::snprintf(text, sizeof(text), "-- %%");
        out.percent = text;
        char speed[64];
        if(speed_kb > 1000) std::snprintf(speed, sizeof(speed), "%.01f MB/s", speed_kb / 1000.0);
        else std::snprintf(speed, sizeof(speed), "%llu kB/s", static_cast<unsigned long long>(speed_kb));
        out.rate = out.percent + "    " + speed;
        return out;
    }

    inline std::size_t character_bytes(std::string_view text, std::size_t at) noexcept {
        const auto lead = static_cast<unsigned char>(text[at]);
        const std::size_t count = lead >= 0xf0 && lead <= 0xf4 ? 4 :
                                  lead >= 0xe0 && lead <= 0xef ? 3 :
                                  lead >= 0xc2 && lead <= 0xdf ? 2 : 1;
        if(at + count > text.size()) return 1;
        for(std::size_t i = 1; i < count; ++i)
            if((static_cast<unsigned char>(text[at + i]) & 0xc0) != 0x80) return 1;
        return count;
    }

    struct FittedLine {
        std::string text;
        bool fits = false;
        bool truncated = false;
        bool budget_exhausted = false;
        unsigned measurements = 0;
    };

    // Dynamic diagnostics only: never changes an engine map name or request.
    // Measure must use the same current font as the draw and return a virtual
    // width, or -1 on failure. The caller supplies a bounded font-aware cache.
    template<class Measure> FittedLine fit_line(std::string_view input, int width, Measure measure) {
        FittedLine out;
        if(width <= 0) return out;
        std::string plain;
        plain.reserve(std::min<std::size_t>(input.size(), 1024));
        bool bounded = false;
        for(std::size_t at = 0; at < input.size();) {
            const auto count = character_bytes(input, at);
            if(plain.size() + count > 1024) { bounded = true; break; }
            const auto c = static_cast<unsigned char>(input[at]);
            // A diagnostic supplied by a provider must not inject another
            // row or Halo inline formatting into this single-line box.
            if(c < 32 || c == 127) plain.push_back(' ');
            else if(c == '|') plain.push_back('/');
            else plain.append(input.substr(at, count));
            at += count;
        }
        auto checked_measure = [&](const std::string &value) {
            if(out.measurements >= 12) { out.budget_exhausted = true; return -1; }
            ++out.measurements;
            return measure(value);
        };
        const int full_width = checked_measure(plain);
        if(full_width < 0) return out;
        if(!bounded && full_width <= width) {
            out.text = std::move(plain); out.fits = true; return out;
        }
        out.truncated = true;
        const std::string ellipsis = "...";
        const int dots_width = checked_measure(ellipsis);
        if(dots_width < 0 || dots_width > width) return out;
        out.text = ellipsis;
        out.fits = true;
        std::array<std::size_t, 1025> ends{};
        std::size_t count = 0;
        for(std::size_t at = 0; at < plain.size(); ++count) {
            at += character_bytes(plain, at);
            ends[count + 1] = at;
        }
        std::size_t lower = 0, upper = count;
        while(lower < upper && out.measurements < 12) {
            const auto middle = lower + (upper - lower + 1) / 2;
            auto candidate = plain.substr(0, ends[middle]) + ellipsis;
            const int measured = checked_measure(candidate);
            if(measured < 0) { out.fits = false; out.text.clear(); return out; }
            if(measured <= width) { out.text = std::move(candidate); lower = middle; }
            else upper = middle - 1;
        }
        // Kerning need not be monotonic. Only an actually measured prefix is
        // returned; no assertion of the mathematically longest prefix is made.
        if(lower < upper) out.budget_exhausted = true;
        return out;
    }
}
#endif
