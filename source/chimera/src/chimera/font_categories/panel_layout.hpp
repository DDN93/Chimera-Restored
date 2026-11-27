// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace Chimera::FontCategories::PanelLayout {
    // Only the editor uses these coordinates; game text/highlight bounds stay
    // in Halo's 480-high virtual space. Input applies the inverse transform.
    inline constexpr double scale=0.8;
    constexpr double to_screen(double value) noexcept {return value*scale;}
    constexpr double from_screen(double value) noexcept {return value/scale;}
    inline constexpr double height=480.0/scale;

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
        static constexpr double status_y(double h) noexcept {return h-70;}
        static constexpr double help_y(double h) noexcept {return h-52;}
        static constexpr double actions_y(double h) noexcept {return h-28;}
    };
    constexpr FontLayout fonts(bool compact) noexcept {return {compact?24.0:28.0};}
}
