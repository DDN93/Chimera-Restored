// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace Chimera::SettingsPanels {
    inline constexpr int focus_min_duration_ms = 2500;
    inline constexpr int focus_max_duration_ms = 10000;
    inline constexpr int focus_min_speed_percent = 10;
    inline constexpr int focus_max_speed_percent = 95;

    struct FocusSettings {
        bool enabled = false;
        int key = 0;
        int duration_ms = focus_min_duration_ms;
        int speed_percent = 75;
        bool audio = true;
        bool vignette = true;
        bool world_audio = false;
        bool operator==(const FocusSettings &) const = default;
    };

    // Win32 virtual keys, kept here without windows.h for host tests.
    constexpr bool focus_modifier_key(int key) noexcept {
        return key == 0x10 || key == 0x11 || (key >= 0xA0 && key <= 0xA3);
    }

    constexpr bool focus_modifier_alias(int binding, int key) noexcept {
        if(binding == key) return true;
        if(binding == 0x10) return key == 0xA0 || key == 0xA1;
        if(binding == 0x11) return key == 0xA2 || key == 0xA3;
        return (key == 0x10 && (binding == 0xA0 || binding == 0xA1)) ||
               (key == 0x11 && (binding == 0xA2 || binding == 0xA3));
    }

    // Escape, F1–F4, F10, Alt and system keys are reserved.
    constexpr bool valid_focus_key(int key) noexcept {
        return focus_modifier_key(key) ||
               (key >= 0x30 && key <= 0x39) || (key >= 0x41 && key <= 0x5A) ||
               (key >= 0x74 && key <= 0x87 && key != 0x79) ||
               (key >= 0x60 && key <= 0x6F) || (key >= 0x20 && key <= 0x28) ||
               key == 0x09 || key == 0x0D || key == 0x2D || key == 0x2E ||
               (key >= 0xBA && key <= 0xC0) || (key >= 0xDB && key <= 0xDF) || key == 0xE2;
    }

    constexpr bool valid_focus_settings(const FocusSettings &settings) noexcept {
        return (settings.key == 0 || valid_focus_key(settings.key)) &&
            settings.duration_ms >= focus_min_duration_ms && settings.duration_ms <= focus_max_duration_ms &&
            settings.speed_percent >= focus_min_speed_percent && settings.speed_percent <= focus_max_speed_percent;
    }

    bool parse_focus(std::string_view raw, FocusSettings &out, std::string &error);
    bool patch_focus(std::string_view raw, const FocusSettings &settings, std::string &out, std::string &error);

    inline constexpr double focus_full_recharge_ms = 20000;

    struct FocusCharge {
        double remaining_ms = focus_min_duration_ms;
        int capacity_ms = focus_min_duration_ms;
        std::uint64_t last_ms = 0;
        bool running = false;
        bool released = false;
        bool sampled = false;

        void set_capacity(int duration_ms) noexcept {
            // Changing the duration changes the size of the reserve, preserving
            // the filled proportion so that rebinding or editing cannot refill it.
            remaining_ms = std::clamp(remaining_ms / capacity_ms * duration_ms,
                                      0.0, static_cast<double>(duration_ms));
            capacity_ms = duration_ms;
        }

        void freeze() noexcept {
            running = false;
            released = false;
            sampled = false;
        }

        void advance(std::uint64_t now) noexcept {
            if(sampled && now >= last_ms) {
                const double elapsed = static_cast<double>(now - last_ms);
                if(running) {
                    remaining_ms = std::max(0.0, remaining_ms - elapsed);
                    if(remaining_ms == 0) running = false;
                }
                else {
                    remaining_ms = std::min(static_cast<double>(capacity_ms),
                        remaining_ms + elapsed * capacity_ms / focus_full_recharge_ms);
                }
            }
            last_ms = now;
            sampled = true;
        }

        bool pressed(bool down) noexcept {
            const bool edge = released && down;
            released = !down;
            return edge;
        }
    };
}
