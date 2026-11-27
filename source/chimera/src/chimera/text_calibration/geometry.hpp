// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "core.hpp"
#include <array>
namespace Chimera::TextCalibration {
    struct InkMetrics { Metrics line; Rect ink; }; // ink relative to draw origin; measured glyphs, not font cell
    Rect intersection(Rect a, Rect b) noexcept;
    bool usable(Rect r) noexcept;
    Rect translate(Rect r, double x, double y) noexcept;
    Rect alpha_rectangle(Rect quad, Rect normalized_alpha) noexcept;
    Rect alpha_rectangle_clipped(Rect quad, Rect uv, Rect normalized_alpha) noexcept;
    Layout geometry_layout(Rect component, const InkMetrics &metrics, Alignment alignment,
                           bool center_vertical, const Adjustment &adjustment) noexcept;
    std::string widget_key(const std::string &language, const std::string &ancestry,
                           const std::string &aspect, const std::string &font);
    std::string language_from_captions(const std::vector<std::u16string> &captions);
    // Bounded stack used by live recursive dispatcher and tested with nested draws.
    template<class T, std::size_t N=64> class ContextStack {
        std::array<T,N> frames{}; std::size_t size=0, overflow=0;
    public:
        bool push(const T &value) { if(size==N || overflow) { ++overflow; return false; } frames[size++]=value; return true; }
        void pop() noexcept { if(overflow) --overflow; else if(size) --size; }
        T *current() noexcept { return overflow || !size ? nullptr : &frames[size-1]; }
        void clear() noexcept { size=overflow=0; }
    };
}
