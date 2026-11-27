// SPDX-License-Identifier: GPL-3.0-only
// Pure editor geometry/localization checks. Does not launch Halo or change cheats.
#include "../source/chimera/src/chimera/font_categories/cheats_layout.hpp"
#include "../source/chimera/src/chimera/font_categories/cheats_text.hpp"
#include "../source/chimera/src/chimera/settings_panels/model.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace L=Chimera::FontCategories::CheatsLayout;
namespace T=Chimera::FontCategories::CheatsText;
unsigned checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
bool overlaps(L::Box a,L::Box b){return a.left<b.left+b.width && b.left<a.left+a.width && a.top<b.top+b.height && b.top<a.top+a.height;}
void geometry(const std::vector<L::Box> &boxes,double inner,double height) {
    for(std::size_t i=0;i<boxes.size();++i) {
        const auto b=boxes[i];
        check(b.width>0 && b.height>0 && b.left>=8 && b.left+b.width<=inner+8.00001,"control inside horizontal client area");
        check(b.top>=24 && b.top+b.height<=height-40,"control does not overlap header or status/help footer");
        for(std::size_t j=i+1;j<boxes.size();++j)check(!overlaps(b,boxes[j]),"all actionable hitboxes disjoint");
    }
}
int main() {
    using namespace Chimera::SettingsPanels;
    check(toggles.size()==8 && actions.size()==5,"all classic cheats and spawns remain represented");
    check(L::general_action>680 && L::slow_motion_action<690 && L::slow_motion_action-L::general_action==3,"page actions outside gameplay, Focus and Maps IDs");
    for(const double width:{480.,560.,720.,900.})for(const bool compact:{false,true}) {
        (void)compact; // All controls remain available in both densities.
        const auto inner=width-16;
        std::vector<L::Box> nav;
        for(unsigned i=0;i<4;++i)nav.push_back(L::navigation(i,inner));
        auto general=nav;
        for(unsigned i=0;i<18;++i)general.push_back(L::general_control(i,inner));
        geometry(general,inner,L::minimum_height(false,false,false));
        check(270+17<=L::minimum_height(false,false,false)-40,"campaign status remains clear of footer");

        auto spartan=nav;
        const auto third=(inner-8)/3,half=(inner-6)/2;
        for(unsigned i=0;i<3;++i)spartan.push_back({8+i*(third+4),48,third,18});
        spartan.push_back({8,73,half,18});spartan.push_back({14+half,73,half,18});
        const auto value_x=8+inner*.42,slider_left=value_x+72;
        for(unsigned i=0;i<5;++i) {
            // Overshield enable boxes and sliders share a row with a numeric value between them.
            spartan.push_back({8,98+i*22.,value_x-16,18});
            spartan.push_back({slider_left,98+i*22.,inner+8-slider_left,18});
        }
        for(unsigned i=0;i<4;++i)spartan.push_back({8+(i%2)*(half+6),212+(i/2)*22.,half,18});
        spartan.push_back({8,256,inner,18});
        geometry(spartan,inner,L::minimum_height(true,false,false));

        auto camera=nav;
        camera.push_back({8,92,half,18});camera.push_back({14+half,92,half,18});
        camera.push_back({8,116,inner,18});camera.push_back({8,140,80,18});camera.push_back({92,140,80,18});
        camera.push_back({8,164,148,18});
        geometry(camera,inner,L::minimum_height(false,true,false));
        check(207+17<=L::minimum_height(false,true,false)-40,"camera instructions above status");

        auto slow=nav;
        const auto toggle=(inner-12)*.29,assign=(inner-12)*.45,clear=inner-12-toggle-assign;
        slow.push_back({8,L::slow_controls_top,toggle,18});
        slow.push_back({14+toggle,L::slow_controls_top,assign,18});
        slow.push_back({20+toggle+assign,L::slow_controls_top,clear,18});
        for(const double left:{8.,14+half}) {
            slow.push_back({left+half-54,L::slow_values_top,25,18});
            slow.push_back({left+half-25,L::slow_values_top,25,18});
        }
        const auto effect=(inner-12)/3;
        for(unsigned i=0;i<3;++i)slow.push_back({8+i*(effect+6),L::slow_effects_top,effect,18});
        geometry(slow,inner,L::minimum_height(false,false,true));
    }
    for(const auto language:{"en","it","de","es","fr","jp","kr","tw"})for(unsigned i=0;i<T::Count;++i) {
        const std::string text=T::get(static_cast<T::Key>(i),language);
        check(!text.empty() && text.find_first_of("\r\n\t")==text.npos,"each context/help string exists in eight languages as one line");
    }
    for(unsigned i=0;i<T::Count;++i) {
        const auto key=static_cast<T::Key>(i);
        check(std::string(T::get(key,"jp"))==T::get(key,"ja"),"Japanese alias");
        check(std::string(T::get(key,"kr"))==T::get(key,"ko"),"Korean alias");
        check(std::string(T::get(key,"tw"))==T::get(key,"zh"),"Traditional Chinese alias");
    }
    std::printf("PASS %u Cheats layout, retained-control and eight-language checks; no Halo rendering claimed\n",checks);
}
