// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_MAIN_MENU_LABELS_IMAGE_HPP
#define CHIMERA_MAIN_MENU_LABELS_IMAGE_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Chimera::MainMenuLabels {
    struct Image {
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        // Straight-alpha A8R8G8B8, suitable for D3DFMT_A8R8G8B8 on little endian x86.
        std::vector<std::uint32_t> argb;
    };

    // Decode native DXT blocks with bounded dimensions/pixel count.
    // pitch is the byte distance between compressed block rows. Failures leave
    // output unchanged; no input or native bitmap metadata is modified.
    bool decode_dxt3(const void *data, std::size_t bytes, std::size_t pitch,
                     std::uint32_t width, std::uint32_t height, Image &output) noexcept;
    bool decode_dxt5(const void *data, std::size_t bytes, std::size_t pitch,
                     std::uint32_t width, std::uint32_t height, Image &output) noexcept;
    // Halo's native format table maps its DXT3 bitmap enum to D3DFMT_DXT2.
    // DXT2 and DXT3 have identical explicit-alpha block layout/interpolation;
    // this decodes stored channels unchanged, without assuming premultiplication.
    bool decode_explicit_alpha(std::uint32_t fourcc, const void *data, std::size_t bytes,
                               std::size_t pitch, std::uint32_t width, std::uint32_t height,
                               Image &output) noexcept;
    // D3D9 source format (DXT1/2/3/4/5, ARGB/XRGB, RGB565, ARGB1555/4444,
    // A8, L8 and A8L8). DXT2/4 preserve stored channels, like Halo's upload.
    // Invalid formats/size/pitch leave output unchanged. Never edits inputs.
    bool decode_texture(std::uint32_t format, const void *data, std::size_t bytes,
                        std::size_t pitch, std::uint32_t width, std::uint32_t height,
                        Image &output) noexcept;
    // Texel-center 2x bilinear interpolation of stored ARGB channels, with edge
    // clamp and nearest-integer rounding. No colour/alpha convention conversion.
    bool resample_bilinear_2x(const Image &source, Image &output) noexcept;

}

#endif
