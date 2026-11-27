// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_NATIVE_UI_MIXED_HPP
#define CHIMERA_NATIVE_UI_MIXED_HPP
namespace Chimera::MainMenuLabels {
    struct Image;
    struct LabelImageRequest;
    struct CompiledFrameInfo;
    // Only our newly rendered title strip is embedded. The rest of each plate
    // comes from the player's validated, read-only original at runtime.
    bool compiled_mixed_frame_info(const char *language, unsigned label, unsigned frame,
                                   CompiledFrameInfo &output) noexcept;
    bool render_compiled_mixed(const LabelImageRequest &request, const char *language,
                               Image &output) noexcept;
}
#endif
