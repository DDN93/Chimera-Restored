// SPDX-License-Identifier: GPL-3.0-only
#include "runtime.hpp"
#include "image.hpp"
#include "compiled.hpp"
#include "../font_categories/font_categories.hpp"
#include "../font_categories/font_policy.hpp"
#include "vector.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include "../event/map_load.hpp"
#include "../event/d3d9_reset.hpp"
#include "../event/game_loop.hpp"
#include "../event/frame.hpp"
#include "../halo_data/bitmaps.hpp"
#include "../halo_data/map.hpp"
#include "../halo_data/tag.hpp"
#include "../signature/hook.hpp"
#include "../signature/signature.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <map>

namespace Chimera::MainMenuLabels {
    namespace {
        // Fixed hard limits keep malformed/custom maps and optional artwork
        // from turning an interface improvement into unbounded GPU memory.
        constexpr std::size_t MAX_FRAMES = 256;
        constexpr std::uint64_t MAX_RESIDENT_BYTES = 128ULL * 1024 * 1024;
        struct Frame {
            BitmapData *bitmap = nullptr;
            IDirect3DBaseTexture9 *original = nullptr;
            IDirect3DTexture9 *restored = nullptr;
            FrameStats counters;
        };
        std::array<Frame, MAX_FRAMES> frames;
        std::array<Frame *, MAX_FRAMES> bindings;
        std::size_t catalog_frames = 0, binding_count = 0;
        std::atomic<bool> use_restoration {true};
        LabelImageGenerator image_generator = nullptr;
        Stats counters;
        Hook bind_hook;
        std::byte *bind_load = nullptr;
        LARGE_INTEGER clock_frequency {};
        bool initialized = false;
        bool assets_registered = false;
        std::uint64_t render_tick = 0;
        thread_local bool in_callback = false;

        bool generate_compiled(const LabelImageRequest &request, Image &output) noexcept {
            try {
                const auto language = TextCalibration::loaded_ui_language();
                return render_compiled_label(request, language.c_str(), output);
            }
            catch(...) { return false; }
        }
        std::uint64_t elapsed_us(const LARGE_INTEGER &begin, const LARGE_INTEGER &end) noexcept {
            return clock_frequency.QuadPart > 0 && end.QuadPart >= begin.QuadPart ?
                static_cast<std::uint64_t>((end.QuadPart - begin.QuadPart) * 1000000 / clock_frequency.QuadPart) : 0;
        }

