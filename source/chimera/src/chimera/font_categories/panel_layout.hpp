// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
namespace Chimera::FontCategories::PanelLayout {
    // Only the editor uses these coordinates; game text/highlight bounds stay
    // in Halo's 480-high virtual space. Input applies the inverse transform.
    inline constexpr double scale=0.8;
    constexpr double to_screen(double value) noexcept {return value*scale;}
    constexpr double from_screen(double value) noexcept {return value/scale;}
    inline constexpr double height=480.0/scale;

    struct Footer {
        static constexpr double status_y(double height) noexcept {return height-70;}
        static constexpr double help_y(double height) noexcept {return height-52;}
        static constexpr double actions_y(double height) noexcept {return height-28;}
        static constexpr double width(double panel_width) noexcept {return (panel_width-42)/3;}
        static constexpr double left(unsigned column,double panel_width) noexcept {return 8+column*(width(panel_width)+4);}
    };

    enum class ButtonRole { Control, Save, Cancel, Action, Preset };
    struct ButtonColors { std::uint32_t background,border,text; };
    constexpr ButtonColors button_colors(ButtonRole role,bool enabled,bool selected) noexcept {
        if(!enabled)return {0x16222E,0x354A58,0x8B9FAD};
        switch(role) {
            case ButtonRole::Save:return {0x174234,0x6BCCA0,0xF5FFF9};
            case ButtonRole::Cancel:return {0x462733,0xEA9098,0xFFF4F5};
            case ButtonRole::Action:return {0x193E59,0x78BAE9,0xF2F9FF};
            case ButtonRole::Preset:return selected?ButtonColors{0x60471F,0xFFDE9C,0xFFF5DD}:
                ButtonColors{0x45371F,0xDBAD62,0xFFF5DD};
            default:return selected?ButtonColors{0x12394D,0x50DCF4,0xC6FAFF}:
                ButtonColors{0x1A293B,0x537989,0xF2F2F2};
        }
    }

    struct VisualLayout {
        static constexpr double tabs=24,margin_heading=50,hud_presets=70,margin_x=94,margin_y=118;
        static constexpr double hud_options=142,widescreen_heading=166,widescreen=184;
        static constexpr double fov_heading=208,fov_number=228,fov_modes=252,weapon_fov=276;
        static constexpr double fps_options=54,fps_number=80;
        static constexpr double minimum_height(bool hud) noexcept { return hud?372.0:210.0; }
    };

    // Both font densities expose all seven properties. Compact only changes
    // spacing, never the selection or the controls available to the player.
    struct FontLayout {
        double property_pitch;
        static constexpr unsigned properties=7;
        static constexpr double general_top=28,mode_top=52,category_top=80;
        static constexpr double options_top=104,family_top=128;
        static constexpr double info_top=152,source_top=168,property_top=192;
        static constexpr double row_height=18;
        static constexpr double label_left=8,label_width=142,number_left=156,number_width=54,slider_left=222;
        constexpr double property_y(unsigned row) const noexcept {return property_top+row*property_pitch;}
        constexpr double property_bottom() const noexcept {return property_y(properties-1)+row_height;}
        constexpr double minimum_height() const noexcept {return property_bottom()+78;}
        constexpr double slider_right(double width) const noexcept {return width-12;}
    };
    constexpr FontLayout fonts(bool compact) noexcept {return {compact?24.0:28.0};}
}
