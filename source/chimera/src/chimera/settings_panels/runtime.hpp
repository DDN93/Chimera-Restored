// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "model.hpp"
#include "visual_model.hpp"
#include "spartan_model.hpp"
#include "focus_model.hpp"
#include "custom_content.hpp"
#include "map_manager_config.hpp"
#include <cstdint>
#include <vector>

namespace Chimera::SettingsPanels {
    bool save_map_p2p_enabled(bool enabled,std::string &status) noexcept;
    bool load_map_transfer_settings(MapTransferSettings &settings,std::string &status) noexcept;
    bool save_map_sharing_settings(Maps::SharingPolicy policy,std::optional<bool> enabled,std::string &status) noexcept;
    const FocusSettings &focus_settings() noexcept;
    bool save_focus_settings(FocusSettings config, std::string &status) noexcept;
    void focus_frame(bool blocked, bool foreground) noexcept;
    bool focus_show_meter() noexcept;
    float focus_fraction() noexcept;
    bool focus_active() noexcept;
    float focus_vignette_strength() noexcept;
    const SpartanConfig &spartan() noexcept;
    bool spartan_overshield_active() noexcept;
    void set_spartan_slider(int id,float fraction,std::string &status) noexcept;
    void set_spartan_push_amount(float amount,std::string &status) noexcept;
    void save_spartan_custom(std::string &status) noexcept;
    void spartan_action(int id,std::string &status) noexcept;
    bool world_ready() noexcept;
    bool take_action_result(std::string &status) noexcept;
    int camouflage_state() noexcept;
    bool exploration_available() noexcept;
    bool free_camera() noexcept;
    bool start_camera(std::string &status) noexcept;
    void stop_camera() noexcept;
    void camera_controls(float yaw,float pitch) noexcept;
    void navigation_state(bool panel_open,bool foreground) noexcept;
    void exploration_action(int id,std::string &status) noexcept;
    float camera_speed() noexcept;
    float simulation_speed() noexcept;
    int wireframe_state() noexcept;
    int hud_visible_state() noexcept;
    using CampaignMap=CustomContent::Level;
    const std::vector<CampaignMap> &campaign_maps() noexcept;
    const CustomContent::ScanResult &custom_content_scan() noexcept;
    void refresh_campaign_maps() noexcept;
    bool load_campaign_map(unsigned index,std::string &status) noexcept;
    // Called once after preferences.txt and halo.exec have both run.
    void initialize_after_legacy_config() noexcept;
    void frame(bool refresh_cheats) noexcept;
    void map_changed() noexcept;
    void visual_report_failure(const std::string &status) noexcept;
    const VisualConfig &visual() noexcept;
    bool preview_visual(VisualConfig config,std::string &status) noexcept;
    bool visual_widescreen_off_available() noexcept;
    const HudConfig &hud() noexcept;
    bool preview_hud(HudConfig config,std::string &status) noexcept;
    bool save_hud(std::string &status) noexcept;
    bool reload_hud(std::string &status) noexcept;
    bool undo_hud(std::string &status) noexcept;
    bool hud_ready() noexcept;
    bool campaign_available() noexcept;
    bool gameplay_cheats_available() noexcept;
    // -1 means unavailable, 0/1 are read from Halo's actual builtin globals.
    int cheat_state(unsigned index) noexcept;
    bool toggle_cheat(unsigned index,std::string &status) noexcept;
    bool run_cheat(unsigned index,std::string &status) noexcept;
    void clear_cheats(std::string &status) noexcept;
}
