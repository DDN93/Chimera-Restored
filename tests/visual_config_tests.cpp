// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/settings_panels/visual_model.hpp"
#include "../source/chimera/src/chimera/settings_panels/visual_text.hpp"
#include "../source/chimera/src/chimera/settings_panels/model.hpp"
#include "../source/chimera/src/chimera/fix/hud_bitmap_scale.hpp"
#include "../source/chimera/src/chimera/font_categories/panel_layout.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace Chimera::SettingsPanels;
int main() {
    using namespace Chimera::FontCategories::PanelLayout;
    constexpr double hud_rows[]={VisualLayout::margin_heading,VisualLayout::hud_presets,VisualLayout::margin_x,
        VisualLayout::margin_y,VisualLayout::hud_options,VisualLayout::widescreen_heading,VisualLayout::widescreen,
        VisualLayout::fov_heading,VisualLayout::fov_number,VisualLayout::fov_modes,VisualLayout::weapon_fov};
    for(unsigned row=1;row<std::size(hud_rows);++row)assert(hud_rows[row-1]+18<=hud_rows[row]);
    assert(hud_rows[0]>VisualLayout::tabs+18 && hud_rows[std::size(hud_rows)-1]+18<Footer::status_y(VisualLayout::minimum_height(true)));
    assert(VisualLayout::fps_options>VisualLayout::tabs+18 && VisualLayout::fps_options+18<=VisualLayout::fps_number &&
        VisualLayout::fps_number+18<Footer::status_y(VisualLayout::minimum_height(false)));
    for(bool hud:{false,true})for(double height:{VisualLayout::minimum_height(hud),480.0,600.0}) {
        assert(Footer::status_y(height)+17<Footer::help_y(height));
        assert(Footer::help_y(height)+17<Footer::actions_y(height));
        assert(Footer::actions_y(height)+18<height);
    }
    const auto linear=[](std::uint32_t byte) {
        const auto channel=byte/255.0;
        return channel<=.04045?channel/12.92:std::pow((channel+.055)/1.055,2.4);
    };
    const auto luminance=[&](std::uint32_t rgb) {
        return .2126*linear((rgb>>16)&255)+.7152*linear((rgb>>8)&255)+.0722*linear(rgb&255);
    };
    constexpr ButtonRole roles[]={ButtonRole::Control,ButtonRole::Save,ButtonRole::Cancel,ButtonRole::Action,ButtonRole::Preset};
    for(unsigned i=0;i<std::size(roles);++i) {
        for(unsigned j=i+1;j<std::size(roles);++j)
            assert(button_colors(roles[i],true,false).background!=button_colors(roles[j],true,false).background);
        for(bool enabled:{true,false})for(bool selected:{true,false}) {
            const auto colors=button_colors(roles[i],enabled,selected);
            assert((luminance(colors.text)+.05)/(luminance(colors.background)+.05)>=4.5);
        }
    }
    using Chimera::legacy_hud_offset;
    static_assert(legacy_hud_offset(60,40,false,48,36).x==40);
    static_assert(legacy_hud_offset(60,40,false,48,36).y==28);
    static_assert(legacy_hud_offset(580,440,false,48,36).x==-40);
    static_assert(legacy_hud_offset(580,440,false,48,36).y==-28);
    static_assert(legacy_hud_offset(580,240,false,48,36).y==0);
    static_assert(legacy_hud_offset(320,35,true,48,36).x==0);
    static_assert(legacy_hud_offset(320,35,true,48,36).y==0);
    static_assert(legacy_hud_offset(60,40,false,8,8).x==0);
    static_assert(legacy_hud_offset(60,40,false,8,8).y==0);
    constexpr auto radar_matches = [](std::int16_t x, std::int16_t y,
                                      std::uint32_t margin_x, std::uint32_t margin_y,
                                      std::int16_t expected_x, std::int16_t expected_y) {
        Chimera::offset_legacy_motion_sensor_origin(x,y,margin_x,margin_y);
        return x==expected_x && y==expected_y;
    };
    static_assert(radar_matches(49,439,8,8,49,439));
    static_assert(radar_matches(49,439,32,24,73,423));
    static_assert(radar_matches(49,439,48,36,89,411));
    static_assert(radar_matches(49,410,48,36,49,410));
    static_assert(radar_matches(320,439,48,36,320,439));
    static_assert(radar_matches(-1,439,48,36,-1,439));
    static_assert(radar_matches(49,480,48,36,49,480));
    const std::string base="\xef\xbb\xbf[halo]\r\nserver_port=2322\r\nintro_videos=1\r\n[font_override]\r\nlarge_font_size=20\r\n";
    VisualConfig c;std::string error,out;assert(parse_visual(base,c,error)&&!c.present);
    unsigned cases=0;
    for(int mode=0;mode<4;++mode)for(int wide=0;wide<4;++wide)for(int flags=0;flags<8;++flags) {
        c={};c.fov_mode=mode;c.widescreen=wide;c.fov=83.5F;c.fps=144;
        c.show_fps=flags&1;c.weapon_fov=flags&2;c.limit_fps=flags&4;
        assert(patch_visual(base,c,out,error));assert(out.starts_with(base));
        VisualConfig got;assert(parse_visual(out,got,error));c.present=true;assert(got==c);
        std::string twice;assert(patch_visual(out,c,twice,error)&&twice==out);
        HudConfig h;h.mode=HudMode::Restored;std::string combined;
        assert(patch_hud(out,h,combined,error));assert(parse_visual(combined,got,error)&&got==c);
        assert(combined.find("large_font_size=20")!=combined.npos);++cases;
    }
    assert(!parse_visual(out+"[visual]\n",c,error));
    assert(!parse_visual("[visual]\nfov=90\n",c,error));
    auto reject=[&](const char *key,const char *val) {
        auto text=out;const auto start=text.find(std::string(key)+"=");assert(start!=text.npos);
        const auto end=text.find('\r',start);text.replace(start,end-start,std::string(key)+"="+val);
        VisualConfig untouched;untouched.fps=73;assert(!parse_visual(text,untouched,error));assert(untouched.fps==73);++cases;
    };
    reject("fov","nan");reject("fov","inf");reject("fov","29");reject("fov","151");reject("fov","90junk");
    reject("fov_mode","4");reject("widescreen","-1");reject("show_fps","2");reject("fps","0");reject("fps","1001");
    auto with_comment=out;auto at=with_comment.find("fps=144\r");assert(at!=out.npos);with_comment.insert(at+7," ; keep comment");
    c={};c.fps=165;assert(patch_visual(with_comment,c,out,error));assert(out.find("fps=165 ; keep comment")!=out.npos);
    for(auto lang:{"en","it","de","es","fr","ja","ko","zh"})for(int k=0;k<VisualText::Count;++k)assert(*VisualText::get(static_cast<VisualText::Key>(k),lang));
    std::cout<<"PASS Visual config: "<<cases<<" roundtrip/range scenarios, HUD/FOV and FPS layouts, button contrast, eight languages\n";
}
