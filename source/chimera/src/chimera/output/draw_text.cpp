#include "../diagnostics/perf_trace.hpp"
// SPDX-License-Identifier: GPL-3.0-only

#include <d3d9.h>
#include <d3dx9.h>
#include <wincrypt.h>
#include <variant>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include "../halo_data/tag.hpp"
#include "../halo_data/game_engine.hpp"
#include "../halo_data/map.hpp"
#include "../chimera.hpp"
#include "../config/ini.hpp"
#include "output.hpp"
#include "../signature/hook.hpp"
#include "../signature/signature.hpp"
#include "draw_text.hpp"
#include "../event/frame.hpp"
#include "../event/d3d9_end_scene.hpp"
#include "../event/d3d9_reset.hpp"
#include "../event/map_load.hpp"
#include "../event/game_loop.hpp"
#include "../halo_data/resolution.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../halo_data/hud_fonts.hpp"
#include "../text_calibration/render.hpp"
#include "../text_calibration/native_metrics.hpp"
#include "../text_calibration/reference_layout.hpp"
#include "../text_calibration/validation_cache.hpp"
#include "../halo_data/font.hpp"
#include <tuple>
#include <set>
#include "../text_calibration/runtime.hpp"
#include "../font_categories/font_categories.hpp"
#include "../font_categories/font_policy.hpp"
#include "../settings_panels/runtime.hpp"
#include "../map_loading/map_loading.hpp"
#include "../console/console.hpp"
#include "../font_categories/font_family_matches.hpp"
#include "../font_categories/editor.hpp"
#include "../font_categories/panel_help.hpp"
#include "../font_categories/panel_layout.hpp"
#include "../font_categories/highlight.hpp"
#include "../font_categories/server_columns.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include "error_box.hpp"

namespace Chimera {
    #include "color_codes.hpp"

    static LPD3DXFONT system_font_override = nullptr, console_font_override = nullptr, small_font_override = nullptr, large_font_override = nullptr, smaller_font_override = nullptr, ticker_font_override = nullptr;
    static std::pair<int, int> system_font_shadow, console_font_shadow, small_font_shadow, large_font_shadow, smaller_font_shadow, ticker_font_shadow;
    static std::pair<int, int> system_font_offset, console_font_offset, small_font_offset, large_font_offset, smaller_font_offset, ticker_font_offset;
    static LPDIRECT3DDEVICE9 dev = nullptr;
    namespace {
        struct CategoryMetrics { int height=0;double space=0;std::string face; };
        bool category_font_metrics(LPD3DXFONT font,CategoryMetrics &result,bool include_face=false);
        int category_measure_width(LPD3DXFONT font,const std::wstring &text,bool conservative=false);
        std::wstring category_wide(const std::string &text,UINT page);
        void category_cache_invalidate() noexcept;
        void category_device_reset() noexcept;
        void category_font_map_changed() noexcept;
        bool category_uses_matched_family(int category) noexcept;
        bool category_policy_allows_font(int category,TagID original) noexcept;
        bool category_matches_families() noexcept;
        LPD3DXFONT matched_category_override(int category,TagID original) noexcept;
        LPD3DXFONT matched_explicit_tag_override(TagID original) noexcept;
        void matched_category_offsets(int category,std::pair<int,int> &offset,std::pair<int,int> &shadow) noexcept;
        const char *category_native_tag_path(TagID id) noexcept;

        constexpr const char *category_font_paths[]={"ui\\interstate","ui\\large_ui","ui\\small_ui",
                                                      "ui\\gamespy","ui\\ticker","old tags\\internal system plain"};
        int category_index(GenericFont font) noexcept {
            switch(font) {
                case FONT_SYSTEM:return 0;case FONT_LARGE:return 1;case FONT_SMALL:return 2;
                case FONT_SMALLER:return 3;case FONT_TICKER:return 4;case FONT_CONSOLE:return 5;
            }
            return -1;
        }
        bool category_widescreen_ready() noexcept {
            if(widescreen_fix_enabled())return true;
            const auto resolution=get_resolution();
            return resolution.width/4*3==resolution.height;
        }
    }

    struct CustomFontOverride {
        std::string family;
        TagID tag_id;
        LPD3DXFONT override;
        int weight;
        int scaled_size;
        std::pair<int, int> shadow;
        std::pair<int, int> offset;
    };
    static std::vector<CustomFontOverride> map_custom_overrides;

    static LPD3DXFONT get_override_font(GenericFont font) {
        // Do NOT use these if widescreen fix is disabled unless we're 4:3
        if(!category_widescreen_ready())return nullptr;
        const int category=category_index(font);
        if(!category_policy_allows_font(category,get_generic_font(font)))return nullptr;
        if(category_uses_matched_family(category))return matched_category_override(category,get_generic_font(font));

        switch(font) {
            case GenericFont::FONT_CONSOLE:
                return console_font_override;
            case GenericFont::FONT_SYSTEM:
                return system_font_override;
            case GenericFont::FONT_SMALL:
                return small_font_override;
            case GenericFont::FONT_LARGE:
                return large_font_override;
            case GenericFont::FONT_SMALLER:
                return smaller_font_override;
            case GenericFont::FONT_TICKER:
                return ticker_font_override;
            default:
                std::terminate();
        }
    }

