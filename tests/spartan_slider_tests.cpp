// SPDX-License-Identifier: GPL-3.0-only
// Focused native slider/INI checks. No Halo process or renderer is involved.
#include "../source/chimera/src/chimera/settings_panels/model.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
using namespace Chimera::SettingsPanels;
namespace {
    unsigned checks=0;
    void check(bool value,const char *message) {
        ++checks;
        if(!value){std::fprintf(stderr,"FAIL %s\n",message);std::exit(1);}
    }
    bool near(float a,float b) {return std::abs(double(a)-double(b))<.000001;}
    bool same_bits(float a,float b) {return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
}
int main() {
    std::set<int> actions;
    const int expected_ids[]={651,615,652,653,614,630,631,632,633,634};
    const float lows[]={.8F,1,.5F,1,1},highs[]={1.5F,3,1,1.3F,2},steps[]={.05F,.1F,.05F,.01F,.05F};
    for(unsigned i=0;i<spartan_sliders.size();++i) {
        const auto &slider=spartan_sliders[i];const unsigned field=i%5;
        check(slider.action==expected_ids[i] && actions.insert(slider.action).second,"unique live pointer action for each row");
        check(spartan_slider(slider.action)==&slider && slider.overshield==(i>=5),"click/drag/release identify Base or overshield row");
        check(near(slider.low,lows[field]) && near(slider.high,highs[field]) && near(slider.step,steps[field]),"documented ranges and steps");
        check(same_bits(spartan_slider_value(slider,0),slider.low) && same_bits(spartan_slider_value(slider,1),slider.high),"both slider endpoints have exact stored float bits");
        check(same_bits(spartan_slider_value(slider,-1),slider.low) && same_bits(spartan_slider_value(slider,2),slider.high),"outside drag clamps to exact endpoints");
        float previous=slider.low;
        for(unsigned n=0;n<=200;++n) {
            const float value=spartan_slider_value(slider,float(n)/200);
            auto config=custom_spartan();spartan_slider_field(config,slider)=value;
            check(valid_spartan(config) && value>=previous,"every drag sample remains valid and monotonic");
            const auto tick=(double(value)-double(slider.low))/double(slider.step);
            check(std::abs(tick-std::round(tick))<.0001,"all drag values use the documented step");
            previous=value;
        }
        auto original=custom_spartan(),edited=original;
        spartan_slider_field(edited,slider)=slider.high;
        spartan_slider_field(edited,slider)=spartan_slider_field(original,slider);
        check(edited==original,"one slider preserves all other fields and toggles");
    }
    check(!spartan_slider(-1) && !spartan_slider(620) && !spartan_slider(650),"legacy buttons, checkbox and released pointer are not sliders");
    for(int action:{653,633})for(unsigned tick=0;tick<=30;++tick)
        check(near(spartan_slider_value(*spartan_slider(action),float(tick)/30),float(100+tick)/100),"all thirty-one jump values reachable");
    std::string error,encoded,second;SpartanConfig parsed;
    auto config=custom_spartan();config.jump=1.12F;config.overshield.enabled=config.overshield.jump_on=true;config.overshield.jump=1.3F;
    const std::string old="[spartan_custom]\r\n; keep user note\r\njump=1.07\r\nos_jump=1.1\r\n";
    check(parse_spartan_custom(old,parsed,error) && near(parsed.jump,1.07F) && near(parsed.overshield.jump,1.1F),"old INI calibration remains valid without migration");
    check(patch_spartan_custom(old,config,encoded,error) && parse_spartan_custom(encoded,parsed,error) && parsed==config,"Base and overshield 1.30 range survives save/reload");
    check(encoded.find("; keep user note")!=encoded.npos && patch_spartan_custom(encoded,parsed,second,error) && second==encoded,"comments retained and save idempotent");
    for(const auto *bad:{"jump=1.31","os_jump=1.31","jump=.99","os_jump=nan"})
        check(!parse_spartan_custom(std::string("[spartan_custom]\n")+bad,parsed,error),"invalid jump rejected in both domains");
    for(unsigned n=0;n<20;++n) {
        check(near(effective_spartan(config,true).jump,1.3F) && near(effective_spartan(config,false).jump,1.12F),"overshield picks strongest jump and returns to Base without stacking");
        check(near(config.jump,1.12F) && near(config.overshield.jump,1.3F),"temporary effective values never rewrite saved calibration");
    }
    const auto books=books_spartan();
    check(near(books.jump,1.05F) && near(books.speed,1.2F),"Books unchanged");
    constexpr float baseline=.07F;
    check(same_bits(spartan_jump_impulse(baseline,effective_spartan(config,true),true),baseline),"Super jump retains the clean native impulse even at Custom1.30");
    check(near(spartan_jump_impulse(baseline,effective_spartan(config,true),false),baseline*1.3F),"Custom jump reapplies after Super jump is disabled");
    std::printf("PASS %u Spartan slider, endpoint, INI and jump checks (native fixture, no Halo)\n",checks);
}
