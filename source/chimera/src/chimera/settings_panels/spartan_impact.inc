// SPDX-License-Identifier: GPL-3.0-only
// Included inside the Spartan private namespace, after checked_spartan_tag.
struct PendingImpact {
    ObjectID target=ObjectID::null_id();
    TagID definition=TagID::null_id();
    unsigned generation=0;
    float dx=0,dy=0,response=0;
    int type=OBJECT_TYPE_BIPED;
    bool alive_before=false,lethal_credit=false;
    float amount=1;bool gentle=false,on_kill=false,always=false,confirmed_lethal=false;
};
std::array<PendingImpact,32> pending_impacts{};
struct PushWitness {
    ObjectID target=ObjectID::null_id();TagID definition=TagID::null_id();
    unsigned generation=0,age=0;float x=0,y=0,z=0;
};
std::array<PushWitness,8> push_witnesses{};
void forget_impacts() {for(auto &p:pending_impacts)p={};for(auto &w:push_witnesses)w={};}
Tag *impact_tag(TagID id,int type) {
    switch(type) {
        case OBJECT_TYPE_BIPED:return checked_spartan_tag(id,TAG_CLASS_BIPED);
        case OBJECT_TYPE_VEHICLE:return checked_spartan_tag(id,TAG_CLASS_VEHICLE);
        case OBJECT_TYPE_WEAPON:return checked_spartan_tag(id,TAG_CLASS_WEAPON);
        case OBJECT_TYPE_EQUIPMENT:return checked_spartan_tag(id,TAG_CLASS_EQUIPMENT);
        case OBJECT_TYPE_GARBAGE:return checked_spartan_tag(id,TAG_CLASS_GARBAGE);
        default:return nullptr; // no scenery, machines, projectiles or scripted fixtures
    }
}
// Bounded, opt-in diagnostic: only explicit melee candidates and their outcomes.
void trace_impact(const char *reason,ObjectID target) {
    if(!spartan_trace_enabled())return;
    static unsigned generation=~0U,count=0;
    if(generation!=world.generation){generation=world.generation;count=0;}
    if(count++>=256)return;
    std::string detail;
    if(object_table_ready())if(auto *o=ObjectTable::get_object_table().get_dynamic_object(target)) {
        detail=" type="+std::to_string(o->object.type)+" team="+std::to_string(o->object.owner_team_index)+" health="+std::to_string(o->object.body_vitality);
        if(o->object.type==OBJECT_TYPE_BIPED) {
            std::uint32_t flags=0;
            if(copy_memory(reinterpret_cast<std::byte *>(o)+sizeof(UnitDynamicObject),&flags,4))detail+=" physics="+std::to_string(flags);
        }
        const auto *tag=impact_tag(o->definition_index,o->object.type);char path[192]{};
        if(tag && tag->path && copy_memory(tag->path,path,sizeof(path)) && std::memchr(path,0,sizeof(path)))detail+=" tag="+std::string(path);
    }
    log("SPARTAN_MELEE_TRACE reason="+std::string(reason)+" object="+std::to_string(target.whole_id)+detail);
}
void observe_melee(ObjectID target,unsigned category,bool from_player,float multiplier) {
    // Only lethal biped credit is superseded by later damage. Mobile collision
    // events must not cancel a confirmed melee before the post-tick impulse.
    for(auto &p:pending_impacts)if(p.target==target && p.type==OBJECT_TYPE_BIPED){trace_impact("superseded_by_damage",target);p={};}
    for(auto &p:pending_impacts)if(p.target==target && p.type==OBJECT_TYPE_VEHICLE && !p.confirmed_lethal && (category!=6 || !from_player))p.lethal_credit=false;
    if(category!=6 || !from_player || multiplier<=0 || !object_table_ready())return;
    trace_impact("candidate",target);
    auto *attacker=local_unit();auto *victim=ObjectTable::get_object_table().get_dynamic_object(target);
    if(!attacker || !victim || !victim->object.parent_object_index.is_null() || !attacker->object.parent_object_index.is_null()){trace_impact("missing_or_attached",target);return;}
    const bool biped=victim->object.type==OBJECT_TYPE_BIPED;
    if(biped && (!std::isfinite(victim->object.body_vitality) || victim->object.body_vitality<=0 ||
       !impact_enemy(attacker->object.owner_team_index,victim->object.owner_team_index))){trace_impact("dead_or_non_enemy",target);return;}
    auto *tag=impact_tag(victim->definition_index,victim->object.type);
    float response=0;
    if(!tag || !copy_memory(tag->data+0x20,&response,sizeof(response)) || melee_impulse(response).horizontal<=0){trace_impact("invalid_tag_or_response",target);return;}
    const float dx=victim->object.position.x-attacker->object.position.x,dy=victim->object.position.y-attacker->object.position.y;
    const float dz=victim->object.position.z-attacker->object.position.z;
    const float radius=victim->object.bounding_sphere_radius;
    const float reach=biped?2.0F:2.0F+(std::isfinite(radius)?std::clamp(radius,0.0F,3.0F):0.0F);
    if(!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz) || dx*dx+dy*dy+dz*dz>reach*reach){trace_impact("out_of_reach",target);return;}
    for(const auto &p:pending_impacts)if(p.target==target)return; // one impulse per object/tick
    for(auto &p:pending_impacts)if(p.target.is_null()) {
        const auto effective=runtime_spartan();
        p={target,victim->definition_index,world.generation,dx,dy,response,victim->object.type,
            std::isfinite(victim->object.body_vitality) && victim->object.body_vitality>0,true,effective.push_amount,effective.melee_push,effective.launch_on_kill,effective.launch_always};
        trace_impact("queued",target);return;
    }
}
void confirm_vehicle_kill(ObjectID target) {
    // Called immediately after this player's synchronous native/fallback melee.
    // An explosion may emit secondary damage before the melee function returns.
    for(auto &p:pending_impacts)if(p.target==target && p.type==OBJECT_TYPE_VEHICLE && p.alive_before && p.generation==world.generation) {
        const auto *o=ObjectTable::get_object_table().get_dynamic_object(target);
        if(o && o->definition_index==p.definition && o->object.type==p.type &&
           std::isfinite(o->object.body_vitality) && o->object.body_vitality<=0)p.confirmed_lethal=true;
    }
}
void finish_impacts() {
    // Observe, never reapply: tell apart a written impulse and motion surviving
    // native ground friction/AI movement on the next one and three ticks.
    if(spartan_trace_enabled())for(auto &w:push_witnesses) {
        if(w.target.is_null())continue;
        const auto *o=w.generation==world.generation && object_table_ready()?ObjectTable::get_object_table().get_dynamic_object(w.target):nullptr;
        if(!o || o->definition_index!=w.definition){w={};continue;}
        if(++w.age==1 || w.age==3 || w.age==6 || w.age==12 || w.age==20 || w.age==30) {
            const auto &p=o->object.position;const auto &v=o->object.translational_velocity;
            log("SPARTAN_PUSH_FOLLOW object="+std::to_string(w.target.whole_id)+" ticks="+std::to_string(w.age)+
                " distance_xy="+std::to_string(std::hypot(p.x-w.x,p.y-w.y))+" rise="+std::to_string(p.z-w.z)+
                " velocity_xy="+std::to_string(std::hypot(v.x,v.y))+" velocity_z="+std::to_string(v.z));
        }
        if(w.age>=30)w={};
    }
    // One post-tick only. Full salted object IDs prevent recycled-slot writes.
    for(auto &slot:pending_impacts) {
        const auto p=slot;slot={};
        if(p.target.is_null() || p.generation!=world.generation || !object_table_ready())continue;
        auto *o=ObjectTable::get_object_table().get_dynamic_object(p.target);
        if(!o || o->definition_index!=p.definition || o->object.type!=p.type ||
           !o->object.parent_object_index.is_null() || !impact_tag(p.definition,p.type))continue;
        auto &v=o->object.translational_velocity;
        const auto native_velocity=v;
        const bool lethal=p.alive_before && (p.lethal_credit || p.confirmed_lethal) && std::isfinite(o->object.body_vitality) && o->object.body_vitality<=0;
        const auto policy=push_response(p.gentle,p.on_kill,p.always,lethal);
        if(policy==PushResponse::None)continue;
        auto impulse=p.type==OBJECT_TYPE_BIPED?melee_impulse(p.response,p.amount):mobile_melee_impulse(p.response,p.amount);
        if(p.type==OBJECT_TYPE_VEHICLE && lethal && p.on_kill && !p.always)
            impulse=lethal_vehicle_impulse(p.response,p.amount);
        if(policy==PushResponse::Gentle){impulse.horizontal*=.18F;impulse.vertical=0;}
        bool applied=false;
        if(p.type==OBJECT_TYPE_BIPED) {
            if(!std::isfinite(o->object.body_vitality))continue;
            auto *physics_flags=reinterpret_cast<std::uint32_t *>(reinterpret_cast<std::byte *>(o)+sizeof(UnitDynamicObject));
            std::uint32_t flags=0;
            if(!copy_memory(physics_flags,&flags,4) || !writable_float(reinterpret_cast<float *>(physics_flags)) || (flags&(1U<<5))){trace_impact("limp_or_invalid_physics",p.target);continue;}
            applied=impact_velocity(p.dx,p.dy,impulse,v.x,v.y,v.z);
            if(applied && impulse.vertical>0)*physics_flags=flags|3U;
            else if(!applied)trace_impact("velocity_rejected",p.target);
        } else {
            applied=mobile_impact_velocity(p.dx,p.dy,impulse,v.x,v.y,v.z);
        }
        if(applied)log(std::string("SPARTAN_PUSH_POLICY policy=")+(policy==PushResponse::Launch?"launch":"gentle")+" lethal="+std::to_string(lethal));
        if(applied) {
            o->object.flags&=~(1U<<OBJECT_DATA_FLAGS_AT_REST_BIT);
            if(impulse.vertical>0)o->object.flags&=~(1U<<OBJECT_DATA_FLAGS_ON_GROUND_BIT);
            o->object.network_at_rest=false;
            char path[192]{};std::string name="unknown";
            const auto *tag=impact_tag(p.definition,p.type);
            if(tag && tag->path && copy_memory(tag->path,path,sizeof(path)) && std::memchr(path,0,sizeof(path))) {
                name=path;for(auto &ch:name)if(static_cast<unsigned char>(ch)<32)ch='_';
            }
            log("SPARTAN_IMPACT object="+std::to_string(p.target.whole_id)+" type="+std::to_string(p.type)+" amount="+std::to_string(p.amount)+" response="+std::to_string(p.response)+
                " horizontal="+std::to_string(std::hypot(v.x,v.y))+" vertical="+std::to_string(v.z)+
                " native_horizontal="+std::to_string(std::hypot(native_velocity.x,native_velocity.y))+
                " extra_horizontal="+std::to_string(std::hypot(v.x-native_velocity.x,v.y-native_velocity.y))+
                " extra_vertical="+std::to_string(v.z-native_velocity.z)+" tag="+name);
            if(spartan_trace_enabled())for(auto &w:push_witnesses)if(w.target.is_null()) {
                const auto &pos=o->object.position;
                w={p.target,p.definition,world.generation,0,pos.x,pos.y,pos.z};break;
            }
        }
    }
}

