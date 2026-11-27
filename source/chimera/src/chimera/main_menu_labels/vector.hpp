// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_MAIN_MENU_LABELS_VECTOR_HPP
#define CHIMERA_MAIN_MENU_LABELS_VECTOR_HPP

#include <cstdint>

namespace Chimera::MainMenuLabels {
    struct LabelImageRequest;
    struct Image;
    // Same production renderer with explicit language for isolated fixture QA.
    bool render_vector_label(const LabelImageRequest &request, const char *language,
                             Image &output) noexcept;
    // Build-time helper for authored overlays. A synthetic transparent reference
    // supplies only scalar geometry/colour; no native glyph pixels are required.
    bool render_vector_caption(const LabelImageRequest &request, const char *language,
                               const wchar_t *caption, bool selected, Image &output) noexcept;
    // Render-thread diagnostic: embedded labels must not enter GDI generation.
    std::uint64_t vector_generation_attempts() noexcept;
    bool vector_language_ready() noexcept;
    // Internal configuration, not a replacement for the player's font editor.
    // label 0..5 selects one main-menu label; 6 selects all labels of a language.
    bool configure_vector_font(const char *language, unsigned label,
                               const wchar_t *family, const wchar_t *private_file,
                               int weight = 400) noexcept;
    void set_up_vector_renderer() noexcept;
}

#endif
