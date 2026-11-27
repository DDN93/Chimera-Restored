// SPDX-License-Identifier: GPL-3.0-only
// Included in SettingsPanels alongside the existing game-speed controls.
namespace {
    FocusSettings focus_config;
    FocusCharge focus_charge;
    bool focus_speed_owned = false;
    bool focus_meter_visible = false;
    float focus_previous_speed = 1.0F;
    float focus_applied_speed = 1.0F;
    ULONGLONG focus_next_restore_attempt = 0;
    bool focus_feedback_active = false;
    ULONGLONG focus_feedback_changed = 0;
    float focus_vignette_at_release = 0;
    bool focus_audio_armed = false;
    bool focus_audio_cancel_pending = false;
    bool focus_mixer_armed = false;
    bool focus_modifier_pending = false;

    bool focus_speed_matches(float current) noexcept {
        return std::fabs(current - focus_applied_speed) < .001F;
    }

    float fade_fraction(ULONGLONG elapsed, float duration) noexcept {
        const float fraction = std::min(static_cast<float>(elapsed) / duration, 1.0F);
        return fraction * fraction * (3.0F - 2.0F * fraction);
    }

    float focus_vignette_at(ULONGLONG now) noexcept {
        const auto elapsed = now >= focus_feedback_changed ? now - focus_feedback_changed : 0;
        if(!focus_feedback_active) {
            return focus_vignette_at_release * (1.0F - fade_fraction(elapsed, 240.0F));
        }
        if(elapsed < 90) return fade_fraction(elapsed, 90.0F);
        return 1.0F - 0.72F * fade_fraction(elapsed - 90, 370.0F);
    }

    void focus_begin_feedback(ULONGLONG now) noexcept {
        focus_feedback_active = true;
        focus_feedback_changed = now;
        focus_vignette_at_release = 0;
        if(focus_config.audio) {
            FocusAudio::start();
            focus_audio_armed = true;
        }
        if(focus_config.world_audio) {
            focus_mixer_armed = FocusMixer::set_active(true);
            static bool reported = false;
            if(!std::exchange(reported, true)) {
                try { log(focus_mixer_armed ? "FOCUS_WORLD_AUDIO_READY" : "FOCUS_WORLD_AUDIO_UNAVAILABLE"); }
                catch(...) {}
            }
        }
    }

    void focus_restore_mixer() noexcept {
        if(std::exchange(focus_mixer_armed, false)) FocusMixer::set_active(false);
    }

    void focus_finish_feedback_after_restore(ULONGLONG now) noexcept {
        if(focus_speed_owned || !focus_feedback_active) return;
        focus_vignette_at_release = focus_vignette_at(now);
        focus_feedback_changed = now;
        focus_feedback_active = false;
        focus_restore_mixer();
        if(focus_audio_armed) FocusAudio::stop(true);
    }

    void focus_suspend() noexcept {
        focus_charge.freeze();
        focus_modifier_pending = false;
        focus_meter_visible = false;
        focus_feedback_active = false;
        focus_vignette_at_release = 0;
        focus_restore_mixer();
        if(std::exchange(focus_audio_armed, false)) focus_audio_cancel_pending = true;
    }

    void focus_flush_audio_cancel() noexcept {
        if(std::exchange(focus_audio_cancel_pending, false)) FocusAudio::stop(false);
    }

    void focus_restore_speed() noexcept {
        if(!focus_speed_owned || !world.ready) return;
        const auto connection=server_type();
        if(connection!=SERVER_NONE && connection!=SERVER_LOCAL) {
            focus_speed_owned=false;
            return;
        }
        if(!focus_speed_matches(simulation_speed())) {
            // A script or another feature changed the speed since activation.
            focus_speed_owned = false;
        }
        else if(GetTickCount64() >= focus_next_restore_attempt) {
            focus_next_restore_attempt = GetTickCount64() + 100;
            if(set_speed(focus_previous_speed)) focus_speed_owned = false;
        }
    }

    void focus_world_changed() noexcept {
        focus_suspend();
        focus_charge.remaining_ms = focus_charge.capacity_ms;
    }

    void focus_reverting() noexcept {
        // Defer script evaluation until a normal frame or tick.
        focus_suspend();
    }

    void focus_load_settings() {
        std::string raw, status;
        FocusSettings settings;
        if(read(raw, status) && parse_focus(raw, settings, status)) {
            focus_config = settings;
            focus_charge.set_capacity(settings.duration_ms);
        }
        else log("FOCUS_LOAD_ERROR " + status);
    }
}

