// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/settings_panels/focus_model.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>

namespace Chimera::SettingsPanels {
    using ULONGLONG = std::uint64_t;
    constexpr int VK_CONTROL = 0x11, VK_SHIFT = 0x10, VK_MENU = 0x12;
    constexpr int VK_LWIN = 0x5B, VK_RWIN = 0x5C;
    constexpr int VK_LBUTTON = 0x01, VK_ESCAPE = 0x1B, VK_F10 = 0x79;
    constexpr int CAMERA_FIRST_PERSON = 0, CAMERA_VEHICLE = 1, SERVER_NONE = 0, SERVER_LOCAL = 2;
    struct { bool ready = true; } world;
    struct { bool cinematic_in_progress = false; } cinematic;
    bool initialized = true, paused = false, console = false, alive = true;
    bool flying = false, campaign = true, held = false, reject_speed = false;
    bool solo_lan=false;
    std::array<bool, 256> keyboard{};
    int connection = SERVER_NONE, writes = 0;
    ULONGLONG clock_ms = 100;
    float speed = 1.0F;
    int hud_visibility = 1;
    int audio_started = 0, audio_released = 0, audio_cancelled = 0;
    bool world_audio_applied = false, world_audio_supported = true;
    int mixer_calls = 0;
    namespace FocusAudio {
        void start() noexcept { ++audio_started; }
        void stop(bool cue) noexcept {
            if(cue) ++audio_released;
            else ++audio_cancelled;
        }
        void service() noexcept {}
    }
    namespace FocusMixer {
        bool set_active(bool active) noexcept {
            ++mixer_calls;
            if(active && !world_audio_supported) return false;
            world_audio_applied = active;
            return true;
        }
    }

    ULONGLONG GetTickCount64() noexcept { return clock_ms; }
    int GetAsyncKeyState(int key) noexcept {
        const bool shift_alias = key == VK_SHIFT && (keyboard[0xA0] || keyboard[0xA1]);
        const bool ctrl_alias = key == VK_CONTROL && (keyboard[0xA2] || keyboard[0xA3]);
        return (keyboard[key] || shift_alias || ctrl_alias || (key == 'K' && held)) ? 0x8000 : 0;
    }
    bool game_paused() noexcept { return paused; }
    bool get_console_open() noexcept { return console; }
    bool gameplay_cheats_available() noexcept {
        return alive && ((campaign && connection==SERVER_NONE) || (solo_lan && connection==SERVER_LOCAL));
    }
    bool free_camera() noexcept { return flying; }
    int camera_type() noexcept { return CAMERA_FIRST_PERSON; }
    const auto &get_cinematic_globals() noexcept { return cinematic; }
    bool has_console_function(const char *) noexcept { return true; }
    int hud_visible_state() noexcept { return hud_visibility; }
    int server_type() noexcept { return connection; }
    float simulation_speed() noexcept { return speed; }
    bool set_speed(float next) noexcept {
        ++writes;
        if(reject_speed) return false;
        speed = next;
        return true;
    }
    std::string ini_bytes = "[halo]\n";
    bool read(std::string &raw, std::string &) { raw = ini_bytes; return true; }
    bool atomic_save(const std::string &, const std::string &raw, std::string &, const char *) {
        ini_bytes = raw;
        return true;
    }
    void log(const std::string &) {}

    #include "../source/chimera/src/chimera/settings_panels/focus.inc"
}

using namespace Chimera::SettingsPanels;
unsigned checks = 0;

void check(bool value, const char *why) {
    ++checks;
    if(!value) {
        std::cerr << "FAIL " << why << '\n';
        std::exit(1);
    }
}

bool near(float a, float b) { return std::fabs(a - b) < .001F; }

void step(unsigned elapsed, bool key_down = false, bool blocked = false, bool foreground = true) {
    held = key_down;
    clock_ms += elapsed;
    focus_frame(blocked, foreground);
}

void fresh() {
    focus_charge = {};
    focus_config = {true, 'K'};
    focus_speed_owned = focus_meter_visible = false;
    focus_feedback_active = focus_audio_armed = focus_audio_cancel_pending = false;
    focus_modifier_pending = false;
    focus_feedback_changed = 0;
    focus_vignette_at_release = 0;
    audio_started = audio_released = audio_cancelled = 0;
    focus_mixer_armed = world_audio_applied = false;
    world_audio_supported = true;
    mixer_calls = 0;
    hud_visibility = 1;
    world.ready = alive = campaign = true;
    solo_lan=false;
    paused = console = flying = reject_speed = cinematic.cinematic_in_progress = false;
    keyboard.fill(false);
    connection = SERVER_NONE;
    speed = 1;
    writes = 0;
    step(1);
}

