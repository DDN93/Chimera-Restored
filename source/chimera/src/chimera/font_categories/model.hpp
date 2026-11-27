// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_FONT_CATEGORIES_MODEL_HPP
#define CHIMERA_FONT_CATEGORIES_MODEL_HPP

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace Chimera::FontCategories {
    // Deliberately independent of GenericFont's historical enum order.
    enum class Category { System, Large, Small, Smaller, Ticker, Console, Count };
    enum class Mode { Automatic, Manual };
    inline constexpr std::size_t category_count = static_cast<std::size_t>(Category::Count);

    struct FontSpec {
        bool enabled = true;
        int size = 12;
        int width = 0; // 0: GDI chooses the natural average character width.
        int weight = 400;
        int offset_x = 0, offset_y = 0;
        int shadow_x = 2, shadow_y = 2;
        std::string family = "Arial"; // UTF-8, not the process ANSI code page.
        bool native_menu = false;
        int native_size = 100, native_width = 0; // Percent. Width 0 follows size.
        int native_offset_x = 0, native_offset_y = 0; // Same units as legacy offsets.
        bool match_family = false;
        bool operator==(const FontSpec &) const = default;
    };
    struct Config {
        bool enabled = true;
        Mode mode = Mode::Manual; // Existing stock INIs opt into Auto explicitly.
        std::array<FontSpec, category_count> manual;
        bool initialized = false; // Persisted one-time language setup; never infer from font differences.
        bool operator==(const Config &) const = default;
    };

    const char *category_name(Category category) noexcept;
    const char *category_key(Category category) noexcept;
    bool validate_spec(const FontSpec &spec, std::string &error);
    bool validate_config(const Config &config, std::string &error);

    // Missing stock enable flags retain the stock reader's false defaults.
    // Failure never changes config. Warnings explain aliases/conflicts.
    bool parse_config(std::string_view raw, Config &config, std::string &error,
                      std::vector<std::string> &warnings);
    // Pure bounded text patch: never opens files or changes unrelated sections.
    // Retired alias lines remain comments; canonical keys are written once.
    bool patch_config(std::string_view raw, const Config &config,
                      std::string &output, std::string &error);

    struct PresetResolution {
        Config config;
        bool found = false;
        bool original_reference = false;
        bool reference_authenticated = false;
        bool visually_verified = false;
        std::string language, aspect, source, status;
    };
    PresetResolution resolve_preset(std::string_view language, std::string_view aspect,
                                    const Config &manual_baseline);
    // Materialize the visible preset for editing/saving; Manual stays exact.
    Config editable_config(const Config &current, std::string_view language,
                           std::string_view aspect);
    bool first_run_config(const Config &current, std::string_view language,
                          std::string_view aspect, Config &result);
}
#endif
