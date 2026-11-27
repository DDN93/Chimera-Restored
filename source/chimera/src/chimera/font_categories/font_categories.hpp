// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "model.hpp"
#include <array>
#include <string>

namespace Chimera::FontCategories {
    struct EffectiveConfig {
        bool enabled=true;
        std::array<FontSpec,6> fonts{};
        std::array<std::string,6> actual_faces{};
        std::string language="unknown",aspect="unknown",preset_name,status;
        bool preset_verified=false;
    };

    void initialize_font_categories() noexcept;
    const Config &saved_config() noexcept;
    const EffectiveConfig &effective_config() noexcept;
    bool preview_config(const Config &config,std::string &error) noexcept;
    bool save_config(const Config &config,std::string &error) noexcept;
    bool reload_config(std::string &error) noexcept;
    void cancel_preview() noexcept;
    bool category_editor_safe() noexcept;
    bool category_editor_owns_input() noexcept;
    // Renderer feedback after a safe-frame transactional resource refresh.
    void category_font_runtime_status(const std::string &status) noexcept;
    void category_font_actual_faces(const std::array<std::string,6> &faces) noexcept;
}
