// SPDX-License-Identifier: GPL-3.0-only
// One bounded ray at the native melee moment, never a per-frame map scan.
struct ShieldContact {
    ObjectID object=ObjectID::null_id();TagID definition=TagID::null_id();float before=0;
};
bool shield_contact_busy=false;
Tag *field_generator(ObjectID id) {
    auto *o=ObjectTable::get_object_table().get_dynamic_object(id);
    if(!o || o->object.type!=OBJECT_TYPE_SCENERY || !o->object.parent_object_index.is_null())return nullptr;
    auto *t=checked_spartan_tag(o->definition_index,TAG_CLASS_SCENERY);char path[64]{};
    if(!t || !t->path || !copy_memory(t->path,path,sizeof(path)) || !std::memchr(path,0,sizeof(path)) ||
       !field_generator_path(path))return nullptr;
    TagID collision;
    if(!copy_memory(t->data+0x7C,&collision,4))return nullptr;
    const auto *c=checked_spartan_tag(collision,TAG_CLASS_MODEL_COLLISION_GEOMETRY);
    std::array<std::byte,0x114> header{};
    if(!c || !copy_memory(c->data,header.data(),header.size()))return nullptr;
    std::uint32_t flags=0;std::uint16_t material=0,indirect=0;float vitality=0;
    std::memcpy(&flags,header.data(),4);std::memcpy(&indirect,header.data()+4,2);
    std::memcpy(&vitality,header.data()+0xCC,4);std::memcpy(&material,header.data()+0xD2,2);
    // Match the audited stock shield, not a door or a renamed scripted object.
    if(flags!=0 || indirect!=1 || material!=16 || !std::isfinite(vitality) || vitality<=0)return nullptr;
    return t;
}
ShieldContact capture_shield_contact(ObjectID actor) {
    ShieldContact result;
    if(shield_contact_busy || !contact_ray || !gameplay_cheats_available())return result;
    const auto *p=local_player();const auto *u=local_unit();
    if(!p || !u || !shield_melee_allowed(runtime_spartan(),true,p->object_id==actor,u->object.parent_object_index.is_null()) ||
       free_camera() || camera_type()!=CAMERA_FIRST_PERSON)return result;
    const auto camera=camera_data();auto direction=camera.orientation[0];
    const auto &pos=u->object.position;
    const auto distance=std::hypot(std::hypot(camera.position.x-pos.x,camera.position.y-pos.y),camera.position.z-pos.z);
    const float length=std::hypot(std::hypot(direction.x,direction.y),direction.z);
    if(!std::isfinite(distance) || distance>1.5F || !std::isfinite(length) || length<.9F || length>1.1F)return result;
    direction.x/=length;direction.y/=length;direction.z/=length;
    alignas(4) std::array<std::byte,0x50> collision{};
    constexpr std::uint32_t mask=(1U<<0)|(1U<<5)|(1U<<7)|(1U<<8)|(1U<<9)|(1U<<10)|(1U<<11)|(1U<<12)|(1U<<14)|(1U<<15)|(1U<<16)|(1U<<17);
    if(!contact_ray(mask,&camera.position,&direction,actor,collision.data()))return result;
    std::int16_t type=-1;ObjectID target;
    std::memcpy(&type,collision.data(),2);std::memcpy(&target,collision.data()+0x38,4);
    if(type!=3 || target.is_null() || !field_generator(target))return result;
    const auto *o=ObjectTable::get_object_table().get_dynamic_object(target);
    if(!o || !shield_needs_contact(o->object.shield_vitality,o->object.shield_vitality))return result;
    return {target,o->definition_index,o->object.shield_vitality};
}
void finish_shield_contact(const ShieldContact &hit,ObjectID actor) {
    if(hit.object.is_null() || shield_contact_busy || !gameplay_cheats_available())return;
    const auto *p=local_player();const auto *u=local_unit();
    if(!p || !u || !shield_melee_allowed(runtime_spartan(),true,p->object_id==actor,u->object.parent_object_index.is_null()))return;
    const auto *o=ObjectTable::get_object_table().get_dynamic_object(hit.object);
    if(!o || o->definition_index!=hit.definition || !shield_needs_contact(hit.before,o->object.shield_vitality) || !field_generator(hit.object))return;
    const auto index=u->unit.current_weapon_index;if(index>=MAXIMUM_WEAPONS_PER_UNIT)return;
    const auto *w=ObjectTable::get_object_table().get_dynamic_object(u->unit.weapon_object_indices[index]);
    if(!w || w->object.type!=OBJECT_TYPE_WEAPON)return;
    const auto *wt=checked_spartan_tag(w->definition_index,TAG_CLASS_WEAPON);TagID effect;
    if(!wt || !copy_memory(wt->data+0x3A0,&effect,4))return;
    auto *tag=checked_spartan_tag(effect,TAG_CLASS_DAMAGE_EFFECT);
    alignas(4) std::array<std::byte,0x2A0> copy{};
    if(!tag || !copy_memory(tag->data,copy.data(),copy.size()) || !shield_melee_effect(copy))return;
    struct Scope {
        Tag *tag;std::byte *original,*temporary;
        Scope(Tag *t,std::byte *p):tag(t),original(t->data),temporary(p){shield_contact_busy=true;tag->data=p;}
        ~Scope(){if(tag->data==temporary)tag->data=original;shield_contact_busy=false;}
    };
    // Only this validated stationary generator gets the 70% balance factor.
    // Native synchronous damage; spartan_damage applies the current Spartan
    // melee factor exactly once. Shared weapon tags and other targets retain
    // their original damage; NPC/firearm damage never enters this path.
    {Scope scope(tag,copy.data());apply_damage(hit.object,effect,ground_shield_melee_scale,get_client_player_id(),actor);}
    o=ObjectTable::get_object_table().get_dynamic_object(hit.object);
    const auto after=o && o->definition_index==hit.definition?std::to_string(o->object.shield_vitality):"removed";
    log("SPARTAN_SHIELD_MELEE factor="+std::to_string(runtime_spartan().melee)+" before="+std::to_string(hit.before)+" after="+after+
        " shield_scale="+std::to_string(ground_shield_melee_scale)+" effective_factor="+std::to_string(runtime_spartan().melee*ground_shield_melee_scale));
}
