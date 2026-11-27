// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_FONT_CATEGORY_PRESETS_DATA_HPP
#define CHIMERA_FONT_CATEGORY_PRESETS_DATA_HPP

#include "model.hpp"

namespace Chimera::FontCategories::Data {
    struct FontData {
        bool enabled;
        int size, width, weight, x, y;
        const char *family;
        bool match_family;
    };

    struct Preset {
        const char *language, *label;
        std::array<FontData, category_count> fonts;
    };

    // User-reviewed r220 calibration INIs, 2026-11-14.
    // Category order: System, Large, Small, Smaller, Ticker, Console.
    // All eight files use Shadow X/Y = 2. Global enable stays live.
    inline constexpr Preset user_presets[] = {
        {"de", "User calibration DE", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 19, 7, 400, 0, 3, "Overpass", true},
            {true, 18, 0, 0, 0, 1, "Overpass", true},
            {true, 17, 0, 400, 0, -2, "Overpass ExtraBold", true},
            {true, 11, 7, 600, 0, 0, "Lucida Console", false},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"en", "User calibration EN", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 18, 0, 400, 0, 3, "Overpass ExtraBold", true},
            {true, 19, 0, 0, 0, -2, "Overpass Heavy", true},
            {true, 14, 0, 400, 0, 2, "Arial", true},
            {true, 11, 7, 600, 0, 0, "Lucida Console", false},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"es", "User calibration ES", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 18, 0, 400, 0, 3, "Overpass", true},
            {true, 18, 0, 0, 0, -1, "Overpass", true},
            {true, 17, 0, 400, 0, -2, "Overpass ExtraBold", true},
            {true, 11, 7, 600, 0, 0, "Lucida Console", false},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"fr", "User calibration FR", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 18, 7, 400, 0, 4, "Overpass", true},
            {true, 17, 0, 0, 0, 1, "Overpass", true},
            {true, 17, 0, 400, 0, -2, "Overpass ExtraBold", true},
            {true, 11, 7, 600, 0, 0, "Lucida Console", false},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"it", "User calibration IT", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 18, 0, 400, 0, 3, "Overpass", true},
            {true, 19, 0, 0, 0, -1, "Overpass", true},
            {true, 17, 0, 400, 0, -2, "Overpass ExtraBold", true},
            {true, 11, 7, 600, 0, 0, "Lucida Console", false},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"jp", "User calibration JP", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 20, 0, 400, 0, 0, "Source Han Sans", true},
            {true, 16, 0, 0, 0, 1, "Source Han Sans", true},
            {true, 15, 0, 400, 0, 1, "Source Han Sans", true},
            {true, 15, 11, 600, 0, -5, "Source Han Sans", true},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"kr", "User calibration KR", {{
            {false, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 23, 0, 1000, 0, -5, "Source Han Sans K", true},
            {true, 19, 0, 0, 0, -3, "Gulim", true},
            {true, 18, 0, 400, 0, -3, "Gulim", true},
            {true, 17, 6, 0, 0, -10, "Gulim", true},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
        {"tw", "User calibration TW", {{
            {true, 10, 0, 200, 0, 1, "Overpass ExtraBold", true},
            {true, 20, 0, 1000, 0, 0, "Source Han Sans TC", true},
            {true, 16, 0, 0, 0, 3, "LXGW WenKai Mono TC", true},
            {true, 13, 0, 400, 0, 3, "LXGW WenKai Mono TC", true},
            {true, 17, 13, 0, 0, -10, "Noto Sans Mono CJK TC", true},
            {true, 10, 0, 400, 0, 0, "Hack Bold", true},
        }}},
    };
}

#endif
