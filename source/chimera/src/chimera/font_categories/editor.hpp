// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_FONT_CATEGORIES_EDITOR_HPP
#define CHIMERA_FONT_CATEGORIES_EDITOR_HPP
#include "../text_calibration/geometry.hpp"

namespace Chimera::FontCategories {
    // A category editor, independent of the legacy per-widget calibration UI.
    // Ctrl+F10/Escape hide while retaining an applied preview. The Cancel button
    // and Ctrl+Backspace restore saved values. Ctrl+P saves the active preset
    // as editable Manual values using the same INI backup as Save.
    // Ctrl+O previews Native/Override without changing the six stored categories.
    // Drag the bottom-right corner to resize (runtime only). Full mode uses row
    // scrolling (arrow buttons or PageUp/PageDown); Tab reveals its selected row.
    // Compact mode keeps the selected property visible at a smaller minimum.
    void initialize_category_editor() noexcept;
    void category_editor_sync_saved() noexcept;
    bool font_preset_export_command(int, const char **) noexcept;
    // Fast state query for the existing menu-input gate; never polls Win32 or
    // traverses widget trees from the input hook itself.
    bool category_editor_owns_input() noexcept;
    // -1 when hidden, disabled or not interactive. Render hooks must test this
    // before measuring anything; the panel's own labels are never collected.
    int category_editor_highlight_category() noexcept;
    void category_editor_record_highlight(const TextCalibration::Rect &bounds) noexcept;
    void category_editor_record_native_font(const char *path) noexcept;
}

#endif