    static LPD3DXFONT get_override_font(const std::variant<TagID, GenericFont> &font, bool *matched = nullptr) {
        if(matched)*matched=false;
        auto *generic = std::get_if<1>(&font);
        if(generic) {
            auto *resource=get_override_font(*generic);
            if(matched && resource)*matched=category_uses_matched_family(category_index(*generic));
            return resource;
        }
        else {
            TagID tag_id = std::get<TagID>(font);
            for(auto &font : map_custom_overrides) {
                if(font.tag_id.whole_id == tag_id.whole_id) {
                    return font.override;
                }
            }
            auto *resource=matched_explicit_tag_override(tag_id);
            if(matched)*matched=resource!=nullptr;
            return resource;
        }
    }

    const TagID &get_generic_font(GenericFont font) noexcept {
        if(font == GenericFont::FONT_SMALLER) {
            auto *tag = get_tag("ui\\gamespy", TagClassInt::TAG_CLASS_FONT);
            if(tag) {
                return tag->id;
            }
            else {
                return get_generic_font(GenericFont::FONT_SMALL);
            }
        }

        if(font == GenericFont::FONT_TICKER) {
            auto *tag = get_tag("ui\\ticker", TagClassInt::TAG_CLASS_FONT);
            if(tag) {
                return tag->id;
            }
            else {
                return get_generic_font(GenericFont::FONT_CONSOLE);
            }
        }

        // Get the globals tag
        auto *globals_tag = get_tag("globals\\globals", TagClassInt::TAG_CLASS_GLOBALS);
        auto *interface_bitmaps = *reinterpret_cast<std::byte **>(globals_tag->data + 0x144);

        // Console font is referenced here
        if(font == GenericFont::FONT_CONSOLE) {
            return *reinterpret_cast<const TagID *>(interface_bitmaps + 0x10 + 0xC);
        }
        // System font
        else if(font == GenericFont::FONT_SYSTEM) {
            return *reinterpret_cast<const TagID *>(interface_bitmaps + 0x00 + 0xC);
        }

        // Get HUD globals which has the remaining two fonts.
        auto *hud_globals = get_tag(*reinterpret_cast<const TagID *>(interface_bitmaps + 0x60 + 0xC));
        if(font == GenericFont::FONT_LARGE) {
            return *reinterpret_cast<const TagID *>(hud_globals->data + 0x48 + 0xC);
        }
        else {
            return *reinterpret_cast<const TagID *>(hud_globals->data + 0x58 + 0xC);
        }
    }

    static const TagID &get_generic_font_if_generic(const std::variant<TagID, GenericFont> &font) noexcept {
        auto *generic = std::get_if<1>(&font);
        if(generic) {
            return get_generic_font(*generic);
        }
        else {
            return std::get<0>(font);
        }
    }

    GenericFont generic_font_from_string(const char *str) noexcept {
        if(std::strcmp(str, "console") == 0) {
            return GenericFont::FONT_CONSOLE;
        }
        else if(std::strcmp(str, "system") == 0) {
            return GenericFont::FONT_SYSTEM;
        }
        else if(std::strcmp(str, "small") == 0) {
            return GenericFont::FONT_SMALL;
        }
        else if(std::strcmp(str, "smaller") == 0) {
            return GenericFont::FONT_SMALLER;
        }
        else if(std::strcmp(str, "large") == 0) {
            return GenericFont::FONT_LARGE;
        }
        else if(std::strcmp(str, "ticker") == 0) {
            return GenericFont::FONT_TICKER;
        }
        return GenericFont::FONT_CONSOLE;
    }

    struct Text {
        // Text to display
        std::variant<std::string, std::wstring> text;

        // X coordinate
        std::int16_t x;

        // Y coordinate
        std::int16_t y;

        // Width of the box
        std::int16_t width;

        // Height of the box
        std::int16_t height;

        // Color of the text
        ColorARGB color;

        // Font to use
        TagID font;

        // Alignment of the font
        FontAlignment alignment;

        // Are we overriding this bad boy?
        LPD3DXFONT override;
        int category=-1;
        const FontCategories::FontSpec *native_menu=nullptr;
        bool match_family=false;
        bool keep_clip_bottom=false;
    };
    namespace {
        bool draw_category_text_now(const Text &text);
        void record_native_highlight(const Text &text) noexcept;
        void draw_native_menu_text(const Text &text) noexcept;
        const FontCategories::FontSpec *native_menu_spec(int category,TagID original) noexcept;
        void record_override_highlight(LPD3DXFONT font, const std::wstring &value, RECT rect,
                                       DWORD flags, const RECT *clip = nullptr) noexcept;
        bool category_highlight_selected(const Text &text) noexcept {
            return text.category >= 0 && text.category == FontCategories::category_editor_highlight_category()
                && text.color.alpha > .01F;
        }
        int highlight_category_for_font(const std::variant<TagID,GenericFont> &font) noexcept {
            if(auto generic=std::get_if<GenericFont>(&font)) {
                return category_index(*generic);
            }
            else if(auto *path=category_native_tag_path(std::get<TagID>(font))) {
                for(int i=0;i<6;++i)if(path==category_font_paths[i])return i;
            }
            return -1;
        }
    }

    template<typename String> struct TextRect {
        String text;
        std::int16_t x;
        std::int16_t y;
        std::int16_t width;
        std::int16_t height;
        FontAlignment align;
    };

