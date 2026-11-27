// SPDX-License-Identifier: GPL-3.0-only
#include "vector.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include "../event/game_loop.hpp"
#include "../event/map_load.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

namespace Chimera::MainMenuLabels {
    namespace {
        constexpr const char *languages[] = {"de", "en", "es", "fr", "it", "ja", "ko", "zh"};
        // Transcribed from the visible bitmap assets, including their original
        // wording. Dormant widget string references differ for several labels.
        constexpr const wchar_t *captions[8][6] = {
            {L"KAMPAGNE", L"MULTIPLAYER", L"PROFILE", L"EINSTELLUNGEN", L"MITARBEITER", L"BEENDEN"},
            {L"CAMPAIGN", L"MULTIPLAYER", L"PROFILES", L"SETTINGS", L"CREDITS", L"QUIT"},
            {L"CAMPAÑA", L"MULTIJUGADOR", L"PERFILES", L"CONFIGURACIÓN", L"CRÉDITOS", L"SALIDO"},
            {L"CAMPAGNE", L"MULTIJOUEUR", L"PROFILS", L"PARAMÈTRES", L"CRÉDITS", L"QUITTER"},
            {L"CAMPAGNA", L"MULTIGIOCATORE", L"PROFILI", L"IMPOSTAZIONI", L"RICONOSCIMENTI", L"ESCI"},
            {L"CAMPAIGN", L"MULTIPLAYER", L"PROFILES", L"SETTINGS", L"CREDITS", L"QUIT"},
            {L"캠페인", L"멀티 플레이", L"프로필", L"설정", L"제작진", L"끝내기"},
            {L"載入戰役", L"多人連線遊戲", L"玩家資料", L"設定", L"製作群", L"離 開"}
        };
        #include "catalog.inc"
        struct FontChoice { std::wstring family, file; int weight = 400; };
        using Choices = std::array<std::array<FontChoice, 6>, 8>;
        constexpr bool is_menu_header(unsigned label) noexcept {
            return label == 6 || label == 7 || label == 10 || label == 12 || (label >= 14 && label <= 41);
        }
        Choices &choices() {
            static Choices value = [] {
                Choices result;
                for(unsigned language = 0; language < 6; language++) {
                    for(auto &font : result[language]) font = {L"Chupathingy Titles", L"fonts\\ChupathingyTitles-Regular.ttf", FW_NORMAL};
                }
                for(auto &font : result[6]) font = {L"Source Han Sans K", L"fonts\\SourceHanSansK-Bold.otf", FW_BOLD};
                for(auto &font : result[7]) font = {L"Source Han Sans TC", L"fonts\\SourceHanSansTC-Bold.otf", FW_BOLD};
                return result;
            }();
            return value;
        }
        const FontChoice &font_choice_for(unsigned language, unsigned label) {
            // Taiwanese menu headings have thin native strokes. Keep the
            // approved main-six and campaign-action choices independent.
            static const FontChoice traditional_header {L"Noto Sans Mono CJK TC", L"fonts\\NotoSansMonoCJKtc-Regular.otf", FW_NORMAL};
            return language == 7 && is_menu_header(label)
                ? traditional_header : choices()[language][label < 6 ? label : 0];
        }
        std::vector<std::wstring> loaded_files;
        int current_language = -1;
        std::uint64_t generation_attempts = 0;
        struct Bounds {
            int left = 0, top = 0, right = 0, bottom = 0;
            bool valid() const noexcept { return right > left && bottom > top; }
            void add(int x, int y) noexcept {
                if(!valid()) { left = x; top = y; right = x + 1; bottom = y + 1; }
                else { left = std::min(left, x); top = std::min(top, y); right = std::max(right, x + 1); bottom = std::max(bottom, y + 1); }
            }
        };
        struct Reference {
            Bounds core, full;
            std::uint32_t blue = 0;
            unsigned peak_alpha = 0;
        };
        struct Dib {
            HDC dc = nullptr;
            HFONT font = nullptr;
            HBITMAP bitmap = nullptr;
            HGDIOBJ old_font = nullptr, old_bitmap = nullptr;
            std::uint32_t *pixels = nullptr;
            unsigned width = 0, height = 0;
            ~Dib() {
                if(dc && old_font) SelectObject(dc, old_font);
                if(dc && old_bitmap) SelectObject(dc, old_bitmap);
                if(bitmap) DeleteObject(bitmap);
                if(font) DeleteObject(font);
                if(dc) DeleteDC(dc);
            }
        };
        int language_index(const char *language) noexcept {
            if(!language) return -1;
            if(!std::strcmp(language, "jp")) language = "ja";
            if(!std::strcmp(language, "kr")) language = "ko";
            if(!std::strcmp(language, "tw")) language = "zh";
            for(unsigned i = 0; i < std::size(languages); i++) if(!std::strcmp(language, languages[i])) return static_cast<int>(i);
            return -1;
        }
        bool load_private_font(const std::wstring &file) {
            if(file.empty()) return false;
            if(std::find(loaded_files.begin(), loaded_files.end(), file) != loaded_files.end()) return true;
            // Private to this process, exactly like the existing Chimera font
            // loader. No installation or Windows font-directory writes.
            loaded_files.push_back(file);
            if(AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr)) return true;
            loaded_files.pop_back();
            return false;
        }
        void unload_fonts() noexcept {
            for(const auto &file : loaded_files) RemoveFontResourceExW(file.c_str(), FR_PRIVATE, nullptr);
            loaded_files.clear();
        }
        void vector_new_map() noexcept { current_language = -1; }
        bool get_reference(const LabelImageRequest &request, Reference &reference, int language = -1, int selected = -1) {
            const bool highlighted = selected < 0 ? request.frame != 0 : selected != 0;
            const auto &image = request.native;
            for(auto pixel : image.argb) reference.peak_alpha = std::max(reference.peak_alpha, pixel >> 24);
            if(reference.peak_alpha < 32) return false;
            const auto threshold = (reference.peak_alpha + 1) / 2;
            std::map<std::uint32_t, unsigned> colours;
            for(unsigned y = 0; y < image.height; y++) {
                for(unsigned x = 0; x < image.width; x++) {
                    const auto pixel = image.argb[static_cast<std::size_t>(y) * image.width + x];
                    const auto alpha = pixel >> 24;
                    if(!alpha) continue;
                    reference.full.add(static_cast<int>(x), static_cast<int>(y));
                    const auto r = (pixel >> 16) & 255, g = (pixel >> 8) & 255, b = pixel & 255;
                    const bool white = r >= (request.label >= 6 ? 192U : 224U) && g >= 224 && b >= 224;
                    // Header plates contain dark navy glow at high alpha. Alpha
                    // alone measures that glow as part of the letter bodies and
                    // stretches the replacement down into the panel border.
                    // Restrict only newly catalogued labels to the bright blue
                    // chroma; keep all96 approved main-menu images unchanged.
                    const bool blue_body = request.label < 6 || (g >= r + 64 && b >= r + 128 && b > g);
                    if(alpha >= threshold && (highlighted ? white : blue_body)) reference.core.add(static_cast<int>(x), static_cast<int>(y));
                    if(alpha >= threshold && b > g && g > r && b - r >= 96) colours[pixel & 0xFFFFFF]++;
                }
            }
            if(!reference.core.valid() || !reference.full.valid() || colours.empty()) return false;
            const auto modal = std::max_element(colours.begin(), colours.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
            reference.blue = modal->first;
            // The selected French CRÉDITS accent is pale blue after DXT
            // compression, rather than pure white. Include that visible
            // accent in the fitting height so it does not compress the
            // capital-letter bodies into the shorter unaccented box.
            if(language == 3 && request.label == 4 && request.frame == 1) {
                int accented_top = reference.core.top;
                const auto threshold = (reference.peak_alpha + 1) / 2;
                for(int y = reference.full.top; y < reference.core.top; y++) {
                    for(int x = reference.core.left; x < reference.core.right; x++) {
                        const auto pixel = request.native.argb[static_cast<std::size_t>(y) * request.native.width + x];
                        const auto red = (pixel >> 16) & 255, green = (pixel >> 8) & 255, blue = pixel & 255;
                        if((pixel >> 24) >= threshold && red >= 192 && green >= 224 && blue >= 224) accented_top = std::min(accented_top, y);
                    }
                }
                reference.core.top = accented_top;
            }
            return true;
        }
        bool draw_vector(const FontChoice &choice, const wchar_t *caption, Dib &dib, Bounds &ink) {
            if(choice.family.empty() || !load_private_font(choice.file)) return false;
            dib.dc = CreateCompatibleDC(nullptr);
            if(!dib.dc) return false;
            dib.font = CreateFontW(-256, 0, 0, 0, choice.weight, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
                                   ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, choice.family.c_str());
            if(!dib.font) return false;
            dib.old_font = SelectObject(dib.dc, dib.font);
            if(!dib.old_font || dib.old_font == HGDI_ERROR) return false;
            wchar_t actual[LF_FACESIZE] {};
            TEXTMETRICW metrics {};
            if(!GetTextFaceW(dib.dc, LF_FACESIZE, actual) || _wcsicmp(actual, choice.family.c_str()) || !GetTextMetricsW(dib.dc, &metrics) || !(metrics.tmPitchAndFamily & TMPF_VECTOR)) return false;
            const auto length = std::wcslen(caption);
            if(!length || length > 96) return false;
            std::vector<WORD> glyphs(length);
            if(GetGlyphIndicesW(dib.dc, caption, static_cast<int>(length), glyphs.data(), GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || std::find(glyphs.begin(), glyphs.end(), static_cast<WORD>(0xFFFF)) != glyphs.end()) return false;
            SIZE extent {};
            if(!GetTextExtentPoint32W(dib.dc, caption, static_cast<int>(length), &extent) || extent.cx <= 0 || extent.cy <= 0 || extent.cx > 8000 || extent.cy > 1024) return false;
            dib.width = static_cast<unsigned>(extent.cx + 128);
            dib.height = static_cast<unsigned>(extent.cy + 128);
            BITMAPINFO info {};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = static_cast<LONG>(dib.width);
            info.bmiHeader.biHeight = -static_cast<LONG>(dib.height);
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void *bits = nullptr;
            dib.bitmap = CreateDIBSection(dib.dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
            if(!dib.bitmap || !bits) return false;
            dib.pixels = static_cast<std::uint32_t *>(bits);
            dib.old_bitmap = SelectObject(dib.dc, dib.bitmap);
            if(!dib.old_bitmap || dib.old_bitmap == HGDI_ERROR) return false;
            std::memset(dib.pixels, 0, static_cast<std::size_t>(dib.width) * dib.height * 4);
            SetBkColor(dib.dc, RGB(0, 0, 0));
            SetTextColor(dib.dc, RGB(255, 255, 255));
            SetBkMode(dib.dc, OPAQUE);
            SetTextAlign(dib.dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
            if(!TextOutW(dib.dc, 64, 64, caption, static_cast<int>(length))) return false;
            GdiFlush();
            for(unsigned y = 0; y < dib.height; y++) {
                for(unsigned x = 0; x < dib.width; x++) {
                    if((dib.pixels[static_cast<std::size_t>(y) * dib.width + x] & 255) >= 128) ink.add(static_cast<int>(x), static_cast<int>(y));
                }
            }
            // Require padding around the outline: no clipped raster is accepted.
            return ink.valid() && ink.left > 1 && ink.top > 1 && ink.right + 1 < static_cast<int>(dib.width) && ink.bottom + 1 < static_cast<int>(dib.height);
        }
        float sample(const Dib &dib, float x, float y) noexcept {
            const int left = static_cast<int>(std::floor(x)), top = static_cast<int>(std::floor(y));
            const float dx = x - left, dy = y - top;
            auto at = [&dib](int px, int py) {
                if(px < 0 || py < 0 || px >= static_cast<int>(dib.width) || py >= static_cast<int>(dib.height)) return 0.0F;
                return static_cast<float>(dib.pixels[static_cast<std::size_t>(py) * dib.width + px] & 255) / 255.0F;
            };
            return (at(left, top) * (1 - dx) + at(left + 1, top) * dx) * (1 - dy) +
                   (at(left, top + 1) * (1 - dx) + at(left + 1, top + 1) * dx) * dy;
        }
        std::vector<float> fit_mask(const Dib &dib, const Bounds &ink, const Bounds &target,
                                    unsigned width, unsigned height) {
            std::vector<float> mask(static_cast<std::size_t>(width) * height);
            const float sx = static_cast<float>(ink.right - ink.left) / (target.right - target.left);
            const float sy = static_cast<float>(ink.bottom - ink.top) / (target.bottom - target.top);
            // The source is a newly rasterised 256px vector font. Four samples
            // integrate each output pixel when reducing that mask; Halo pixels
            // are never enlarged. Outside the fitted outline the mask is zero.
            const unsigned first_x = static_cast<unsigned>(std::max(0, target.left - 3));
            const unsigned first_y = static_cast<unsigned>(std::max(0, target.top - 3));
            const unsigned last_x = static_cast<unsigned>(std::min(static_cast<int>(width), target.right + 3));
            const unsigned last_y = static_cast<unsigned>(std::min(static_cast<int>(height), target.bottom + 3));
            for(unsigned y = first_y; y < last_y; y++) {
                for(unsigned x = first_x; x < last_x; x++) {
                    const float px = (static_cast<float>(x) + 0.5F - target.left) * sx + ink.left - 0.5F;
                    const float py = (static_cast<float>(y) + 0.5F - target.top) * sy + ink.top - 0.5F;
                    mask[static_cast<std::size_t>(y) * width + x] = 0.25F *
                        (sample(dib, px - sx * 0.25F, py - sy * 0.25F) +
                         sample(dib, px + sx * 0.25F, py - sy * 0.25F) +
                         sample(dib, px - sx * 0.25F, py + sy * 0.25F) +
                         sample(dib, px + sx * 0.25F, py + sy * 0.25F));
                }
            }
            return mask;
        }
        std::vector<float> outside_distance(const std::vector<float> &mask, unsigned width, unsigned height) {
            std::vector<float> distance(mask.size());
            for(std::size_t i = 0; i < mask.size(); i++) distance[i] = mask[i] >= 0.5F ? 0.0F : 100000.0F;
            constexpr float diagonal = 1.41421356237F;
            for(unsigned y = 0; y < height; y++) {
                for(unsigned x = 0; x < width; x++) {
                    const auto i = static_cast<std::size_t>(y) * width + x;
                    auto &d = distance[i];
                    if(x) d = std::min(d, distance[i - 1] + 1);
                    if(y) {
                        d = std::min(d, distance[i - width] + 1);
                        if(x) d = std::min(d, distance[i - width - 1] + diagonal);
                        if(x + 1 < width) d = std::min(d, distance[i - width + 1] + diagonal);
                    }
                }
            }
            for(int y = static_cast<int>(height) - 1; y >= 0; y--) {
                for(int x = static_cast<int>(width) - 1; x >= 0; x--) {
                    const auto i = static_cast<std::size_t>(y) * width + x;
                    auto &d = distance[i];
                    if(x + 1 < static_cast<int>(width)) d = std::min(d, distance[i + 1] + 1);
                    if(y + 1 < static_cast<int>(height)) {
                        d = std::min(d, distance[i + width] + 1);
                        if(x) d = std::min(d, distance[i + width - 1] + diagonal);
                        if(x + 1 < static_cast<int>(width)) d = std::min(d, distance[i + width + 1] + diagonal);
                    }
                }
            }
            return distance;
        }
        std::uint32_t byte(float value) noexcept { return static_cast<std::uint32_t>(std::clamp(value * 255.0F + 0.5F, 0.0F, 255.0F)); }
        bool generate_caption(const LabelImageRequest &request, const char *language, const wchar_t *caption, bool selected, Image &output) noexcept {
            generation_attempts++;
            try {
                if(!caption || !request.native.width || !request.native.height || request.native.width > 2048 || request.native.height > 1024 ||
                   request.native.argb.size() != static_cast<std::size_t>(request.native.width) * request.native.height ||
                   request.target_width > 4096 || request.target_height > 2048 ||
                   (request.target_width != request.native.width * 2 && request.target_width != request.native.width * 4) ||
                   request.target_height * request.native.width != request.target_width * request.native.height) return false;
                const int index = language_index(language);
                if(index < 0) return false;
                const auto &font = font_choice_for(static_cast<unsigned>(index), request.label);
                Reference reference;
                if(!get_reference(request, reference, index, selected ? 1 : 0)) return false;
                Dib dib;
                Bounds ink;
                if(!draw_vector(font, caption, dib, ink)) return false;
                // Preserve the heavier, square-ended Korean title style using
                // a small dilation of the new 256px vector outline before fit.
                // Native Halo pixels, placement and clickable areas are untouched.
                if(index == 6) {
                    constexpr int radius = 4;
                    const int left = std::max(0, ink.left - radius);
                    const int top = std::max(0, ink.top - radius);
                    const int right = std::min(static_cast<int>(dib.width), ink.right + radius);
                    const int bottom = std::min(static_cast<int>(dib.height), ink.bottom + radius);
                    std::vector<unsigned char> horizontal(static_cast<std::size_t>(dib.width) * dib.height);
                    for(int y = top; y < bottom; y++) for(int x = left; x < right; x++) {
                        unsigned maximum = 0;
                        for(int dx = -radius; dx <= radius; dx++) {
                            const int px = x + dx;
                            if(px >= 0 && px < static_cast<int>(dib.width)) maximum = std::max(maximum, dib.pixels[static_cast<std::size_t>(y) * dib.width + px] & 255U);
                        }
                        horizontal[static_cast<std::size_t>(y) * dib.width + x] = static_cast<unsigned char>(maximum);
                    }
                    for(int y = top; y < bottom; y++) for(int x = left; x < right; x++) {
                        unsigned maximum = 0;
                        for(int dy = -radius; dy <= radius; dy++) {
                            const int py = y + dy;
                            if(py >= 0 && py < static_cast<int>(dib.height)) maximum = std::max(maximum, static_cast<unsigned>(horizontal[static_cast<std::size_t>(py) * dib.width + x]));
                        }
                        dib.pixels[static_cast<std::size_t>(y) * dib.width + x] = maximum * 0x010101U;
                    }
                    ink.left = left; ink.top = top; ink.right = right; ink.bottom = bottom;
                }
                const auto scale = static_cast<int>(request.target_width / request.native.width);
                const auto scale_bounds = [scale](Bounds bounds) { return Bounds {bounds.left * scale, bounds.top * scale, bounds.right * scale, bounds.bottom * scale}; };
                const auto target = scale_bounds(reference.core);
                const auto full = scale_bounds(reference.full);
                const auto mask = fit_mask(dib, ink, target, request.target_width, request.target_height);
                std::vector<float> distance;
                if(selected) distance = outside_distance(mask, request.target_width, request.target_height);
                Image rendered;
                rendered.width = request.target_width;
                rendered.height = request.target_height;
                rendered.argb.resize(static_cast<std::size_t>(rendered.width) * rendered.height);
                const float r = static_cast<float>((reference.blue >> 16) & 255) / 255.0F;
                const float g = static_cast<float>((reference.blue >> 8) & 255) / 255.0F;
                const float b = static_cast<float>(reference.blue & 255) / 255.0F;
                const float padding = std::max(1.0F, static_cast<float>((reference.core.left - reference.full.left) + (reference.full.right - reference.core.right) + (reference.core.top - reference.full.top) + (reference.full.bottom - reference.core.bottom)) * 0.25F);
                for(unsigned y = 0; y < rendered.height; y++) {
                    for(unsigned x = 0; x < rendered.width; x++) {
                        const auto i = static_cast<std::size_t>(y) * rendered.width + x;
                        const float coverage = mask[i];
                        if(!selected) {
                            const auto alpha = byte(coverage * reference.peak_alpha / 255.0F);
                            rendered.argb[i] = alpha ? (alpha << 24) | reference.blue : 0;
                            continue;
                        }
                        if(static_cast<int>(x) < full.left || static_cast<int>(x) >= full.right || static_cast<int>(y) < full.top || static_cast<int>(y) >= full.bottom) continue;
                        const float d = std::max(0.0F, distance[i] - 0.5F) * (6.0F / padding) * 0.25F;
                        const float boundary = std::min({x + 0.5F - full.left, full.right - x - 0.5F,
                                                         y + 0.5F - full.top, full.bottom - y - 0.5F});
                        const float fade = std::clamp(boundary / 8.0F, 0.0F, 1.0F);
                        const float edge = fade * fade * (3.0F - 2.0F * fade);
                        const float glow = 0.65F * edge * std::exp(-0.24F * d - 0.034F * d * d);
                        const float alpha = coverage + glow * (1 - coverage);
                        if(alpha <= 0) continue;
                        const float blue_weight = glow * (1 - coverage);
                        rendered.argb[i] = (byte(alpha) << 24) |
                            (byte((coverage + r * blue_weight) / alpha) << 16) |
                            (byte((coverage + g * blue_weight) / alpha) << 8) |
                            byte((coverage + b * blue_weight) / alpha);
                    }
                }
                output = std::move(rendered);
                return true;
            }
            catch(...) { return false; }
        }
        bool generate_for_language(const LabelImageRequest &request, const char *language, Image &output) noexcept {
            if(request.label >= std::size(title_paths) || request.frame >= title_frame_counts[request.label]) return false;
            const auto index = language_index(language);
            if(index < 0) return false;
            const wchar_t *caption = request.label < 6 ? captions[index][request.label] : title_captions[index][request.label][request.frame];
            return generate_caption(request, language, caption, title_selected_states[request.label] && request.frame != 0, output);
        }
        bool generate(const LabelImageRequest &request, Image &output) noexcept {
            if(!vector_language_ready()) return false;
            return generate_for_language(request, languages[current_language], output);
        }
    }
    bool render_vector_label(const LabelImageRequest &request, const char *language, Image &output) noexcept {
        return generate_for_language(request, language, output);
    }
    bool render_vector_caption(const LabelImageRequest &request, const char *language, const wchar_t *caption,
                               bool selected, Image &output) noexcept {
        return generate_caption(request, language, caption, selected, output);
    }
    std::uint64_t vector_generation_attempts() noexcept { return generation_attempts; }
    bool vector_language_ready() noexcept {
        if(current_language >= 0) return true;
        try {
            TextCalibration::widget_bridge_frame();
            current_language = language_index(TextCalibration::loaded_ui_language().c_str());
            return current_language >= 0;
        }
        catch(...) { return false; }
    }
    bool configure_vector_font(const char *language, unsigned label, const wchar_t *family,
                               const wchar_t *private_file, int weight) noexcept {
        try {
            const auto index = language_index(language);
            if(index < 0 || label > 6 || !family || !private_file || weight < 0 || weight > 1000) return false;
            const FontChoice value {family, private_file, weight};
            if(label == 6) for(auto &font : choices()[static_cast<unsigned>(index)]) font = value;
            else choices()[static_cast<unsigned>(index)][label] = value;
            invalidate_images();
            return true;
        }
        catch(...) { return false; }
    }
    void set_up_vector_renderer() noexcept {
        set_image_generator(generate);
        add_map_load_event(vector_new_map, EVENT_PRIORITY_AFTER);
        add_game_exit_event(unload_fonts, EVENT_PRIORITY_AFTER);
    }
}