        // Used only at map load, never in the per-draw path. Protected/custom
        // tag tables must not turn an optional visual improvement into a crash.
        bool readable(const void *pointer, std::size_t bytes) noexcept {
            auto address = reinterpret_cast<std::uintptr_t>(pointer);
            if(!address || bytes > std::numeric_limits<std::uintptr_t>::max() - address) return false;
            const auto end = address + bytes;
            while(address < end) {
                MEMORY_BASIC_INFORMATION region {};
                if(!VirtualQuery(reinterpret_cast<const void *>(address), &region, sizeof(region)) || region.State != MEM_COMMIT || (region.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
                const DWORD access = region.Protect & 0xFF;
                if(access != PAGE_READONLY && access != PAGE_READWRITE && access != PAGE_WRITECOPY && access != PAGE_EXECUTE_READ && access != PAGE_EXECUTE_READWRITE && access != PAGE_EXECUTE_WRITECOPY) return false;
                const auto start = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
                if(region.RegionSize > std::numeric_limits<std::uintptr_t>::max() - start) return false;
                const auto next = start + static_cast<std::uintptr_t>(region.RegionSize);
                if(next <= address) return false;
                address = std::min(next, end);
            }
            return true;
        }
        void release(Frame &frame) noexcept {
            if(frame.restored) {
                const auto bytes = static_cast<std::uint64_t>(frame.counters.restored_width) * frame.counters.restored_height * 4;
                counters.resident_bytes = bytes <= counters.resident_bytes ? counters.resident_bytes - bytes : 0;
                frame.restored->Release();
            }
            if(frame.original) frame.original->Release();
            frame.restored = nullptr;
            frame.original = nullptr;
            frame.counters.ready = frame.counters.failed = false;
            frame.counters.failure_stage = 0;
            frame.counters.restored_width = frame.counters.restored_height = 0;
            frame.counters.compiled_asset = false;
        }
        void release_resources() noexcept {
            for(auto &frame : frames) release(frame);
        }
        bool register_assets() noexcept {
            const auto &map = get_map_header();
            if(!map.is_valid() || (map.game_type != MAP_USER_INTERFACE && map.game_type != MAP_SINGLE_PLAYER && map.game_type != MAP_MULTIPLAYER)) return false;
            auto &header = get_tag_data_header();
            if(!readable(&header, sizeof(header)) || header.tag_count > 65536 || !readable(header.tag_array, header.tag_count * sizeof(Tag))) return false;
            counters.catalog_labels = compiled_label_count();
            if(counters.catalog_labels > MAX_FRAMES) return false;
            std::array<std::size_t, MAX_FRAMES> offsets {};
            for(unsigned label = 0; label < counters.catalog_labels; label++) {
                const auto *entry = compiled_label(label);
                if(!entry || !entry->path || !entry->frame_count || entry->frame_count > MAX_FRAMES - catalog_frames) return false;
                offsets[label] = catalog_frames;
                for(unsigned j = 0; j < entry->frame_count; j++) {
                    auto &frame = frames[catalog_frames++];
                    frame.counters.label = label;
                    frame.counters.frame = j;
                }
            }
            for(std::uint32_t i = 0; i < header.tag_count; i++) {
                const auto &tag = header.tag_array[i];
                if(tag.primary_class != TagClassInt::TAG_CLASS_BITMAP) continue;
                for(std::uint32_t label = 0; label < counters.catalog_labels; label++) {
                    const auto *entry = compiled_label(label);
                    const auto length = std::strlen(entry->path) + 1;
                    if(!readable(tag.path, length) || std::memcmp(tag.path, entry->path, length)) continue;
                    if(!readable(tag.data, sizeof(Bitmap))) { counters.registration_rejections++; continue; }
                    const auto &bitmap = *reinterpret_cast<const Bitmap *>(tag.data);
                    if(bitmap.bitmap_data.count != entry->frame_count || !readable(bitmap.bitmap_data.address, entry->frame_count * sizeof(BitmapData))) { counters.registration_rejections++; continue; }
                    auto *items = reinterpret_cast<BitmapData *>(bitmap.bitmap_data.address);
                    bool valid = true;
                    for(unsigned j = 0; j < entry->frame_count; j++) {
                        const auto &item = items[j];
                        const bool format = item.format == BITMAP_DATA_FORMAT_DXT1 || item.format == BITMAP_DATA_FORMAT_DXT3 || item.format == BITMAP_DATA_FORMAT_DXT5 ||
                                            item.format == BITMAP_DATA_FORMAT_A8R8G8B8 || item.format == BITMAP_DATA_FORMAT_X8R8G8B8 ||
                                            item.format == BITMAP_DATA_FORMAT_A8Y8;
                        valid = valid && item.type == BITMAP_DATA_TYPE_2D && format && item.width > 0 && item.width <= 2048 &&
                            item.height > 0 && item.height <= 2048 && static_cast<std::size_t>(item.width) * item.height <= 1024 * 1024 &&
                            item.depth == 1 && item.mipmap_count == 0;
                    }
                    if(!valid) { counters.registration_rejections++; continue; }
                    for(std::uint32_t j = 0; j < entry->frame_count; j++) {
                        auto &frame = frames[offsets[label] + j];
                        // Ambiguous duplicate paths are deliberately unsupported.
                        if(frame.bitmap) { counters.registration_rejections++; return false; }
                        frame.bitmap = items + j;
                        std::memcpy(&frame.counters.tag_id, &tag.id, sizeof(tag.id));
                        frame.counters.original_width = items[j].width;
                        frame.counters.original_height = items[j].height;
                        frame.counters.registered = true;
                        frame.counters.native_only = !compiled_frame_has_words(label, j);
                        if(frame.counters.native_only) counters.native_only_frames++;
                        else if(label >= 44) counters.hud_frames++;
                    }
                    counters.recognized_labels++;
                }
            }
            for(std::size_t i = 0; i < catalog_frames; i++) if(frames[i].bitmap && !frames[i].counters.native_only) bindings[binding_count++] = &frames[i];
            std::sort(bindings.begin(), bindings.begin() + binding_count, [](const Frame *a, const Frame *b) {
                return reinterpret_cast<std::uintptr_t>(a->bitmap) < reinterpret_cast<std::uintptr_t>(b->bitmap);
            });
            return binding_count != 0;
        }
        extern "C" void main_menu_select_texture_asm() noexcept;
        void update_hook() noexcept {
            ++render_tick;
            // Pure menus require only frontend/actual pause. When verified HUD
            // word atlases are present their same texture-bind path is needed
            // during play as well; unrelated bindings only take a bounded lookup.
            const bool wanted = assets_registered && (counters.ui_map || counters.hud_frames || TextCalibration::category_editor_safe_bridge());
            if(wanted == counters.hook_active) return;
            if(!wanted) {
                bind_hook.rollback();
                counters.hook_active = false;
                counters.hook_transitions++;
                return;
            }
            try {
                write_jmp_call(bind_load, bind_hook, nullptr, reinterpret_cast<const void *>(main_menu_select_texture_asm), false);
                counters.hook_active = true;
                counters.hook_transitions++;
            }
            catch(...) { bind_hook.rollback(); counters.failures++; }
        }
        void new_map() noexcept {
            bind_hook.rollback();
            counters.hook_active = false;
            assets_registered = false;
            release_resources();
            frames = {};
            bindings = {};
            catalog_frames = binding_count = 0;
            counters.generation++;
            counters.ui_map = false;
            counters.recognized_frames = counters.recognized_labels = counters.catalog_labels = counters.registration_rejections = 0;
            counters.native_only_frames = counters.hud_frames = 0;
            if(!bind_load || !register_assets()) {
                frames = {};
                bindings = {};
                catalog_frames = binding_count = 0;
                counters.recognized_labels = 0;
                return;
            }
            assets_registered = true;
            counters.ui_map = get_map_header().game_type == MAP_USER_INTERFACE;
            counters.recognized_frames = static_cast<std::uint32_t>(binding_count);
            update_hook();
        }
        void reset(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *) noexcept {
            release_resources();
        }
        void shutdown() noexcept {
            bind_hook.rollback();
            counters.hook_active = false;
            assets_registered = false;
            release_resources();
        }
        bool reserve_texture_bytes(std::uint64_t bytes, Frame &current, IDirect3DDevice9 *device) noexcept {
            if(bytes > MAX_RESIDENT_BYTES) return false;
            if(counters.resident_bytes <= MAX_RESIDENT_BYTES - bytes) return true;
            struct BoundTexture {
                IDirect3DBaseTexture9 *value = nullptr;
                ~BoundTexture() { if(value) value->Release(); }
            } bound;
            // Only on cache pressure, never per draw. Do not evict the device's
            // currently bound texture, the current asset or any asset used in
            // this render tick. An old unused title is cheaper to rebuild later.
            device->GetTexture(0, &bound.value);
            while(counters.resident_bytes > MAX_RESIDENT_BYTES - bytes) {
                Frame *victim = nullptr;
                for(std::size_t i = 0; i < catalog_frames; i++) {
                    auto &candidate = frames[i];
                    if(&candidate == &current || !candidate.restored || candidate.restored == bound.value ||
                       candidate.counters.last_bind_tick >= render_tick) continue;
                    if(!victim || candidate.counters.last_bind_tick < victim->counters.last_bind_tick) victim = &candidate;
                }
                if(!victim) return false;
                release(*victim);
                victim->counters.cache_evictions++;
                counters.cache_evictions++;
            }
            return true;
        }
        bool build(Frame &frame, IDirect3DBaseTexture9 *native, IDirect3DDevice9 *device) {
            LARGE_INTEGER source_begin {}, generator_begin {}, generator_end {}, upload_end {};
            QueryPerformanceCounter(&source_begin);
            frame.counters.failure_stage = 1;
            frame.counters.native_type = static_cast<std::uint32_t>(native->GetType());
            if(frame.counters.native_type != D3DRTYPE_TEXTURE) return false;
            auto *source = static_cast<IDirect3DTexture9 *>(native);
            D3DSURFACE_DESC descriptor {};
            frame.counters.failure_stage = 2;
            const auto descriptor_result = source->GetLevelDesc(0, &descriptor);
            frame.counters.native_desc_hr = static_cast<std::int32_t>(descriptor_result);
            frame.counters.native_format = static_cast<std::uint32_t>(descriptor.Format);
            frame.counters.native_width = descriptor.Width;
            frame.counters.native_height = descriptor.Height;
            frame.counters.native_pool = static_cast<std::uint32_t>(descriptor.Pool);
            frame.counters.native_levels = source->GetLevelCount();
            // The verified Halo format table maps source BITMAP_DATA_FORMAT_DXT3
            // to D3DFMT_DXT2. Native upload copies those 16-byte blocks without
            // a colour conversion; accept that alias, not unrelated formats.
            const bool explicit_alpha = descriptor.Format == D3DFMT_DXT2 || descriptor.Format == D3DFMT_DXT3;
            const bool interpolated_alpha = descriptor.Format == D3DFMT_DXT4 || descriptor.Format == D3DFMT_DXT5;
            const bool colour_key = descriptor.Format == D3DFMT_DXT1;
            const bool native_argb = descriptor.Format == D3DFMT_A8R8G8B8 || descriptor.Format == D3DFMT_X8R8G8B8;
            const bool native_mono = descriptor.Format == D3DFMT_A8L8;
            if(FAILED(descriptor_result) || (!explicit_alpha && !interpolated_alpha && !colour_key && !native_argb && !native_mono) ||
               descriptor.Width != frame.counters.original_width || descriptor.Height != frame.counters.original_height) return false;
            CompiledFrameInfo expected {};
            frame.counters.failure_stage = 12;
            const auto language = TextCalibration::loaded_ui_language();
            if(!compiled_frame_info(language.c_str(), frame.counters.label, frame.counters.frame, expected) ||
               expected.native_width != descriptor.Width || expected.native_height != descriptor.Height) return false;
            D3DLOCKED_RECT lock {};
            frame.counters.failure_stage = 3;
            if(FAILED(source->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return false;
            Image decoded;
            // DXT pitch is bytes per row of 4x4 blocks, not per pixel row.
            const auto rows = native_argb || native_mono ? descriptor.Height : (descriptor.Height + 3) / 4;
            const auto row_bytes = native_argb ? descriptor.Width * 4 : native_mono ? descriptor.Width * 2 : ((descriptor.Width + 3) / 4) * (colour_key ? 8 : 16);
            const bool valid_pitch = lock.pBits && lock.Pitch > 0 && static_cast<unsigned>(lock.Pitch) >= row_bytes && lock.Pitch <= 65536;
            const bool decoded_ok = valid_pitch && decode_texture(static_cast<std::uint32_t>(descriptor.Format), lock.pBits,
                static_cast<std::size_t>(lock.Pitch) * rows, static_cast<std::size_t>(lock.Pitch), descriptor.Width, descriptor.Height, decoded);
            const auto unlock = source->UnlockRect(0);
            frame.counters.failure_stage = 4;
            if(!decoded_ok || FAILED(unlock)) return false;
            frame.counters.decoded_peak_alpha = 0;
            frame.counters.decoded_modal_blue = 0;
            frame.counters.decoded_nonpremultiplied_pixels = 0;
            // The original twelve main frames retain their detailed reference
            // diagnostics. Large composite plates do not need a map allocation
            // for every blue colour in their unrelated background artwork.
            if(frame.counters.label < 6) {
                for(const auto pixel : decoded.argb) frame.counters.decoded_peak_alpha = std::max(frame.counters.decoded_peak_alpha, pixel >> 24);
                std::map<std::uint32_t, unsigned> blue_colours;
                for(const auto pixel : decoded.argb) {
                    const auto alpha = pixel >> 24;
                    if(!alpha) continue;
                    const auto r = (pixel >> 16) & 255, g = (pixel >> 8) & 255, b = pixel & 255;
                    if(r > alpha || g > alpha || b > alpha) frame.counters.decoded_nonpremultiplied_pixels++;
                    if(alpha >= (frame.counters.decoded_peak_alpha + 1) / 2 && b >= r + 64 && g >= r + 32 && b >= g + 32) blue_colours[pixel & 0xFFFFFF]++;
                }
                if(!blue_colours.empty()) frame.counters.decoded_modal_blue = std::max_element(blue_colours.begin(), blue_colours.end(), [](const auto &a, const auto &b) { return a.second < b.second; })->first;
            }
            Image restored;
            const LabelImageRequest request {frame.counters.label, frame.counters.frame, frame.counters.tag_id, decoded, expected.target_width, expected.target_height};
            frame.counters.failure_stage = 5;
            QueryPerformanceCounter(&generator_begin);
            const bool generated = image_generator && image_generator(request, restored);
            QueryPerformanceCounter(&generator_end);
            frame.counters.source_microseconds += elapsed_us(source_begin, generator_begin);
            frame.counters.generator_microseconds += elapsed_us(generator_begin, generator_end);
            if(image_generator == generate_compiled) {
                if(generated) counters.compiled_asset_hits++;
                else counters.compiled_asset_misses++;
                frame.counters.compiled_asset = generated;
            }
            if(!generated) return false;
            frame.counters.failure_stage = 6;
            if(restored.width != request.target_width || restored.height != request.target_height || restored.argb.size() != static_cast<std::size_t>(restored.width) * restored.height) return false;
            frame.counters.failure_stage = 11;
            const auto texture_bytes = static_cast<std::uint64_t>(restored.width) * restored.height * 4;
            if(!reserve_texture_bytes(texture_bytes, frame, device)) return false;
            IDirect3DTexture9 *texture = nullptr;
            frame.counters.failure_stage = 7;
            if(FAILED(device->CreateTexture(restored.width, restored.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)) || !texture) return false;
            D3DLOCKED_RECT destination {};
            frame.counters.failure_stage = 8;
            if(FAILED(texture->LockRect(0, &destination, nullptr, 0))) {
                texture->Release();
                return false;
            }
            bool copied = destination.pBits && destination.Pitch >= static_cast<int>(restored.width * sizeof(std::uint32_t));
            if(copied) {
                for(std::uint32_t y = 0; y < restored.height; y++) {
                    auto *row = static_cast<std::byte *>(destination.pBits) + static_cast<std::size_t>(y) * destination.Pitch;
                    std::memcpy(row, restored.argb.data() + static_cast<std::size_t>(y) * restored.width, restored.width * sizeof(std::uint32_t));
                }
            }
            const auto unlocked = texture->UnlockRect(0);
            QueryPerformanceCounter(&upload_end);
            frame.counters.upload_microseconds += elapsed_us(generator_end, upload_end);
            frame.counters.failure_stage = 9;
            if(!copied || FAILED(unlocked)) {
                texture->Release();
                return false;
            }
            frame.restored = texture;
            frame.counters.restored_width = restored.width;
            frame.counters.restored_height = restored.height;
            counters.resident_bytes += texture_bytes;
            counters.maximum_resident_bytes = std::max(counters.maximum_resident_bytes, counters.resident_bytes);
            frame.counters.ready = true;
            frame.counters.failure_stage = 0;
            return true;
        }
    }

    extern "C" IDirect3DBaseTexture9 *main_menu_select_texture(BitmapData *bitmap, IDirect3DBaseTexture9 *native, IDirect3DDevice9 *device) noexcept {
        if(!native || !device || !image_generator || !use_restoration.load(std::memory_order_relaxed) ||
           !FontCategories::effective_config().enabled || !FontCategories::custom_font_override_allowed() || in_callback) return native;
        auto found = std::lower_bound(bindings.begin(), bindings.begin() + binding_count, bitmap, [](const Frame *frame, const BitmapData *value) {
            return reinterpret_cast<std::uintptr_t>(frame->bitmap) < reinterpret_cast<std::uintptr_t>(value);
        });
        if(found == bindings.begin() + binding_count || (*found)->bitmap != bitmap) return native;
        // Unknown/custom maps do not repeat language setup for unrelated world
        // textures. A candidate stays retryable while UI setup is finishing.
        if(!vector_language_ready()) return native;
        auto &frame = **found;
        counters.bindings++;
        frame.counters.bindings++;
        frame.counters.last_bind_tick = render_tick;
        if(frame.original != native) {
            release(frame);
            frame.original = native;
            native->AddRef();
        }
        if(!frame.restored && !frame.counters.failed) {
            in_callback = true;
            LARGE_INTEGER before {}, after {};
            QueryPerformanceCounter(&before);
            bool success = false;
            try { success = build(frame, native, device); }
            catch(...) { success = false; frame.counters.failure_stage = 10; }
            QueryPerformanceCounter(&after);
            in_callback = false;
            if(after.QuadPart >= before.QuadPart) frame.counters.build_ticks += static_cast<std::uint64_t>(after.QuadPart - before.QuadPart);
            const auto elapsed = clock_frequency.QuadPart > 0 ? static_cast<std::uint64_t>((after.QuadPart - before.QuadPart) * 1000000 / clock_frequency.QuadPart) : 0;
            frame.counters.build_microseconds += elapsed;
            counters.build_microseconds += elapsed;
            counters.maximum_build_microseconds = std::max(counters.maximum_build_microseconds, elapsed);
            counters.builds++;
            if(!success) {
                // Temporary pressure may disappear after another menu closes;
                // allow retry instead of making the native fallback permanent.
                frame.counters.failed = frame.counters.failure_stage != 11;
                counters.failures++;
            }
        }
        if(!frame.restored) return native;
        counters.replacements++;
        frame.counters.replacements++;
        return frame.restored;
    }
    bool enabled() noexcept { return use_restoration.load(std::memory_order_relaxed); }
    void set_enabled(bool value) noexcept { use_restoration.store(value, std::memory_order_relaxed); }
    void set_image_generator(LabelImageGenerator generator) noexcept {
        if(image_generator == generator) return;
        release_resources();
        image_generator = generator;
    }
    void invalidate_images() noexcept { release_resources(); }
    Stats stats() noexcept {
        auto result = counters;
        result.renderer_available = image_generator != nullptr;
        result.performance_frequency = clock_frequency.QuadPart > 0 ? static_cast<std::uint64_t>(clock_frequency.QuadPart) : 0;
        result.vector_generation_attempts = vector_generation_attempts();
        for(const auto &frame : frames) {
            result.ready_frames += frame.counters.ready;
            result.failed_frames += frame.counters.failed;
        }
        return result;
    }
    std::array<FrameStats, 12> frame_stats() noexcept {
        std::array<FrameStats, 12> result;
        for(std::size_t i = 0; i < result.size(); i++) result[i] = frames[i].counters;
        return result;
    }
    std::vector<FrameStats> all_frame_stats() noexcept {
        try {
            std::vector<FrameStats> result;
            result.reserve(catalog_frames);
            for(std::size_t i = 0; i < catalog_frames; i++) result.push_back(frames[i].counters);
            return result;
        }
        catch(...) { return {}; }
    }
    void set_up() noexcept {
        if(initialized) return;
        initialized = true;
        QueryPerformanceFrequency(&clock_frequency);
        // Exact native bind ABI: ESI=BitmapData, EDX=[ESI+0x28], EAX=device.
        // Hook only the five-byte A1 load; no instruction-decoder extensions or
        // absolute executable addresses. Fail closed if missing or ambiguous.
        constexpr SigByte pattern[] = {0x8B,0x56,0x28,0xA1,-1,-1,-1,-1,0x8B,0x08,0x83,0xC4,0x08,0x52,0x0F,0xBF,0x54,0x24,0x0C,0x52,0x50,0xFF,0x91,0x04,0x01,0x00,0x00,0x8A,0xC3,0x5B,0xC3};
        try {
            Signature first("main_menu_texture_bind", "client", pattern, std::size(pattern), 0);
            Signature second("main_menu_texture_bind_duplicate", "client", pattern, std::size(pattern), 1);
            if(!first.data() || second.data()) return;
            bind_load = first.data() + 3;
            counters.hook_available = true;
            set_up_vector_renderer();
            // Preserve language-cache lifecycle and the explicit vector API for
            // offline regeneration, but never rasterise fonts on first hover.
            set_image_generator(generate_compiled);
            add_map_load_event(new_map);
            add_preframe_event(update_hook, EVENT_PRIORITY_BEFORE);
            add_d3d9_reset_event(reset);
            add_game_exit_event(shutdown, EVENT_PRIORITY_BEFORE);
        }
        catch(...) {
            bind_load = nullptr;
            counters.failures++;
        }
    }
}
