// SPDX-License-Identifier: GPL-3.0-only

#include <cstring>
#include <optional>
#include "../signature/hook.hpp"
#include "../signature/signature.hpp"
#include "../chimera.hpp"
#include "../config/ini.hpp"
#include "../output/draw_text.hpp"
#include "../halo_data/tag.hpp"
#include "../halo_data/font.hpp"
#include "../halo_data/hud_defs.hpp"
#include "../output/output.hpp"
#include "../halo_data/resolution.hpp"
#include "../fix/hud_bitmap_scale.hpp"
#include "../fix/map_hacks/map_hacks.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../event/frame.hpp"
#include "../chimera.hpp"

#include "hud_fonts.hpp"
#include "../font_categories/font_categories.hpp"
#include "../font_categories/font_policy.hpp"
#include "../text_calibration/runtime.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include "multiplayer_labels.hpp"

namespace Chimera {
    static GenericFont scoreboard_font;
    static std::byte *f2_motd_heading_operand = nullptr;
    static const wchar_t *last_motd_heading = nullptr;
    extern "C" void localized_f1_header_asm() noexcept;
    extern "C" void f2_health_label_index_asm() noexcept;

    extern "C" const wchar_t *localized_f1_header(const wchar_t *header) noexcept {
        if(!header || TextCalibration::loaded_ui_language()!="ja")return header;
        const auto length=wcsnlen(header,256);
        if(length==256)return header;
        static std::wstring previous,translated;
        const std::wstring_view current(header,length);
        if(current!=previous) {
            translated=MultiplayerLabels::japanese_column_header(current);
            previous=current;
        }
        return translated.empty()?header:translated.c_str();
    }

    extern "C" void f2_rules_font_asm() noexcept;
    extern "C" void compact_f2_glyph_quad_asm() noexcept;
    extern "C" void fit_f2_rules_text_asm() noexcept;
    extern "C" {
        bool f2_compact_native_glyphs = false;
        bool f2_fit_rules_text = false;
        const void *f2_draw_text_original = nullptr;
    }
    static bool f2_spacing_available = false;
    static NativeMenuTransform native_menu_transform;
    extern "C" {
        bool native_menu_transform_active = false;
    }

    bool native_menu_transform_available() noexcept {
        return f2_spacing_available;
    }

    void set_native_menu_transform(const NativeMenuTransform *transform) noexcept {
        if(transform)native_menu_transform=*transform;
        native_menu_transform_active=transform!=nullptr;
    }

    extern "C" std::uint32_t get_f2_rules_font(std::uint32_t original) noexcept {
        bool compact;
        const auto selected = TextCalibration::localized_rules_font(original, compact);
        f2_compact_native_glyphs = f2_spacing_available && compact;
        const auto language = TextCalibration::loaded_ui_language();
        const auto *heading=MultiplayerLabels::motd_heading(language);
        if(f2_motd_heading_operand && heading!=last_motd_heading) {
            // Change only the immediate pointer at the MOTD-title draw site.
            // No maps or executables on disk are changed; no per-frame writes.
            overwrite(f2_motd_heading_operand,heading);
            last_motd_heading=heading;
        }
        f2_fit_rules_text = language == "it" || language == "de" ||
                            language == "es" || language == "fr";
        return selected;
    }

    static void finish_f2_rules() noexcept {
        f2_compact_native_glyphs = false;
        f2_fit_rules_text = false;
    }

    struct F2TextBounds {
        std::int16_t top, left, bottom, right;
    };

