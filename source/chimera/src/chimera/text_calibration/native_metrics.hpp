// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "geometry.hpp"
#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace Chimera::TextCalibration {
    // Owned snapshot entries. Ink is relative to the baseline, not line top.
    struct NativeGlyph {
        std::uint16_t codepoint=0;
        double advance=0;
        Rect ink{};
        bool ink_present=false;
    };
    struct NativeFontView {
        double ascent=0, descent=0, leading=0;
        std::span<const NativeGlyph> glyphs; // ordered by codepoint, unique
    };
    struct NativeLine {
        InkMetrics metrics{}; // local line-top; no accumulated vertical pitch
        std::size_t glyph_count=0;
        bool empty_ink=true;
    };
    struct NativeMetrics {
        InkMetrics metrics{}; // ink is relative to line-top draw origin
        double advance_width=0, line_height=0, baseline=0;
        std::size_t lines=0, glyph_count=0;
        std::uint32_t font_tag=UINT32_MAX;
        int style=0;
        bool valid=false, exact_ink=false, empty_ink=true;
        // Stable across dynamic text/focus changes, selected once per font.
        std::u16string sizing_sample;
        double reference_ink_height=0;
        bool sizing_reference_available=false;
        // Empty for single-line hot path. Explicit-break text retains every
        // logical line including blanks/trailing newline, at most128entries.
        std::vector<NativeLine> explicit_lines;
    };
    // This does not use GDI, D3DX, override families or global configuration.
    // |n/newline, tabs/|t and literal || are handled; layout-changing controls
    // and icon escapes fail explicitly until a run-aware adapter supplies them.
    bool measure_native_text(std::u16string_view text, NativeFontView font,
                             const std::array<double,18> &tabs,
                             NativeMetrics &out, std::string &reason) noexcept;
    // 8-bit native glyph coverage; returns tight ink relative to baseline.
    bool native_bitmap_ink(std::span<const unsigned char> pixels,std::size_t offset,
                           int width,int height,int origin_x,int origin_y,
                           Rect &ink,bool &present) noexcept;
}
