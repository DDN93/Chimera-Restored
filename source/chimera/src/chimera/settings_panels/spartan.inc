// SPDX-License-Identifier: GPL-3.0-only
// SettingsPanels scope, after actions.inc. Memory leases never cross map loads.
namespace {
    SpartanConfig spartan_config{},custom_config=custom_spartan();
    bool custom_dirty=false;
    ULONGLONG custom_save_due=0;
    void load_spartan_custom() {
        std::string raw,error;
        if(read(raw,error) && parse_spartan_custom(raw,custom_config,error))log("SPARTAN_CUSTOM_LOADED startup=Original");
        else log("SPARTAN_CUSTOM_LOAD_FAILED "+error);
        // Loading preferences never activates cheats.
    }
    void remember_spartan_custom() {
        spartan_config.mode=SpartanMode::Custom;custom_config=spartan_config;
        custom_dirty=true;custom_save_due=GetTickCount64()+750;
    }
    void flush_spartan_custom_if_due() {
        if(custom_dirty && custom_save_due && GetTickCount64()>=custom_save_due) {
            custom_save_due=0;std::string status;save_spartan_custom(status);action_result=status;
        }
    }
    SpartanSpeedState speed_state;
    SpartanSpeedLease lan_speed;
    TagID jump_tag=TagID::null_id();
    float *jump_address=nullptr,jump_original=0,jump_applied=0;
    bool spartan_hook=false;
    unsigned spartan_damage_logs=0;
    constexpr std::size_t biped_jump_offset=0x3B4,damage_category_offset=0x1C6;
    Tag *checked_spartan_tag(TagID id,TagClassInt type) {
        const auto &h=get_tag_data_header();
        if(!h.tag_array || h.tag_count>65535 || id.is_null() || id.index.index>=h.tag_count)return nullptr;
        auto *t=h.tag_array+id.index.index;
        return t->id==id && t->primary_class==type && t->data?t:nullptr;
    }
    bool writable_float(float *p) {
        MEMORY_BASIC_INFORMATION m{};
        return p && VirtualQuery(p,&m,sizeof(m))==sizeof(m) && m.State==MEM_COMMIT &&
            !(m.Protect&(PAGE_GUARD|PAGE_NOACCESS)) && (m.Protect&(PAGE_READWRITE|PAGE_WRITECOPY|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)) &&
            reinterpret_cast<std::uintptr_t>(p)+sizeof(float)<=reinterpret_cast<std::uintptr_t>(m.BaseAddress)+m.RegionSize;
    }
    bool spartan_trace_enabled() {
        static const bool enabled=[](){char value[8]{};return GetEnvironmentVariableA("CHIMERA_SPARTAN_TRACE",value,sizeof(value))==1 && value[0]=='1';}();
        return enabled;
    }
    bool runtime_overshield() {
        const auto *unit=gameplay_cheats_available()?local_unit():nullptr;
        return overshield_active(spartan_config,unit!=nullptr,unit!=nullptr,
            unit?unit->object.shield_vitality:0);
    }
    SpartanConfig runtime_spartan() {return effective_spartan(spartan_config,runtime_overshield());}
    #include "spartan_impact.inc"
    #include "spartan_contact.inc"
    void spartan_forget() {
        forget_impacts();forget_acceleration();
        speed_state.invalidate();jump_tag=TagID::null_id();jump_address=nullptr;
        lan_speed={};
        spartan_damage_logs=0;
    }
    void spartan_restore() {
        if(world.ready && get_map_header().is_valid()) {
            restore_acceleration();
            if(auto *p=local_player()) {
                const auto id=get_client_player_id().whole_id;
                bool restored=false;
                if(campaign_session()){
                    speed_state.invalidate();
                    restored=speed_state.apply(p->speed,SpartanConfig{},id);
                }
                else restored=lan_speed.restore(p->speed,id);
                if(restored)try {log("SPARTAN_RESTORE speed="+std::to_string(p->speed));}catch(...){}
            }
            const auto *tag=checked_spartan_tag(jump_tag,TAG_CLASS_BIPED);
            if(tag && reinterpret_cast<float *>(tag->data+biped_jump_offset)==jump_address && writable_float(jump_address) && *jump_address==jump_applied) {
                *jump_address=jump_original;
                try {log("SPARTAN_RESTORE jump="+std::to_string(*jump_address));}catch(...){}
            }
        }
        spartan_forget();
    }
    void spartan_reverting() {
        // Before engine restore: invalidate only handles/pending impacts here.
        // Keep tag leases: checkpoint data and loaded tag memory differ.
        speed_state.invalidate();forget_impacts();
        log("SPARTAN_CHECKPOINT_PENDING");
    }
    #include "spartan_damage.inc"
    void spartan_trace_tick() {
        static const bool enabled=[](){char value[8]{};return GetEnvironmentVariableA("CHIMERA_SPARTAN_TRACE",value,sizeof(value))==1 && value[0]=='1';}();
        if(!enabled || !gameplay_cheats_available())return;
        auto *p=local_player();const auto *o=local_unit();if(!p || !o)return;
        static ObjectID last=ObjectID::null_id();static unsigned generation=0;
        static float last_z=0,last_vz=0,start_z=0,peak_z=0;static bool rising=false;static unsigned samples=0;
        static bool braking=false,was_moving=false;static unsigned brake_ticks=0;
        static float brake_distance=0,brake_speed=0,last_x=0,last_y=0;
        static int previous_melee=-100;
        if(previous_melee!=o->unit.melee_attack_state){previous_melee=o->unit.melee_attack_state;log("SPARTAN_MELEE_STATE value="+std::to_string(previous_melee));}
        const auto z=o->object.position.z,vz=o->object.translational_velocity.z;
        if(!std::isfinite(z) || !std::isfinite(vz))return;
        if(last!=p->object_id || generation!=world.generation){last=p->object_id;generation=world.generation;last_z=z;last_vz=vz;rising=false;braking=false;was_moving=false;}
        const auto &v=o->object.translational_velocity;
        const float horizontal=std::hypot(v.x,v.y);
        const bool moving=std::hypot(o->unit.throttle.x,o->unit.throttle.y)>.01F;
        if(was_moving && !moving && horizontal>.001F){braking=true;brake_ticks=0;brake_distance=0;brake_speed=horizontal;last_x=o->object.position.x;last_y=o->object.position.y;}
        if(braking) {
            brake_distance+=std::hypot(o->object.position.x-last_x,o->object.position.y-last_y);++brake_ticks;
            if(moving || brake_ticks>60)braking=false;
            else if(horizontal<.001F){log("SPARTAN_STOP mode="+std::to_string(static_cast<int>(spartan_config.mode))+" ticks="+std::to_string(brake_ticks)+" distance="+std::to_string(brake_distance)+" release_speed="+std::to_string(brake_speed));braking=false;}
        }
        was_moving=moving;last_x=o->object.position.x;last_y=o->object.position.y;
        if(vz>.02F && last_vz<=0 && o->object.parent_object_index.is_null()){rising=true;start_z=last_z;peak_z=z;}
        if(rising){peak_z=std::max(peak_z,z);if(vz<=0){log("SPARTAN_ASCENT mode="+std::to_string(static_cast<int>(spartan_config.mode))+" rise="+std::to_string(peak_z-start_z));rising=false;}}
        last_z=z;last_vz=vz;
        if(++samples%60==0){const auto &v=o->object.translational_velocity;log("SPARTAN_SAMPLE mode="+std::to_string(static_cast<int>(spartan_config.mode))+" speed="+std::to_string(p->speed)+" horizontal_velocity="+std::to_string(std::hypot(v.x,v.y)));}
    }
    void spartan_tick() {
        if(!world.ready)return;
        if(!gameplay_cheats_available()){
            if(spartan_config.mode!=SpartanMode::Original && (campaign_session() || jump_address || lan_speed.player!=~0U))spartan_restore();
            return;
        }
        const bool active=runtime_overshield();const auto effective=runtime_spartan();
        if(auto *player=local_player()) {
            const auto id=get_client_player_id().whole_id;
            const bool changed=campaign_session()?speed_state.apply(player->speed,effective,id):
                effective.mode!=SpartanMode::Original && lan_speed.apply(player->speed,effective.speed,id);
            if(changed)log("SPARTAN_SPEED_RECONCILE mode="+std::to_string(static_cast<int>(spartan_config.mode))+" value="+std::to_string(player->speed));
        }
        static bool previous=false;
        if(active!=previous){previous=active;const auto *u=local_unit();
            log("SPARTAN_OVERSHIELD active="+std::to_string(active)+" shield="+std::to_string(u?u->object.shield_vitality:0)+
                " speed="+std::to_string(effective.speed)+" melee="+std::to_string(effective.melee)+" incoming="+std::to_string(effective.incoming)+
                " jump="+std::to_string(effective.jump)+" push="+std::to_string(effective.push_amount));}
        spartan_trace_tick();
        if(spartan_config.mode==SpartanMode::Original)return;
        finish_impacts(); // each contact retains its own resolved policy
        auto *p=local_player();auto *unit=local_unit();
        if(!p || !unit)return;
        apply_acceleration(effective.speed);
        auto *tag=checked_spartan_tag(unit->definition_index,TAG_CLASS_BIPED);
        if(!tag)return;
        auto *address=reinterpret_cast<float *>(tag->data+biped_jump_offset);
        if(jump_tag!=tag->id || jump_address!=address) {
            if(jump_address) {
                const auto *previous=checked_spartan_tag(jump_tag,TAG_CLASS_BIPED);
                if(previous && reinterpret_cast<float *>(previous->data+biped_jump_offset)==jump_address && writable_float(jump_address) && *jump_address==jump_applied)*jump_address=jump_original;
            }
            jump_address=nullptr;jump_tag=TagID::null_id();
            float value=0;
            if(!writable_float(address) || !copy_memory(address,&value,sizeof(value)) || !std::isfinite(value) || value<=0 || value>1)return;
            jump_original=value;jump_address=address;jump_tag=tag->id;
            log("SPARTAN_BIND speed_base="+std::to_string(1.0F)+" jump_base="+std::to_string(jump_original));
        }
        // Keep the clean tag baseline for this lease. A checkpoint/previous
        // applied value must never become a new baseline.
        // The native cheat owns jump while enabled. Give it the clean map
        // impulse, including when a Custom overshield would modify jump.
        bool super_jump=false;
        read_console_boolean("cheat_super_jump",super_jump);
        jump_applied=spartan_jump_impulse(jump_original,effective,super_jump);
        *jump_address=jump_applied;
    }
}
const SpartanConfig &spartan() noexcept {return spartan_config;}
bool spartan_overshield_active() noexcept {return runtime_overshield();}
void save_spartan_custom(std::string &status) noexcept {
    if(!custom_dirty)return;
    try {
        std::string before,after,error;
        if(!read(before,error) || !patch_spartan_custom(before,custom_config,after,error) ||
           (before!=after && !atomic_save(before,after,error,"SPARTAN_CUSTOM"))) {
            status="Custom NOT saved: "+error;log("SPARTAN_CUSTOM_SAVE_FAILED "+error);custom_save_due=0;return;
        }
        custom_dirty=false;custom_save_due=0;status="Custom saved to chimera.ini; startup remains Original";
    }catch(...){status="Custom NOT saved: unexpected INI error";custom_save_due=0;}
}
void set_spartan_push_amount(float amount,std::string &status) noexcept {
    if(!gameplay_cheats_available() || spartan_config.mode==SpartanMode::Original || !std::isfinite(amount))return;
    amount=std::clamp(std::round(amount*20)/20,1.0F,2.0F);
    if(std::memcmp(&amount,&spartan_config.push_amount,sizeof(amount))==0)return;
    spartan_config.push_amount=amount;remember_spartan_custom();forget_impacts();
    status="Melee push: "+std::to_string(amount)+"x; Custom autosave pending";
    log("SPARTAN_PUSH_AMOUNT value="+std::to_string(amount));
}
void set_spartan_slider(int id,float fraction,std::string &status) noexcept {
    if(!gameplay_cheats_available() || spartan_config.mode==SpartanMode::Original || !std::isfinite(fraction))return;
    const auto *slider=spartan_slider(id);if(!slider)return;
    auto &field=spartan_slider_field(spartan_config,*slider);
    const float value=spartan_slider_value(*slider,fraction);
    if(field==value)return;
    field=value;remember_spartan_custom();forget_impacts();
    status="Custom autosave pending; base and overshield choices stay separate";
}
void spartan_action(int id,std::string &status) noexcept {
    if(id==610){save_spartan_custom(status);const bool unsaved=custom_dirty;spartan_restore();spartan_config={};if(!unsaved)status="Spartan: Original; saved Custom retained";return;}
    if(!gameplay_cheats_available()){status="Spartan requires campaign or a solo private LAN host";return;}
    if(id==650 || id==613 || (id>=617 && id<=619) || (id>=640 && id<=649)) {
        if(spartan_config.mode==SpartanMode::Original){status="Select Books or Custom first";return;}
        auto &o=spartan_config.overshield;bool *flag=nullptr;
        switch(id) {
            case 650:flag=&spartan_config.shield_melee;break;
            case 613:flag=&spartan_config.melee_push;break;
            case 617:flag=&spartan_config.launch_on_kill;break;
            case 618:flag=&spartan_config.launch_always;break;
            case 619:flag=&spartan_config.instant_kill;break;
            case 640:flag=&o.enabled;break;
            case 641:flag=&o.speed_on;break;case 642:flag=&o.melee_on;break;
            case 643:flag=&o.incoming_on;break;case 644:flag=&o.jump_on;break;case 645:flag=&o.push_on;break;
            case 646:flag=&o.melee_push;break;case 647:flag=&o.launch_on_kill;break;
            case 648:flag=&o.launch_always;break;case 649:flag=&o.instant_kill;break;
        }
        if(flag){*flag=!*flag;remember_spartan_custom();forget_impacts();save_spartan_custom(status);}return;
    }
    for(unsigned i:{0U,3U,6U}) {
        bool on=false;if(read_console_boolean(toggles[i].command,on) && on) {
            status="Turn off "+std::string(toggles[i].label)+" before changing the Spartan preset";return;
        }
    }
    auto next=spartan_config;
    if(id==611){save_spartan_custom(status);next=books_spartan();}
    else if(id==612)next=custom_config;
    else if(id>=620 && id<628) {
        next.mode=SpartanMode::Custom;const int row=(id-620)/2;const float direction=(id%2)?1.0F:-1.0F;
        if(row==0)next.speed=std::clamp(std::round((next.speed+direction*.05F)*100)/100,.8F,1.5F);
        if(row==1)next.melee=std::clamp(std::round((next.melee+direction*.1F)*100)/100,1.0F,3.0F);
        if(row==2)next.incoming=std::clamp(std::round((next.incoming+direction*.05F)*100)/100,.5F,1.0F);
        if(row==3)next.jump=std::clamp(std::round((next.jump+direction*.01F)*100)/100,1.0F,spartan_jump_max);
    } else return;
    if(!valid_spartan(next)){status="Invalid Spartan values";return;}
    install_player_melee_contact();
    if(!spartan_hook){add_damage_event(spartan_damage,EVENT_PRIORITY_AFTER);spartan_hook=true;}
    spartan_config=next;if(id>=620 && id<628)remember_spartan_custom();spartan_tick();
    log("SPARTAN_CONFIG speed="+std::to_string(next.speed)+" melee="+std::to_string(next.melee)+" incoming="+std::to_string(next.incoming)+" jump="+std::to_string(next.jump));
    if(auto *p=local_player())log("SPARTAN_APPLIED speed="+std::to_string(p->speed)+" jump="+std::to_string(jump_address?*jump_address:0));
    status=next.mode==SpartanMode::Books?"Books restored: push ON at 1x; saved Custom unchanged":"Saved Custom values applied";
    if(id>=620 && id<628)save_spartan_custom(status);
}
