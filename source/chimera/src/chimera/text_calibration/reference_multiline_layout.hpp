// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "native_metrics.hpp"
#include "reference_layout.hpp"
#include <span>
#include <vector>

namespace Chimera::TextCalibration {
    // Explicit breaks only. No word-wrap, inline alignment, tabs or icon runs.
    struct ReferenceMultilineLayoutInput {
        Rect content{},native_bounds{};
        const NativeMetrics *native=nullptr;
        std::span<const NativeLine> replacement_lines;
        Alignment alignment=Alignment::left;
        Adjustment adjustment{};
        double scale=1,tolerance=1;
        Rect dispatch_clip{};
        bool dispatch_clip_verified=false;
        double replacement_pitch=0; // zero preserves native line-height pitch
        bool boxed=false; // verified real button => centre complete ink union
    };
    struct ReferenceMultilineLayoutResult {
        ReferenceLayoutResult block{};
        std::vector<Layout> lines; // logical-line order, including blank lines
        bool valid=false;
        double pitch=0;
    };
    ReferenceMultilineLayoutResult reference_multiline_layout(const ReferenceMultilineLayoutInput &) noexcept;
}
