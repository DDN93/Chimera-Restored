// SPDX-License-Identifier: GPL-3.0-only
// Included within SettingsPanels after the logging and lifecycle helpers.
namespace {
    bool object_table_ready() noexcept {
        auto &t=ObjectTable::get_object_table();
        return valid_table(t.first_element!=nullptr,t.element_size,sizeof(ObjectTableIndexHeader),t.current_size,t.count,t.max_elements,4096);
    }
    UnitDynamicObject *local_unit() noexcept {
        auto *p=local_player();
        if(!p || p->object_id.is_null() || !object_table_ready())return nullptr;
        auto *o=ObjectTable::get_object_table().get_dynamic_object(p->object_id);
        return o && o->object.type==OBJECT_TYPE_BIPED && living_unit(o->object.body_vitality,
            (o->object.damage_flags & (1U<<OBJECT_DAMAGE_FLAGS_DEAD_BIT))!=0)?static_cast<UnitDynamicObject *>(o):nullptr;
    }
    void clear_camouflage() {
        auto *p=local_player();auto *o=local_unit();
        if(p && o)disable_camo(o->unit.flags,o->unit.active_camouflage,o->unit.active_camouflage_super_amount,p->invisibility_time);
    }
    bool copy_memory(const void *from,void *to,SIZE_T size) {
        SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),from,to,size,&got) && got==size;
    }
    #include "spawn.inc"
    void action_tick() {
        try {
            if(!world.ready && get_map_header().is_valid()) {
                if(world.tick_complete(GetTickCount64())) {
                    action_result="Map did not start. You can reopen Maps and retry.";
                    log("MAP_LOAD_NO_TRANSITION");
                } else if(world.ready) {
                    if(restore_after_load){restore_after_load=false;focus_restore_speed();reset_exploration();clear_owned();}
                    log("MAP_READY generation="+std::to_string(world.generation));
                }
            }
            if(world.ready){spartan_tick();spawn_step();spawn_diagnostics_tick();}
            if(!world.ready || pending_action<0)return;
            const auto action=static_cast<unsigned>(std::exchange(pending_action,-1));
            if(!campaign_available() || !local_unit()){action_result="Action cancelled: player/map changed";return;}
            if(action==0) {
                auto *o=local_unit();const bool before=camouflage_state()>0;
                clear_camouflage();
                if(!before){o->unit.flags|=1U<<UNIT_DATUM_FLAGS_ACTIVE_CAMOUFLAGED_BIT;o->unit.active_camouflage=1.0F;}
                action_result=before?"Camouflage OFF":"Camouflage ON";
                log(action_result+" flags="+std::to_string(o->unit.flags)+" amount="+std::to_string(o->unit.active_camouflage));
            }
            else spawn_loaded(action);
        }catch(...){action_result="Action failed; inspect settings_panels.log";}
    }
}
int camouflage_state() noexcept {
    if(!campaign_available())return -1;
    const auto *o=local_unit();const auto *p=local_player();
    return o && p?int((o->unit.flags&camo_mask)!=0 || p->invisibility_time>0):-1;
}
