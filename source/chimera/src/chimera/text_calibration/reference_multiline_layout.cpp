// SPDX-License-Identifier: GPL-3.0-only
#include "reference_multiline_layout.hpp"
#include <algorithm>
#include <cmath>

namespace Chimera::TextCalibration {
    namespace {
        bool finite(double n,double low,double high){return std::isfinite(n)&&n>=low&&n<=high;}
        void unite(Rect &target,bool &present,Rect r){
            if(!present){target=r;present=true;return;}
            target={std::min(target.left,r.left),std::min(target.top,r.top),
                    std::max(target.right,r.right),std::max(target.bottom,r.bottom)};
        }
        double origin(Rect box,double width,Alignment align){
            return align==Alignment::left?box.left:align==Alignment::right?box.right-width:(box.left+box.right-width)/2;
        }
    }
    ReferenceMultilineLayoutResult reference_multiline_layout(const ReferenceMultilineLayoutInput &in) noexcept {
        ReferenceMultilineLayoutResult out;
        try {
            if(!in.native || !in.native->valid || !usable(in.content) || !usable(in.native_bounds) ||
               !finite(in.scale,.01,128) || !finite(in.tolerance,0,1))return out;
            const auto &native=*in.native;const auto n=native.explicit_lines.size();
            if(n<2 || n>128 || n!=native.lines || in.replacement_lines.size()!=n || !finite(native.line_height,.001,1024))return out;
            out.pitch=in.replacement_pitch==0?native.line_height:in.replacement_pitch;
            if(!finite(out.pitch,.001,1024))return out;
            const auto &a=in.adjustment;
            if(((a.mask&Y)&&!finite(a.dy,-256,256)) || ((a.mask&VERTICAL)&&(a.vertical<0||a.vertical>2))) {
                out.block.status=ReferenceLayoutStatus::invalid_adjustment;out.block.reason="Invalid multiline vertical property";return out;
            }
            // reference_layout owns each line's X, bearing and native origin.
            // Block V/Y are applied ONCE after accumulating candidate ink.
            auto line_adjustment=a;line_adjustment.mask&=~(Y|VERTICAL);
            std::vector<ReferenceLayoutResult> placements(n);
            out.lines.resize(n);bool any_native=false,any_ink=false,any_cell=false,any_envelope=false;
            Rect ink{},native_ink{},cells{};
            const double first_native_baseline=in.native_bounds.top+native.metrics.line.ascent;
            for(std::size_t i=0;i<n;++i){
                const auto &nm=native.explicit_lines[i];const auto &rm=in.replacement_lines[i];
                if(!finite(nm.metrics.line.ascent,.001,1024)||!finite(nm.metrics.line.descent,0,1024)||
                   !finite(rm.metrics.line.ascent,.001,1024)||!finite(rm.metrics.line.descent,0,1024)||
                   !finite(nm.metrics.line.width,0,1048576)||!finite(rm.metrics.line.width,0,1048576))return out;
                const Rect native_line_bounds=translate(in.native_bounds,0,i*native.line_height);
                if(nm.empty_ink || rm.empty_ink){
                    if(nm.empty_ink!=rm.empty_ink){out.block.reason="Native/replacement empty-line ink disagreement";return out;}
                    auto align=in.alignment;
                    if(a.mask&HORIZONTAL){if(a.horizontal<0||a.horizontal>2)return out;align=static_cast<Alignment>(a.horizontal);}
                    const double x=origin((a.mask&HORIZONTAL)?in.content:native_line_bounds,rm.metrics.line.width,align)+((a.mask&X)?a.dx:0);
                    const double y=first_native_baseline+i*out.pitch-rm.metrics.line.ascent;
                    out.lines[i]={{x,y,x+rm.metrics.line.width,y+rm.metrics.line.ascent+rm.metrics.line.descent},
                                  y+rm.metrics.line.ascent,true,true};
                    continue;
                }
                auto placed=reference_layout({in.content,native_line_bounds,nm.metrics,rm.metrics,in.alignment,false,
                    line_adjustment,in.scale,in.tolerance,in.dispatch_clip,in.dispatch_clip_verified});
                if(!placed.valid){out.block=placed;return out;}
                // Optional explicit pitch changes the replacement sequence only;
                // the native ink/baselines retain their reference positions.
                const double delta=i*(out.pitch-native.line_height);
                placed.layout.text=translate(placed.layout.text,0,delta);
                placed.layout.baseline+=delta;placed.ink=translate(placed.ink,0,delta);
                placements[i]=placed;out.lines[i]=placed.layout;
                unite(ink,any_ink,placed.ink);unite(native_ink,any_native,placed.native_ink);
                unite(cells,any_cell,placed.layout.text);
                if(!any_envelope){out.block.fit_envelope=placed.fit_envelope;out.block.horizontal_anchor=placed.horizontal_anchor;any_envelope=true;}
                else {
                    out.block.fit_envelope.bounds.left=std::min(out.block.fit_envelope.bounds.left,placed.fit_envelope.bounds.left);
                    out.block.fit_envelope.left_extended|=placed.fit_envelope.left_extended;
                    out.block.fit_envelope.native_left_bearing=std::min(out.block.fit_envelope.native_left_bearing,placed.fit_envelope.native_left_bearing);
                    out.block.fit_envelope.coordinate_loss=std::max(out.block.fit_envelope.coordinate_loss,placed.fit_envelope.coordinate_loss);
                }
            }
            if(!any_ink || !any_native || !any_cell){out.block.reason="Explicit lines have no measurable ink";return out;}
            double shift=in.boxed?(in.content.top+in.content.bottom-ink.top-ink.bottom)/2:0;
            if(a.mask&VERTICAL)shift=a.vertical==0?in.content.top-ink.top:a.vertical==1?in.content.bottom-ink.bottom:
                                     (in.content.top+in.content.bottom-ink.top-ink.bottom)/2;
            if(a.mask&Y)shift+=a.dy;
            out.block.layout.text=translate(cells,0,shift);
            out.block.layout.baseline=first_native_baseline+shift;
            out.block.layout.automatic_applied=true;out.block.layout.fit=true;
            out.block.native_ink=native_ink;out.block.ink=translate(ink,0,shift);
            out.block.native_baseline=first_native_baseline;
            for(std::size_t i=0;i<n;++i){
                out.lines[i].text=translate(out.lines[i].text,0,shift);out.lines[i].baseline+=shift;
                if(in.replacement_lines[i].empty_ink)continue;
                placements[i].ink=translate(placements[i].ink,0,shift);
                out.lines[i].fit=reference_envelope_contains(placements[i].fit_envelope,placements[i].ink,in.scale,in.tolerance);
                out.block.layout.fit&=out.lines[i].fit;
            }
            // A deliberate manual size may make distinct lines collide even
            // when their union fits the cell. Do not stretch pitch to hide it.
            const double t=in.tolerance/in.scale;bool overlap=false;
            for(std::size_t i=0;i<n;++i)if(!in.replacement_lines[i].empty_ink)
                for(std::size_t j=i+1;j<n;++j)if(!in.replacement_lines[j].empty_ink){
                    const auto hit=intersection(placements[i].ink,placements[j].ink);
                    if(hit.right-hit.left>t && hit.bottom-hit.top>t){overlap=true;out.lines[i].fit=out.lines[j].fit=false;}
                }
            out.block.layout.fit&=!overlap;out.valid=out.block.valid=true;
            const bool manual=(a.mask&127)!=0;
            out.block.status=out.block.layout.fit?ReferenceLayoutStatus::fits:
                manual?ReferenceLayoutStatus::manual_conflict:ReferenceLayoutStatus::overflow;
            out.block.reason=overlap?"Explicit line ink overlaps; no fit PASS":out.block.layout.fit?
                in.boxed?"Explicit lines retain per-line native anchors and pitch; boxed ink union centred":
                         "Explicit lines retain per-line native horizontal anchors and baseline pitch":
                manual?"Manual multiline conflict; no fit PASS":"Explicit line ink exceeds verified content envelope; no fit PASS";
            return out;
        }catch(...){out.valid=false;out.block.valid=false;out.block.reason="Multiline layout allocation failure";return out;}
    }
}
