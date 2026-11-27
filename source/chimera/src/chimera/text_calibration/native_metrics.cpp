// SPDX-License-Identifier: GPL-3.0-only
#include "native_metrics.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Chimera::TextCalibration {
    bool native_bitmap_ink(std::span<const unsigned char> pixels,std::size_t offset,
                           int width,int height,int origin_x,int origin_y,
                           Rect &ink,bool &present) noexcept {
        ink={};present=false;
        if(height<0 || height>512 || width < -512 || width>512 || (width<0 && height!=0) ||
           origin_x < -1024 || origin_x>1024 || origin_y < -1024 || origin_y>1024)return false;
        // Real r220 ticker spaces use width=-2,height=0. No bitmap exists;
        // its signed width/origin/offset cannot authorize any pixel access.
        if(height==0 || width==0)return true;
        if(offset>pixels.size() || std::size_t(width)*height>pixels.size()-offset)return false;
        int left=width,top=height,right=0,bottom=0;
        for(int y=0;y<height;++y)for(int x=0;x<width;++x)if(pixels[offset+std::size_t(y)*width+x]) {
            left=std::min(left,x);right=std::max(right,x+1);top=std::min(top,y);bottom=std::max(bottom,y+1);
        }
        present=right>left && bottom>top;
        if(present)ink={double(left-origin_x),double(top-origin_y),double(right-origin_x),double(bottom-origin_y)};
        return true;
    }
    bool measure_native_text(std::u16string_view text, NativeFontView font,
                             const std::array<double,18> &tabs,
                             NativeMetrics &out, std::string &reason) noexcept {
        out={};
        try {
            if(text.empty() || text.size()>4096 || font.glyphs.empty() ||
               !std::isfinite(font.ascent) || !std::isfinite(font.descent) ||
               font.ascent<=0 || font.descent<0 || font.ascent+font.descent>1024 ||
               !std::isfinite(font.leading) || font.leading<0 || font.leading>1024) {
                reason="Native font/text metrics unavailable";return false;
            }
            out.baseline=font.ascent;
            out.line_height=font.ascent+font.descent+font.leading;
            out.lines=1;
            double x=0, baseline=font.ascent, widest=0;
            std::size_t tab=0;
            Rect ink{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity(),
                     -std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()};
            Rect line_ink=ink;std::size_t line_glyph_start=0;
            auto append_line=[&](Rect local_ink){
                const bool empty=!std::isfinite(local_ink.left);
                out.explicit_lines.push_back({{{x,font.ascent,font.descent,font.leading},empty?Rect{}:local_ink},
                    out.glyph_count-line_glyph_start,empty});
            };
            for(std::size_t i=0;i<text.size();++i) {
                char16_t c=text[i];
                if(c==u'|' && i+1<text.size()) {
                    // Match handle_formatting: only n/r/l/c/t are controls.
                    // Unknown sequences, doubled and trailing bars are literal.
                    const auto next=text[i+1];
                    if(next==u'n') { ++i;c=u'\n'; }
                    else if(next==u't') { ++i;c=u'\t'; }
                    else if(next==u'r' || next==u'l' || next==u'c') {
                        reason="Native run/control adapter required";return false;
                    }
                }
                if(c==u'\r') { if(i+1<text.size() && text[i+1]==u'\n')++i;c=u'\n'; }
                if(c==u'\n') {
                    // First-line ink is already local: no extra accumulation
                    // or allocation is needed on the common single-line path.
                    append_line(out.lines==1?ink:line_ink);
                    widest=std::max(widest,x);x=0;tab=0;baseline+=out.line_height;
                    if(++out.lines>128) { reason="Native line-count bound exceeded";return false; }
                    line_glyph_start=out.glyph_count;
                    line_ink={std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity(),
                              -std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()};
                    continue;
                }
                if(c==u'\t') {
                    if(++tab>=tabs.size() || !std::isfinite(tabs[tab]) || tabs[tab]<0 || tabs[tab]>32767) {
                        reason="Native tab slot unavailable";return false;
                    }
                    // Halo tab positions are absolute offsets from this run's origin.
                    x=tabs[tab];continue;
                }
                if(c<32 || (c>=0xd800 && c<=0xdfff) || (c>=0xe000 && c<=0xf8ff)) {
                    reason="Native icon/control or surrogate adapter required";return false;
                }
                auto it=std::lower_bound(font.glyphs.begin(),font.glyphs.end(),c,
                    [](const NativeGlyph &g,char16_t code){return g.codepoint<code;});
                if(it==font.glyphs.end() || it->codepoint!=c) {
                    reason="Missing native glyph U+";
                    static constexpr char hex[]="0123456789ABCDEF";
                    for(int shift=12;shift>=0;shift-=4)reason+=hex[(c>>shift)&15];
                    return false;
                }
                if(!std::isfinite(it->advance) || std::abs(it->advance)>1024) {reason="Invalid native advance";return false;}
                if(it->ink_present) {
                    if(!usable(it->ink)) {reason="Invalid native ink rectangle";return false;}
                    ink.left=std::min(ink.left,x+it->ink.left);ink.right=std::max(ink.right,x+it->ink.right);
                    ink.top=std::min(ink.top,baseline+it->ink.top);ink.bottom=std::max(ink.bottom,baseline+it->ink.bottom);
                    if(out.lines>1) {
                        line_ink.left=std::min(line_ink.left,x+it->ink.left);line_ink.right=std::max(line_ink.right,x+it->ink.right);
                        line_ink.top=std::min(line_ink.top,font.ascent+it->ink.top);line_ink.bottom=std::max(line_ink.bottom,font.ascent+it->ink.bottom);
                    }
                    out.empty_ink=false;
                }
                x+=it->advance;++out.glyph_count;
                if(std::abs(x)>65536) {reason="Native advance bound exceeded";return false;}
            }
            out.advance_width=std::max(widest,x);
            if(!out.explicit_lines.empty())append_line(line_ink);
            out.metrics.line={out.advance_width,font.ascent,font.descent,font.leading};
            // Space-only text is a valid advance measurement, explicitly without ink.
            out.metrics.ink=out.empty_ink?Rect{}:ink;
            out.valid=true;out.exact_ink=true;
            reason=out.empty_ink?"Native advances valid; text has no ink":"Native glyph bitmap ink and advances";
            return true;
        } catch(...) {out={};return false;}
    }
}