const FocusSettings &focus_settings() noexcept { return focus_config; }
bool focus_show_meter() noexcept {
    return focus_meter_visible && hud_visible_state() == 1;
}
bool focus_active() noexcept { return focus_charge.running; }
float focus_vignette_strength() noexcept {
    if(!focus_config.vignette || !focus_show_meter()) return 0;
    return focus_vignette_at(GetTickCount64());
}
float focus_fraction() noexcept {
    return static_cast<float>(focus_charge.remaining_ms / focus_charge.capacity_ms);
}

bool save_focus_settings(FocusSettings config, std::string &status) noexcept {
    try {
        if(config == focus_config) return true;
        std::string before, after;
        if(!read(before, status) || !patch_focus(before, config, after, status) ||
           (before != after && !atomic_save(before, after, status, "FOCUS"))) {
            return false;
        }
        focus_suspend();
        focus_restore_speed();
        focus_config = config;
        focus_charge.set_capacity(config.duration_ms);
        status = "Focus settings saved";
        return true;
    }
    catch(...) {
        status = "Could not save Focus settings";
        return false;
    }
}

namespace {
bool focus_key_triggered(int key) noexcept {
    const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    const auto reserved_key_down = [&]() noexcept {
        return down(VK_F10) || down(VK_ESCAPE) || down(VK_MENU) ||
            down(VK_LWIN) || down(VK_RWIN);
    };
    const bool held = down(key);
    const bool pressed = focus_charge.pressed(held);
    if(!focus_modifier_key(key)) {
        return pressed && !reserved_key_down();
    }

    // Keep gameplay inputs independent. A reserved key cancels the modifier
    // gesture until the next press, including F10 during a Ctrl+F10 shortcut.
    if(pressed) focus_modifier_pending = true;
    if(!focus_modifier_pending) return false;
    if(reserved_key_down()) {
        focus_modifier_pending = false;
        return false;
    }
    return !held && std::exchange(focus_modifier_pending, false);
}

void focus_update(bool blocked, bool foreground) noexcept {
    if(!initialized || !world.ready) {
        focus_suspend();
        return;
    }
    if(!focus_config.enabled || focus_config.key == 0) {
        focus_suspend();
        focus_restore_speed();
        return;
    }

    const bool playable = foreground && !blocked && !game_paused() && !get_console_open() &&
        gameplay_cheats_available() && !free_camera() &&
        (camera_type() == CAMERA_FIRST_PERSON || camera_type() == CAMERA_VEHICLE) &&
        !get_cinematic_globals().cinematic_in_progress;
    if(!playable) {
        focus_suspend();
        focus_restore_speed();
        return;
    }

    if(focus_charge.running && !focus_speed_matches(simulation_speed())) {
        focus_speed_owned = false;
        focus_suspend();
    }
    const auto now = GetTickCount64();
    focus_charge.advance(now);
    if(!focus_charge.running) {
        focus_restore_speed();
        focus_finish_feedback_after_restore(now);
    }

    if(focus_key_triggered(focus_config.key)) {
        if(focus_charge.running) {
            focus_charge.running = false;
            focus_restore_speed();
            focus_finish_feedback_after_restore(now);
        }
        else if(!focus_speed_owned && focus_charge.remaining_ms > 0 && has_console_function("game_speed")) {
            const float previous = simulation_speed();
            constexpr float minimum_speed = focus_min_speed_percent / 100.0F;
            if(std::isfinite(previous) && previous > minimum_speed && previous <= 2.0F) {
                const float speed = std::max(minimum_speed, previous * static_cast<float>(focus_config.speed_percent) / 100.0F);
                if(set_speed(speed) && simulation_speed() < previous) {
                    focus_previous_speed = previous;
                    focus_applied_speed = simulation_speed();
                    focus_speed_owned = true;
                    focus_next_restore_attempt = 0;
                    focus_charge.running = true;
                    focus_begin_feedback(now);
                }
            }
        }
    }
    focus_meter_visible = focus_charge.running || focus_charge.remaining_ms < focus_charge.capacity_ms;
}
}

void focus_frame(bool blocked, bool foreground) noexcept {
    // Audio calls stay on the frame thread, including cleanup requested by map/revert hooks.
    focus_flush_audio_cancel();
    focus_update(blocked, foreground);
    focus_flush_audio_cancel();
    FocusAudio::service();
}
