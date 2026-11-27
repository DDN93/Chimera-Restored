// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace Chimera::FontCategories::CheatsLayout {
    inline constexpr int general_action=681,spartan_action=682,camera_action=683,slow_motion_action=684;
    inline constexpr double control_height=18,nav_top=24,section_offset=24;
    inline constexpr double general_actions_top=48,toggle_top=76,toggle_pitch=22,spawn_top=172,spawn_pitch=22;
    inline constexpr double slow_controls_top=52,slow_values_top=80,slow_effects_top=108;
    struct Box { double left,top,width,height; };
    constexpr Box navigation(unsigned index,double inner) noexcept {
        const auto width=(inner-12)/4;
        return {8+index*(width+4),nav_top,width,control_height};
    }
    constexpr Box general_control(unsigned index,double inner) noexcept {
        const auto cell=(inner-6)/2;
        if(index<2)return {8+index*(cell+6),general_actions_top,cell,control_height};
        if(index<10){index-=2;return {8+(index%2)*(cell+6),toggle_top+(index/2)*toggle_pitch,cell,control_height};}
        if(index<15){index-=10;return {8+(index%2)*(cell+6),spawn_top+(index/2)*spawn_pitch,cell,control_height};}
        const auto width=(cell-4)/3;
        return {14+cell+(index-15)*(width+2),244,width,control_height};
    }
    constexpr double minimum_height(bool spartan,bool camera,bool slow) noexcept {
        return spartan?316:camera?268:slow?244:340;
    }
}