int main(int argc, char **argv) {
    for(int key : {0xA0, 0xA1, 0xA2, 0xA3}) {
        fresh();
        focus_config.key = key;
        keyboard[key] = true;
        step(10);
        step(10);
        check(!focus_active() && writes == 0, "holding a modifier does not activate Focus");
        keyboard[key] = false;
        step(10);
        check(focus_active() && near(speed, .75F), "solo physical modifier activates on release");
        keyboard[key] = true;
        step(10);
        keyboard[key] = false;
        step(10);
        check(!focus_active() && near(speed, 1), "second solo modifier tap restores speed");
    }

    for(int key : {0xA0, 0xA2}) {
        fresh();
        focus_config.key = key;
        keyboard['W'] = true;
        step(10);
        keyboard[key] = true;
        step(10);
        keyboard[VK_LBUTTON] = true;
        step(10);
        check(!focus_active() && writes == 0, "a held modifier waits for release during gameplay");
        keyboard[key] = false;
        step(10);
        check(focus_active() && near(speed, .75F), "modifier release activates while moving and using an action");
        keyboard[key] = true;
        step(10);
        keyboard[key] = false;
        step(10);
        check(!focus_active() && near(speed, 1), "modifier release restores speed with gameplay inputs still held");
    }

    fresh();
    focus_config.key = 0xA2;
    keyboard[0xA2] = true;
    step(10);
    keyboard[VK_F10] = true;
    step(10, false, true);
    keyboard[VK_F10] = false;
    step(10);
    keyboard[0xA2] = false;
    step(10);
    check(!focus_active() && writes == 0, "Ctrl+F10 and panel drain cancel the pending tap");

    for(int reserved : {VK_F10, VK_ESCAPE, VK_MENU, VK_LWIN, VK_RWIN}) {
        fresh();
        focus_config.key = 0xA2;
        keyboard[0xA2] = true;
        step(10);
        keyboard[reserved] = true;
        step(10);
        keyboard[reserved] = false;
        step(10);
        keyboard[0xA2] = false;
        step(10);
        check(!focus_active() && writes == 0, "a reserved key cancels the modifier gesture until release");
        keyboard[0xA2] = true;
        step(10);
        keyboard[0xA2] = false;
        step(10);
        check(focus_active(), "a fresh modifier gesture works after a reserved combination");
    }

    fresh();
    focus_config.key = 0xA2;
    keyboard[0xA3] = true;
    step(10);
    keyboard[0xA3] = false;
    step(10);
    check(!focus_active() && writes == 0, "the opposite physical modifier alone does not match the binding");
    keyboard[0xA3] = true;
    step(10);
    keyboard[0xA2] = true;
    step(10);
    keyboard[0xA2] = false;
    step(10);
    check(focus_active(), "a side-specific release activates while the opposite modifier remains held");

    fresh();
    focus_config.key = VK_SHIFT;
    keyboard[0xA1] = true;
    step(10);
    keyboard[0xA1] = false;
    step(10);
    check(focus_active(), "generic Shift accepts either physical side");

    fresh();
    check(near(focus_vignette_strength(), 0) && audio_started == 0, "idle has no vignette or cue");
    step(10, true);
    check(near(focus_vignette_strength(), 0) && audio_started == 1 && mixer_calls == 0,
          "activation cues once, fades in from zero and leaves experimental audio off");
    step(90, true);
    check(near(focus_vignette_strength(), 1) && audio_started == 1, "vignette peaks without retriggering audio");
    step(370, true);
    check(near(focus_vignette_strength(), .28F), "steady vignette is subtle");
    hud_visibility = 0;
    check(near(focus_vignette_strength(), 0), "vignette hides with HUD");
    hud_visibility = 1;
    step(1);
    step(1, true);
    check(audio_released == 1 && audio_cancelled == 0 && near(focus_vignette_strength(), .28F),
          "normal stop plays the release and begins its fade");
    step(120, true);
    check(near(focus_vignette_strength(), .14F), "release fades smoothly");
    step(120, true);
    check(near(focus_vignette_strength(), 0) && audio_released == 1, "release ends without retriggering");
    step(10, false, false, false);
    step(10, false, false, false);
    check(audio_cancelled == 1, "focus loss silences queued cues exactly once");

    fresh();
    focus_config.audio = false;
    step(10, true);
    step(90, true);
    check(focus_active() && audio_started == 0 && near(focus_vignette_strength(), 1),
          "audio option leaves speed and vignette independent");
    fresh();
    focus_config.vignette = false;
    step(10, true);
    step(90, true);
    check(focus_active() && audio_started == 1 && near(focus_vignette_strength(), 0),
          "vignette option leaves speed and audio independent");
    focus_world_changed();
    world.ready = false;
    check(audio_cancelled == 0, "map hook defers audio device work");
    step(10, false, true);
    check(audio_cancelled == 1 && audio_released == 0 && near(focus_vignette_strength(), 0),
          "next frame silences previous map audio");
    fresh();
    focus_config.world_audio = true;
    focus_config.audio = false;
    step(10, true);
    check(world_audio_applied && mixer_calls == 1 && audio_started == 0,
          "selected world audio processing is independent of cue playback");
    step(5000, true);
    check(!world_audio_applied && mixer_calls == 2 && near(speed, 1),
          "empty charge restores mixer and simulation");
    fresh();
    focus_config.world_audio = true;
    step(10, true);
    focus_reverting();
    check(!world_audio_applied && mixer_calls == 2,
          "checkpoint load clears the world audio multiplier");
    fresh();
    world_audio_supported = false;
    focus_config.world_audio = true;
    step(10, true);
    check(!world_audio_applied && mixer_calls == 1 && focus_active() && audio_started == 1,
          "unavailable mixer leaves cues and simulation functioning");

    fresh();
    step(10, true);
    check(focus_active() && near(speed, .75F) && focus_show_meter(), "mapped key activates Focus");
    step(1000, true);
    check(focus_active() && near(focus_fraction(), .60F) && writes == 1, "hold drains charge with no retrigger");
    step(1);
    const float before_stop = focus_fraction();
    step(1, true);
    check(!focus_active() && near(focus_fraction(), before_stop) && near(speed, 1), "second press restores speed and keeps reserve");
    step(1);
    step(1, true);
    check(focus_active() && focus_fraction() < .61F, "partial reserve can be used again immediately");
    step(2000, true);
    check(!focus_active() && near(focus_fraction(), 0) && near(speed, 1), "depletion restores speed");
    step(10000);
    check(near(focus_fraction(), .5F), "half refill after ten real seconds");
    step(10000);
    check(near(focus_fraction(), 1) && !focus_show_meter(), "full refill after twenty real seconds");

    fresh();
    std::string status;
    check(save_focus_settings({true, 'K', 10000, 10}, status), "user can save ten seconds and 0.10x slowdown");
    step(1);
    step(1, true);
    check(focus_active() && near(speed, .10F), "minimum configured speed applies");
    step(5000, true);
    check(focus_active() && near(focus_fraction(), .50F), "ten second reserve is half spent after 5000 real ms");
    step(4999, true);
    check(focus_active(), "active just before ten second deadline");
    step(1, true);
    check(!focus_active() && near(speed, 1) && near(focus_fraction(), 0), "ten second expiry restores speed");
    step(20000);
    check(near(focus_fraction(), 1), "larger capacity still recharges fully in twenty real seconds");

    fresh();
    check(save_focus_settings({true, 'K', 10000, 10}, status), "configure strongest setting for the speed floor");
    speed = .12F;
    step(1);
    step(1, true);
    check(focus_active() && near(speed, .10F), "focus never drives pre-slowed simulation below 0.10x");
    step(10, true, true);
    check(!focus_active() && near(speed, .12F), "restores pre-existing slowdown");
    speed = .10F;
    step(1);
    const int writes_before_floor = writes;
    step(1, true);
    check(!focus_active() && writes == writes_before_floor && near(speed, .10F),
          "already at the Focus floor must not apply a speed write");
    speed = .09F;
    step(1);
    step(1, true);
    check(!focus_active() && writes == writes_before_floor && near(speed, .09F),
          "already below the Focus floor must not speed up");

    fresh();
    step(1, true);
    step(1250, true);
    check(save_focus_settings({true, 'K', 5000, 80}, status) &&
          !focus_active() && near(speed, 1) && near(focus_fraction(), .50F),
          "edit restores speed and preserves fraction of charge");

    for(int reason = 0; reason < 7; ++reason) {
        fresh();
        speed = 1.2F;
        step(1, true);
        check(near(speed, .9F), "scaled speed uses previous game speed");
        step(500, true);
        const auto balance = focus_fraction();
        if(reason == 2) paused = true;
        if(reason == 3) console = true;
        if(reason == 4) alive = false;
        if(reason == 5) flying = true;
        if(reason == 6) cinematic.cinematic_in_progress = true;
        step(500, true, reason == 0, reason != 1);
        check(!focus_active() && near(speed, 1.2F) && !focus_show_meter(), "cancel restores prior speed on gameplay interruption");
        paused = console = flying = cinematic.cinematic_in_progress = false;
        alive = true;
        step(500, true);
        check(!focus_active() && near(focus_fraction(), balance), "held key cannot reactivate across interruption");
    }

    fresh();
    step(1, true);
    const int initial_writes = writes;
    world.ready = false;
    focus_world_changed();
    step(25);
    check(!focus_active() && writes == initial_writes && !focus_show_meter(), "map unload never evaluates speed command");
    world.ready = true;
    focus_restore_speed();
    check(near(speed, 1) && near(focus_fraction(), 1), "next live map restores speed and fills reserve");

    fresh();
    step(1, true);
    step(600, true);
    focus_reverting();
    check(!focus_active() && near(speed, .75F), "revert hook defers speed command");
    step(1, true);
    check(!focus_active() && near(speed, 1) && near(focus_fraction(), .76F), "post-revert restore preserves reserve");

    fresh();
    step(1, true);
    speed = 1.5F;
    step(1, true);
    check(!focus_active() && near(speed, 1.5F) && writes == 1, "external speed change is preserved");
    fresh();
    connection = SERVER_LOCAL;
    step(1, true);
    check(writes == 0 && !focus_active(), "shared LAN cannot start Focus");
    fresh();
    campaign=false;
    connection=SERVER_LOCAL;
    solo_lan=true;
    speed=1.2F;
    step(1,true);
    check(focus_active() && near(speed,.9F),"solo LAN can start Focus over the existing simulation speed");
    solo_lan=false;
    step(1,true);
    check(!focus_active() && near(speed,1.2F),"peer arrival restores the old speed of the local host");
    fresh();
    step(1,true);
    connection=1;
    const auto remote_writes=writes;
    step(1,true);
    check(!focus_active() && writes==remote_writes && !focus_speed_owned,"remote transition forgets the old speed lease without a write");
    for(int key : {0xA0, 0xA2}) {
        fresh();
        keyboard[key] = true;
        step(1, true);
        check(focus_active() && writes == 1, "an ordinary hotkey activates while Shift or Ctrl is held");
        step(1);
        step(1, true);
        check(!focus_active() && near(speed, 1), "an ordinary hotkey toggles off while Shift or Ctrl is held");
    }
    fresh();
    keyboard[VK_MENU] = true;
    step(1, true);
    keyboard[VK_MENU] = false;
    step(1, true);
    check(writes == 0 && !focus_active(), "an Alt shortcut does not trigger an ordinary hotkey on press or hold");
    fresh();
    reject_speed = true;
    step(1, true);
    check(writes == 1 && !focus_active() && near(focus_fraction(), 1), "rejected command does not spend charge");

    fresh();
    step(1, true);
    reject_speed = true;
    step(10, true, true);
    check(!focus_active() && near(speed, .75F), "rejected first restoration keeps the original speed lease");
    reject_speed = false;
    step(99, true, true);
    check(near(speed, .75F), "restore retry is rate-limited");
    step(1, true, true);
    check(near(speed, 1), "deferred retry restores the exact original speed");

    const std::string original = "\xef\xbb\xbf; preserve\r\n[halo]\r\nfoo=bar\r\n";
    FocusSettings settings;
    std::string output, error, second;
    check(parse_focus(original, settings, error) && settings == FocusSettings{}, "missing settings keep all existing defaults");
    check(patch_focus(original, {true, 'K'}, output, error) && output.starts_with(original), "config preserves existing sections");
    check(parse_focus(output, settings, error) && settings == FocusSettings{true, 'K'}, "config roundtrip");
    check(patch_focus(output, settings, second, error) && second == output, "config saves idempotently");
    check(output.find("; duration_ms: 2500..10000. speed_percent: 10..95.") != std::string::npos,
          "new section documents the effective limits");
    check(patch_focus("[focus]\nkey_vk = 75 ; key\n[next]\nx=1", {false, 0}, output, error) &&
          output == "[focus]\nkey_vk = 0 ; key\naudio=1\nduration_ms=2500\nenabled=0\n"
                    "speed_percent=75\nvignette=1\nworld_audio=0\n[next]\nx=1",
          "config inserts missing fields and retains comments");
    check(parse_focus("[focus]\nkey_vk=75\nenabled=1\n",settings,error) && settings==FocusSettings{true, 'K'},
          "old prototype config retains key and gains safe defaults");
    check(patch_focus("[focus]\nspeed_percent = 75 ; speed\nduration_ms = 2500\n", {true,'K',5000,95},output,error) &&
          parse_focus(output,settings,error) && settings==FocusSettings{true,'K',5000,95} &&
          output.find("speed_percent = 95 ; speed")!=std::string::npos, "custom values roundtrip and preserve INI comments");
    check(patch_focus("[focus]\n; duration_ms: 2500..5000. speed_percent: 50..95.\n; user's note\n",
                      {true, 'K', 10000, 10}, output, error) &&
          parse_focus(output, settings, error) && settings == FocusSettings{true, 'K', 10000, 10} &&
          output.starts_with("[focus]\n; duration_ms: 2500..10000. speed_percent: 10..95.\n; user's note\n"),
          "expanded limits roundtrip and migrate only the generated bounds annotation");
    check(!parse_focus("[focus]\nduration_ms=2499\n",settings,error), "shorter duration rejected");
    check(!parse_focus("[focus]\nduration_ms=10001\n",settings,error), "longer duration rejected");
    check(!parse_focus("[focus]\nspeed_percent=9\n",settings,error), "speed less than floor rejected");
    check(!parse_focus("[focus]\nspeed_percent=96\n",settings,error), "speed above supported maximum rejected");
    check(!parse_focus("[focus]\nspeed_percent=75\nspeed_percent=50\n",settings,error), "duplicate speed rejected");
    check(!parse_focus("[focus]\nkey_vk=121\n", settings, error), "reserved F10 cannot be loaded from disk");
    check(!parse_focus("[focus]\nenabled=1\nenabled=0", settings, error), "duplicate values are rejected");
    check(!parse_focus("[focus]\naudio=2\n", settings, error), "audio requires a binary option");
    check(!parse_focus("[focus]\nworld_audio=0\nworld_audio=1\n", settings, error),
          "duplicate world audio preference is rejected");
    check(!parse_focus("[focus]\n[focus]\n", settings, error), "duplicate sections are rejected");
    fresh();
    check(save_focus_settings({true, 'J', 10000, 10}, error), "panel settings at expanded limits persist");
    focus_config = {};
    focus_load_settings();
    check(focus_settings() == FocusSettings{true, 'J', 10000, 10}, "startup restores enabled flag, mapped key and expanded limits");
    const FocusSettings without_feedback{true, 'K', 2500, 60, false, false, true};
    check(patch_focus("[focus]\naudio=1  ; custom note\n", without_feedback, output, error) &&
          output.find("audio=0  ; custom note") != std::string::npos &&
          parse_focus(output, settings, error) && settings == without_feedback,
          "effect preferences persist independently and preserve comments");
    for(int key : {VK_SHIFT, VK_CONTROL, 0xA0, 0xA1, 0xA2, 0xA3}) {
        const FocusSettings bound_to_modifier{true, key};
        check(patch_focus(original, bound_to_modifier, output, error) &&
              parse_focus(output, settings, error) && settings == bound_to_modifier,
              "modifier virtual keys survive an INI roundtrip");
    }
    for(int i = 1; i < argc; ++i) {
        std::ifstream input(argv[i], std::ios::binary);
        check(bool(input), "release INI readable");
        const std::string bytes((std::istreambuf_iterator<char>(input)), {});
        check(patch_focus(bytes, {true, 'K', 10000, 10}, output, error) && output.starts_with(bytes),
              "existing localized release INI bytes preserved");
        check(patch_focus(output, {true, 'K', 10000, 10}, second, error) && second == output, "release INI save idempotent");
    }
    std::cout << "PASS " << checks << " Focus lifecycle and configuration checks\n";
}
