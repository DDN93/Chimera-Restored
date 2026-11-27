// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
#include <string_view>
#include <cmath>
namespace Chimera::SettingsPanels {
    struct VisualConfig {
        bool present=false;
        int fov_mode=0; // auto, horizontal degrees, vertical degrees, original/off
        float fov=70;
        int widescreen=1;
        bool weapon_fov=true,show_fps=true,limit_fps=true;
        int fps=240;
        bool operator==(const VisualConfig &) const = default;
    };
    inline bool valid(const VisualConfig &v) noexcept {
        return v.fov_mode>=0 && v.fov_mode<=3 && std::isfinite(v.fov) && v.fov>=30 && v.fov<=150 &&
               v.widescreen>=0 && v.widescreen<=3 && v.fps>=30 && v.fps<=1000;
    }
    bool parse_visual(std::string_view raw,VisualConfig &out,std::string &error);
    bool patch_visual(std::string_view raw,const VisualConfig &config,std::string &out,std::string &error);
}
