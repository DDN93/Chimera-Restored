// SPDX-License-Identifier: GPL-3.0-only

#ifndef CHIMERA_HUD_BITMAP_SCALE_HPP
#define CHIMERA_HUD_BITMAP_SCALE_HPP

#include <cstdint>
#include <cstddef>

namespace Chimera {
    const std::uint16_t HUD_MARGIN = 8;

    // Safe zone margin. Xbox values are 48, 36. Gearbox is 8 (except on bottom edge because yes).
    const std::uint16_t XBOX_SAFE_ZONE_WIDTH = 48;
    const std::uint16_t XBOX_SAFE_ZONE_HEIGHT = 36;

    const std::uint16_t HUD_BASE_WIDTH = 640;
    const std::uint16_t HUD_BASE_HEIGHT = 480;
    struct LegacyHudOffset { float x, y; };

    // Legacy maps can put centered widgets on corner anchors. The caller
    // supplies the existing widescreen classification for those widgets.
    constexpr LegacyHudOffset legacy_hud_offset(float center_x, float center_y, bool centered,
                                                std::uint32_t margin_x, std::uint32_t margin_y) noexcept {
        if (centered) return {};
        const auto x = static_cast<float>(margin_x) - HUD_MARGIN;
        const auto y = static_cast<float>(margin_y) - HUD_MARGIN;
        return {center_x < HUD_BASE_WIDTH / 2.0F ? x : -x,
                center_y < 70.0F ? y : center_y > 410.0F ? -y : 0.0F};
    }

    constexpr void offset_legacy_motion_sensor_origin(std::int16_t &x, std::int16_t &y,
                                                      std::uint32_t margin_x, std::uint32_t margin_y) noexcept {
        if(x >= 0 && x < HUD_BASE_WIDTH / 2 && y > 410 && y < HUD_BASE_HEIGHT) {
            x += static_cast<int>(margin_x) - HUD_MARGIN;
            y -= static_cast<int>(margin_y) - HUD_MARGIN;
        }
    }

    extern "C" std::uint32_t safe_zone_x;
    extern "C" std::uint32_t safe_zone_y;
    extern "C" int hud_widescreen_right_edge_offset;

    void set_safe_zone_margins(std::uint32_t x, std::uint32_t y) noexcept;
    void get_safe_zone_margins(std::uint32_t &x, std::uint32_t &y) noexcept;

    /**
     * Support highres scaling flags in bitmap tags: "hud scale 0.5" from MCC and
     * the custom "force hud use highres scale"
     */
    void set_up_hud_bitmap_scale_fix() noexcept;
}

#endif
