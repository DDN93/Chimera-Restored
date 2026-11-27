// SPDX-License-Identifier: GPL-3.0-only
// The session can stay eligible while the host is waiting to respawn.
namespace {
    void refresh_cheat_session() {
        if(!world.ready)return;
        const bool solo=solo_lan_session();
        const bool was_solo=std::exchange(solo_lan_active,solo);
        const bool solo_ended=was_solo && !solo;
        if(solo && !was_solo)spartan_config={};
        if((solo_ended || (!solo && !campaign_session())) &&
           std::any_of(owned.begin(),owned.end(),[](bool active){return active;}))clear_owned();
        if(!solo_ended)return;

        const bool had_action=pending_action>=0 || spawn_busy();
        pending_action=-1;
        spawn_cancel();
        focus_world_changed();
        focus_restore_speed();
        reset_exploration();
        restore_camouflage();
        spartan_restore();
        spartan_config={};
        if(had_action)action_result="Cheat action cancelled: solo LAN ended";
        log("CHEATS_SOLO_LAN_ENDED");
    }

    void pretick_cheats() {
        try {refresh_cheat_session();}catch(...){}
    }
}
