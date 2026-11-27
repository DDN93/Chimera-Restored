// SPDX-License-Identifier: GPL-3.0-only
// Executes the production shield contact implementation in a deterministic world.
#include "../source/chimera/src/chimera/settings_panels/spartan_shield_model.hpp"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace Chimera::SettingsPanels;
struct ID {unsigned id=~0U;static ID null_id(){return {};}bool is_null()const{return id==~0U;}bool operator==(const ID &)const=default;};
using ObjectID=ID;using TagID=ID;
enum {OBJECT_TYPE_SCENERY=6,OBJECT_TYPE_WEAPON=2,TAG_CLASS_SCENERY=1,TAG_CLASS_MODEL_COLLISION_GEOMETRY=2,TAG_CLASS_WEAPON=3,TAG_CLASS_DAMAGE_EFFECT=4,CAMERA_FIRST_PERSON=0,MAXIMUM_WEAPONS_PER_UNIT=4};
struct Point3D {float x=0,y=0,z=0;};
struct Object {TagID definition_index;struct {int type=6;ID parent_object_index;float shield_vitality=1;Point3D position;} object;struct {unsigned current_weapon_index=0;ID weapon_object_indices[4]={{3},{},{},{}};} unit;};
Object player{},shield{},weapon{};
struct ObjectTable {static ObjectTable &get_object_table(){static ObjectTable t;return t;}Object *get_dynamic_object(ID id){return id.id==2?&shield:id.id==3?&weapon:nullptr;}};
std::array<std::byte,0x400> scenery{},collision_data{},weapon_data{};
std::array<std::byte,0x2A0> effect_data{};
char path[64]="scenery\\c_field_generator\\c_field_generator";
struct Tag {ID id;int type;std::byte *data;char *path=nullptr;};
Tag tags[]={{ID{2},1,scenery.data(),path},{ID{3},2,collision_data.data()},{ID{4},3,weapon_data.data()},{ID{5},4,effect_data.data()}};
bool campaign=true,on_player=true,freecam=false,ray_hit=true;int ray_type=3;unsigned damage_calls=0;
float native_damage=.5F;
SpartanConfig config=books_spartan();
bool gameplay_cheats_available(){return campaign;}Object *local_unit(){return &player;}
struct Player {ID object_id{1};} local;
Player *local_player(){return &local;}ID get_client_player_id(){return ID{9};}
SpartanConfig runtime_spartan(){return effective_spartan(config,config.overshield.enabled);}
bool free_camera(){return freecam;}int camera_type(){return CAMERA_FIRST_PERSON;}
struct Camera {Point3D position{},orientation[1]={{1,0,0}};};Camera camera_data(){return {};}
Tag *checked_spartan_tag(ID id,int type){for(auto &t:tags)if(t.id==id && t.type==type)return &t;return nullptr;}
bool copy_memory(const void *p,void *to,std::size_t n){if(!p)return false;std::memcpy(to,p,n);return true;}
void log(const std::string &){}
unsigned checks=0;void check(bool v,const char *why){++checks;if(!v){std::cerr<<why<<'\n';std::exit(1);}}
bool ray(std::uint32_t,const Point3D *,const Point3D *,ID,void *out){std::int16_t type=ray_type;ID id{2};std::memcpy(out,&type,2);std::memcpy(static_cast<std::byte *>(out)+0x38,&id,4);return ray_hit;}
auto contact_ray=ray;
void apply_damage(ID,ID,float,ID,ID);
#include "../source/chimera/src/chimera/settings_panels/spartan_shield.inc"
template<class T> void put(auto &a,unsigned off,T v){std::memcpy(a.data()+off,&v,sizeof(v));}
void apply_damage(ID target,ID effect,float multiplier,ID causer,ID source) {
    ++damage_calls;check(target.id==2 && effect.id==5 && causer.id==9 && source.id==1,"correct attribution");
    check(multiplier==.70F,"only shield balance scale, no pre-applied Spartan factor");
    check(tags[3].data!=effect_data.data(),"isolated temporary effect");
    std::uint32_t flags;std::memcpy(&flags,tags[3].data+0x1C8,4);check(flags==(5U|64U),"only shield flag added");
    for(unsigned i=0x1F4;i<0x200;++i)check(tags[3].data[i]==std::byte{},"no impulse");
    check(capture_shield_contact(ID{1}).object.is_null(),"nested contact blocked");
    // Stand-in for the native engine + existing Spartan damage hook, not an
    // assertion of real Halo shield behavior (that requires an in-game test).
    shield.object.shield_vitality-=native_damage*multiplier*spartan_damage_factor(runtime_spartan(),6,false,true);
}
void reset() {
    player.definition_index={1};weapon.definition_index={4};campaign=true;freecam=false;ray_hit=true;ray_type=3;config=books_spartan();player.object.parent_object_index={};
    shield.object.type=6;shield.object.shield_vitality=1;shield.definition_index={2};weapon.object.type=2;
    put(scenery,0x7C,ID{3});put(collision_data,0,std::uint32_t{0});put(collision_data,4,std::uint16_t{1});
    put(collision_data,0xCC,100.0F);put(collision_data,0xD2,std::uint16_t{16});put(weapon_data,0x3A0,ID{5});
    effect_data.fill(std::byte{});put(effect_data,0x1C6,std::uint16_t{6});put(effect_data,0x1C8,std::uint32_t{5});
    put(effect_data,0x1D0,40.0F);put(effect_data,0x1D4,50.0F);put(effect_data,0x1D8,60.0F);put(effect_data,0x240,1.0F);
    damage_calls=0;native_damage=.5F;
}
int main() {
    reset();auto hit=capture_shield_contact(ID{1});check(!hit.object.is_null(),"stock shield selected");
    const auto original=effect_data;finish_shield_contact(hit,ID{1});
    check(damage_calls==1 && std::abs(shield.object.shield_vitality-.475F)<.000001F,"Books factor once with 70 percent shield scale");
    check(effect_data==original && tags[3].data==effect_data.data() && !shield_contact_busy,"effect restored");
    reset();hit=capture_shield_contact(ID{1});shield.object.shield_vitality=.8F;finish_shield_contact(hit,ID{1});check(damage_calls==0,"native hit never doubled");
    for(int block=0;block<8;++block){reset();if(block==0)campaign=false;if(block==1)config.mode=SpartanMode::Original;if(block==2)config.shield_melee=false;if(block==3)player.object.parent_object_index={8};if(block==4)freecam=true;if(block==5)ray_hit=false;if(block==6)ray_type=1;if(block==7)shield.object.type=7;check(capture_shield_contact(ID{1}).object.is_null(),"invalid context excluded");}
    reset();check(capture_shield_contact(ID{8}).object.is_null(),"NPC excluded");
    reset();hit=capture_shield_contact(ID{1});shield.definition_index={88};finish_shield_contact(hit,ID{1});check(damage_calls==0,"object reuse excluded");
    reset();put(collision_data,0,std::uint32_t{32});check(capture_shield_contact(ID{1}).object.is_null(),"scripted/explosive-only collision excluded");
    reset();hit=capture_shield_contact(ID{1});config=custom_spartan();config.melee=2;config.overshield.enabled=true;config.overshield.melee_on=true;config.overshield.melee=3;finish_shield_contact(hit,ID{1});check(std::abs(shield.object.shield_vitality+.05F)<.000001F,"overshield uses effective damage once with shield scale");
    for(float native:{.5F,.55F,.6F})for(float strength:{1.0F,1.5F,3.0F}) {
        reset();native_damage=native;config=custom_spartan();config.melee=strength;
        const auto untouched=effect_data;
        while(shield.object.shield_vitality>0 && damage_calls<8) {
            hit=capture_shield_contact(ID{1});finish_shield_contact(hit,ID{1});
            check(effect_data==untouched && tags[3].data==effect_data.data(),"shared weapon damage unchanged after each shield hit");
        }
        check(damage_calls==(strength==1?3U:strength==1.5F?2U:1U),"50-60 native damage: 3 hits at 1x, 2 at Books strength, 1 at 3x");
    }
    for(int type:{0,1,2,3,4,5,7}) {
        reset();shield.object.type=type;
        hit=capture_shield_contact(ID{1});finish_shield_contact(hit,ID{1});
        check(damage_calls==0,"bipeds vehicles and other object classes never receive shield balance");
    }
    check(!field_generator_path("scenery\\door\\door") && !field_generator_path("scenery\\c_field_generator\\c_field_generator_fake"),"exact allowlist");
    for(float amount:{0.0F,-1.0F,NAN,INFINITY})check(!shield_needs_contact(amount,amount),"invalid shield state");
    reset();auto malformed=effect_data;put(malformed,0x1C6,std::uint16_t{2});check(!shield_melee_effect(malformed),"non-melee effect excluded");
    malformed=effect_data;put(malformed,0x1C8,std::uint32_t{512});check(!shield_melee_effect(malformed),"shield-skipping custom effect not overridden");
    malformed=effect_data;put(malformed,0x240,0.0F);check(!shield_melee_effect(malformed),"custom immunity preserved");
    std::cout<<"PASS "<<checks<<" shield runtime checks\n";
}
