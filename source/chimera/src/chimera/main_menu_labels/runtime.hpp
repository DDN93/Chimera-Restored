// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_MAIN_MENU_LABELS_RUNTIME_HPP
#define CHIMERA_MAIN_MENU_LABELS_RUNTIME_HPP

#include <array>
#include <cstdint>
#include <vector>

namespace Chimera::MainMenuLabels {
    struct Image;
    struct LabelImageRequest {
        std::uint32_t label, frame, tag_id;
        const Image &native;
        std::uint32_t target_width, target_height;
    };
    // A renderer must supply real vector-font lettering, with the source image
    // available only as the native placement/colour/glow reference. If a font
    // cannot be matched, return false and Halo continues drawing its original.
    using LabelImageGenerator = bool (*)(const LabelImageRequest &, Image &) noexcept;
    void set_image_generator(LabelImageGenerator generator) noexcept;
    void invalidate_images() noexcept;
    // This gate is intentionally transient: QA can compare the same live menu
    // without changing the player's configuration or the native tag data.
    bool enabled() noexcept;
    void set_enabled(bool value) noexcept;

    struct Stats {
        bool hook_available = false, hook_active = false, ui_map = false, renderer_available = false;
        std::uint32_t generation = 0, recognized_frames = 0, ready_frames = 0, failed_frames = 0;
        std::uint64_t bindings = 0, replacements = 0, builds = 0, failures = 0;
        std::uint64_t build_microseconds = 0, maximum_build_microseconds = 0;
        std::uint64_t performance_frequency = 0;
        std::uint64_t compiled_asset_hits = 0, compiled_asset_misses = 0;
        std::uint64_t vector_generation_attempts = 0;
        std::uint32_t catalog_labels = 0, recognized_labels = 0, registration_rejections = 0;
        std::uint64_t resident_bytes = 0, maximum_resident_bytes = 0;
        std::uint64_t hook_transitions = 0;
        std::uint64_t cache_evictions = 0;
        std::uint32_t native_only_frames = 0, hud_frames = 0;
    };
    struct FrameStats {
        std::uint32_t label = 0, frame = 0, tag_id = 0;
        std::uint64_t bindings = 0, replacements = 0, build_microseconds = 0;
        std::uint32_t original_width = 0, original_height = 0, restored_width = 0, restored_height = 0;
        bool ready = false, failed = false;
        // 0=none; 1=unsupported type; 2=format/size; 3=source lock;
        // 4=decode/unlock; 5=vector renderer; 6=output shape; 7=allocation;
        // 8=destination lock; 9=destination pitch/unlock; 10=exception;
        // 11=bounded texture-cache budget; 12=compiled reference dimensions.
        std::uint32_t failure_stage = 0;
        std::uint32_t native_type = 0, native_format = 0, native_width = 0, native_height = 0;
        std::uint32_t native_pool = 0, native_levels = 0;
        std::int32_t native_desc_hr = 0;
        std::uint32_t decoded_peak_alpha = 0, decoded_modal_blue = 0, decoded_nonpremultiplied_pixels = 0;
        std::uint64_t build_ticks = 0;
        bool compiled_asset = false;
        std::uint64_t source_microseconds = 0, generator_microseconds = 0, upload_microseconds = 0;
        bool registered = false;
        bool native_only = false;
        std::uint64_t last_bind_tick = 0, cache_evictions = 0;
    };
    // Read these on the render thread, like the existing UI diagnostics.
    Stats stats() noexcept;
    std::array<FrameStats, 12> frame_stats() noexcept;
    // All catalog frames, including absent/rejected references. The first
    // twelve keep the original main-menu diagnostic order. QA only.
    std::vector<FrameStats> all_frame_stats() noexcept;
    void set_up() noexcept;
}

#endif