    extern "C" const F2TextBounds *fit_f2_rule(const F2TextBounds *bounds, const void *clip,
                                             const wchar_t *line) noexcept {
        const auto &style = get_current_font_data();
        // F2 submits single rules in two 300-unit columns, with a 15-unit
        // row pitch. The first rule in Mastodonte starts at 85. The heading,
        // description and MOTD use different widths, alignment or bottom.
        if(!bounds || clip || !line || style.alignment != ALIGN_LEFT ||
           bounds->right - bounds->left != 300 || bounds->top < 85 || bounds->top >= 350 ||
           bounds->bottom != 450 || style.xy_offset || native_menu_transform_active) return nullptr;

        const auto *tag = get_tag(style.font);
        if(!tag || tag->id.whole_id != style.font.whole_id ||
           tag->primary_class != TagClassInt::TAG_CLASS_FONT || !tag->data) return nullptr;
        const auto &font = *reinterpret_cast<const Font *>(tag->data);
        const auto *tables = reinterpret_cast<const FontCharacterTablesEntry *>(font.character_tables.address);
        const auto *glyphs = reinterpret_cast<const FontCharacter *>(font.characters.address);
        if(!tables || !glyphs || font.character_tables.count > 256) return nullptr;
        int advance = 0;
        int right = 0;
        unsigned length = 0;
        for(; length < 255 && line[length]; ++length) {
            const auto code = static_cast<std::uint16_t>(line[length]);
            if(code < 32 || code == '|' || (code >> 8) >= font.character_tables.count) return nullptr;
            const auto &table = tables[code >> 8].table;
            if(!table.address || (code & 255) >= table.count) return nullptr;
            const auto *entries = reinterpret_cast<const FontCharacterTableEntry *>(table.address);
            const auto index = entries[code & 255].character_index;
            if(index >= font.characters.count) return nullptr;
            const auto &glyph = glyphs[index];
            const auto width = static_cast<int>(glyph.bitmap_width);
            if(width > 0) right = std::max(right, advance + width - glyph.bitmap_origin.x);
            advance += glyph.character_width;
        }
        constexpr int usable_width = 296;
        const int layout_width = std::max(right, advance);
        if(length == 255 || layout_width > 600) return nullptr;
        const bool fit_width = right > usable_width;
        // The lower rules start at 220. Moving the group together retains the
        // 15-unit spacing and keeps the last row inside the F2 background.
        const bool lift_lower_group = bounds->top >= 220;
        if(!fit_width && !lift_lower_group) return nullptr;

        static F2TextBounds expanded;
        expanded = *bounds;
        if(lift_lower_group) expanded.top -= 4;
        if(fit_width) {
            // Halo clips during layout. Let it emit every glyph, then fit the
            // resulting quads to the original column around its left edge.
            expanded.right = bounds->left + layout_width + 3;
            const NativeMenuTransform transform{
                static_cast<float>(usable_width) / right, 1.0F, static_cast<float>(bounds->left)
            };
            set_native_menu_transform(&transform);
        }
        return &expanded;
    }

    extern "C" void compact_f2_glyph_quad(float *vertices, int top, int clipped_top,
                                          const FontCharacter *glyph) noexcept {
        if(native_menu_transform_active) {
            const auto &t=native_menu_transform;
            for(int i=0;i<4;++i) {
                auto &x=vertices[6*i];
                auto &y=vertices[6*i+1];
                x=t.anchor_x+(x-t.anchor_x)*t.scale_x+t.offset_x;
                y=t.anchor_y+(y-t.anchor_y)*t.scale_y+t.offset_y;
            }
            return;
        }
        // F2 advances 15 units per rule. The TW font has up to 20 units of
        // ink, so fit it in 13 while retaining native advances and UVs.
        const float baseline = top - clipped_top + glyph->bitmap_origin.y;
        for(int i = 0; i < 4; ++i) {
            auto &y = vertices[6 * i + 1];
            y = baseline + (y - baseline) * 0.65F;
        }
    }

    void set_up_f2_rules_font() noexcept {
        auto &chimera = get_chimera();
        if(chimera.feature_present("client_f2_health_label")) {
            static Hook health_label;
            // CE requests player_options_labels[0] twice. The second call
            // formats maximum health, whose existing localized label is [1].
            // Hook the CALL after the argument setup. The generic trampoline
            // decoder does not support the preceding XOR EDX,EDX instruction.
            write_jmp_call(chimera.get_signature("f2_health_label_index_sig").data()+5,health_label,
                           reinterpret_cast<const void *>(f2_health_label_index_asm),nullptr,false);
        }
        if(chimera.feature_present("client_f1_header_localization")) {
            static Hook columns;
            write_jmp_call(chimera.get_signature("f1_column_header_localization_sig").data()+12,
                           columns,reinterpret_cast<const void *>(localized_f1_header_asm),nullptr,false);
        }
        if(chimera.feature_present("client_f2_rules_font")) {
            if(chimera.feature_present("client_f2_motd_localization")) {
                auto *operand=chimera.get_signature("f2_motd_localization_sig").data()+1;
                const auto *original=*reinterpret_cast<const wchar_t *const *>(operand);
                wchar_t text[26]{};
                SIZE_T copied=0;
                if(ReadProcessMemory(GetCurrentProcess(),original,text,sizeof(text),&copied) &&
                   copied==sizeof(text) && std::wstring_view(text,25)==L"Server Message of the Day" && text[25]==0)
                    f2_motd_heading_operand=operand;
            }
            static Hook hook;
            // Replace the local font ID before the engine measures or draws F2.
            write_jmp_call(chimera.get_signature("f2_rules_font_sig").data(), hook,
                           nullptr, reinterpret_cast<const void *>(f2_rules_font_asm), false);
            if(chimera.feature_present("client_f2_taiwanese_spacing")) {
                static Hook render_scope;
                static Hook native_quad;
                write_jmp_call(chimera.get_signature("f2_rules_render_call_sig").data(), render_scope,
                               nullptr, reinterpret_cast<const void *>(finish_f2_rules));
                write_jmp_call(chimera.get_signature("native_glyph_quad_sig").data(), native_quad,
                               reinterpret_cast<const void *>(compact_f2_glyph_quad_asm), nullptr, false);
                f2_spacing_available = true;
                static Hook draw_rules;
                write_function_override(chimera.get_signature("draw_16_bit_text_sig").data(), draw_rules,
                                        reinterpret_cast<const void *>(fit_f2_rules_text_asm),
                                        &f2_draw_text_original);
            }
        }
    }

