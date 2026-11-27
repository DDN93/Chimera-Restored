// SPDX-License-Identifier: GPL-3.0-only
#include "atlas.hpp"
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include <cstdint>
#include <cstring>
#include <iterator>
#include <utility>
#include <vector>
#include <zstd.h>

namespace Chimera::MainMenuLabels {
    namespace {
        struct AtlasOverlay {
            std::uint32_t x, y, width, height, offset, bytes;
        };
        struct AtlasAsset {
            std::uint32_t language, label, frame, native_width, native_height, first_overlay, overlay_count;
            std::uint64_t reference;
        };
        // Generated Arimo vector word crops and scalar native placement/hash
        // metadata. No original weapon/controller/HUD image is embedded.
        #include "atlas_data.inc"
        constexpr CompiledLabel labels[] = {
            {"ui\\hud\\bitmaps\\combined\\hud_reticle_warnings", 1},
            {"ui\\hud\\bitmaps\\combined\\hud_msg_icons", 5},
            {"ui\\hud\\bitmaps\\hud_msg_icons_sm", 2}
        };
        int language_index(const char *language) noexcept {
            if(!language) return -1;
            if(!std::strcmp(language, "ja")) language = "jp";
            if(!std::strcmp(language, "ko")) language = "kr";
            if(!std::strcmp(language, "zh")) language = "tw";
            constexpr const char *names[] = {"de", "en", "es", "fr", "it", "jp", "kr", "tw"};
            for(unsigned i = 0; i < std::size(names); i++) if(!std::strcmp(language, names[i])) return static_cast<int>(i);
            return -1;
        }
        const AtlasAsset *asset_for(const char *language, unsigned label, unsigned frame) noexcept {
            const auto index = language_index(language);
            if(index < 0 || !compiled_atlas_frame_has_words(label, frame)) return nullptr;
            const auto slot = label == 44 ? 0 : label == 45 ? frame : 4 + frame;
            const auto &asset = atlas_assets[static_cast<unsigned>(index) * 6 + slot];
            if(asset.language != static_cast<unsigned>(index) || asset.label != label || asset.frame != frame) return nullptr;
            return &asset;
        }
        static_assert(std::size(atlas_assets) == 48);
    }
    unsigned compiled_atlas_label_count() noexcept { return static_cast<unsigned>(std::size(labels)); }
    const CompiledLabel *compiled_atlas_label(unsigned label) noexcept {
        return label >= 44 && label < 47 ? &labels[label - 44] : nullptr;
    }
    bool compiled_atlas_frame_has_words(unsigned label, unsigned frame) noexcept {
        return (label == 44 && frame == 0) || (label == 45 && frame >= 1 && frame <= 3) || (label == 46 && frame < 2);
    }
    bool compiled_atlas_frame_info(const char *language, unsigned label, unsigned frame,
                                   CompiledFrameInfo &output) noexcept {
        const auto *asset = asset_for(language, label, frame);
        if(!asset || !asset->reference) return false;
        output = {asset->native_width, asset->native_height, asset->native_width * 2, asset->native_height * 2, asset->reference};
        return true;
    }
    bool render_compiled_atlas(const LabelImageRequest &request, const char *language,
                               Image &output) noexcept {
        const auto *asset = asset_for(language, request.label, request.frame);
        if(!asset || !asset->reference || !asset->native_width || !asset->native_height ||
           asset->native_width > 1024 || asset->native_height > 512 ||
           request.native.width != asset->native_width || request.native.height != asset->native_height ||
           request.native.argb.size() != static_cast<std::size_t>(asset->native_width) * asset->native_height ||
           request.target_width != asset->native_width * 2 || request.target_height != asset->native_height * 2 ||
           reference_fingerprint(request.native) != asset->reference || !asset->overlay_count ||
           asset->first_overlay > std::size(atlas_overlays) || asset->overlay_count > std::size(atlas_overlays) - asset->first_overlay) return false;
        try {
            Image result;
            if(!resample_bilinear_2x(request.native, result)) return false;
            // First erase ALL word rectangles. One-pixel source padding covers
            // the old glyph's filtering footprint. Adjacent line padding may
            // overlap, so no clear may occur after the new letters are drawn.
            for(unsigned i = 0; i < asset->overlay_count; i++) {
                const auto &word = atlas_overlays[asset->first_overlay + i];
                const auto x = static_cast<std::uint64_t>(word.x) * 2, y = static_cast<std::uint64_t>(word.y) * 2;
                if(!word.width || !word.height || word.width % 2 || word.height % 2 ||
                   x + word.width > result.width || y + word.height > result.height) return false;
                for(unsigned row = 0; row < word.height; row++) {
                    auto *destination = result.argb.data() + static_cast<std::size_t>(y + row) * result.width + x;
                    std::memset(destination, 0, word.width * sizeof(std::uint32_t));
                }
            }
            std::vector<std::uint32_t> crop;
            for(unsigned i = 0; i < asset->overlay_count; i++) {
                const auto &word = atlas_overlays[asset->first_overlay + i];
                const auto x = static_cast<std::uint64_t>(word.x) * 2, y = static_cast<std::uint64_t>(word.y) * 2;
                if(!word.width || !word.height || word.width % 2 || word.height % 2 ||
                   x + word.width > result.width || y + word.height > result.height ||
                   word.offset > std::size(atlas_data) || word.bytes > std::size(atlas_data) - word.offset) return false;
                const auto pixels = static_cast<std::size_t>(word.width) * word.height;
                const auto *compressed = atlas_data + word.offset;
                if(ZSTD_getFrameContentSize(compressed, word.bytes) != pixels * 4) return false;
                crop.resize(pixels);
                const auto size = ZSTD_decompress(crop.data(), pixels * 4, compressed, word.bytes);
                if(ZSTD_isError(size) || size != pixels * 4) return false;
                // Generated crops use premultiplied gray ARGB(a,a,a,a), like
                // the original A8Y8 text edges. Source-over preserves adjacent
                // line antialiasing where their transparent padding overlaps.
                for(unsigned row = 0; row < word.height; row++) {
                    auto *destination = result.argb.data() + static_cast<std::size_t>(y + row) * result.width + x;
                    const auto *source = crop.data() + row * word.width;
                    for(unsigned column = 0; column < word.width; column++) {
                        const auto pixel = source[column];
                        const auto alpha = pixel >> 24;
                        if(!alpha) continue;
                        if(alpha == 255 || !destination[column]) { destination[column] = pixel; continue; }
                        const auto previous = destination[column];
                        std::uint32_t combined = 0;
                        for(unsigned shift = 0; shift < 32; shift += 8) {
                            const auto value = ((pixel >> shift) & 255) + ((((previous >> shift) & 255) * (255 - alpha) + 127) / 255);
                            combined |= (value > 255 ? 255 : value) << shift;
                        }
                        destination[column] = combined;
                    }
                }
            }
            output = std::move(result);
            return true;
        }
        catch(...) { return false; }
    }
}
