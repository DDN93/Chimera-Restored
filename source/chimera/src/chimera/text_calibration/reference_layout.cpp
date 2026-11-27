// SPDX-License-Identifier: GPL-3.0-only
#include "reference_layout.hpp"
#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace Chimera::TextCalibration {
    double reference_ink_target(double native_height, double configured_height) noexcept {
        if(!std::isfinite(native_height) || native_height <= 0) return 0;
        return std::isfinite(configured_height) && configured_height > 0
            ? std::min(native_height, configured_height) : native_height;
    }
    namespace {
        bool bounded(double n,double low,double high) noexcept {
            return std::isfinite(n) && n>=low && n<=high;
        }
        bool valid_metrics(const InkMetrics &m) noexcept {
            return usable(m.ink) && bounded(m.line.width,.001,1048576) &&
                   bounded(m.line.ascent,.001,1024) && bounded(m.line.descent,0,1024) &&
                   bounded(m.line.external_leading,0,1024);
        }
        double advance_origin(Rect bounds,double width,Alignment a) noexcept {
            return a==Alignment::left?bounds.left:a==Alignment::right?bounds.right-width:
                   (bounds.left+bounds.right-width)/2;
        }
        double ink_anchor(Rect ink,Alignment a) noexcept {
            return a==Alignment::left?ink.left:a==Alignment::right?ink.right:(ink.left+ink.right)/2;
        }
        bool valid_alignment(Alignment a) noexcept {
            return a==Alignment::left || a==Alignment::right || a==Alignment::center;
        }
    }
    const char *reference_role_name(ReferenceRole role) noexcept {
        switch(role) {
            case ReferenceRole::button:return "button";
            case ReferenceRole::label:return "label";
            case ReferenceRole::option_value:return "option_value";
            case ReferenceRole::list_cell:return "list_cell";
            case ReferenceRole::dialog_body:return "dialog_body";
            case ReferenceRole::multiline:return "multiline";
            case ReferenceRole::editable:return "editable";
            case ReferenceRole::mixed_text_icon:return "mixed_text_icon";
            default:return "unknown";
        }
    }
    ReferenceRole classify_reference_role(const ReferenceRoleHints &h) noexcept {
        if(h.editable) return ReferenceRole::editable;
        if(h.mixed) return ReferenceRole::mixed_text_icon;
        if(h.multiline) return ReferenceRole::multiline;
        // Sources 3/4 have distinct prompt/modal adapters; do not infer a stale
        // textbox identity for them merely because an outer widget is active.
        if(h.draw_source<1 || h.draw_source>2 || h.scope_source<1 || h.scope_source>2)
            return ReferenceRole::unknown;
        if(h.list_cell) return ReferenceRole::list_cell;
        if(h.dialog_body) return ReferenceRole::dialog_body;
        if(h.boxed) return ReferenceRole::button;
        if(h.widget_type==2 || h.scope_source==2) return ReferenceRole::option_value;
        return ReferenceRole::label;
    }
    std::string reference_role_slot(const ReferenceRoleIdentity &id) {
        if(!id.stable_cell_verified || id.role==ReferenceRole::unknown ||
           id.draw_source<1 || id.draw_source>4 || id.scope_source<1 || id.scope_source>2 ||
           id.widget_type>6 || !usable(id.local_cell)) return {};
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<"slot-v3/"<<reference_role_name(id.role)<<"/source="<<id.draw_source
         <<"/scope="<<id.scope_source<<"/type="<<id.widget_type<<"/cell=";
        // 1/16 virtual pixel canonicalization tolerates harmless representation
        // noise while keeping distinct columns/cells separate. Adapters must
        // establish stability before enabling this identity.
        for(double n:{id.local_cell.left,id.local_cell.top,id.local_cell.right,id.local_cell.bottom})
            s<<std::llround(n*16)<<',';
        return s.str();
    }
    bool legacy_single_role_profile_eligible(unsigned n,bool exact,bool stable) noexcept {
        return n==1 && exact && stable;
    }
    ReferenceLayoutResult reference_layout(const ReferenceLayoutInput &in) noexcept {
        ReferenceLayoutResult out;
        if(!usable(in.content) || !usable(in.native_bounds) || !valid_alignment(in.alignment) ||
           !bounded(in.physical_pixels_per_virtual,.01,128) ||
           !bounded(in.rounding_tolerance_pixels,0,1)) return out;
        if(!valid_metrics(in.native_metrics) || !valid_metrics(in.replacement_metrics)) {
            out.status=ReferenceLayoutStatus::invalid_metrics;out.reason="Native or replacement metrics unavailable";return out;
        }
        const auto &a=in.adjustment;
        if(((a.mask&X) && !bounded(a.dx,-256,256)) || ((a.mask&Y) && !bounded(a.dy,-256,256)) ||
           ((a.mask&HORIZONTAL) && (a.horizontal<0 || a.horizontal>2)) ||
           ((a.mask&VERTICAL) && (a.vertical<0 || a.vertical>2))) {
            out.status=ReferenceLayoutStatus::invalid_adjustment;out.reason="Invalid manual property";return out;
        }
        const auto &n=in.native_metrics;const auto &m=in.replacement_metrics;
        const double native_x=advance_origin(in.native_bounds,n.line.width,in.alignment);
        out.native_ink=translate(n.ink,native_x,in.native_bounds.top);
        out.native_baseline=in.native_bounds.top+n.line.ascent;
        out.horizontal_anchor=ink_anchor(out.native_ink,in.alignment);
        double x=out.horizontal_anchor-ink_anchor(m.ink,in.alignment);
        double y=in.boxed?(in.content.top+in.content.bottom-m.ink.top-m.ink.bottom)/2:
                          out.native_baseline-m.line.ascent;
        if(a.mask&HORIZONTAL) {
            const auto manual_align=static_cast<Alignment>(a.horizontal);
            const double anchor=manual_align==Alignment::left?in.content.left:
                                manual_align==Alignment::right?in.content.right:
                                (in.content.left+in.content.right)/2;
            x=anchor-ink_anchor(m.ink,manual_align);
        }
        if(a.mask&VERTICAL) {
            y=a.vertical==0?in.content.top-m.ink.top:a.vertical==1?in.content.bottom-m.ink.bottom:
              (in.content.top+in.content.bottom-m.ink.top-m.ink.bottom)/2;
        }
        if(a.mask&X) x+=a.dx;
        if(a.mask&Y) y+=a.dy;
        out.layout.text={x,y,x+m.line.width,y+m.line.ascent+m.line.descent};
        out.layout.baseline=y+m.line.ascent;
        out.layout.automatic_applied=true;
        out.ink=translate(m.ink,x,y);
        if(!usable(out.layout.text) || !usable(out.ink)) return out;
        out.fit_envelope=reference_fit_envelope(in.content,in.native_bounds,n,in.alignment,
                                                 in.dispatch_clip,in.dispatch_clip_verified,
                                                 in.label_component,in.exact_leaf_label_proof&&!in.boxed);
        if(!out.fit_envelope.valid) return out;
        out.layout.fit=reference_envelope_contains(out.fit_envelope,out.ink,
            in.physical_pixels_per_virtual,in.rounding_tolerance_pixels);
        out.valid=true;
        const bool manual=(a.mask&(X|Y|SIZE|FAMILY|WEIGHT|HORIZONTAL|VERTICAL))!=0;
        out.status=out.layout.fit?ReferenceLayoutStatus::fits:
                   manual?ReferenceLayoutStatus::manual_conflict:ReferenceLayoutStatus::overflow;
        out.reason=out.layout.fit?(in.boxed?"Native horizontal anchor; centred candidate ink":"Native horizontal anchor and baseline"):
                   manual?"Manual font/offset conflicts with content cell; no clipping PASS":"Candidate ink exceeds content cell; no clipping PASS";
        if(out.fit_envelope.vertical_extended && out.layout.fit)
            out.reason="Native horizontal anchor/baseline; verified leaf-label component vertical fit";
        return out;
    }
}
