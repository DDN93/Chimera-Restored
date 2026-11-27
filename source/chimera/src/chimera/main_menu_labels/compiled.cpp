// SPDX-License-Identifier: GPL-3.0-only
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include "mixed.hpp"
#include "atlas.hpp"
#include "digital.hpp"
#include "placeholders.hpp"
#include <array>
#include <zstd.h>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

namespace Chimera::MainMenuLabels {
    namespace {
        struct CompiledAsset {
            std::uint64_t reference;
            std::uint32_t offset, bytes;
            std::uint32_t native_width, native_height, width, height;
        };
        // Generated only from our own GDI vector lettering. No original Halo
        // bitmap pixels are compiled into this table or its compressed payload.
        #include "compiled_data.inc"
        #include "catalog.inc"
        constexpr auto label_descriptors = [] {
            std::array<CompiledLabel, 44> result {};
            for(unsigned i = 0; i < std::size(title_paths); i++) result[i] = {title_paths[i], title_frame_counts[i]};
            result[42] = {"ui\\bkd_virtual_keyboard", 1};
            result[43] = {"ui\\shell\\bitmaps\\postgame_carnage_report", 1};
            return result;
        }();
        int language_index(const char *language) noexcept {
            if(!language) return -1;
            if(!std::strcmp(language, "ja")) language = "jp";
            if(!std::strcmp(language, "ko")) language = "kr";
            if(!std::strcmp(language, "zh")) language = "tw";
            constexpr const char *languages[] = {"de", "en", "es", "fr", "it", "jp", "kr", "tw"};
            for(unsigned i = 0; i < std::size(languages); i++) if(!std::strcmp(language, languages[i])) return static_cast<int>(i);
            return -1;
        }
                const CompiledAsset *find_asset(const char *language, unsigned label, unsigned frame) noexcept {
            const int index = language_index(language);
            if(index < 0 || label >= std::size(title_paths) || frame >= title_frame_counts[label]) return nullptr;
            return &compiled_assets[static_cast<unsigned>(index) * title_frames_per_language + title_frame_offsets[label] + frame];
        }
        static_assert(std::size(compiled_assets) == 8 * title_frames_per_language);
    }
    std::uint64_t reference_fingerprint(const Image &image) noexcept {
        if(!image.width || !image.height || image.width > 2048 || image.height > 1024 ||
           image.argb.size() != static_cast<std::size_t>(image.width) * image.height || image.argb.size() > 1024 * 1024) return 0;
        std::uint64_t result = UINT64_C(14695981039346656037);
        // Fold numeric ARGB values rather than host byte order. Generated
        // metadata uses this exact operation and validates every original frame.
        for(const auto pixel : image.argb) {
            result ^= pixel;
            result *= UINT64_C(1099511628211);
        }
        return result;
    }
    unsigned compiled_label_count() noexcept { return static_cast<unsigned>(label_descriptors.size()) + compiled_atlas_label_count() + 13; }
    const CompiledLabel *compiled_label(unsigned label) noexcept {
        if(label >= 48) return compiled_placeholder_label(label);
        if(label == 47) return compiled_digital_label(label);
        if(label >= 44) return compiled_atlas_label(label);
        return label < label_descriptors.size() ? &label_descriptors[label] : nullptr;
    }
    bool compiled_frame_has_words(unsigned label, unsigned frame) noexcept {
        if(label >= 47) {
            const auto *descriptor = compiled_label(label);
            return descriptor && frame < descriptor->frame_count;
        }
        if(label >= 44) return compiled_atlas_frame_has_words(label, frame);
        const auto *descriptor = compiled_label(label);
        return descriptor && frame < descriptor->frame_count;
    }
    bool compiled_frame_info(const char *language, unsigned label, unsigned frame, CompiledFrameInfo &output) noexcept {
        if(label >= 48) return compiled_placeholder_frame_info(language, label, frame, output);
        if(label == 47) return compiled_digital_frame_info(language, label, frame, output);
        if(label >= 44) return compiled_atlas_frame_info(language, label, frame, output);
        if(label >= 42) return compiled_mixed_frame_info(language, label, frame, output);
        const auto *asset = find_asset(language, label, frame);
        if(!asset) return false;
        output = {asset->native_width, asset->native_height, asset->width, asset->height, asset->reference};
        return true;
    }
    bool render_compiled_label(const LabelImageRequest &request, const char *language,
                               Image &output) noexcept {
        if(request.label >= 48) return render_compiled_placeholder(request, language, output);
        if(request.label == 47) return render_compiled_digital(request, language, output);
        if(request.label >= 44) return render_compiled_atlas(request, language, output);
        if(request.label >= 42) return render_compiled_mixed(request, language, output);
        const auto *entry = find_asset(language, request.label, request.frame);
        if(!entry) return false;
        const auto &asset = *entry;
        if(request.native.width != asset.native_width || request.native.height != asset.native_height ||
           request.target_width != asset.width || request.target_height != asset.height ||
           !asset.reference || reference_fingerprint(request.native) != asset.reference) return false;
        if(asset.offset > std::size(compiled_data) || asset.bytes > std::size(compiled_data) - asset.offset) return false;
        const auto pixels = static_cast<std::size_t>(asset.width) * asset.height;
        if(!pixels || pixels > 4 * 1024 * 1024) return false;
        const auto decoded_bytes = pixels * sizeof(std::uint32_t);
        const auto *data = compiled_data + asset.offset;
        if(ZSTD_getFrameContentSize(data, asset.bytes) != decoded_bytes) return false;
        try {
            Image result;
            result.width = asset.width;
            result.height = asset.height;
            result.argb.resize(pixels);
            const auto bytes = ZSTD_decompress(result.argb.data(), decoded_bytes, data, asset.bytes);
            if(ZSTD_isError(bytes) || bytes != decoded_bytes) return false;
            output = std::move(result);
            return true;
        }
        catch(...) { return false; }
    }
}
