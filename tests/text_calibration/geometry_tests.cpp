// SPDX-License-Identifier: GPL-3.0-only
#include "geometry.hpp"
#include "r220_fingerprints.inc"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace Chimera::TextCalibration;
static unsigned checks=0;
void check(bool b,const char *what) { ++checks; if(!b) throw std::runtime_error(what); }
bool near(double a,double b) { return std::abs(a-b)<1e-6; }
int main(int argc,char **argv) {
 try {
    for(const auto &f:R220_FINGERPRINTS) {
        std::vector<std::u16string> strings(std::begin(f.captions),std::end(f.captions));
        check(language_from_captions(strings)==f.language,"exact eight-caption fingerprint");
        strings[1]+=u"!"; check(language_from_captions(strings)=="unknown","modified resource must not be classified");
        strings.pop_back(); check(language_from_captions(strings)=="unknown","incomplete captions rejected");
        for(auto aspect:{4./3,16./9,21./9}) {
            double shift=(480*aspect-640)/2;
            Rect widget={380+shift,414,502+shift,446};
            // Alpha fixture from r220 common_button bitmap; position comes from live geometry.
            auto visible=alpha_rectangle(widget,{1./128,1./32,127./128,21./32});
            InkMetrics m{{68,12,3,1},{1,3,67,13}};
            for(auto align:{Alignment::left,Alignment::right,Alignment::center}) {
                auto out=geometry_layout(visible,m,align,true,{});
                auto ink=translate(m.ink,out.text.left,out.text.top);
                check(out.automatic_applied && out.fit,"language/aspect shared algorithm fits");
                check(near((ink.top+ink.bottom)/2,(visible.top+visible.bottom)/2),"centers ink in visible button, not texture cell");
                if(align==Alignment::left) check(near(ink.left,visible.left),"left alignment retained");
                if(align==Alignment::right) check(near(ink.right,visible.right),"right alignment retained");
                if(align==Alignment::center) check(near((ink.left+ink.right)/2,(visible.left+visible.right)/2),"horizontal centering");
                Adjustment a; a.mask=X; a.dx=3;
                auto edited=geometry_layout(visible,m,align,true,a);
                check(near(edited.text.left,out.text.left+3) && near(edited.text.top,out.text.top),"only X is overridden; automatic Y survives");
                a.mask=VERTICAL; a.vertical=1;
                auto bottom=geometry_layout(visible,m,align,true,a);
                check(near(bottom.text.top+m.ink.bottom,visible.bottom),"manual vertical only");
            }
        }
    }
    auto clipped=alpha_rectangle_clipped({0,0,100,20},{.25,0,.75,1},{.1,.1,.9,.8});
    check(near(clipped.left,0) && near(clipped.right,100) && near(clipped.top,2) && near(clipped.bottom,16),"clipped UV maps alpha into actual transformed quad");
    check(!usable(alpha_rectangle_clipped({0,0,100,20},{0,0,0,1},{0,0,1,1})),"invalid UV cannot produce an optical rectangle");
    ContextStack<unsigned,4> stack;
    check(!stack.current(),"no widget outside dispatcher");
    for(unsigned i=1;i<=4;++i) check(stack.push(i),"nested context push");
    check(!stack.push(5) && !stack.current(),"overflow disables binding instead of borrowing parent");
    stack.pop(); check(*stack.current()==4,"restore after overflow");
    for(unsigned i=4;i;--i) { check(*stack.current()==i,"nested instance identity restored"); stack.pop(); }
    check(!stack.current(),"no stale binding after render");
    auto key=widget_key("es","menu@0>button@0","16:9","Interstate/13/400");
    check(key==widget_key("es","menu@0>button@0","16:9","Interstate/13/400"),"stable widget identity");
    check(key!=widget_key("es","menu@0>button@1","16:9","Interstate/13/400"),"same-tag siblings isolated");
    check(key!=widget_key("es","other-menu@0>button@0","16:9","Interstate/13/400"),"different hierarchy isolated");
    check(key!=widget_key("ja","menu@0>button@0","16:9","Interstate/13/400"),"language isolated");
    check(key!=widget_key("es","menu@0>button@0","4:3","Interstate/13/400"),"aspect isolated");
    ProfileStore s; auto &a=s.profiles[key]; a.mask=X|SIZE|WIDGET_Y|VERTICAL; a.dx=7.25; a.dy=100; a.size_scale=.8; a.vertical=2; a.widget_dy=-9; a.language="es"; a.menu="ui\\shell\\video_settings"; a.widget="menu@0>button@0";
    std::string error; auto path=std::filesystem::path(argc>1?argv[1]:"/tmp")/"profile-v2.ini";
    check(s.save(path,error),"atomic save v2");
    ProfileStore reloaded; check(reloaded.load(path,error),"fresh store reload (restart simulation)");
    const auto &loaded=reloaded.profiles.at(key);
    check(loaded.mask==a.mask && loaded.dx==7.25 && loaded.widget_dy==-9 && loaded.widget==a.widget,"metadata and independent mask persist");
    check(!geometry_layout({0,0,0,0},{{1,1,1,0},{0,0,1,1}},Alignment::center,true,{}).automatic_applied,"empty geometry fails closed");
    check(!usable({0,0,std::numeric_limits<double>::infinity(),1}),"nonfinite geometry rejected");
    a.mask=4096; check(serialize_profiles(s,error).empty(),"unknown future override bits rejected");
    std::cout<<"PASS "<<checks<<" assertions; 8 fingerprints x 3 aspects; synthetic layout metrics, not Windows font rendering\n";
 } catch(const std::exception &e) { std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<'\n'; return 1; }
}
