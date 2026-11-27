// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "../../map_downloader/map_manager.hpp"
#include <string>
#include <string_view>
namespace Chimera::SettingsPanels {
    struct MapTransferSettings {
        bool p2p = true;
        bool sharing = true;
        Maps::SharingPolicy policy{};
    };
    bool parse_map_transfer_settings(std::string_view raw, MapTransferSettings &settings, std::string &error);
    bool patch_map_sharing_policy(std::string_view raw, Maps::SharingPolicy policy, std::string &output, std::string &error);
    bool patch_map_p2p_enabled(std::string_view raw,bool enabled,std::string &output,std::string &error);
    bool patch_map_sharing_enabled(std::string_view raw,bool enabled,std::string &output,std::string &error);
}
