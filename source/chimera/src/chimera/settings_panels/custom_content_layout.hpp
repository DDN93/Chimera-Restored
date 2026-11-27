// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "map_manager_layout.hpp"
namespace Chimera::SettingsPanels {
    struct ContentLayout {unsigned rows;double list_top,load_top,code_top,font_top;};
    constexpr ContentLayout content_layout(double height) noexcept {
        constexpr double top=116.0;
        const double load=height-MapManagerUI::content_offset(MapManagerUI::View::Local)-108.0;
        return {MapManagerUI::fitted_rows(top,load),top,load,load+22,load+44};
    }
}