    template<typename String> static std::vector<TextRect<String>> handle_formatting(String text, std::int16_t x, std::int16_t y, std::int16_t width, std::int16_t height, FontAlignment align, const std::variant<TagID, GenericFont> &font, int line_height=-1) {
        auto size = text.size();
        std::vector<TextRect<String>> fmt;
        if(size == 0) {
            return fmt;
        }

        std::size_t start = 0;
        auto font_height = line_height < 0 ? font_pixel_height(font) : line_height;
        std::size_t tabs = 0;
        auto original_align = align;
        auto &font_data = get_current_font_data();

        auto original_x = x;
        x += font_data.xy_offset >> 16;

        auto append_thing = [&fmt, &x, &y, &width, &height, &align, &text, &tabs, &start, &font_data](std::size_t end) {
            auto substr_size = end - start;
            if(substr_size == 0) {
                return;
            }
            auto &new_fmt = fmt.emplace_back();
            new_fmt.x = x;
            new_fmt.width = width;

            if(tabs == 0) {
                new_fmt.x = x;
                new_fmt.width = width;
            }
            else {
                // int end_x = font_data.tabs[tabs + 1];
                int start_x = font_data.tabs[tabs];

                new_fmt.x = x + start_x;
                //new_fmt.width = end_x - start_x;

                if(new_fmt.width > width) {
                    new_fmt.width = width;
                }
            }

            new_fmt.y = y;
            new_fmt.height = height;
            new_fmt.text = text.substr(start, substr_size);
            new_fmt.align = align;
        };

        for(std::size_t i = 0; i < size - 1 && height > 0; i++) {
            bool break_it_up = false;
            bool tabbed = text[i] == '\t';

            // Check if we hit an escape character
            if(text[i] == '|' || tabbed) {
                char control_char = text[i+1];
                switch(control_char) {
                    case 'n':
                    case 'r':
                    case 'l':
                    case 'c':
                    case 't':
                        break_it_up = true;
                        break;
                }

                // Are we tabbed from some other meme?
                if(tabbed) {
                    control_char = 't';
                    break_it_up = true;
                }

                // If we did, break it up
                if(break_it_up) {
                    append_thing(i);
                    switch(control_char) {
                        case 'n':
                            tabs = 0;
                            y += font_height;
                            height -= font_height;
                            align = original_align;
                            x = original_x;
                            break;
                        case 'r':
                            tabs = 0;
                            align = FontAlignment::ALIGN_RIGHT;
                            break;
                        case 'l':
                            tabs = 0;
                            align = FontAlignment::ALIGN_LEFT;
                            break;
                        case 'c':
                            tabs = 0;
                            align = FontAlignment::ALIGN_CENTER;
                            break;
                        case 't':
                            align = FontAlignment::ALIGN_LEFT;
                            if(tabs + 1 < sizeof(font_data.tabs) / sizeof(*font_data.tabs)) {
                                tabs++;
                            }
                            break;
                    }

                    // If a |, skip this character too
                    if(text[i] == '|') {
                        i += 1;
                    }
                    start = i + 1;
                }
            }
        }

        append_thing(size);
        return fmt;
    }

    static std::vector<Text> text_list;

    static FontData *font_data;
    FontData &get_current_font_data() noexcept {
        return *font_data;
    }

    extern "C" void display_text(const void *data, std::uint32_t xy, std::uint32_t wh, const void *function_to_use);

    static void *draw_text_8_bit = nullptr;
    static void *draw_text_16_bit = nullptr;

