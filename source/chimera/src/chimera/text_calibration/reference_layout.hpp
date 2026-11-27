// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "geometry.hpp"
#include "reference_fit_envelope.hpp"
#include <string>

namespace Chimera::TextCalibration {
    // A configured, measurable reference is a ceiling, never a reason to grow
    // beyond the native target. Zero means no usable configured reference.
    double reference_ink_target(double native_height, double configured_height) noexcept;
    enum class ReferenceRole { unknown, button, label, option_value, list_cell,
                               dialog_body, multiline, editable, mixed_text_icon };
    struct ReferenceRoleHints {
        int draw_source=0, scope_source=0;
        unsigned widget_type=0;
        bool boxed=false, editable=false, multiline=false, mixed=false;
        bool list_cell=false, dialog_body=false;
    };
    ReferenceRole classify_reference_role(const ReferenceRoleHints &) noexcept;
    const char *reference_role_name(ReferenceRole) noexcept;

    struct ReferenceRoleIdentity {
        ReferenceRole role=ReferenceRole::unknown;
        int draw_source=0, scope_source=0;
        unsigned widget_type=0;
        // Canonical, resolution-independent cell geometry local to the widget,
        // established by its adapter. Not a string's measured bounding box.
        Rect local_cell{};
        bool stable_cell_verified=false;
    };
    // Empty means the adapter has not established a safe semantic identity.
    // No text, frame counter, draw ordinal or process pointer participates.
    std::string reference_role_slot(const ReferenceRoleIdentity &);
    bool legacy_single_role_profile_eligible(unsigned observed_role_count,
                                             bool exact_widget_metadata,
                                             bool stable_cell_verified) noexcept;

    enum class ReferenceLayoutStatus { invalid_geometry, invalid_metrics,
                                       invalid_adjustment, fits, overflow,
                                       manual_conflict };
    struct ReferenceLayoutInput {
        Rect content{};             // Cell after padding/arrows/neighbours/clip.
        Rect native_bounds{};       // Original draw rectangle, same coordinate space.
        InkMetrics native_metrics{}, replacement_metrics{};
        Alignment alignment=Alignment::left;
        bool boxed=false;           // Single-line box => actual ink centre in Y.
        Adjustment adjustment{};    // Size already resolved by the font fitter.
        double physical_pixels_per_virtual=1;
        double rounding_tolerance_pixels=1;
        Rect dispatch_clip{};
        bool dispatch_clip_verified=false;
        // Fit/scissor only for a verified static leaf label. The content box,
        // horizontal anchor, native baseline and manual alignment stay intact.
        Rect label_component{};
        bool exact_leaf_label_proof=false;
    };
    struct ReferenceLayoutResult {
        ReferenceFitEnvelope fit_envelope{};
        Layout layout{};            // text.left/top are replacement draw origin.
        Rect native_ink{}, ink{};
        double native_baseline=0, horizontal_anchor=0;
        ReferenceLayoutStatus status=ReferenceLayoutStatus::invalid_geometry;
        bool valid=false;
        const char *reason="Invalid reference geometry";
    };
    // Native advance placement defines native visible anchors, including the
    // native bearing. Candidate bearing is compensated without glyph stretching.
    // Unboxed roles preserve native baseline; boxed roles centre candidate ink.
    // X/Y/H/V manual masks override only their respective parameter.
    ReferenceLayoutResult reference_layout(const ReferenceLayoutInput &) noexcept;
}
