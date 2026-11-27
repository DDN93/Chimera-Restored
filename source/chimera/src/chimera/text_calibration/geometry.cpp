// SPDX-License-Identifier: GPL-3.0-only
#include "geometry.hpp"
#include "r220_fingerprints.inc"
#include <algorithm>
#include <cmath>
namespace Chimera::TextCalibration {
    bool usable(Rect r) noexcept {
        return std::isfinite(r.left) && std::isfinite(r.top) && std::isfinite(r.right) && std::isfinite(r.bottom) &&
            r.left>=-8192 && r.top>=-8192 && r.right<=8192 && r.bottom<=8192 && r.right>r.left && r.bottom>r.top;
    }
    Rect translate(Rect r,double x,double y) noexcept { return {r.left+x,r.top+y,r.right+x,r.bottom+y}; }
    Rect intersection(Rect a,Rect b) noexcept { return {std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)}; }
    Rect alpha_rectangle(Rect q,Rect a) noexcept { double w=q.right-q.left,h=q.bottom-q.top; return {q.left+w*a.left,q.top+h*a.top,q.left+w*a.right,q.top+h*a.bottom}; }
    Rect alpha_rectangle_clipped(Rect q,Rect uv,Rect a) noexcept {
        if(!usable(q) || !usable(uv) || uv.left<0 || uv.top<0 || uv.right>1.001 || uv.bottom>1.001) return {};
        a=intersection(a,uv); if(!usable(a)) return {};
        return alpha_rectangle(q,{(a.left-uv.left)/(uv.right-uv.left),(a.top-uv.top)/(uv.bottom-uv.top),
                                  (a.right-uv.left)/(uv.right-uv.left),(a.bottom-uv.top)/(uv.bottom-uv.top)});
    }
    Layout geometry_layout(Rect c,const InkMetrics &m,Alignment align,bool center_vertical,const Adjustment &a) noexcept {
        Layout out;
        if(!usable(c) || !usable(m.ink) || !std::isfinite(m.line.width) || m.line.ascent<=0) return out;
        if((a.mask&HORIZONTAL) && a.horizontal>=0) align=static_cast<Alignment>(a.horizontal);
        int vertical=(a.mask&VERTICAL) && a.vertical>=0?a.vertical:(center_vertical?2:0);
        double x=c.left-m.ink.left, y=c.top-m.ink.top;
        if(align==Alignment::center) x=(c.left+c.right-m.ink.left-m.ink.right)/2;
        if(align==Alignment::right) x=c.right-m.ink.right;
        if(vertical==2) y=(c.top+c.bottom-m.ink.top-m.ink.bottom)/2;
        if(vertical==1) y=c.bottom-m.ink.bottom;
        if(a.mask&X) x+=a.dx;
        if(a.mask&Y) y+=a.dy;
        out.text={x,y,x+m.line.width,y+m.line.ascent+m.line.descent};
        out.baseline=y+m.line.ascent;
        auto ink=translate(m.ink,x,y);
        out.fit=ink.left>=c.left-.01 && ink.top>=c.top-.01 && ink.right<=c.right+.01 && ink.bottom<=c.bottom+.01;
        out.automatic_applied=true;
        return out;
    }
    std::string widget_key(const std::string &language,const std::string &ancestry,const std::string &aspect,const std::string &font) {
        // Reuse the canonical hash encoding, but NO displayed text or draw rect participates.
        return stable_key("widget-v2/"+language+"/"+aspect+"/"+ancestry,L"",{},font,0);
    }
    std::string language_from_captions(const std::vector<std::u16string> &captions) {
        if(captions.size()!=8) return "unknown";
        for(const auto &fingerprint:R220_FINGERPRINTS) {
            bool equal=true;
            for(std::size_t i=0;i<8;++i) if(captions[i]!=fingerprint.captions[i]) { equal=false; break; }
            if(equal) return fingerprint.language;
        }
        return "unknown";
    }
}