    static void draw_text_now(const Text &text) {
        if(text.native_menu) {
            draw_native_menu_text(text);
            return;
        }
        if(text.override && draw_category_text_now(text))return;
        const bool highlight = category_highlight_selected(text);
        auto old_font_data = *font_data;
        if(text.override) {
            auto res = get_resolution();
            double scale = res.height / 480.0;

            // Figure out shadow
            std::pair<int,int> shadow_offset, offset;
            if(text.match_family) {
                // The legacy renderer may run if the shared D3DX sprite is
                // unavailable. Use the same stock offsets as the normal path.
                matched_category_offsets(text.category,offset,shadow_offset);
            }
            else if(system_font_override == text.override) {
                shadow_offset = system_font_shadow;
                offset = system_font_offset;
            }
            else if(small_font_override == text.override) {
                shadow_offset = small_font_shadow;
                offset = small_font_offset;
            }
            else if(smaller_font_override == text.override) {
                shadow_offset = smaller_font_shadow;
                offset = smaller_font_offset;
            }
            else if(large_font_override == text.override) {
                shadow_offset = large_font_shadow;
                offset = large_font_offset;
            }
            else if(console_font_override == text.override) {
                shadow_offset = console_font_shadow;
                offset = console_font_offset;
            }
            else if(ticker_font_override == text.override) {
                shadow_offset = ticker_font_shadow;
                offset = ticker_font_offset;
            }
            else {
                for(auto &font : map_custom_overrides) {
                    if(font.override == text.override) {
                        shadow_offset = font.shadow;
                        offset = font.offset;
                        break;
                    }
                }
            }

            // Get our rects up
            RECT rect;
            rect.left = (text.x) * scale + offset.first;
            rect.right = (text.width) * scale + offset.first;
            rect.top = (text.y) * scale + offset.second;
            rect.bottom = text.height * scale + (text.keep_clip_bottom ? 0 : offset.second);

            bool draw_shadow = shadow_offset.first != 0 || shadow_offset.second != 0;
            RECT rshadow = rect;
            if(draw_shadow) {
                rshadow.left += shadow_offset.first;
                rshadow.right += shadow_offset.first;
                rshadow.top += shadow_offset.second;
                if(!text.keep_clip_bottom)rshadow.bottom += shadow_offset.second;
            }

            auto align = DT_LEFT;

            // Colors
            D3DCOLOR color = D3DCOLOR_ARGB(
                static_cast<int>(UINT8_MAX * text.color.alpha),
                static_cast<int>(UINT8_MAX * text.color.red),
                static_cast<int>(UINT8_MAX * text.color.green),
                static_cast<int>(UINT8_MAX * text.color.blue)
            );
            D3DCOLOR color_shadow = D3DCOLOR_ARGB(
                static_cast<int>(UINT8_MAX * (text.color.alpha * 0.75)),
                static_cast<int>(UINT8_MAX * (text.color.red * 0.15)),
                static_cast<int>(UINT8_MAX * (text.color.green * 0.15)),
                static_cast<int>(UINT8_MAX * (text.color.blue * 0.15))
            );

            switch(text.alignment) {
                case ALIGN_LEFT:
                    align = DT_LEFT;
                    break;
                case ALIGN_CENTER:
                    align = DT_CENTER;
                    break;
                case ALIGN_RIGHT:
                    align = DT_RIGHT;
                    break;
            }

            auto *u8 = std::get_if<std::string>(&text.text);
            auto *u16 = std::get_if<std::wstring>(&text.text);

            auto *override_font = text.override;

            // Calculate the width of a space for the given override font.
            RECT temp_rect_1{};
            RECT temp_rect_2{};

            std::string space = ("_ _");
            std::string underscore = ("__");
            override_font->DrawText(NULL, space.data(), -1, &temp_rect_1, DT_CALCRECT, 0xFFFFFFFF);
            override_font->DrawText(NULL, underscore.data(), -1, &temp_rect_2, DT_CALCRECT, 0xFFFFFFFF);
            //Small fudge factor because override fonts have different widths compared to the games.
            auto space_width = (temp_rect_1.right - temp_rect_1.left) - (temp_rect_2.right - temp_rect_2.left) + (0.15 * scale);

            if(u8) {
                if(!u8->empty()) {
                    if(align == DT_RIGHT && u8->back() == static_cast<char>(' ')) {
                        // Add the trailing spaces as an offset to the rect struct.
                        auto num_spaces = u8->find_last_not_of(static_cast<char>(' '));
                        rect.right = rect.right - (u8->length() - num_spaces) * space_width;
                        rect.left = rect.left - (u8->length() - num_spaces) * space_width;
                        rshadow.right = rshadow.right - (u8->length() - num_spaces) * space_width;
                        rshadow.left = rshadow.left - (u8->length() - num_spaces) * space_width;
                    }
                    if(draw_shadow) {
                        override_font->DrawText(NULL, u8->data(), -1, &rshadow, align, color_shadow);
                    }
                    const auto drawn = override_font->DrawText(NULL, u8->data(), -1, &rect, align, color);
                    if(drawn > 0 && highlight) {
                        try {
                            record_override_highlight(override_font, category_wide(*u8, CP_ACP), rect, align);
                        } catch(...) {}
                    }
                }
            }
            else if(u16) {
                if(!u16->empty()) {
                    if(align == DT_RIGHT && u16->back() == static_cast<wchar_t>(' ')) {
                        // Add the trailing spaces as an offset to the rect struct.
                        auto num_spaces = u16->find_last_not_of(static_cast<wchar_t>(' '));
                        rect.right = rect.right - (u16->length() - num_spaces) * space_width;
                        rect.left = rect.left - (u16->length() - num_spaces) * space_width;
                        rshadow.right = rshadow.right - (u16->length() - num_spaces) * space_width;
                        rshadow.left = rshadow.left - (u16->length() - num_spaces) * space_width;
                    }
                    if(draw_shadow) {
                        override_font->DrawTextW(NULL, u16->data(), -1, &rshadow, align, color_shadow);
                    }
                    const auto drawn = override_font->DrawTextW(NULL, u16->data(), -1, &rect, align, color);
                    if(drawn > 0 && highlight) record_override_highlight(override_font, *u16, rect, align);
                }
            }
        }
        else {
            if(highlight) record_native_highlight(text);
            font_data->color = text.color;
            font_data->alignment = text.alignment;
            font_data->font = text.font;

            // Depending on if we're using 8-bit or 16-bit, draw stuff
            auto *u8 = std::get_if<std::string>(&text.text);
            auto *u16 = std::get_if<std::wstring>(&text.text);

            if(u8) {
                display_text(u8->data(), text.x * 0x10000 + text.y, text.width * 0x10000 + text.height, draw_text_8_bit);
            }
            else {
                display_text(u16->data(), text.x * 0x10000 + text.y, text.width * 0x10000 + text.height, draw_text_16_bit);
            }
        }
        *font_data = old_font_data;
    }

    // This is called every frame, giving us a chance to add text
    static void on_text() {
        if(text_list.size() == 0) {
            return;
        }

        // TODO: SIGNATURE FOR FONT DATA
        auto old_font_data = *font_data;

        for(auto &text : text_list) {
            draw_text_now(text);
        }

        *font_data = old_font_data;
        text_list.clear();
    }

    static LPD3DXFONT get_d3dx9_resource_for_vector_font(VectorFont *vector_font) {
        LPD3DXFONT d3dx9_font = NULL;
        switch(font_data->style) {
            case 1:
                d3dx9_font = reinterpret_cast<LPD3DXFONT>(vector_font->bold.hardware_format);
                break;
            case 2:
                d3dx9_font = reinterpret_cast<LPD3DXFONT>(vector_font->italic.hardware_format);
                break;
            case 3:
                d3dx9_font = reinterpret_cast<LPD3DXFONT>(vector_font->condensed.hardware_format);
                break;
            case 4:
                d3dx9_font = reinterpret_cast<LPD3DXFONT>(vector_font->underline.hardware_format);
                break;
            default:
                d3dx9_font = reinterpret_cast<LPD3DXFONT>(vector_font->regular.hardware_format);
                break;
        }
        return d3dx9_font;
    }

