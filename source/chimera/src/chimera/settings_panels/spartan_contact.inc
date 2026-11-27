// SPDX-License-Identifier: GPL-3.0-only
// Verified CE 1.10 client ABI, independently checked against local executable.
// OpenSauce documents these entry points and collision result layout.
using NativePlayerMelee=void (__cdecl *)(ObjectID);
using NativeContactRay=bool (__cdecl *)(std::uint32_t,const Point3D *,const Point3D *,ObjectID,void *);
VehicleMeleeCredit vehicle_melee_credit;
bool vehicle_damage_busy=false;
const void *original_player_melee=nullptr;
NativeContactRay contact_ray=nullptr;
#include "spartan_shield.inc"
void damage_contact_vehicle(ObjectID target,ObjectID actor) {
    if(vehicle_damage_busy || !vehicle_melee_credit.permits(target.whole_id))return;
    const auto *unit=local_unit();const auto *player=local_player();
    if(!unit || !player || player->object_id!=actor)return;
    const auto index=unit->unit.current_weapon_index;
    if(index>=MAXIMUM_WEAPONS_PER_UNIT)return;
    const auto *weapon=ObjectTable::get_object_table().get_dynamic_object(unit->unit.weapon_object_indices[index]);
    if(!weapon || weapon->object.type!=OBJECT_TYPE_WEAPON)return;
    auto *weapon_tag=checked_spartan_tag(weapon->definition_index,TAG_CLASS_WEAPON);TagID effect;
    if(!weapon_tag || !copy_memory(weapon_tag->data+0x3A0,&effect,4))return;
    auto *tag=checked_spartan_tag(effect,TAG_CLASS_DAMAGE_EFFECT);
    alignas(4) std::array<std::byte,0x2A0> copy{};
    if(!tag || !copy_memory(tag->data,copy.data(),copy.size()) || !vehicle_melee_effect(copy))return;
    auto *victim=ObjectTable::get_object_table().get_dynamic_object(target);
    if(!victim || victim->object.type!=OBJECT_TYPE_VEHICLE || !victim->object.parent_object_index.is_null() ||
       !std::isfinite(victim->object.body_vitality) || victim->object.body_vitality<=0)return;
    const auto definition=victim->definition_index;const float before=victim->object.body_vitality;
    // Scoped runtime copy, never alter map files or retain a stack pointer.
    // Native apply_damage consumes the effect synchronously for this object.
    struct ScopedEffect {
        Tag *tag;std::byte *original,*temporary;
        ScopedEffect(Tag *t,std::byte *p):tag(t),original(t->data),temporary(p){vehicle_damage_busy=true;tag->data=p;}
        ~ScopedEffect(){if(tag->data==temporary)tag->data=original;vehicle_damage_busy=false;}
    };
    {ScopedEffect scope(tag,copy.data());apply_damage(target,effect,1.0F,get_client_player_id(),actor);}
    confirm_vehicle_kill(target);
    victim=ObjectTable::get_object_table().get_dynamic_object(target);
    const std::string after=victim && victim->definition_index==definition?std::to_string(victim->object.body_vitality):"removed";
    log("SPARTAN_VEHICLE_MELEE object="+std::to_string(target.whole_id)+" factor="+std::to_string(runtime_spartan().melee)+" before="+std::to_string(before)+" after="+after);
}
void __cdecl player_melee_contact(ObjectID actor) {
    const bool nested=vehicle_melee_credit.active;
    if(!nested)vehicle_melee_credit.begin();
    const auto shield=nested?ShieldContact{}:capture_shield_contact(actor);
    reinterpret_cast<NativePlayerMelee>(original_player_melee)(actor);
    if(nested)return;
    vehicle_melee_credit.active=false;
    finish_shield_contact(shield,actor);
    for(unsigned i=0;i<vehicle_melee_credit.count;++i){ObjectID id;id.whole_id=vehicle_melee_credit.targets[i];confirm_vehicle_kill(id);}
    if(!gameplay_cheats_available() || spartan_config.mode==SpartanMode::Original || !contact_ray || free_camera() || camera_type()!=CAMERA_FIRST_PERSON)return;
    const auto *player=local_player();const auto *unit=local_unit();
    if(!player || !unit || player->object_id!=actor || !unit->object.parent_object_index.is_null())return;
    const auto camera=camera_data();auto direction=camera.orientation[0];
    const auto &p=unit->object.position;
    const float distance=std::hypot(std::hypot(camera.position.x-p.x,camera.position.y-p.y),camera.position.z-p.z);
    const float length=std::hypot(std::hypot(direction.x,direction.y),direction.z);
    if(!std::isfinite(distance) || distance>1.5F || !std::isfinite(length) || length<.9F || length>1.1F)return;
    // Short physical ray: structure and all relevant objects block it.
    direction.x/=length;direction.y/=length;direction.z/=length;
    alignas(4) std::array<std::byte,0x50> collision{};
    constexpr std::uint32_t mask=(1U<<0)|(1U<<5)|(1U<<7)|(1U<<8)|(1U<<9)|(1U<<10)|(1U<<11)|(1U<<12)|(1U<<14)|(1U<<15)|(1U<<16)|(1U<<17);
    if(!contact_ray(mask,&camera.position,&direction,actor,collision.data())){log("SPARTAN_CONTACT miss");return;}
    std::int16_t type=-1;ObjectID target;
    std::memcpy(&type,collision.data(),2);std::memcpy(&target,collision.data()+0x38,4);
    if(type!=3 || target.is_null())return;
    const auto *object=ObjectTable::get_object_table().get_dynamic_object(target);
    if(!object || object->object.type==OBJECT_TYPE_BIPED || !impact_tag(object->definition_index,object->object.type))return;
    log("SPARTAN_CONTACT object="+std::to_string(target.whole_id)+" type="+std::to_string(object->object.type));
    if(object->object.type==OBJECT_TYPE_VEHICLE)damage_contact_vehicle(target,actor);
    if(spartan_push_enabled(runtime_spartan()))observe_melee(target,6,true,1);
}
void install_player_melee_contact() {
    static bool attempted=false;if(attempted)return;attempted=true;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    auto *melee=reinterpret_cast<void *>(base+0x172C50);
    auto *ray=reinterpret_cast<void *>(base+0x109190);
    constexpr unsigned char melee_bytes[]={0x81,0xEC,0x30,0x01,0,0,0x8B,0x8C,0x24,0x34,0x01,0,0};
    constexpr unsigned char ray_bytes[]={0x81,0xEC,0x38,0x04,0,0,0x8B,0x8C,0x24,0x44,0x04,0,0};
    unsigned char a[sizeof(melee_bytes)]{},b[sizeof(ray_bytes)]{};
    if(!copy_memory(melee,a,sizeof(a)) || !copy_memory(ray,b,sizeof(b)) || std::memcmp(a,melee_bytes,sizeof(a)) || std::memcmp(b,ray_bytes,sizeof(b))) {
        log("SPARTAN_CONTACT unavailable: native function signature mismatch");return;
    }
    static Hook hook;
    contact_ray=reinterpret_cast<NativeContactRay>(ray);
    write_function_override(melee,hook,reinterpret_cast<const void *>(player_melee_contact),&original_player_melee);
    log("SPARTAN_CONTACT native melee and collision ray bound (CE 1.10)");
}
