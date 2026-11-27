// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace Chimera::FontCategories::FocusHud {
    enum class Canvas { Native, Wide, CenteredFourThree, CenteredSixteenNine };

    struct MeterPlacement {
        double x;
        double y;
    };

    inline constexpr double meter_width = 129.0;

    // The shield and health geometry was checked against all eight r220
    // variants of each mission. Treat other HUDs as unknown rather than
    // guessing from the mission name alone.
    constexpr bool has_stock_shield(std::string_view mission, std::uint32_t crc) noexcept {
        struct Mission {
            std::string_view name;
            std::array<std::uint32_t, 8> crc;
        };
        constexpr Mission stock[] = {
            {"a10", {0xe50eb0ee, 0x62a8a6de, 0x68bcdeba, 0x2744e07b, 0x37282151, 0xa8936ed8, 0xb1357ca3, 0xfae7d6c2}},
            {"a30", {0xd2b19e89, 0x47422f8a, 0x31e46770, 0xada497d8, 0x2f8d9bde, 0x2f794fed, 0x98fad793, 0x0efa2149}},
            {"a50", {0xd9b42ec0, 0x131eef2a, 0x1d7225c1, 0xddf69c98, 0x599ca808, 0x11c0fb7b, 0xa1ee3859, 0x5b8f5fe6}},
            {"b30", {0x7d0e734e, 0xa43406ca, 0x7f01edd7, 0xefebf690, 0xc180f435, 0x334cb217, 0x3169ef91, 0xe047c5a2}},
            {"b40", {0x029cc838, 0xc5c3a9a6, 0x74b79b29, 0xf17f12c5, 0xb462eead, 0xee39843d, 0xc6baa809, 0x439910e6}},
            {"c10", {0xca97dbd9, 0xf62d6a56, 0x9003e3d8, 0xe15add8d, 0x6855183a, 0xaeb26e3b, 0xa4a31753, 0x1171cbcd}},
            {"c20", {0x2b6c05f7, 0xadb8f71b, 0xce934f11, 0x6d14d5bd, 0x3eafa661, 0xfefd5a76, 0xe55f4898, 0x2935e572}},
            {"c40", {0xe266a4cb, 0xd2062684, 0x12d626a8, 0x9fa2d64c, 0xdc4abe7f, 0xa50a6e1d, 0x07667cfc, 0xac21fe17}},
            {"d20", {0x8c2d8111, 0x4557ed79, 0xb11d817b, 0x02c7a126, 0x59483457, 0x64045b7f, 0x4efc8aa3, 0xc2b9f1b6}},
            {"d40", {0xfd0c07e3, 0x3dbb8dfb, 0x990f7923, 0x7799eadf, 0x89253290, 0x894a1374, 0x271eb480, 0x9f625f20}}
        };
        for(const auto &entry : stock) {
            if(entry.name == mission) return std::find(entry.crc.begin(), entry.crc.end(), crc) != entry.crc.end();
        }
        return false;
    }

    // Sizes and offsets are in the same 480-high virtual HUD coordinates
    // used by Chimera's native HUD layout and the text renderer.
    constexpr MeterPlacement meter_placement(double screen_width, Canvas canvas, bool stock,
                                             double margin_x, double margin_y) noexcept {
        if(!stock) return {(screen_width - meter_width) / 2.0, 480.0 - std::max(28.0, margin_y + 17.0)};
        double hud_width = screen_width;
        if(canvas == Canvas::CenteredFourThree) hud_width = std::min(hud_width, 640.0);
        if(canvas == Canvas::CenteredSixteenNine) hud_width = std::min(hud_width, 480.0 * 16.0 / 9.0);
        // Without widescreen correction the native 640-wide canvas stretches
        // its horizontal coordinates across the screen.
        const double native_scale = canvas == Canvas::Native ? screen_width / 640.0 : 1.0;
        const double right = (screen_width + hud_width) / 2.0 - (margin_x + 9.0) * native_scale;
        return {std::max(0.0, right - meter_width), margin_y + 35.0};
    }
}