    std::int16_t font_pixel_height(const std::variant<TagID, GenericFont> &font) noexcept {
        // Find the font
        TagID font_tag = get_generic_font_if_generic(font);
        auto *override_font = get_override_font(font);

        if(override_font) {
            CategoryMetrics metrics;
            if(!category_font_metrics(override_font,metrics))return 0;
            auto res = get_resolution();
            return static_cast<int>((metrics.height * 480 + 240) / res.height);
        }

        auto *tag = get_tag(font_tag);
        std::int16_t height = 0;
        if(tag->primary_class == TAG_CLASS_VECTOR_FONT) {
            VectorFont *tag_data = reinterpret_cast<VectorFont *>(tag->data);
            LPD3DXFONT d3dx9_font = get_d3dx9_resource_for_vector_font(tag_data);
            height = tag_data->font_size;
            if(!d3dx9_font) { 
                return 0; // return 0 if the font is not loaded yet to avoid render the text in the wrong place
            }
        }
        else {
            auto *tag_data = tag->data;
            height = *reinterpret_cast<std::uint16_t *>(tag_data + 0x4) + *reinterpret_cast<std::uint16_t *>(tag_data + 0x6);
        }
        return height;
    }

    template <typename C> static void get_dimensions_template(std::int32_t &width, std::int32_t &height, const C *text) {

    }

    template<typename T> std::int16_t text_pixel_length_t(const T *text, const std::variant<TagID, GenericFont> &font) {
        // Find the font
        TagID font_tag = get_generic_font_if_generic(font);
        auto *tag = get_tag(font_tag);
        LPD3DXFONT override_font = get_override_font(font);

        // Do the buffer thing
        T buffer[1025];
        std::size_t buffer_length = 0;
        for(const T *i = text; *i && buffer_length + 1 < sizeof(buffer) / sizeof(T); i++, buffer_length++) {
            if(*i == '|' && (i[1] == 'n')) {
                buffer[buffer_length] = '\n';
                i++;
            }
            else {
                buffer[buffer_length] = *i;
            }
        }
        buffer[buffer_length] = 0;

        if(tag->primary_class == TAG_CLASS_VECTOR_FONT) {
            VectorFont *vector_font = reinterpret_cast<VectorFont *>(tag->data);
            LPD3DXFONT d3dx9_font = get_d3dx9_resource_for_vector_font(vector_font);
            override_font = d3dx9_font;
            if(!d3dx9_font) { 
                return 0; // the font is not loaded yet
            }
        }

        if(override_font) {
            std::wstring normalized;
            if constexpr(sizeof(T)==sizeof(wchar_t))normalized.assign(reinterpret_cast<const wchar_t *>(buffer));
            else normalized=category_wide(std::string(reinterpret_cast<const char *>(buffer)),CP_ACP);
            if(auto cached=category_measure_width(override_font,normalized);cached>=0)return static_cast<std::int16_t>(std::clamp(cached,0,32767));
            RECT rect{};

            // DrawText automatically strips any trailing spaces before rendering. Since we are
            // calculating the width, we need these. Work around the issue by adding a character at
            // the end of the buffer, then subtracting the width of it from the final result.
            int added_width = 0;
            if (buffer_length > 1 && buffer_length < 1024 && buffer[buffer_length-1] == ' '){
                buffer[buffer_length] = '_';
                buffer[++buffer_length] = 0;

                override_font->DrawText(NULL, "_", -1, &rect, DT_CALCRECT, 0xFFFFFFFF);
                added_width = rect.right - rect.left;
            }

            if(sizeof(T) == sizeof(char)) {
                override_font->DrawText(NULL, reinterpret_cast<const char *>(buffer), -1, &rect, DT_CALCRECT, 0xFFFFFFFF);
            }
            else {
                override_font->DrawTextW(NULL, reinterpret_cast<const wchar_t *>(buffer), -1, &rect, DT_CALCRECT, 0xFFFFFFFF);
            }

            auto res = get_resolution();
            return static_cast<int>((rect.right - rect.left - added_width) * 480 + 240) / res.height;
        }

        struct Character {
            std::uint16_t character;
            std::uint16_t character_width;
            char i_stopped_caring[16];
        };
        static_assert(sizeof(Character) == 0x14);

        // If it's not loaded, don't care
        if(tag->indexed && reinterpret_cast<std::uintptr_t>(tag->data) < 65536) {
            return 0;
        }
        std::int16_t length = 0;

        auto tag_chars_count = *reinterpret_cast<std::uint32_t *>(tag->data + 0x7C);
        auto *tag_chars = *reinterpret_cast<Character **>(tag->data + 0x7C + 4);

        while(*text != 0) {
            auto old_length = length;

            int char_length = 0;
            for(std::size_t i = 0; i < tag_chars_count; i++) {
                bool same = false;
                if(sizeof(T) == 1) {
                    same = *reinterpret_cast<const std::uint8_t *>(text) == tag_chars[i].character;
                }
                else {
                    same = *text == tag_chars[i].character;
                }
                if(same) {
                    char_length = tag_chars[i].character_width;
                    break;
                }
            }

            if(char_length > 0) {
                length += char_length;

                // If overflow, no point continuing.
                if(old_length > length) {
                    return old_length;
                }
            }

            text++;
        }

        return length;
    }

