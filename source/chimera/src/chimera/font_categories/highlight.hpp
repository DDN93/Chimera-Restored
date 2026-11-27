// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "../text_calibration/geometry.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace Chimera::FontCategories {
// Console owns its input while visible. Only its explicitly selected category
// may keep a passive outline after the panel has been hidden.
constexpr int selected_highlight_category(unsigned category,bool enabled,bool panel_active,
                                          bool console_open,bool console_armed) noexcept {
    return enabled && category<6 && (panel_active || (console_open && console_armed && category==5))
        ?static_cast<int>(category):-1;
}

inline TextCalibration::Rect highlight_text_bounds(TextCalibration::Rect draw, TextCalibration::Rect clip,
                                                  TextCalibration::Rect ink, double advance,
                                                  double horizontal_anchor) noexcept {
    const double x = draw.left + horizontal_anchor * (draw.right - draw.left - advance);
    auto bounds = TextCalibration::intersection(TextCalibration::translate(ink, x, draw.top), clip);
    if(!TextCalibration::usable(bounds)) return {};
    // Keep the outline clear of the glyphs without extending it beyond the clip.
    return TextCalibration::intersection(
        {bounds.left - 1.5, bounds.top - 1, bounds.right + 1.5, bounds.bottom + 1}, clip);
}

// One frame only; bounded storage, no allocation or tag traversal.
struct HighlightFrame {
    using Rect=TextCalibration::Rect;
    std::array<Rect,128> boxes{};
    std::size_t count=0;
    bool truncated=false;
    void clear() noexcept { count=0;truncated=false; }
    void add(Rect b,double width,double height) noexcept {
        if(!std::isfinite(b.left)||!std::isfinite(b.top)||!std::isfinite(b.right)||!std::isfinite(b.bottom))return;
        b.left=std::max(0.0,b.left);b.top=std::max(0.0,b.top);
        b.right=std::min(width,b.right);b.bottom=std::min(height,b.bottom);
        if(b.right<=b.left || b.bottom<=b.top)return;
        for(std::size_t i=0;i<count;++i) {
            const auto &a=boxes[i];
            if(std::abs(a.left-b.left)<.25 && std::abs(a.top-b.top)<.25 &&
               std::abs(a.right-b.right)<.25 && std::abs(a.bottom-b.bottom)<.25)return;
        }
        if(count==boxes.size()){truncated=true;return;}
        boxes[count++]=b;
    }
    std::size_t covered(Rect panel) const noexcept {
        std::size_t result=0;
        for(std::size_t i=0;i<count;++i) {
            const auto &b=boxes[i];
            if(b.left>=panel.left && b.top>=panel.top && b.right<=panel.right && b.bottom<=panel.bottom)++result;
        }
        return result;
    }
};
}
