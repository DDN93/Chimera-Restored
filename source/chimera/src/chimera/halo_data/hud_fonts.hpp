// SPDX-License-Identifier: GPL-3.0-only

#ifndef CHIMERA_HALO_DATA_HUD_FONTS_HPP
#define CHIMERA_HALO_DATA_HUD_FONTS_HPP

namespace Chimera {
    struct ColorARGB;

    /**
     * Set the scoreboard font
     */
    void set_up_scoreboard_font() noexcept;
    void set_up_f2_rules_font() noexcept;
    bool native_menu_transform_available() noexcept;
    struct NativeMenuTransform {
        float scale_x=1,scale_y=1;
        float anchor_x=0,anchor_y=0;
        float offset_x=0,offset_y=0;
    };
    void set_native_menu_transform(const NativeMenuTransform *transform) noexcept;

    /**
     * Set the name font
     */
    void set_up_name_font() noexcept;

    /**
     * Initialize the sexiest HUD text you'll ever see
     */
    void initialize_hud_text() noexcept;

    /**
     * Get whether or not we initialized this stuff
     * @return true if we did it
     */
    bool hud_text_mod_initialized() noexcept;

    /**
     * Get the HUD color
     * @return HUD color
     */
    const ColorARGB &get_hud_text_color() noexcept;
}

#endif