    std::int16_t text_pixel_length(const char *text, const std::variant<TagID, GenericFont> &font) noexcept {
        return text_pixel_length_t(text, font);
    }

    std::int16_t text_pixel_length(const wchar_t *text, const std::variant<TagID, GenericFont> &font) noexcept {
        return text_pixel_length_t(text, font);
    }

    // Internal per-menu-draw calibration; original apply_text remains unchanged.
    #include "../text_calibration/native_font.inc"
    #include "../text_calibration/render.inc"
    #include "category_font_bridge.inc"
    #include "../font_categories/font_policy_runtime.inc"

    float widescreen_width_480p = 640.0;

    void apply_text(std::variant<std::string, std::wstring> text, std::int16_t x, std::int16_t y, std::int16_t width, std::int16_t height, const ColorARGB &color, const std::variant<TagID, GenericFont> &font, FontAlignment alignment, TextAnchor anchor, bool immediate, std::uint32_t native_menu_tag) noexcept {
        // Find the font
        TagID font_tag = get_generic_font_if_generic(font);

        // Adjust the coordinates based on the given anchor
        switch(anchor) {
            case TextAnchor::ANCHOR_TOP_LEFT:
                break;
            case TextAnchor::ANCHOR_TOP_RIGHT:
                x = static_cast<std::int16_t>(widescreen_width_480p - x);
                break;
            case TextAnchor::ANCHOR_BOTTOM_RIGHT:
                x = static_cast<std::int16_t>(widescreen_width_480p - x);
                y = static_cast<std::int16_t>(480 - y);
                break;
            case TextAnchor::ANCHOR_BOTTOM_LEFT:
                y = static_cast<std::int16_t>(480 - y);
                break;
            case TextAnchor::ANCHOR_CENTER:
                y += 240;
                x += static_cast<std::int16_t>(widescreen_width_480p / 2.0f);
                break;
        }

        auto *u8 = std::get_if<0>(&text);
        auto *u16 = std::get_if<1>(&text);
        const auto highlight=FontCategories::category_editor_highlight_category();
        const bool menu=immediate && native_menu_tag!=UINT32_MAX && u16;
        const int category=menu || highlight>=0 || category_matches_families()?highlight_category_for_font(font):-1;
        TagID original_menu_font;
        original_menu_font.whole_id=native_menu_tag;
        const bool native_protected=menu && !category_policy_allows_font(category,original_menu_font);
        auto actual_font=font;
        if(native_protected) {font_tag=original_menu_font;actual_font=original_menu_font;}
        const auto *native=menu?native_menu_spec(category,original_menu_font):nullptr;
        const bool matched_menu=menu && !native_protected && category_widescreen_ready() && category_uses_matched_family(category) &&
                                std::holds_alternative<GenericFont>(font);
        bool matched=false;
        auto *override_font=native_protected?nullptr:matched_menu?matched_category_override(category,original_menu_font):get_override_font(actual_font,&matched);
        if(matched_menu)matched=override_font!=nullptr;
        const bool keep_clip_bottom=matched_menu && matched && category==category_index(FONT_TICKER) &&
                                    matched_menu_keeps_clip_bottom(original_menu_font);
        int line_height=native_protected?font_pixel_height(original_menu_font):-1;
        if(matched_menu) {
            font_tag=original_menu_font;
            if(override_font) {
                CategoryMetrics metrics;
                if(category_font_metrics(override_font,metrics) && get_resolution().height)
                    line_height=(metrics.height*480+240)/get_resolution().height;
            }
            else line_height=font_pixel_height(original_menu_font);
        }
        if(menu && category==highlight && category>=0 && color.alpha>.01F)
            if(const auto *path=category_native_tag_path(original_menu_font))
                FontCategories::category_editor_record_native_font(path);

        #define handle_formatting_call(what) handle_formatting(*what, x, y, width, height, alignment, actual_font, line_height)

        if(u8) {
            for(auto &i : handle_formatting_call(u8)) {
                auto text = Text { i.text, i.x, i.y, static_cast<std::int16_t>(i.x + i.width), static_cast<std::int16_t>(i.y + i.height), color, font_tag, i.align, override_font, category, nullptr, matched };
                if(immediate) {
                    draw_text_now(text);
                }
                else {
                    text_list.emplace_back(text);
                }
            }
        }

        if(u16) {
            for(auto &i : handle_formatting_call(u16)) {
                auto text = Text { i.text, i.x, i.y, static_cast<std::int16_t>(i.x + i.width), static_cast<std::int16_t>(i.y + i.height), color,
                                   native?original_menu_font:font_tag, i.align, override_font, category, native, matched, keep_clip_bottom };
                if(immediate) {
                    draw_text_now(text);
                }
                else {
                    text_list.emplace_back(text);
                }
            }
        }

        #undef handle_formatting_call
    }

