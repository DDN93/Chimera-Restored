// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_TEXT_CALIBRATION_CORE_HPP
#define CHIMERA_TEXT_CALIBRATION_CORE_HPP

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Chimera::TextCalibration {
    // Coordinates and metrics use Halo's 480-high virtual coordinate system.
    struct Rect { double left = 0, top = 0, right = 0, bottom = 0; };
    struct Metrics { double width = 0, ascent = 0, descent = 0, external_leading = 0; };
    struct Adjustment {
        double dx = 0, dy = 0, size_scale = 1;
        int weight = 0; // 0 inherits the existing font; otherwise 100..900.
        std::string family; // Empty inherits the existing font.
        bool manual = false;
        // v2: independent overrides; a changed X must not disable automatic Y/fit.
        std::uint32_t mask = 0;
        double widget_dx=0, widget_dy=0, widget_dw=0, widget_dh=0;
        int horizontal = -1, vertical = -1; // inherit / left, right, center; top, bottom, center
        std::string language, menu, widget;
        // v3 role metadata. v2 profiles retain their original size semantics.
        std::string role;
        bool native_scale=false;
    };
    enum Override : std::uint32_t { X=1, Y=2, SIZE=4, WEIGHT=8, FAMILY=16, HORIZONTAL=32, VERTICAL=64, WIDGET_X=128, WIDGET_Y=256, WIDGET_W=512, WIDGET_H=1024 };
    struct Layout {
        Rect text;
        double baseline = 0;
        bool automatic_applied = false;
        bool fit = false;
    };
    enum class Alignment { left, right, center };

    // Only credible, bounded, centered single-line rectangles receive auto
    // centering. The caller must reject multiline/formatting before calling.
    // Manual dx/dy are applied last. Legacy INI offsets remain in the result
    // unless automatic centering was confidently applied to this one element.
    Layout layout(Rect container, Metrics metrics, Alignment align, bool automatic,
                  const Adjustment &adjustment, double legacy_dx = 0, double legacy_dy = 0) noexcept;
    bool plain_single_line(const std::wstring &text) noexcept;
    std::string stable_key(const std::string &context, const std::wstring &text,
                           Rect original_bounds, const std::string &font_identity, int source);
    std::string aspect_bucket(unsigned width, unsigned height);
    std::string language_for_ui_crc(std::uint32_t crc);

    struct Settings {
        bool enabled = true;
        bool automatic = true;
        std::string language = "auto";
        std::vector<std::string> font_families = {"Interstate-Bold", "Arial", "Tahoma", "Verdana", "Meiryo", "Yu Gothic", "MS Gothic", "Malgun Gothic", "Gulim", "Microsoft JhengHei", "PMingLiU", "Noto Sans CJK JP", "Noto Sans CJK KR", "Noto Sans CJK TC"};
    };
    struct ProfileStore {
        Settings settings;
        std::map<std::string, Adjustment> profiles;
        // Missing file succeeds without changes. Bad input fails without any
        // changes. The caller retains its working/saved copies for Cancel.
        bool load(const std::filesystem::path &path, std::string &error);
        // Write bounded data to a sibling temporary file, then atomic replace.
        // Never reads/writes chimera.ini. Existing profile survives any failure.
        bool save(const std::filesystem::path &path, std::string &error) const;
    };
    bool parse_profiles(const std::string &input, ProfileStore &out, std::string &error);
    std::string serialize_profiles(const ProfileStore &store, std::string &error);
}

#endif
