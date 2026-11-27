// SPDX-License-Identifier: GPL-3.0-only
#include "native_metrics.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace Chimera::TextCalibration;
static unsigned assertions=0;
static void check(bool condition,const char *message) {++assertions;if(!condition)throw std::runtime_error(message);}
static bool eq(double a,double b){return std::abs(a-b)<1e-9;}
int main() {
    try {
        const std::vector<unsigned char> bitmap={0,0,0, 0,255,0, 0,1,0, 0,0,0};
        Rect cropped;bool present;
        check(native_bitmap_ink(bitmap,0,3,4,-2,7,cropped,present),"native bitmap crop");
        check(present&&eq(cropped.left,3)&&eq(cropped.right,4)&&eq(cropped.top,-6)&&eq(cropped.bottom,-4),"negative origin and alpha crop");
        check(!native_bitmap_ink(bitmap,1,3,4,0,0,cropped,present),"native bitmap offset bounds");
        check(!native_bitmap_ink(bitmap,0,-1,4,0,0,cropped,present),"negative bitmap dimensions rejected");
        check(!native_bitmap_ink(bitmap,0,513,0,0,0,cropped,present),"large glyph bounds rejected");
        check(!native_bitmap_ink(bitmap,0,3,4,std::numeric_limits<int>::min(),0,cropped,present),"origin integer minimum rejected without overflow");
        check(native_bitmap_ink({},0,0,0,0,0,cropped,present)&&!present,"zero bitmap safely empty");
        check(native_bitmap_ink({},std::numeric_limits<std::size_t>::max(),-2,0,2,-3,cropped,present)&&!present,"real r220 space sentinel safely advance-only without pixel access");
        check(native_bitmap_ink(std::vector<unsigned char>(12),0,3,4,0,0,cropped,present)&&!present,"transparent bitmap empty");
        std::vector<NativeGlyph> glyphs={
            {32,3,{},false},{65,7,{-1,-9,6,0},true},{112,7,{0,-6,6,3},true},{124,2,{0,-9,1,1},true},
            {193,7,{-1,-11,6,0},true},{0x301,0,{-3,-12,0,-9},true},
            {0x4e2d,11,{0,-10,10,2},true},{0xd55c,11,{0,-10,10,2},true}};
        NativeFontView font{10,3,2,glyphs};std::array<double,18> tabs{};tabs[1]=20;tabs[2]=40;
        NativeMetrics out;std::string reason;
        check(measure_native_text(u"Ap",font,tabs,out,reason),"Latin measurement");
        check(out.valid&&out.exact_ink&&!out.empty_ink,"valid ink distinction");
        check(eq(out.advance_width,14),"advances separate from ink");
        check(eq(out.metrics.ink.left,-1)&&eq(out.metrics.ink.right,13),"negative bearing");
        check(eq(out.metrics.ink.top,1)&&eq(out.metrics.ink.bottom,13),"baseline origin and descender");
        check(eq(out.baseline,10)&&eq(out.line_height,15),"ascent descent leading");
        check(measure_native_text(u"\u00c1p",font,tabs,out,reason),"accent measurement");
        check(eq(out.metrics.ink.top,-1)&&eq(out.metrics.ink.bottom,13),"accent can exceed ascent cell");
        check(measure_native_text(u"A\u0301",font,tabs,out,reason),"combining glyph");
        check(eq(out.advance_width,7)&&eq(out.metrics.ink.top,-2),"zero advance combining ink");
        check(measure_native_text(u"\u4e2d\ud55c",font,tabs,out,reason),"mixed CJK BMP");
        check(eq(out.advance_width,22)&&eq(out.metrics.ink.bottom,12),"CJK advances/ink");
        check(measure_native_text(u"A  ",font,tabs,out,reason),"trailing spaces");
        check(eq(out.advance_width,13)&&eq(out.metrics.ink.right,6),"trailing spaces not ink");
        check(measure_native_text(u"  ",font,tabs,out,reason),"space-only reference");
        check(out.empty_ink&&eq(out.advance_width,6),"empty ink explicit valid advances");
        check(measure_native_text(u"A\np",font,tabs,out,reason),"newline");
        check(out.lines==2&&eq(out.metrics.ink.bottom,28),"multiline block spacing");
        check(measure_native_text(u"A|np",font,tabs,out,reason)&&out.lines==2,"Halo newline");
        check(measure_native_text(u"A\r\np",font,tabs,out,reason)&&out.lines==2,"CRLF one linebreak");
        check(measure_native_text(u"A\tp",font,tabs,out,reason)&&eq(out.advance_width,27),"actual native tab stop");
        check(measure_native_text(u"A|tp",font,tabs,out,reason)&&eq(out.advance_width,27),"Halo tab stop");
        check(!measure_native_text(u"AB",font,tabs,out,reason)&&!out.valid,"missing glyph not valid zero");
        check(reason.find("0042")!=std::string::npos,"missing glyph named");
        check(!measure_native_text(u"A|c",font,tabs,out,reason),"alignment run adapter explicitly unsupported");
        check(measure_native_text(u"A|",font,tabs,out,reason)&&eq(out.advance_width,9),"trailing pipe is a literal native glyph");
        check(measure_native_text(u"A| p",font,tabs,out,reason)&&eq(out.advance_width,19),"unknown pipe-space sequence remains literal");
        check(measure_native_text(u"A|p",font,tabs,out,reason)&&eq(out.advance_width,16),"unknown pipe-letter sequence remains literal");
        check(measure_native_text(u"||",font,tabs,out,reason)&&eq(out.advance_width,4)&&out.glyph_count==2,"two pipes are two glyphs, not an escape");
        check(measure_native_text(u"||nA",font,tabs,out,reason)&&out.lines==2&&out.glyph_count==2,"literal pipe followed by actual newline control");
        check(!measure_native_text(std::u16string{char16_t(0xd83d),char16_t(0xde00)},font,tabs,out,reason),"surrogates explicitly unsupported");
        check(!measure_native_text(u"\ue000",font,tabs,out,reason),"icon adapter explicitly unsupported");
        check(!measure_native_text(u"",font,tabs,out,reason),"empty string unavailable");
        check(!measure_native_text(std::u16string(4097,u'A'),font,tabs,out,reason),"bounded text");
        check(!measure_native_text(u"A",{0,3,2,glyphs},tabs,out,reason),"bad font rejected");
        auto bad=font;bad.leading=-1;check(!measure_native_text(u"A",bad,tabs,out,reason),"bad leading rejected");
        check(!measure_native_text(u"A",{10,3,2,{}},tabs,out,reason),"missing glyph block rejected");
        auto modified=glyphs;modified[1].advance=2000;
        check(!measure_native_text(u"A",{10,3,2,modified},tabs,out,reason),"advance bounds");
        check(measure_native_text(u"Ap",font,tabs,out,reason)&&out.explicit_lines.empty()&&out.explicit_lines.capacity()==0,"single-line path allocates no line vector");
        check(measure_native_text(u"A\np",font,tabs,out,reason)&&out.explicit_lines.size()==2,"explicit newline retains two lines");
        check(eq(out.explicit_lines[0].metrics.line.width,7)&&eq(out.explicit_lines[1].metrics.line.width,7),"each line owns its native advance");
        check(eq(out.explicit_lines[0].metrics.ink.left,-1)&&eq(out.explicit_lines[0].metrics.ink.top,1),"first-line negative bearing local to line top");
        check(eq(out.explicit_lines[1].metrics.ink.top,4)&&eq(out.explicit_lines[1].metrics.ink.bottom,13),"second-line ink has no accumulated pitch");
        check(eq(out.metrics.ink.bottom,28)&&out.explicit_lines[0].glyph_count==1&&out.explicit_lines[1].glyph_count==1,"aggregate pitch and per-line counts retained");
        check(measure_native_text(u"Ap|nA",font,tabs,out,reason)&&out.explicit_lines.size()==2&&eq(out.explicit_lines[0].metrics.line.width,14)&&eq(out.explicit_lines[1].metrics.line.width,7),"Halo newline preserves differing line widths");
        check(measure_native_text(u"A\r\np",font,tabs,out,reason)&&out.explicit_lines.size()==2,"CRLF produces two logical lines");
        check(measure_native_text(u"A||p",font,tabs,out,reason)&&out.explicit_lines.empty(),"literal doubled bar creates no line detail");
        check(measure_native_text(u"||nA",font,tabs,out,reason)&&out.explicit_lines.size()==2&&out.explicit_lines[0].glyph_count==1,"literal bar then actual control newline");
        check(measure_native_text(u"A\n\np\n",font,tabs,out,reason)&&out.explicit_lines.size()==4,"blank and trailing lines retained");
        check(!out.explicit_lines[0].empty_ink&&out.explicit_lines[1].empty_ink&&!out.explicit_lines[2].empty_ink&&out.explicit_lines[3].empty_ink,"blank line ink flags exact");
        check(out.explicit_lines[1].glyph_count==0&&out.explicit_lines[3].glyph_count==0&&eq(out.explicit_lines[3].metrics.line.width,0),"blank lines have valid zero advances and no glyphs");
        check(eq(out.metrics.ink.bottom,43),"blank lines still advance native pitch");
        check(measure_native_text(u"\nA",font,tabs,out,reason)&&out.explicit_lines[0].empty_ink&&eq(out.metrics.ink.top,16),"leading empty line preserves baseline sequence");
        check(measure_native_text(u" \n  ",font,tabs,out,reason)&&out.empty_ink&&out.explicit_lines.size()==2,"space-only explicit lines valid advance-only");
        check(eq(out.explicit_lines[0].metrics.line.width,3)&&eq(out.explicit_lines[1].metrics.line.width,6),"space-only line advances remain distinct");
        check(measure_native_text(std::u16string(127,u'\n'),font,tabs,out,reason)&&out.explicit_lines.size()==128,"maximum logical line count bounded and retained");
        check(!measure_native_text(std::u16string(128,u'\n'),font,tabs,out,reason)&&!out.valid,"129th logical line rejected");
        std::cout<<"PASS native metric model: "<<assertions<<" assertions; synthetic glyph snapshots, not renderer proof\n";
        return 0;
    } catch(const std::exception &e) {std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