    template<class T> static void apply_text_quake_colors_t(T text, std::int16_t x, std::int16_t y, std::int16_t width, std::int16_t height, const ColorARGB &color, const std::variant<TagID, GenericFont> &font, TextAnchor anchor, bool immediate) {
        std::vector<std::tuple<char,T>> segments;

        // Find the font
        TagID font_tag = get_generic_font_if_generic(font);
        bool matched=false;
        LPD3DXFONT override = get_override_font(font,&matched);

        // Adjust the base coordinates based on the given anchor
        switch(anchor) {
            case TextAnchor::ANCHOR_TOP_LEFT:
                break;
            case TextAnchor::ANCHOR_TOP_RIGHT:
                x = static_cast<std::int16_t>(widescreen_width_480p - x);
                break;
            case TextAnchor::ANCHOR_BOTTOM_RIGHT:
                x = static_cast<std::int16_t>(widescreen_width_480p - x);
                y = static_cast<std::int16_t>(480 - y);
                break;
            case TextAnchor::ANCHOR_BOTTOM_LEFT:
                y = static_cast<std::int16_t>(480 - y);
                break;
            case TextAnchor::ANCHOR_CENTER:
                y += 240;
                x += static_cast<std::int16_t>(widescreen_width_480p / 2.0f);
                break;
        }

        const auto *text_data = text.data();
        const auto *segment_start_position = text.data();
        bool last_char_was_caret = false;
        int current_color = 8;

        while(*text_data != 0) {
            // Check if this is a color code
            if(last_char_was_caret) {
                // Replace ^^ with ^ so ^ can be used in messages
                if(*text_data == '^') {
                    std::size_t length = text_data - text.data();
                    for(std::size_t i = length - 1; i < text.size(); i++) {
                        text[i] = text[i + 1];
                    }

                    last_char_was_caret = false;
                    continue;
                }

                const auto *last_char = text_data - 1;
                std::size_t length = last_char - segment_start_position;

                // If we do have a string, add it.
                if(length > 0) {
                    std::vector<typename T::value_type> substring(length + 1);
                    for(std::size_t i = 0; i < length; i++) {
                        substring[i] = segment_start_position[i];
                    }
                    substring[length] = 0;
                    segments.emplace_back(std::make_tuple(current_color, substring.data()));
                }

                // Record current color
                current_color = *text_data;
                segment_start_position = text_data + 1;

                last_char_was_caret = false;
            }
            else if(*text_data == '^') {
                last_char_was_caret = true;
            }

            text_data++;
        }

        // Add this last segment
        segments.push_back(std::make_tuple(current_color, T(segment_start_position)));

        for(auto &segment : segments) {
            auto color_int = std::get<char>(segment);
            auto &string = std::get<T>(segment);

            std::int16_t old_x = x;

            // Figure out what color is needed
            ColorARGB chosen_color = color;
            color_for_code(color_int, chosen_color);

            // Add the color to the list
            const int category=FontCategories::category_editor_highlight_category()>=0 || category_matches_families()?highlight_category_for_font(font):-1;
            Text text = Text { string, x, y, static_cast<std::int16_t>(x + width), static_cast<std::int16_t>(y + height), chosen_color, font_tag, FontAlignment::ALIGN_LEFT, override, category, nullptr, matched };
            if(immediate) {
                draw_text_now(text);
            }
            else {
                text_list.emplace_back(text);
            }

            // Offset, giving up if we're overflowing or exceed y
            x += text_pixel_length(string.data(), font);
            if(old_x > x) {
                break;
            }
        }
    }

    void apply_text_quake_colors(std::wstring text, std::int16_t x, std::int16_t y, std::int16_t width, std::int16_t height, const ColorARGB &color, const std::variant<TagID, GenericFont> &font, TextAnchor anchor, bool immediate) noexcept {
        for(auto &i : handle_formatting(text, x, y, width, height, FontAlignment::ALIGN_LEFT, font)) {
            apply_text_quake_colors_t(i.text, i.x, i.y, i.width, i.height, color, font, anchor, immediate);
        }
    }

    void apply_text_quake_colors(std::string text, std::int16_t x, std::int16_t y, std::int16_t width, std::int16_t height, const ColorARGB &color, const std::variant<TagID, GenericFont> &font, TextAnchor anchor, bool immediate) noexcept {
        for(auto &i : handle_formatting(text, x, y, width, height, FontAlignment::ALIGN_LEFT, font)) {
            apply_text_quake_colors_t(i.text, i.x, i.y, i.width, i.height, color, font, anchor, immediate);
        }
    }

    void override_custom_font(TagID font_tag, std::string family, int size, int weight, std::pair<int, int> offset, std::pair<int, int> shadow) {
        auto *tag = get_tag(font_tag);
        if(!tag) {
            throw std::runtime_error("invalid font tag");
        }

        // Check if font override exists
        for(std::size_t i = 0; i < map_custom_overrides.size(); i++) {
            if(map_custom_overrides[i].tag_id.whole_id == font_tag.whole_id) {
                throw std::runtime_error("font already overrode");
            }
        }

        auto scale = get_resolution().height / 480.0;
        int scaled_size = size * scale;
        int shadow_x = shadow.first * (scale / 2);
        int shadow_y = shadow.second * (scale / 2);
        int offset_x = offset.first * (scale / 2);
        int offset_y = offset.second * (scale / 2);
        auto &font = map_custom_overrides.emplace_back(CustomFontOverride{family, font_tag, nullptr, weight, scaled_size, std::make_pair(shadow_x, shadow_y), std::make_pair(offset_x, offset_y)});

        if(dev) {
            D3DXCreateFontA(dev, font.scaled_size, 0, font.weight, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, font.family.c_str(), &font.override);

            for(auto &text : text_list) {
                if(font.tag_id == text.font) {
                    text.override = font.override;
                }
            }
        }
    }

    void clear_custom_font_overrides() noexcept {
        category_cache_invalidate();
        clear_calibration_fonts();
        if(dev) {
            for(auto &font : map_custom_overrides) {
                for(auto &text : text_list) {
                    if(font.tag_id == text.font) {
                        text.override = NULL;
                    }
                }
                font.override->Release();
            }
        }
        map_custom_overrides.clear();
    }

