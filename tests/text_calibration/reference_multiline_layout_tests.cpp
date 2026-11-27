// SPDX-License-Identifier: GPL-3.0-only
#include "reference_multiline_layout.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace Chimera::TextCalibration;
namespace {
unsigned count=0;void require(bool t,const char *name){++count;if(!t)throw std::runtime_error(name);}
bool near(double a,double b){return std::abs(a-b)<1e-8;}
NativeMetrics measure(std::u16string_view text){
 const std::vector<NativeGlyph> glyphs{{32,3,{},false},{65,7,{-1,-9,6,0},true},{112,7,{0,-6,6,3},true},{124,2,{0,-10,1,1},true}};
 NativeMetrics native;std::string reason;std::array<double,18> tabs{};
 if(!measure_native_text(text,{10,3,2,glyphs},tabs,native,reason))throw std::runtime_error(reason);
 return native;
}
std::vector<NativeLine> replacement(){return {{{{18,8,2,0},{-2,2,16,10}},2,false},{{{9,8,2,0},{-1,2,7,10}},1,false}};}
ReferenceMultilineLayoutInput input(const NativeMetrics &native,const std::vector<NativeLine> &lines){
 ReferenceMultilineLayoutInput in;in.content={0,0,240,80};in.native_bounds={20,5,220,75};in.native=&native;in.replacement_lines=lines;in.tolerance=0;return in;
}
Rect ink(const Layout &layout,const NativeLine &line){return translate(line.metrics.ink,layout.text.left,layout.text.top);}
}
int main(){try{
 auto native=measure(u"Ap\np");auto lines=replacement();auto in=input(native,lines);auto out=reference_multiline_layout(in);
 require(out.valid&&out.block.layout.fit&&out.lines.size()==2,"explicit left lines fit");
 require(near(out.pitch,15)&&near(out.lines[0].baseline,15)&&near(out.lines[1].baseline,30),"native baseline pitch preserved for every line");
 require(near(ink(out.lines[0],lines[0]).left,19)&&near(ink(out.lines[1],lines[1]).left,20),"left anchors retain each native line's own bearing");
 require(near(out.block.ink.left,19)&&near(out.block.ink.right,37)&&near(out.block.ink.top,9)&&near(out.block.ink.bottom,32),"candidate block union matches actual line draws");
 require(near(out.block.native_ink.left,19)&&near(out.block.native_ink.right,33)&&near(out.block.native_ink.bottom,33),"native union uses independent line pitch and origins");
 require(near(out.block.native_baseline,15)&&near(out.block.layout.baseline,15),"first native baseline unchanged");
 for(auto align:{Alignment::center,Alignment::right}){
  in=input(native,lines);in.alignment=align;out=reference_multiline_layout(in);require(out.valid&&out.block.layout.fit,"nonleft explicit lines fit");
  for(unsigned i=0;i<2;++i){
   const auto &nm=native.explicit_lines[i].metrics;const double pen=align==Alignment::right?220-nm.line.width:(240-nm.line.width)/2;
   const auto original=translate(nm.ink,pen,5+i*15),candidate=ink(out.lines[i],lines[i]);
   require(align==Alignment::right?near(original.right,candidate.right):near(original.left+original.right,candidate.left+candidate.right),"each line retains its own center/right visible anchor");
  }
  require(!near(out.lines[0].text.left,out.lines[1].text.left),"different native line widths cannot share one block X origin");
 }
 in=input(native,lines);const auto base=reference_multiline_layout(in);
 in.adjustment.mask=X;in.adjustment.dx=3;out=reference_multiline_layout(in);
 require(near(out.lines[0].text.left,base.lines[0].text.left+3)&&near(out.lines[1].text.left,base.lines[1].text.left+3),"manual X applied once to each line");
 require(near(out.lines[0].baseline,base.lines[0].baseline),"manual X does not alter Y");
 in=input(native,lines);in.adjustment.mask=Y;in.adjustment.dy=4;out=reference_multiline_layout(in);
 require(near(out.lines[0].baseline,19)&&near(out.lines[1].baseline,34),"manual Y shifts full block once");
 in=input(native,lines);in.adjustment.mask=VERTICAL;in.adjustment.vertical=2;out=reference_multiline_layout(in);
 require(near(out.block.ink.top+out.block.ink.bottom,80),"explicit manual V centers union as one block");
 require(near(out.lines[1].baseline-out.lines[0].baseline,15),"manual V retains pitch");
 in.adjustment.mask|=Y;in.adjustment.dy=2;out=reference_multiline_layout(in);
 require(near(out.block.ink.top+out.block.ink.bottom,84),"manual Y adds after block V exactly once");
 in=input(native,lines);in.adjustment.mask=VERTICAL;in.adjustment.vertical=0;out=reference_multiline_layout(in);require(near(out.block.ink.top,0),"manual block top");
 in.adjustment.vertical=1;out=reference_multiline_layout(in);require(near(out.block.ink.bottom,80),"manual block bottom");
 in=input(native,lines);in.adjustment.mask=HORIZONTAL;in.adjustment.horizontal=2;out=reference_multiline_layout(in);
 require(near(ink(out.lines[0],lines[0]).left+ink(out.lines[0],lines[0]).right,240)&&near(ink(out.lines[1],lines[1]).left+ink(out.lines[1],lines[1]).right,240),"manual H operates independently per line");
 in=input(native,lines);in.replacement_pitch=18;out=reference_multiline_layout(in);
 require(out.valid&&near(out.pitch,18)&&near(out.lines[0].baseline,15)&&near(out.lines[1].baseline,33),"explicit replacement pitch shared by measure/layout/draw");
 require(near(out.block.native_ink.bottom,33),"candidate pitch never mutates native reference");
 auto spaced=measure(u"Ap\n\np\n");std::vector<NativeLine> blanks{lines[0],{{{0,8,2,0},{}},0,true},lines[1],{{{0,8,2,0},{}},0,true}};
 in=input(spaced,blanks);out=reference_multiline_layout(in);
 require(out.valid&&out.block.layout.fit&&out.lines.size()==4,"empty and trailing lines retained without fake ink");
 require(near(out.lines[0].baseline,15)&&near(out.lines[1].baseline,30)&&near(out.lines[2].baseline,45)&&near(out.lines[3].baseline,60),"blank/trailing lines advance baseline pitch");
 require(near(out.block.ink.bottom,47),"empty trailing line does not invent visible ink");
 auto crlf=measure(u"Ap\r\np");in=input(crlf,lines);out=reference_multiline_layout(in);require(out.valid&&out.lines.size()==2,"CRLF layout two lines");
 auto halo=measure(u"Ap|np");in=input(halo,lines);out=reference_multiline_layout(in);require(out.valid&&out.lines.size()==2,"Halo control explicit line layout");
 auto plain=measure(u"Ap||p");in=input(plain,lines);require(!reference_multiline_layout(in).valid,"literal doubled bars never misclassified multiline");
 in=input(native,lines);in.content.right=30;out=reference_multiline_layout(in);require(out.valid&&!out.block.layout.fit,"real line overflow remains explicit");
 in=input(native,lines);in.dispatch_clip={25,0,240,80};in.dispatch_clip_verified=true;out=reference_multiline_layout(in);require(out.valid&&!out.block.layout.fit,"actual dispatch clip is a hard limit");
 auto big=lines;big[0].metrics.ink.bottom=25;in=input(native,big);in.adjustment.mask=SIZE;out=reference_multiline_layout(in);
 require(out.valid&&!out.block.layout.fit&&out.block.status==ReferenceLayoutStatus::manual_conflict,"manual glyph size collision reported without stretching pitch");
 in=input(native,lines);in.replacement_pitch=std::numeric_limits<double>::quiet_NaN();require(!reference_multiline_layout(in).valid,"nonfinite pitch rejected");
 in=input(native,lines);in.replacement_lines=in.replacement_lines.first(1);require(!reference_multiline_layout(in).valid,"logical line count mismatch rejected");
 auto wrong=blanks;wrong[1].empty_ink=false;wrong[1].metrics.ink={0,1,2,5};in=input(spaced,wrong);require(!reference_multiline_layout(in).valid,"empty-line native/candidate disagreement not accepted");
 auto no_ink=measure(u"\n");std::vector<NativeLine> empty_lines(2,{{{0,8,2,0},{}},0,true});in=input(no_ink,empty_lines);require(!reference_multiline_layout(in).valid,"all-empty block has no false ink fit");
 in=input(native,lines);in.adjustment.mask=VERTICAL;in.adjustment.vertical=3;require(!reference_multiline_layout(in).valid,"invalid manual V rejected");
 in=input(native,lines);in.boxed=true;out=reference_multiline_layout(in);
 require(out.valid&&out.block.layout.fit&&near(out.block.ink.top+out.block.ink.bottom,80),"verified two-line button centres complete actual ink union");
 require(near(out.lines[1].baseline-out.lines[0].baseline,15),"boxed centre preserves native baseline pitch");
 const auto boxed=out;in.adjustment.mask=X;in.adjustment.dx=3;out=reference_multiline_layout(in);
 require(near(out.block.ink.top,boxed.block.ink.top)&&near(out.block.ink.left,boxed.block.ink.left+3),"manual X keeps boxed automatic Y");
 in.adjustment.mask=Y;in.adjustment.dy=2;out=reference_multiline_layout(in);
 require(near(out.block.ink.top,boxed.block.ink.top+2)&&near(out.block.ink.left,boxed.block.ink.left),"manual Y adds once to boxed automatic centre");
 in.adjustment.mask=VERTICAL;in.adjustment.vertical=0;out=reference_multiline_layout(in);
 require(near(out.block.ink.top,0),"manual V overrides boxed automatic union centre");
 std::printf("PASS staged explicit multiline layout: %u assertions; independent native line anchors, pitch, empty lines, manual block V and overlap detection\n",count);return 0;
}catch(const std::exception &error){std::fprintf(stderr,"FAIL %s\n",error.what());return 1;}}
