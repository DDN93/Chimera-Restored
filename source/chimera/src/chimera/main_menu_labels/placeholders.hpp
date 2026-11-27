// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_NATIVE_UI_PLACEHOLDERS_HPP
#define CHIMERA_NATIVE_UI_PLACEHOLDERS_HPP
namespace Chimera::MainMenuLabels {
    struct Image; struct LabelImageRequest; struct CompiledFrameInfo; struct CompiledLabel;
    const CompiledLabel *compiled_placeholder_label(unsigned label) noexcept;
    bool compiled_placeholder_frame_info(const char *language,unsigned label,unsigned frame,CompiledFrameInfo &output) noexcept;
    bool render_compiled_placeholder(const LabelImageRequest &request,const char *language,Image &output) noexcept;
}
#endif