    extern "C" {
        const void *draw_text_8_bit_original;
        const void *draw_text_16_bit_original;
    }

    static void on_add_scene(LPDIRECT3DDEVICE9 device) noexcept {
        if(!dev) {
            dev = device;

            // Reload custom font overrides
            for(auto &font : map_custom_overrides) {
                D3DXCreateFontA(dev, font.scaled_size, 0, font.weight, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, font.family.c_str(), &font.override);
            }
        }
        refresh_category_fonts_at_frame();
    }

    static void on_reset(LPDIRECT3DDEVICE9, D3DPRESENT_PARAMETERS *) {
        clear_calibration_fonts();
        category_device_reset();text_list.clear();
        text_list.clear();
        if(small_font_override) {
            small_font_override->Release();
            small_font_override = nullptr;
        }
        if(large_font_override) {
            large_font_override->Release();
            large_font_override = nullptr;
        }
        if(console_font_override) {
            console_font_override->Release();
            console_font_override = nullptr;
        }
        if(system_font_override) {
            system_font_override->Release();
            system_font_override = nullptr;
        }
        if(smaller_font_override) {
            smaller_font_override->Release();
            smaller_font_override = nullptr;
        }
        if(ticker_font_override) {
            ticker_font_override->Release();
            ticker_font_override = nullptr;
        }
        for(auto &font : map_custom_overrides) {
            font.override->Release();
            font.override = nullptr;
        }
        dev = nullptr;
    }

    extern "C" {
        HRESULT (FAR WINAPI * D3DXCreateFontFN)(LPDIRECT3DDEVICE9, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD, LPCTSTR, LPD3DXFONT) = 0;

        __stdcall HRESULT D3DXCreateFontA(LPDIRECT3DDEVICE9 a, INT b, UINT c, UINT d, UINT e, BOOL f, DWORD g, DWORD h, DWORD i, DWORD j, LPCTSTR k, LPD3DXFONT l) {
            return D3DXCreateFontFN(a,b,c,d,e,f,g,h,i,j,k,l);
        }
    }

    void setup_text_hook() noexcept {
        static Hook hook;
        auto *text_hook_addr = get_chimera().get_signature("text_hook_sig").data();
        write_jmp_call(reinterpret_cast<void *>(text_hook_addr), hook, reinterpret_cast<const void *>(on_text));
        add_frame_event(+[] { text_list.clear(); }); // unary+ on lamba with no captures decays to a function pointer
        draw_text_8_bit = get_chimera().get_signature("draw_8_bit_text_sig").data();
        draw_text_16_bit = get_chimera().get_signature("draw_16_bit_text_sig").data();
        font_data = *reinterpret_cast<FontData **>(get_chimera().get_signature("text_font_data_sig").data() + 13);

        auto *chimera_ini = get_chimera().get_ini();
        // Keep the font backend available for live master/category toggles.
        if(chimera_ini) {
            // First load d3dx9_43.dll
            auto *d3dx9_43 = GetModuleHandle("d3dx9_43.dll");
            if(!d3dx9_43) {
                d3dx9_43 = LoadLibrary("d3dx9_43.dll");
            }

            // Okay, did we do that? Let's set this value and initialize things.
            if(d3dx9_43) {
                D3DXCreateFontFN = reinterpret_cast<decltype(D3DXCreateFontFN)>(reinterpret_cast<std::uint32_t>(GetProcAddress(d3dx9_43, "D3DXCreateFontA")));

                auto fonts_dir = std::filesystem::path("fonts");
                if(std::filesystem::is_directory(fonts_dir)) {
                    try {
                        for(auto &f : std::filesystem::directory_iterator(fonts_dir)) {
                            if(!f.is_regular_file() || (f.path().extension().string() != ".otf" && f.path().extension().string() != ".ttf" && f.path().extension().string() != ".ttc")) {
                                continue;
                            }

                            std::printf("Loading font %s...", f.path().string().c_str());
                            std::fflush(stdout);
                            if(AddFontResourceEx(f.path().string().c_str(), FR_PRIVATE, 0)) {
                                std::printf("done\n");
                            }
                            else {
                                std::printf("FAILED\n");
                                char error_message[256 + MAX_PATH];
                                std::snprintf(error_message, sizeof(error_message), "Failed to load %s.\nMake sure this is a valid font.", f.path().string().c_str());
                                show_error_box("Font error", error_message);
                                std::exit(EXIT_FAILURE);
                            }
                        }
                    }
                    catch(std::exception &e) {
                        show_error_box("Font error", "Failed to iterate through font directory.");
                        std::exit(EXIT_FAILURE);
                    }
                }

                add_d3d9_end_scene_event(on_add_scene);
                add_d3d9_reset_event(on_reset);
                add_map_load_event(category_font_map_changed, EVENT_PRIORITY_BEFORE);
                add_map_load_event(clear_custom_font_overrides, EVENT_PRIORITY_BEFORE);

                // Hell yes
                const auto original_widescreen=get_widescreen_fix();
                initialize_hud_text();
                if(!chimera_ini->get_value_bool("font_override.enabled").value_or(false))set_widescreen_fix(original_widescreen);
                add_game_exit_event(clear_calibration_fonts, EVENT_PRIORITY_BEFORE);
                FontCategories::initialize_font_categories();
            }
        }
    }

    extern "C" void scale_halo_drawn_text(std::uint8_t *) noexcept {
    }

    extern "C" void unscale_halo_drawn_text() noexcept {
    }
}