    extern "C" void get_scoreboard_font_esi_asm() noexcept;
    extern "C" void get_scoreboard_font_edx_asm() noexcept;
    extern "C" std::uint32_t get_scoreboard_font() {
        return get_generic_font(scoreboard_font).whole_id;
    }

    extern "C" std::uint32_t get_scoreboard_font_generic() noexcept {
        return scoreboard_font;
    }

    static GenericFont name_font;

    //extern "C" void get_scoreboard_font_esi_asm() noexcept;
    extern "C" void get_name_font_eax_asm() noexcept;
    extern "C" std::uint32_t get_name_font() {
        return get_generic_font(scoreboard_font).whole_id;
    }

    void set_up_scoreboard_font() noexcept {
        auto &chimera = get_chimera();
        auto *ini = chimera.get_ini();

        // Get the generic font set (if it is set)
        auto *font = ini->get_value("scoreboard.font");
        if(!font) {
            return;
        }

        scoreboard_font = generic_font_from_string(font);
        static Hook hook;

        // Non-trial
        if(chimera.feature_present("client_score_screen")) {
            auto &ss_elements_sig_b = chimera.get_signature("ss_elements_sig_b");
            write_jmp_call(ss_elements_sig_b.data(), hook, reinterpret_cast<const void *>(get_scoreboard_font_esi_asm), nullptr, false);
        }

        // Trial
        else if(chimera.feature_present("client_score_screen_font_demo")) {
            auto &ss_elements_font_demo_sig = chimera.get_signature("ss_elements_font_demo_sig");
            write_jmp_call(ss_elements_font_demo_sig.data(), hook, nullptr, reinterpret_cast<const void *>(get_scoreboard_font_edx_asm), false);
        }
    }

    void set_up_name_font() noexcept {
        auto &chimera = get_chimera();
        auto *ini = chimera.get_ini();

        // Get the generic font set (if it is set)
        auto *font = ini->get_value("name.font");
        if(!font) {
            return;
        }

        name_font = generic_font_from_string(font);
        static Hook hook;

        if(chimera.feature_present("client_name_font")) {
            auto &name_font_demo_sig = chimera.get_signature("name_font_sig");
            write_jmp_call(name_font_demo_sig.data(), hook, nullptr, reinterpret_cast<const void *>(get_name_font_eax_asm), false);
        }
    }

    extern "C" {
        void on_pickup_hud_text_asm() noexcept;
        void on_hold_prompt_text_asm() noexcept;
        void on_hold_prompt_button_asm() noexcept;
        void on_cutscene_text_asm() noexcept;
        void offset_legacy_pickup_prompt_bounds_asm() noexcept;
        const void *hold_prompt_text_original = nullptr;
        const void *hold_prompt_button_original = nullptr;
        const void *cutscene_text_original = nullptr;
        void on_weapon_pick_up_hud_text_asm() noexcept;
        void on_names_above_heads_hud_text_asm() noexcept;
        void on_stare_hud_text_asm() noexcept;
        void hud_text_fmul_with_0_asm() noexcept;
        void on_menu_hud_text_double_scaled_asm() noexcept;
        void on_menu_hud_text_double_scaled_large_asm() noexcept;
        void on_menu_hud_text_asm() noexcept;
        void on_calibration_menu_text_asm() noexcept;
        void on_calibration_menu_text_2_asm() noexcept;
        void on_calibration_menu_prompt_asm() noexcept;
        void on_calibration_menu_buttons_asm() noexcept;
        void on_menu_hud_text_large_asm() noexcept;
        void on_menu_hud_text_scoreboard_asm() noexcept;
        void on_menu_hud_text_unscaled_asm() noexcept;
        void on_menu_hud_text_unscaled_large_asm() noexcept;
        void on_hud_text_textbox_esi_asm() noexcept;
        const void *on_hud_text_textbox_esi_inst = nullptr;
        void on_draw_textbox_icons_asm() noexcept;

        float hud_text_new_line_spacing = 0.0F;
        bool hud_text_draw_is_textbox = false;
        std::byte *skip_icon_hud_test_draw = nullptr;
    }

