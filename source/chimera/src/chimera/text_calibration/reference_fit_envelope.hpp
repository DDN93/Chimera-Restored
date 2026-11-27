// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "geometry.hpp"
#include <algorithm>
#include <cmath>

namespace Chimera::TextCalibration {
    struct ReferenceFitEnvelope {
        Rect bounds{};       // fit/scissor envelope; never used for centring
        Rect hard_clip{};    // authoritative live dispatcher clip when verified
        double coordinate_loss=0, native_left_bearing=0;
        bool valid=false, hard_clip_verified=false, left_extended=false;
        bool vertical_extended=false;
        bool label_component_verified=false;
    };

    // Caller proves these facts from the current live dispatcher/definition.
    // The direct parent is static. A containing list higher in the active
    // hierarchy is allowed; rejecting all type3 ancestors would reject Video.
    struct ReferenceLeafLabelProof {
        bool exact_instance=false,active_hierarchy=false,current_generation=false;
        bool matching_definition=false,leaf=false,static_parent=false;
        bool has_background=false,has_events=false,has_game_inputs=false;
        bool has_conditional=false,clickable=false,editable=false,multiline=false;
        int draw_source=0,scope_source=0;
        unsigned widget_type=~0u;
    };
    inline bool verified_leaf_label(const ReferenceLeafLabelProof &p) noexcept {
        return p.exact_instance&&p.active_hierarchy&&p.current_generation&&p.matching_definition&&
            p.leaf&&p.static_parent&&p.draw_source==1&&p.scope_source==1&&p.widget_type==1&&
            !p.has_background&&!p.has_events&&!p.has_game_inputs&&!p.has_conditional&&
            !p.clickable&&!p.editable&&!p.multiline;
    }

    // Halo's draw wrapper truncates widescreen translation to an integer virtual
    // coordinate, while the instance box retains the fraction. Admit at most one
    // virtual pixel of that coordinate loss, plus the actual native left bearing.
    // No right expansion or union with a full native text extent. Top/bottom
    // may use only the separately verified leaf component's vertical extent.
    // The caller must prove the supplied clip belongs to this live dispatch.
    inline ReferenceFitEnvelope reference_fit_envelope(Rect content, Rect native_bounds,
            const InkMetrics &native, Alignment alignment, Rect dispatch_clip={},
            bool dispatch_clip_verified=false, Rect verified_leaf_component={},
            bool exact_leaf_label_proof=false) noexcept {
        ReferenceFitEnvelope out; out.bounds=content;bool component_guard=false;
        if(!usable(content) || !usable(native_bounds) || !usable(native.ink)) return out;
        if(alignment!=Alignment::left && alignment!=Alignment::right && alignment!=Alignment::center) return out;
        if(dispatch_clip_verified) {
            if(!usable(dispatch_clip)) return out;
            out.hard_clip=dispatch_clip;out.hard_clip_verified=true;
            const double delta=content.left-native_bounds.left;
            const double bearing=native.ink.left;
            if(alignment==Alignment::left && std::isfinite(delta) && delta>=0 && delta<=1 &&
               std::isfinite(bearing) && bearing>=-1024 && bearing<=1024) {
                out.coordinate_loss=delta;
                out.native_left_bearing=std::min(0.0,bearing);
                out.bounds.left=std::min(content.left,native_bounds.left+out.native_left_bearing);
            }
            // A text origin rectangle with positive Y padding is not itself a
            // hard vertical clip. A verified plain leaf label may use the real
            // containing component's vertical extent, without moving its native
            // origin/baseline, manual-alignment content or any horizontal edge.
            // Check ORIGINAL content and native Y, not the already extended
            // native-left-bearing envelope. Native X may legitimately start
            // outside the component due to integer translation/bearing; it is
            // governed separately above. Epsilon is numeric only.
            constexpr double epsilon=1e-9;
            if(exact_leaf_label_proof && usable(verified_leaf_component) &&
               content.left>=verified_leaf_component.left-epsilon &&
               content.right<=verified_leaf_component.right+epsilon &&
               content.top>=verified_leaf_component.top-epsilon &&
               content.bottom<=verified_leaf_component.bottom+epsilon &&
               native_bounds.top>=verified_leaf_component.top-epsilon &&
               native_bounds.bottom<=verified_leaf_component.bottom+epsilon) {
                component_guard=true;
                out.bounds.top=std::min(content.top,verified_leaf_component.top);
                out.bounds.bottom=std::max(content.bottom,verified_leaf_component.bottom);
            }
            out.bounds=intersection(out.bounds,dispatch_clip);
            out.left_extended=out.bounds.left<content.left;
            out.vertical_extended=out.bounds.top<content.top || out.bounds.bottom>content.bottom;
        }
        out.valid=usable(out.bounds);out.label_component_verified=component_guard&&out.valid;return out;
    }

    inline bool reference_envelope_contains(const ReferenceFitEnvelope &envelope, Rect ink,
            double physical_scale, double rounding_tolerance_pixels=1) noexcept {
        if(!envelope.valid || !usable(ink) || !std::isfinite(physical_scale) ||
           physical_scale<.01 || physical_scale>128 || !std::isfinite(rounding_tolerance_pixels) ||
           rounding_tolerance_pixels<0 || rounding_tolerance_pixels>1) return false;
        const double t=rounding_tolerance_pixels/physical_scale;
        const auto &b=envelope.bounds;
        if(ink.left<b.left-t || ink.top<b.top-t || ink.right>b.right+t || ink.bottom>b.bottom+t) return false;
        // The soft one-physical-pixel tolerance cannot certify text that is
        // actually outside the dispatcher's hard clip. Tiny epsilon is numeric.
        if(envelope.hard_clip_verified) {
            constexpr double epsilon=1e-9;const auto &c=envelope.hard_clip;
            if(ink.left<c.left-epsilon || ink.top<c.top-epsilon ||
               ink.right>c.right+epsilon || ink.bottom>c.bottom+epsilon) return false;
        }
        return true;
    }
}
