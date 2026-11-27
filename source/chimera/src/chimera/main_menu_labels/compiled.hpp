// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_MAIN_MENU_LABELS_COMPILED_HPP
#define CHIMERA_MAIN_MENU_LABELS_COMPILED_HPP

#include <cstdint>

namespace Chimera::MainMenuLabels {
    struct Image;
    struct LabelImageRequest;
    // Stable IDs 0..5 retain the original six main-menu entries. The remaining
    // entries are native bitmap titles/actions, not Chimera font categories.
    struct CompiledLabel {
        const char *path;
        std::uint32_t frame_count;
    };
    struct CompiledFrameInfo {
        std::uint32_t native_width = 0, native_height = 0;
        std::uint32_t target_width = 0, target_height = 0;
        std::uint64_t reference = 0;
    };
    unsigned compiled_label_count() noexcept;
    const CompiledLabel *compiled_label(unsigned label) noexcept;
    // Some atlas frames contain icons only and intentionally remain native.
    bool compiled_frame_has_words(unsigned label, unsigned frame) noexcept;
    bool compiled_frame_info(const char *language, unsigned label, unsigned frame,
                             CompiledFrameInfo &output) noexcept;
    // Compatibility fingerprint of decoded native pixels, never a map CRC or
    // multiplayer security decision. Unknown/custom artwork stays native.
    std::uint64_t reference_fingerprint(const Image &image) noexcept;
    // Decode our pre-rendered vector artwork. No GDI or font measurement is
    // performed while a menu label is first selected. Native pixels are used
    // only to ensure this compiled label matches the player's original asset.
    bool render_compiled_label(const LabelImageRequest &request,
                               const char *language, Image &output) noexcept;
}

#endif