    static const HUDGlobals *hud_globals_data() noexcept {
        auto *tag = get_tag("globals\\globals", TagClassInt::TAG_CLASS_GLOBALS);
        auto *tag_data = tag->data;
        auto *interface_bitmaps = *reinterpret_cast<const std::byte **>(tag_data + 0x140 + 4);
        auto &hud_globals = *reinterpret_cast<const TagID *>(interface_bitmaps + 0x60 + 0xC);
        auto *hud_globals_tag = get_tag(hud_globals);
        return reinterpret_cast<HUDGlobals *>(hud_globals_tag->data);
    }

    static std::uint32_t hud_line_size() noexcept {
        return hud_globals_data()->messaging.spacing * font_pixel_height(GenericFont::FONT_LARGE);
    }

    static void on_frame() noexcept {
        hud_text_new_line_spacing = hud_line_size();
    }

    // This is just to get help textboxes rendering semi correctly.
    extern "C" void is_textbox_with_icons(std::int16_t *element) noexcept {
        if(!hud_text_draw_is_textbox) {
            auto res = get_resolution();
            int add = widescreen_fix_enabled() ? (static_cast<std::int16_t>((static_cast<double>(res.width) / res.height) * 480.000f - 640.000f) / 2.0f) : 0;

            element[1] += add;
            element[3] += add;

            hud_text_draw_is_textbox = true;
        }
        else {
            hud_text_draw_is_textbox = false;
        }
    }

    extern "C" bool use_native_hold_prompt_layout() noexcept {
        // Halo must lay out the native prompt and icon with the same metrics.
        return !FontCategories::custom_font_override_allowed() || !FontCategories::effective_config().enabled;
    }

    static LegacyHudOffset legacy_native_pickup_offset() noexcept {
        if(!global_fix_flags.old_widescreen_fix || !global_fix_flags.legacy_hud_margins ||
           !widescreen_fix_enabled() || !use_native_hold_prompt_layout()) {
            return {};
        }

        std::uint32_t margin_x, margin_y;
        get_safe_zone_margins(margin_x, margin_y);
        return {static_cast<float>(margin_x) - HUD_MARGIN, static_cast<float>(margin_y) - HUD_MARGIN};
    }

    extern "C" void on_pickup_hud_text(const wchar_t *string, std::uint32_t xy) noexcept {
        auto &fd = get_current_font_data();

        // Halo positions queued notifications from the unshifted HUD anchor.
        // Translate each drawn row with the prompt, keeping the queue's spacing.
        const auto offset = legacy_native_pickup_offset();
        const auto x = static_cast<std::int16_t>(xy >> 16) + static_cast<int>(offset.x);
        const auto y = static_cast<std::int16_t>(xy) + static_cast<int>(offset.y);
        apply_text(std::wstring(string), x, y, 1024, 1024, fd.color, GenericFont::FONT_LARGE, fd.alignment, TextAnchor::ANCHOR_TOP_LEFT, true);
    }

    extern "C" void offset_legacy_pickup_prompt_bounds(Rectangle2D &cursor, Rectangle2D &bounds) noexcept {
        const auto offset = legacy_native_pickup_offset();
        const auto x = static_cast<int>(offset.x);
        const auto y = static_cast<int>(offset.y);
        if(x == 0 && y == 0) {
            return;
        }
        // The text and icons consume the same cursor. Move both rectangles to
        // preserve relative positions, clipping width and pen advance.
        for(auto *rect : {&cursor, &bounds}) {
            rect->left += x;
            rect->right += x;
            rect->top += y;
            rect->bottom += y;
        }
    }

    extern "C" unsigned cutscene_text_layout() noexcept {
        if(FontCategories::custom_font_context_trusted() || !use_native_hold_prompt_layout()) {
            return 0; // Restored text renderer.
        }
        return widescreen_fix_enabled() ? 2 : 1; // Halo renderer, with optional widescreen bounds.
    }

