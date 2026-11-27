// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "spartan_model.hpp"
#include <array>
#include <string>
#include <string_view>

namespace Chimera::SettingsPanels {
    enum class HudMode { Manual, Restored, Xbox, PC };
    struct Margins {
        int x=8,y=8;
        bool operator==(const Margins &) const = default;
    };
    struct HudConfig {
        bool present=false;
        HudMode mode=HudMode::Manual;
        Margins manual{};
        bool operator==(const HudConfig &) const = default;
    };
    inline bool valid(Margins m) noexcept {return m.x>=8 && m.x<=48 && m.y>=8 && m.y<=36;}
    inline Margins effective(const HudConfig &c) noexcept {
        switch(c.mode) {
            case HudMode::Restored:return {32,24};
            case HudMode::Xbox:return {48,36};
            case HudMode::PC:return {8,8};
            default:return c.manual;
        }
    }
    inline HudConfig as_manual(HudConfig c) noexcept {c.manual=effective(c);c.mode=HudMode::Manual;return c;}
    const char *mode_name(HudMode mode) noexcept;
    bool parse_hud(std::string_view raw,HudConfig &out,std::string &error);
    bool patch_hud(std::string_view raw,const HudConfig &config,std::string &out,std::string &error);

    bool parse_spartan_custom(std::string_view raw,SpartanConfig &out,std::string &error);
    bool patch_spartan_custom(std::string_view raw,const SpartanConfig &config,std::string &out,std::string &error);

    struct Cheat {const char *label,*command;};
    inline constexpr std::array<Cheat,8> toggles{{
        {"Invincibility","cheat_deathless_player"},
        {"Infinite ammo","cheat_infinite_ammo"},
        {"Bottomless clip","cheat_bottomless_clip"},
        {"Medusa","cheat_medusa"},
        {"Super jump","cheat_super_jump"},
        {"No fall damage","cheat_jetpack"},
        {"One-hit kills","cheat_omnipotent"},
        {"Bump possession","cheat_bump_possession"}
    }};
    inline constexpr std::array<Cheat,5> actions{{
        {"Camouflage","cheat_active_camouflage"},
        {"Spawn weapons","cheat_all_weapons"},
        {"Spawn powerups","cheat_all_powerups"},
        {"Spawn vehicles","cheat_all_vehicles"},
        {"Spawn Warthog","cheat_spawn_warthog"}
    }};
    inline bool exploration_allowed(bool valid_map,int type,int server,bool alive,unsigned players,bool roster_valid) noexcept {
        return valid_map && alive && ((type==0 && server==0) ||
            (type==1 && server==2 && roster_valid && players==1));
    }
    // Keep campaign-only operations, such as teleport, separate.
    inline bool cheats_allowed(bool valid_map,int map_type,int server_kind,bool player_alive) noexcept {
        return valid_map && map_type==0 && server_kind==0 && player_alive;
    }
    inline bool solo_lan_allowed(bool valid_map,int map_type,int server_kind,bool private_host,
                                 bool local_listed,unsigned players,unsigned reported_players) noexcept {
        return valid_map && map_type==1 && server_kind==2 && private_host && local_listed &&
            players==1 && reported_players==1;
    }
}
