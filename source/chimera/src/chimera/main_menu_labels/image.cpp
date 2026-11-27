// SPDX-License-Identifier: GPL-3.0-only
#include "image.hpp"

#include <array>
#include <utility>

namespace Chimera::MainMenuLabels {
    namespace {
        constexpr std::uint32_t MAX_SOURCE_DIMENSION = 2048;
        constexpr std::size_t MAX_SOURCE_PIXELS = 1024 * 1024;

        bool valid_shape(std::uint32_t width, std::uint32_t height) noexcept {
            return width && height && width <= MAX_SOURCE_DIMENSION && height <= MAX_SOURCE_DIMENSION &&
                   static_cast<std::size_t>(width) * height <= MAX_SOURCE_PIXELS;
        }
        bool valid_rows(std::size_t bytes, std::size_t pitch, std::size_t row_bytes,
                        std::size_t rows) noexcept {
            return rows && pitch >= row_bytes && bytes >= row_bytes &&
                   (rows == 1 || pitch <= (bytes - row_bytes) / (rows - 1));
        }

        std::uint16_t read16(const unsigned char *data) noexcept {
            return static_cast<std::uint16_t>(data[0]) |
                   static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[1]) << 8);
        }

        std::uint32_t rgb565(std::uint16_t value) noexcept {
            const auto r = static_cast<std::uint32_t>((value >> 11) & 31);
            const auto g = static_cast<std::uint32_t>((value >> 5) & 63);
            const auto b = static_cast<std::uint32_t>(value & 31);
            return (((r << 3) | (r >> 2)) << 16) |
                   (((g << 2) | (g >> 4)) << 8) |
                   ((b << 3) | (b >> 2));
        }

        std::uint32_t mix_colour(std::uint32_t first, std::uint32_t second,
                                 unsigned first_weight) noexcept {
            std::uint32_t result = 0;
            for(unsigned shift = 0; shift < 24; shift += 8) {
                const auto a = (first >> shift) & 255;
                const auto b = (second >> shift) & 255;
                result |= ((a * first_weight + b * (3 - first_weight)) / 3) << shift;
            }
            return result;
        }

    }

    bool decode_dxt3(const void *data, std::size_t bytes, std::size_t pitch,
                     std::uint32_t width, std::uint32_t height, Image &output) noexcept {
        if(!data || !valid_shape(width, height)) {
            return false;
        }
        const std::size_t columns = (width + 3) / 4;
        const std::size_t rows = (height + 3) / 4;
        const std::size_t row_bytes = columns * 16;
        if(!valid_rows(bytes, pitch, row_bytes, rows)) {
            return false;
        }
        try {
            Image decoded;
            decoded.width = width;
            decoded.height = height;
            decoded.argb.resize(static_cast<std::size_t>(width) * height);
            const auto *input = static_cast<const unsigned char *>(data);
            for(std::size_t by = 0; by < rows; by++) {
                for(std::size_t bx = 0; bx < columns; bx++) {
                    const auto *block = input + by * pitch + bx * 16;
                    std::array<std::uint32_t, 4> colours;
                    colours[0] = rgb565(read16(block + 8));
                    colours[1] = rgb565(read16(block + 10));
                    // DXT3 always uses four colours, including when c0 <= c1.
                    colours[2] = mix_colour(colours[0], colours[1], 2);
                    colours[3] = mix_colour(colours[0], colours[1], 1);
                    for(std::uint32_t y = 0; y < 4 && by * 4 + y < height; y++) {
                        const auto alpha = read16(block + y * 2);
                        const auto selectors = block[12 + y];
                        for(std::uint32_t x = 0; x < 4 && bx * 4 + x < width; x++) {
                            const auto a = static_cast<std::uint32_t>((alpha >> (x * 4)) & 15) * 17;
                            decoded.argb[(by * 4 + y) * width + bx * 4 + x] =
                                (a << 24) | colours[(selectors >> (x * 2)) & 3];
                        }
                    }
                }
            }
            output = std::move(decoded);
            return true;
        }
        catch(...) {
            return false;
        }
    }

    bool decode_explicit_alpha(std::uint32_t fourcc, const void *data, std::size_t bytes,
                               std::size_t pitch, std::uint32_t width, std::uint32_t height,
                               Image &output) noexcept {
        if(fourcc != 0x32545844U && fourcc != 0x33545844U) return false;
        return decode_dxt3(data, bytes, pitch, width, height, output);
    }

    bool decode_dxt5(const void *data, std::size_t bytes, std::size_t pitch,
                     std::uint32_t width, std::uint32_t height, Image &output) noexcept {
        if(!data || !valid_shape(width, height)) return false;
        const auto columns = (width + 3U) / 4U, rows = (height + 3U) / 4U;
        if(!valid_rows(bytes, pitch, static_cast<std::size_t>(columns) * 16, rows)) return false;
        try {
            Image decoded {width, height, {}};
            decoded.argb.resize(static_cast<std::size_t>(width) * height);
            const auto *input = static_cast<const unsigned char *>(data);
            for(std::uint32_t by = 0; by < rows; by++) {
                for(std::uint32_t bx = 0; bx < columns; bx++) {
                    const auto *block = input + by * pitch + bx * 16;
                    std::array<std::uint32_t, 8> alphas {block[0], block[1]};
                    if(alphas[0] > alphas[1]) {
                        for(unsigned i = 2; i < 8; i++) alphas[i] = ((8 - i) * alphas[0] + (i - 1) * alphas[1]) / 7;
                    }
                    else {
                        for(unsigned i = 2; i < 6; i++) alphas[i] = ((6 - i) * alphas[0] + (i - 1) * alphas[1]) / 5;
                        alphas[6] = 0; alphas[7] = 255;
                    }
                    std::uint64_t selectors = 0;
                    for(unsigned i = 0; i < 6; i++) selectors |= static_cast<std::uint64_t>(block[i + 2]) << (i * 8);
                    std::array<std::uint32_t, 4> colours {rgb565(read16(block + 8)), rgb565(read16(block + 10))};
                    colours[2] = mix_colour(colours[0], colours[1], 2);
                    colours[3] = mix_colour(colours[0], colours[1], 1);
                    for(std::uint32_t y = 0; y < 4 && by * 4 + y < height; y++) {
                        for(std::uint32_t x = 0; x < 4 && bx * 4 + x < width; x++) {
                            const auto alpha = alphas[(selectors >> ((y * 4 + x) * 3)) & 7];
                            const auto colour = colours[(block[12 + y] >> (x * 2)) & 3];
                            decoded.argb[(by * 4 + y) * width + bx * 4 + x] = (alpha << 24) | colour;
                        }
                    }
                }
            }
            output = std::move(decoded);
            return true;
        }
        catch(...) { return false; }
    }

    bool decode_texture(std::uint32_t format, const void *data, std::size_t bytes,
                        std::size_t pitch, std::uint32_t width, std::uint32_t height,
                        Image &output) noexcept {
        if(format == 0x32545844U || format == 0x33545844U) return decode_dxt3(data, bytes, pitch, width, height, output);
        if(format == 0x34545844U || format == 0x35545844U) return decode_dxt5(data, bytes, pitch, width, height, output);
        if(!data || !valid_shape(width, height)) return false;
        const auto *input = static_cast<const unsigned char *>(data);
        if(format == 0x31545844U) {
            const auto columns = (width + 3U) / 4U, rows = (height + 3U) / 4U;
            if(!valid_rows(bytes, pitch, static_cast<std::size_t>(columns) * 8, rows)) return false;
            try {
                Image decoded {width, height, {}};
                decoded.argb.resize(static_cast<std::size_t>(width) * height);
                for(std::uint32_t by = 0; by < rows; by++) for(std::uint32_t bx = 0; bx < columns; bx++) {
                    const auto *block = input + by * pitch + bx * 8;
                    const auto first = read16(block), second = read16(block + 2);
                    std::array<std::uint32_t, 4> colours {0xFF000000U | rgb565(first), 0xFF000000U | rgb565(second)};
                    if(first > second) {
                        colours[2] = 0xFF000000U | mix_colour(colours[0], colours[1], 2);
                        colours[3] = 0xFF000000U | mix_colour(colours[0], colours[1], 1);
                    }
                    else {
                        for(unsigned shift = 0; shift < 24; shift += 8) colours[2] |= ((((colours[0] >> shift) & 255) + ((colours[1] >> shift) & 255)) / 2) << shift;
                        colours[2] |= 0xFF000000U;
                        colours[3] = 0;
                    }
                    for(std::uint32_t y = 0; y < 4 && by * 4 + y < height; y++) for(std::uint32_t x = 0; x < 4 && bx * 4 + x < width; x++) {
                        decoded.argb[(by * 4 + y) * width + bx * 4 + x] = colours[(block[4 + y] >> (x * 2)) & 3];
                    }
                }
                output = std::move(decoded);
                return true;
            }
            catch(...) { return false; }
        }
        const std::size_t bpp = format == 21 || format == 22 ? 4 :
                                format == 23 || format == 25 || format == 26 || format == 51 ? 2 :
                                format == 28 || format == 50 ? 1 : 0;
        if(!bpp || !valid_rows(bytes, pitch, static_cast<std::size_t>(width) * bpp, height)) return false;
        try {
            Image decoded {width, height, {}};
            decoded.argb.resize(static_cast<std::size_t>(width) * height);
            for(std::uint32_t y = 0; y < height; y++) for(std::uint32_t x = 0; x < width; x++) {
                const auto *pixel = input + y * pitch + x * bpp;
                std::uint32_t value = 0;
                if(format == 21 || format == 22) value = (static_cast<std::uint32_t>(format == 22 ? 255 : pixel[3]) << 24) |
                    (static_cast<std::uint32_t>(pixel[2]) << 16) | (static_cast<std::uint32_t>(pixel[1]) << 8) | pixel[0];
                else if(format == 23) value = 0xFF000000U | rgb565(read16(pixel));
                else if(format == 25) {
                    const auto p = read16(pixel);
                    const auto r = (p >> 10) & 31, g = (p >> 5) & 31, b = p & 31;
                    value = (p & 0x8000 ? 0xFF000000U : 0) | (((r << 3) | (r >> 2)) << 16) |
                            (((g << 3) | (g >> 2)) << 8) | (b << 3) | (b >> 2);
                }
                else if(format == 26) {
                    const auto p = read16(pixel);
                    value = static_cast<std::uint32_t>((p >> 12) & 15) * 17 << 24 |
                            static_cast<std::uint32_t>((p >> 8) & 15) * 17 << 16 |
                            static_cast<std::uint32_t>((p >> 4) & 15) * 17 << 8 | (p & 15) * 17;
                }
                else if(format == 28) value = (static_cast<std::uint32_t>(*pixel) << 24) | 0xFFFFFFU;
                else {
                    const auto alpha = format == 51 ? pixel[1] : 255;
                    value = (static_cast<std::uint32_t>(alpha) << 24) | static_cast<std::uint32_t>(*pixel) * 0x10101U;
                }
                decoded.argb[y * width + x] = value;
            }
            output = std::move(decoded);
            return true;
        }
        catch(...) { return false; }
    }

    bool resample_bilinear_2x(const Image &source, Image &output) noexcept {
        if(!valid_shape(source.width, source.height) || source.argb.size() != static_cast<std::size_t>(source.width) * source.height) return false;
        try {
            Image result {source.width * 2, source.height * 2, {}};
            result.argb.resize(static_cast<std::size_t>(result.width) * result.height);
            for(unsigned y = 0; y < source.height; y++) {
                const auto *center = source.argb.data() + y * source.width;
                const auto *above = source.argb.data() + (y ? y - 1 : y) * source.width;
                const auto *below = source.argb.data() + (y + 1 < source.height ? y + 1 : y) * source.width;
                auto *first = result.argb.data() + y * 2 * result.width;
                auto *second = first + result.width;
                for(unsigned x = 0; x < source.width; x++) {
                    const auto left = x ? x - 1 : x, right = x + 1 < source.width ? x + 1 : x;
                    const auto a = center[x];
                    const auto rb9 = (a & 0x00FF00FFU) * 9 + 0x00080008U;
                    const auto ag9 = ((a >> 8) & 0x00FF00FFU) * 9 + 0x00080008U;
                    // Four destination samples share their central 9x term
                    // and neighbors. Besides fewer loads this removes the old
                    // per-output divisions/parity tests on the x86 hot loop.
                    auto sample = [rb9, ag9](std::uint32_t horizontal, std::uint32_t vertical, std::uint32_t diagonal) {
                        const auto rb = ((rb9 + (horizontal & 0x00FF00FFU) * 3 +
                                          (vertical & 0x00FF00FFU) * 3 + (diagonal & 0x00FF00FFU)) >> 4) & 0x00FF00FFU;
                        const auto ag = ((ag9 + ((horizontal >> 8) & 0x00FF00FFU) * 3 +
                                          ((vertical >> 8) & 0x00FF00FFU) * 3 + ((diagonal >> 8) & 0x00FF00FFU)) >> 4) & 0x00FF00FFU;
                        return rb | (ag << 8);
                    };
                    first[x * 2] = sample(center[left], above[x], above[left]);
                    first[x * 2 + 1] = sample(center[right], above[x], above[right]);
                    second[x * 2] = sample(center[left], below[x], below[left]);
                    second[x * 2 + 1] = sample(center[right], below[x], below[right]);
                }
            }
            output = std::move(result);
            return true;
        }
        catch(...) { return false; }
    }
}