    extern "C" void on_hold_hud_text(const wchar_t *string, std::uint32_t *xy_to, std::uint32_t xy) noexcept {
        auto &fd = get_current_font_data();

        auto x = xy >> 16;
        auto y = xy & 0xFFFF;
        auto font = GenericFont::FONT_LARGE;

        apply_text(std::wstring(string), x, y, 1024, 1024, fd.color, font, fd.alignment, TextAnchor::ANCHOR_TOP_LEFT, true);

        // Do we have a newline? If so, reset xy_to. Otherwise, continue it
        bool new_line_present = false;
        std::size_t next_line_length = 0;
        for(auto *c = string; *c; c++) {
            std::size_t l = 0;
            if(*c == '\n') {
                l = 1;
            }
            else if(*c == '|' && c[1] == 'n') {
                l = 2;
            }
            if(l) {
                new_line_present = true;
                next_line_length = text_pixel_length(c + l, font);
            }
        }

        // If we do have a newline, we need to put the cursor at the next line after the text we just drew
        if(new_line_present) {
            *xy_to = static_cast<std::uint16_t>(y + font_pixel_height(font));
            *xy_to |= ((xy >> 16) + next_line_length) << 16;
        }
        else {
            *xy_to = static_cast<std::uint16_t>(y);
            *xy_to |= (x + (fd.xy_offset >> 16) + (text_pixel_length(string, font))) << 16;
        }
    }

    extern "C" void on_names_above_heads_hud_text(const wchar_t *string, std::uint32_t *xy, std::uint32_t stare) noexcept {
        auto &fd = get_current_font_data();

        auto res = get_resolution();
        auto x0 = xy[0] >> 16;
        auto x1 = xy[1] >> 16;
        auto avg = (x0 + x1) / 2;
        double scale = widescreen_fix_enabled() ? ((static_cast<float>(res.width) / static_cast<float>(res.height) * 480) / 640.0) : 1.0;
        auto x_middle = avg * scale;

        auto y = *xy & 0xFFFF;
        auto font_to_use = (!stare) ? GenericFont::FONT_SMALLER : name_font;
        auto width = text_pixel_length(string, font_to_use);
        apply_text(std::wstring(string), x_middle - width / 2, y, width, 1024, fd.color, font_to_use, fd.alignment, TextAnchor::ANCHOR_TOP_LEFT, true);
    }

    static void render_menu_hud_text(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force, int calibration_source) noexcept {
        auto &fd = get_current_font_data();

        auto res = get_resolution();
        int add = widescreen_fix_enabled() ? (scale * (static_cast<std::int16_t>((static_cast<double>(res.width) / res.height) * 480.000f - 640.000f) / 2.0f)) : 0;

        std::variant<TagID, GenericFont> font;

        // Determine the font tag based on the tag path
        if(force == 0xFFFFFFFF) {
            auto *tag = get_tag(fd.font);
            if(tag == nullptr) {
                std::printf("You just tried to call bullshit. Get fucked.\n");
                return;
            }
            auto *tag_path = tag->path;
            if(std::strcmp(tag_path, "ui\\large_ui") == 0) {
                font = GenericFont::FONT_LARGE;
            }
            else if(std::strcmp(tag_path, "ui\\small_ui") == 0) {
                font = GenericFont::FONT_SMALL;
            }
            else if(std::strcmp(tag_path, "ui\\gamespy") == 0) {
                font = GenericFont::FONT_SMALLER;
            }
            else if(std::strcmp(tag_path, "ui\\ticker") == 0) {
                font = GenericFont::FONT_TICKER;
            }
            else {
                font = fd.font; // give up - use a crappy bitmap font instead
            }
        }

        // Some things should just be the same font regardless of map
        else {
            font = static_cast<GenericFont>(force);
        }

        auto x1 = (*xy >> 16) + add;
        auto y1 = (*xy & 0xFFFF);

        auto x2 = (xy[1] >> 16) + add;
        auto y2 = (xy[1] & 0xFFFF);

        // These are engine text draw bounds, not a claimed widget hitbox.
        // All other HUD, subtitle, scoreboard and input callbacks pass source 0.
        if(calibration_source != 0) {
            const TextCalibration::Rect original { double(static_cast<std::int16_t>(*xy >> 16)), double(static_cast<std::int16_t>(*xy)), double(static_cast<std::int16_t>(xy[1] >> 16)), double(static_cast<std::int16_t>(xy[1])) };
            const TextCalibration::Rect bounds { original.left+add,original.top,original.right+add,original.bottom };
            if(calibrate_menu_text(std::wstring(string), bounds, original, fd.color, font, fd.alignment, calibration_source)) {
                return;
            }
        }
        const TagID native_tag=force==UINT32_MAX?fd.font:get_generic_font(std::get<GenericFont>(font));
        apply_text(std::wstring(string), x1, y1, x2 - x1, y2 - y1, fd.color, font, fd.alignment,
                   TextAnchor::ANCHOR_TOP_LEFT, true, calibration_source?native_tag.whole_id:UINT32_MAX);
    }