TagID acceleration_tag=TagID::null_id();
float *run_acceleration=nullptr,*sneak_acceleration=nullptr;
float run_original=0,sneak_original=0,run_applied=0,sneak_applied=0;
bool acceleration_attempted=false;
float acceleration_speed=1;
void forget_acceleration() {
    acceleration_tag=TagID::null_id();run_acceleration=nullptr;sneak_acceleration=nullptr;acceleration_attempted=false;acceleration_speed=1;
}
bool acceleration_valid() {
    const auto *tag=checked_spartan_tag(acceleration_tag,TAG_CLASS_GLOBALS);
    std::uint32_t count=0;std::byte *info=nullptr;
    return tag && copy_memory(tag->data+0x170,&count,4) && count==1 &&
        copy_memory(tag->data+0x174,&info,4) && info &&
        reinterpret_cast<float *>(info+0x40)==run_acceleration && reinterpret_cast<float *>(info+0x50)==sneak_acceleration;
}
void restore_acceleration() {
    if(acceleration_valid()) {
        if(writable_float(run_acceleration) && *run_acceleration==run_applied)*run_acceleration=run_original;
        if(writable_float(sneak_acceleration) && *sneak_acceleration==sneak_applied)*sneak_acceleration=sneak_original;
        log("SPARTAN_ACCEL_RESTORE run="+std::to_string(run_original)+" sneak="+std::to_string(sneak_original));
    }
    forget_acceleration();
}
void apply_acceleration(float speed) {
    if(!acceleration_attempted) {
        acceleration_attempted=true;
        const auto &h=get_tag_data_header();
        if(!h.tag_array || h.tag_count>65535)return;
        for(unsigned i=0;i<h.tag_count;++i)if(h.tag_array[i].primary_class==TAG_CLASS_GLOBALS) {
            const auto *tag=checked_spartan_tag(h.tag_array[i].id,TAG_CLASS_GLOBALS);
            std::uint32_t count=0;std::byte *info=nullptr;
            if(!tag || !copy_memory(tag->data+0x170,&count,4) || count!=1 ||
               !copy_memory(tag->data+0x174,&info,4) || !info)continue;
            auto *r=reinterpret_cast<float *>(info+0x40),*s=reinterpret_cast<float *>(info+0x50);
            float rv=0,sv=0;
            if(!writable_float(r) || !writable_float(s) || !copy_memory(r,&rv,4) || !copy_memory(s,&sv,4) ||
               !std::isfinite(rv) || !std::isfinite(sv) || rv<=0 || rv>10 || sv<=0 || sv>10)continue;
            acceleration_tag=tag->id;run_acceleration=r;sneak_acceleration=s;
            run_original=run_applied=rv;sneak_original=sneak_applied=sv;
            log("SPARTAN_ACCEL_BIND run="+std::to_string(rv)+" sneak="+std::to_string(sv));break;
        }
    }
    if(!run_acceleration)return;
    // Change only when requested speed changes; no VirtualQuery per frame.
    // Compare stored input bits: x87 intermediate products may have excess precision.
    if(std::memcmp(&speed,&acceleration_speed,sizeof(float))==0)return;
    const float r=run_original*speed,s=sneak_original*speed;
    if(!acceleration_valid() || *run_acceleration!=run_applied || *sneak_acceleration!=sneak_applied) {
        run_acceleration=nullptr;sneak_acceleration=nullptr;return;
    }
    *run_acceleration=run_applied=r;*sneak_acceleration=sneak_applied=s;
    acceleration_speed=speed;
    log("SPARTAN_ACCEL_APPLIED run="+std::to_string(r)+" sneak="+std::to_string(s));
}
