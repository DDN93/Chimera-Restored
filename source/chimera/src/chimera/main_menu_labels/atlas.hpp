// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_NATIVE_UI_ATLAS_HPP
#define CHIMERA_NATIVE_UI_ATLAS_HPP
namespace Chimera::MainMenuLabels {
    struct Image;
    struct LabelImageRequest;
    struct CompiledFrameInfo;
    struct CompiledLabel;
    // Scalar compatibility/geometry plus OUR cropped vector words only.
    // Native icon artwork and sprite UVs always come from the user's game.
    unsigned compiled_atlas_label_count() noexcept;
    const CompiledLabel *compiled_atlas_label(unsigned label) noexcept;
    bool compiled_atlas_frame_has_words(unsigned label, unsigned frame) noexcept;
    bool compiled_atlas_frame_info(const char *language, unsigned label, unsigned frame,
                                   CompiledFrameInfo &output) noexcept;
    bool render_compiled_atlas(const LabelImageRequest &request, const char *language,
                               Image &output) noexcept;
}
#endif