    extern "C" void on_menu_hud_text(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force) noexcept {
        render_menu_hud_text(string, xy, scale, force, 0);
    }
    extern "C" void on_calibration_menu_text(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force) noexcept {
        render_menu_hud_text(string, xy, scale, force, 1);
    }
    extern "C" void on_calibration_menu_text_2(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force) noexcept {
        render_menu_hud_text(string, xy, scale, force, 2);
    }
    extern "C" void on_calibration_menu_prompt(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force) noexcept {
        render_menu_hud_text(string, xy, scale, force, 3);
    }
    extern "C" void on_calibration_menu_buttons(const wchar_t *string, std::uint32_t *xy, std::uint32_t scale, std::uint32_t force) noexcept {
        render_menu_hud_text(string, xy, scale, force, 4);
    }

    static bool enabled = false;

    bool hud_text_mod_initialized() noexcept {
        return enabled;
    }

    static void redirect_hud_text_call(std::byte *call, const void *replacement, const void *&original) noexcept {
        // The text signatures identify five-byte rel32 calls. Keep the original
        // target so the dispatcher can forward Halo's registers and arguments.
        if(*call != std::byte{0xE8}) {
            return;
        }
        std::int32_t displacement;
        std::memcpy(&displacement, call + 1, sizeof(displacement));
        const auto next_instruction = reinterpret_cast<std::uintptr_t>(call + 5);
        original = reinterpret_cast<const void *>(next_instruction + displacement);
        overwrite(call + 1, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(replacement) - next_instruction));
    }

    void initialize_hud_text() noexcept {
        enabled = true;
        set_widescreen_fix(WidescreenFixSetting::WIDESCREEN_ON);

        auto &chimera = get_chimera();

        add_preframe_event(on_frame);

        static SigByte nop_fn[5] = { 0x90, 0x90, 0x90, 0x90, 0x90 };

        // Picked up %i rounds
        static Hook picked_up_ammo;
        auto *picked_up_ammo_draw_text_call = chimera.get_signature("picked_up_ammo_draw_text_call_sig").data() + 11;
        write_code_s(picked_up_ammo_draw_text_call, nop_fn);
        write_jmp_call(picked_up_ammo_draw_text_call, picked_up_ammo, reinterpret_cast<const void *>(on_pickup_hud_text_asm), nullptr, false);

        // "Hold" "to pick up"
        if(chimera.feature_present("client_legacy_pickup_prompt")) {
            static Hook prompt_bounds;
            write_jmp_call(chimera.get_signature("legacy_pickup_prompt_bounds_sig").data(), prompt_bounds,
                           reinterpret_cast<const void *>(offset_legacy_pickup_prompt_bounds_asm));
        }
        auto *hold_to_pick_up_text_call_sig = chimera.get_signature("hold_to_pick_up_text_call_sig").data() + 14;
        redirect_hud_text_call(hold_to_pick_up_text_call_sig, reinterpret_cast<const void *>(on_hold_prompt_text_asm), hold_prompt_text_original);

        // This is for the button part
        auto *hold_button_text_call_sig = chimera.get_signature("hold_button_text_call_sig").data() + 11;
        redirect_hud_text_call(hold_button_text_call_sig, reinterpret_cast<const void *>(on_hold_prompt_button_asm), hold_prompt_button_original);

        // Picked up weapon
        static Hook picked_up_weapon;
        auto *picked_up_a_weapon_text_call_sig = chimera.get_signature("picked_up_a_weapon_text_call_sig").data() + 7;
        write_code_s(picked_up_a_weapon_text_call_sig, nop_fn);
        write_jmp_call(picked_up_a_weapon_text_call_sig, picked_up_weapon, reinterpret_cast<const void *>(on_weapon_pick_up_hud_text_asm), nullptr, false);

        // F3 stuff
        if(chimera.feature_present("core_custom_edition")) {
            static Hook widescreen_text_f3_name;
            auto *widescreen_text_f3_name_sig = chimera.get_signature("widescreen_text_f3_name_sig").data();
            write_code_s(widescreen_text_f3_name_sig, nop_fn);
            write_jmp_call(widescreen_text_f3_name_sig, widescreen_text_f3_name, reinterpret_cast<const void *>(on_names_above_heads_hud_text_asm), nullptr, false);
        }

        // Stare text
        static Hook stare_name;
        auto *widescreen_text_stare_name_sig = chimera.get_signature("widescreen_text_stare_name_sig").data();
        write_code_s(widescreen_text_stare_name_sig, nop_fn);
        write_jmp_call(widescreen_text_stare_name_sig, stare_name, reinterpret_cast<const void *>(on_stare_hud_text_asm), nullptr, false);

        // Fix multiplayer text (Some bullshit included to stop help textboxes with icons completely breaking)
        static Hook hold_f1;
        auto *multiplayer_spawn_timer_hold_f1_for_score_text_call_sig = chimera.get_signature("multiplayer_spawn_timer_hold_f1_for_score_text_call_sig").data() + 14;
        skip_icon_hud_test_draw = chimera.get_signature("multiplayer_spawn_timer_hold_f1_for_score_text_call_sig").data() + 19;
        //write_code_s(multiplayer_spawn_timer_hold_f1_for_score_text_call_sig, nop_fn);

        write_function_override(multiplayer_spawn_timer_hold_f1_for_score_text_call_sig, hold_f1, reinterpret_cast<const void *>(on_hud_text_textbox_esi_asm), &on_hud_text_textbox_esi_inst);
        static Hook is_textbox;
        write_jmp_call(chimera.get_signature("widescreen_menu_text_icon_sig").data() + 9, is_textbox, reinterpret_cast<const void *>(on_draw_textbox_icons_asm), reinterpret_cast<const void *>(on_draw_textbox_icons_asm));

        // Menu text
        static Hook widescreen_menu_text;
        auto *widescreen_menu_text_sig = chimera.get_signature("widescreen_menu_text_sig").data() + 9;
        write_code_s(widescreen_menu_text_sig, nop_fn);
        write_jmp_call(widescreen_menu_text_sig, widescreen_menu_text, reinterpret_cast<const void *>(on_calibration_menu_text_asm), nullptr, false);

        // Text shown when connecting (hardcode to large)
        static Hook connection_text;
        auto *connecting_text_call_sig = chimera.get_signature("connecting_text_call_sig").data() + 9;
        write_code_s(connecting_text_call_sig, nop_fn);
        write_jmp_call(connecting_text_call_sig, connection_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook esrb_text;
        auto *esrb_text_call_sig = chimera.get_signature("esrb_text_call_sig").data() + 9;
        write_code_s(esrb_text_call_sig, nop_fn);
        write_jmp_call(esrb_text_call_sig, esrb_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook hold_to_cancel_text;
        auto *hold_to_cancel_connect_sig = chimera.get_signature("hold_to_cancel_connect_text_call_sig").data() + 9;
        write_code_s(hold_to_cancel_connect_sig, nop_fn);
        write_jmp_call(hold_to_cancel_connect_sig, hold_to_cancel_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook connecting_to_server_text;
        auto *connecting_to_server_text_call_sig = chimera.get_signature("connecting_to_server_text_call_sig").data() + 9;
        write_code_s(connecting_to_server_text_call_sig, nop_fn);
        write_jmp_call(connecting_to_server_text_call_sig, connecting_to_server_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook hosting_server_text;
        auto *hosting_server_text_call_sig = chimera.get_signature("hosting_server_text_call_sig").data() + 9;
        write_code_s(hosting_server_text_call_sig, nop_fn);
        write_jmp_call(hosting_server_text_call_sig, hosting_server_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook hosting_loading_map_text;
        auto *hosting_loading_map_text_call_sig = chimera.get_signature("hosting_loading_map_text_call_sig").data() + 13;
        write_code_s(hosting_loading_map_text_call_sig, nop_fn);
        write_jmp_call(hosting_loading_map_text_call_sig, hosting_loading_map_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        static Hook connection_established_text;
        auto *connection_established_text_call_sig = chimera.get_signature("connection_established_text_call_sig").data() + 13;
        write_code_s(connection_established_text_call_sig, nop_fn);
        write_jmp_call(connection_established_text_call_sig, connection_established_text, reinterpret_cast<const void *>(on_menu_hud_text_unscaled_large_asm), nullptr, false);

        // Postgame carnage report text (hardcode to large)
        static Hook pgcr_text;
        auto *widescreen_text_pgcr_sig = chimera.get_signature("widescreen_text_pgcr_sig").data();
        write_code_s(widescreen_text_pgcr_sig, nop_fn);
        write_jmp_call(widescreen_text_pgcr_sig, pgcr_text, reinterpret_cast<const void *>(on_menu_hud_text_large_asm), nullptr, false);

        // F1 stuff (use scoreboard or small)
        static Hook f1_text;
        bool demo = chimera.feature_present("client_demo");
        auto *widescreen_text_f1_sig = chimera.get_signature(demo ? "widescreen_text_f1_demo_sig" : "widescreen_text_f1_sig").data();
        write_code_s(widescreen_text_f1_sig, nop_fn);
        write_jmp_call(widescreen_text_f1_sig, f1_text, reinterpret_cast<const void *>(on_menu_hud_text_scoreboard_asm), nullptr, false);

        // Server name & IP stuff (hardcode to large)
        static Hook f1_server_name;
        std::byte *server_name_text_call_sig;
        if(chimera.feature_present("client_custom_edition")) {
            server_name_text_call_sig = chimera.get_signature("server_name_text_call_custom_edition_sig").data() + 10;
        }
        else if(demo) {
            server_name_text_call_sig = chimera.get_signature("server_name_text_call_demo_sig").data() + 6;
        }
        else {
            server_name_text_call_sig = chimera.get_signature("server_name_text_call_retail_sig").data() + 6;
        }
        write_code_s(server_name_text_call_sig, nop_fn);
        write_jmp_call(server_name_text_call_sig, f1_server_name, reinterpret_cast<const void *>(on_menu_hud_text_double_scaled_large_asm), nullptr, false);

        static Hook f1_ip;
        auto *server_ip_text_call_sig = chimera.get_signature("server_ip_text_call_sig").data() + 10;
        write_code_s(server_ip_text_call_sig, nop_fn);
        write_jmp_call(server_ip_text_call_sig, f1_ip, reinterpret_cast<const void *>(on_menu_hud_text_double_scaled_large_asm), nullptr, false);

        // Prompt text
        static Hook main_menu_prompt_text;
        auto *main_menu_prompt_text_sig = chimera.get_signature("main_menu_prompt_text_sig").data() + 28;
        write_code_s(main_menu_prompt_text_sig, nop_fn);
        write_jmp_call(main_menu_prompt_text_sig, main_menu_prompt_text, reinterpret_cast<const void *>(on_calibration_menu_prompt_asm), nullptr, false);

        // Cutscene text
        auto *widescreen_text_cutscene_sig = chimera.get_signature("widescreen_text_cutscene_sig").data() + 8;
        redirect_hud_text_call(widescreen_text_cutscene_sig, reinterpret_cast<const void *>(on_cutscene_text_asm), cutscene_text_original);

        // Enter/Cancel buttons
        static Hook main_menu_text_input;
        auto *main_menu_text_input_sig = chimera.get_signature("main_menu_text_input_sig").data() + 24;
        write_code_s(main_menu_text_input_sig, nop_fn);
        write_jmp_call(main_menu_text_input_sig, main_menu_text_input, reinterpret_cast<const void *>(on_calibration_menu_buttons_asm), nullptr, false);

        // Menu text
        static Hook main_menu_text_input_text;
        auto *widescreen_input_text_sig = get_chimera().get_signature("widescreen_input_text_sig").data();
        write_code_s(widescreen_input_text_sig, nop_fn);
        write_jmp_call(widescreen_input_text_sig, main_menu_text_input_text, reinterpret_cast<const void *>(on_menu_hud_text_asm), nullptr, false);

        static Hook widescreen_menu_2_text;
        auto *widescreen_menu_text_2_sig = chimera.get_signature("widescreen_menu_text_2_sig").data();
        write_code_s(widescreen_menu_text_2_sig, nop_fn);
        write_jmp_call(widescreen_menu_text_2_sig, widescreen_menu_2_text, reinterpret_cast<const void *>(on_calibration_menu_text_2_asm), nullptr, false);

        // Make the line spacing use our font instead of the map's font
        static Hook line_spacing_1, line_spacing_2;
        static SigByte nop_flt[6] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
        auto *line_spacing_draw_text_1_sig = chimera.get_signature("line_spacing_draw_text_1_sig").data();
        auto *line_spacing_draw_text_2_sig = chimera.get_signature("line_spacing_draw_text_2_sig").data();
        write_code_s(line_spacing_draw_text_1_sig, nop_flt);
        write_code_s(line_spacing_draw_text_2_sig, nop_flt);
        write_jmp_call(line_spacing_draw_text_1_sig, line_spacing_1, reinterpret_cast<const void *>(hud_text_fmul_with_0_asm), nullptr, false);
        write_jmp_call(line_spacing_draw_text_2_sig, line_spacing_2, reinterpret_cast<const void *>(hud_text_fmul_with_0_asm), nullptr, false);
    }
}
