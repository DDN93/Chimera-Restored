// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_TEXT_CALIBRATION_RUNTIME_HPP
#define CHIMERA_TEXT_CALIBRATION_RUNTIME_HPP

#include "core.hpp"
#include "../output/draw_text.hpp"

namespace Chimera {
    // Registered only when the existing font-override renderer is available.
    void initialize_text_calibration() noexcept;

    // Called only by the four explicit menu sites in hud_fonts.cpp. Sources 3
    // (menu prompt) and 4 (Enter/Cancel labels) are manual-only. Bounds exclude the
    // widescreen translation and keep profile identities stable.
    bool calibrate_menu_text(const std::wstring &text,
                             const TextCalibration::Rect &bounds,
                             const TextCalibration::Rect &original_bounds,
                             const ColorARGB &color,
                             const std::variant<TagID, GenericFont> &font,
                             FontAlignment alignment, int source) noexcept;
}

#endif
