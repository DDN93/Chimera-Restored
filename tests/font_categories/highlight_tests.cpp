// SPDX-License-Identifier: GPL-3.0-only
#include "../../source/chimera/src/chimera/font_categories/highlight.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using Chimera::FontCategories::HighlightFrame;
using Chimera::FontCategories::selected_highlight_category;
using Chimera::FontCategories::highlight_text_bounds;
using Chimera::TextCalibration::Rect;
using Chimera::TextCalibration::usable;
int main() {
    HighlightFrame f;
    f.add({-20,-5,30,20},640,480);
    assert(f.count==1 && f.boxes[0].left==0 && f.boxes[0].top==0);
    f.add({-20,-5,30,20},640,480);assert(f.count==1);
    f.add({0.1,0.1,30.1,20.1},640,480);assert(f.count==1);
    f.add({700,0,720,30},640,480);assert(f.count==1);
    f.add({0,490,10,500},640,480);assert(f.count==1);
    f.add({0,10,0,20},640,480);assert(f.count==1);
    f.add({std::numeric_limits<double>::quiet_NaN(),0,30,20},640,480);assert(f.count==1);
    assert(f.covered({0,0,30,20})==1);
    assert(f.covered({0,0,29,20})==0);
    f.add({600,450,800,550},640,480);assert(f.count==2);
    assert(f.boxes[1].right==640 && f.boxes[1].bottom==480);
    assert(f.covered({0,0,640,480})==2);
    f.clear();assert(f.count==0 && !f.truncated);
    for(int i=0;i<129;++i)f.add({double(i*3),10,double(i*3+1),20},640,480);
    assert(f.count==128 && f.truncated);
    f.clear();assert(f.count==0 && !f.truncated);
    for(unsigned category=0;category<6;++category) {
        assert(selected_highlight_category(category,true,true,false,false)==static_cast<int>(category));
        assert(selected_highlight_category(category,true,false,false,true)==-1);
        assert(selected_highlight_category(category,true,false,true,true)==(category==5?5:-1));
        assert(selected_highlight_category(category,false,true,true,true)==-1);
    }
    assert(selected_highlight_category(5,true,false,true,false)==-1);
    assert(selected_highlight_category(6,true,true,true,true)==-1);
    const Rect draw{100,200,220,260};
    const Rect ink{2,3,58,18};
    const auto left = highlight_text_bounds(draw,draw,ink,60,0);
    assert(left.left==100.5 && left.top==202 && left.right==159.5 && left.bottom==219);
    const auto center = highlight_text_bounds(draw,draw,ink,60,.5);
    assert(center.left==130.5 && center.right==189.5);
    const auto right = highlight_text_bounds(draw,draw,ink,60,1);
    assert(right.left==160.5 && right.right==219.5);
    const Rect moved{110,216,230,276};
    const auto resized = highlight_text_bounds(moved,moved,{0,0,90,30},90,.5);
    assert(resized.left==123.5 && resized.top==216 && resized.right==216.5 && resized.bottom==247);
    const Rect server_clip{100,200,170,225};
    const auto clipped = highlight_text_bounds(draw,server_clip,{0,0,90,30},90,0);
    assert(clipped.left==100 && clipped.top==200 && clipped.right==170 && clipped.bottom==225);
    assert(!usable(highlight_text_bounds(draw,server_clip,ink,40,1)));
    std::puts("Highlight category selection, alignment, live offsets and clipping passed");
}
