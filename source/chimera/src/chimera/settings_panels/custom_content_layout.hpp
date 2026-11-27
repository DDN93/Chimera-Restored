// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace Chimera::SettingsPanels {
    struct ContentLayout {unsigned rows;double load_top,code_top,font_top,minimum_height;};
    constexpr ContentLayout content_layout(bool compact) noexcept {
        return compact?ContentLayout{3,168,190,212,274}:ContentLayout{5,216,238,260,326};
    }
}
