// SPDX-License-Identifier: GPL-3.0-only

#include "../../command.hpp"
#include "../../../signature/hook.hpp"
#include "../../../signature/signature.hpp"
#include "../../../chimera.hpp"
#include "../../../output/output.hpp"
#include "../../../math_trig/math_trig.hpp"
#include "../../../fix/hud_bitmap_scale.hpp"

namespace Chimera {
    bool safe_zone_command(int argc, const char **argv) {
        if(argc == 2) {
            auto horiz = PIN(fast_ftol(strtof(argv[0], nullptr)), HUD_MARGIN, XBOX_SAFE_ZONE_WIDTH);
            auto vert = PIN(fast_ftol(strtof(argv[1], nullptr)), HUD_MARGIN, XBOX_SAFE_ZONE_HEIGHT);

            set_safe_zone_margins(horiz, vert);
        }
        else if(argc == 1) {
            bool enabled = STR_TO_BOOL(argv[0]);
            if(enabled) {
                set_safe_zone_margins(XBOX_SAFE_ZONE_WIDTH, XBOX_SAFE_ZONE_HEIGHT);
            }
            else {
                set_safe_zone_margins(HUD_MARGIN, HUD_MARGIN);
            }
        }
        
        // The HUD panel and saved INI also change the margins. Report the
        // actual values, rather than the last arguments passed to this command.
        std::uint32_t horiz,vert;
        get_safe_zone_margins(horiz,vert);
        if(horiz!=HUD_MARGIN || vert!=HUD_MARGIN) {
            console_output("%u, %u", static_cast<unsigned>(horiz), static_cast<unsigned>(vert));
        }
        else {
            console_output("off");
        }
        return true;
    }
}
