// SPDX-License-Identifier: GPL-3.0-only
// Execute the actual spawn queue against a deterministic fake engine, not Halo.
#include "../source/chimera/src/chimera/settings_panels/spawn_policy.hpp"
#include "../source/chimera/src/chimera/settings_panels/action_policy.hpp"
#include <vector>
#include <string>
#include <algorithm>
#include <cstring>
#include <cstddef>
#include <cctype>
#include <iostream>
#include <cstdlib>
using namespace Chimera::SettingsPanels;
using ULONGLONG=unsigned long long;
struct ID {
    union {std::uint32_t whole_id=~0U;struct {std::uint16_t index,id;} index;};
    static ID null_id(){return {};}
    bool is_null() const{return whole_id==~0U;}
    bool operator==(const ID &o)const{return whole_id==o.whole_id;}
};
using TagID=ID;using ObjectID=ID;
enum TagClassInt {TAG_CLASS_GLOBALS,TAG_CLASS_VEHICLE,TAG_CLASS_WEAPON,TAG_CLASS_EQUIPMENT,TAG_CLASS_GBXMODEL,TAG_CLASS_MODEL,TAG_CLASS_MODEL_ANIMATIONS,TAG_CLASS_EFFECT};
enum {OBJECT_TYPE_BIPED,OBJECT_TYPE_VEHICLE,OBJECT_TYPE_WEAPON,OBJECT_TYPE_EQUIPMENT};
struct Point3D {float x=0,y=0,z=0;};
struct Obj {
    TagID definition_index;
    struct {ObjectID parent_object_index;Point3D position;int type=0;float bounding_sphere_radius=.3F;} object;
    struct {Point3D aiming_vector{1,0,0};} unit;
};
struct Tag {TagClassInt primary_class=TAG_CLASS_GLOBALS;TagID id;char *path=nullptr;std::byte *data=nullptr;};
std::array<Tag,10> tags;
std::array<std::array<char,256>,10> paths;
std::array<std::array<std::byte,1536>,10> data;
std::array<std::byte,320> weapon_list;
struct TagDataHeader {Tag *tag_array=tags.data();unsigned tag_count=tags.size();} header;
struct ObjectTable {
    unsigned current_size=0,count=0,max_elements=2048;
    std::array<Obj,2048> rows;std::array<ID,2048> ids;
    Obj *get_dynamic_object(ID id){return !id.is_null() && id.index.index<current_size && ids[id.index.index]==id?&rows[id.index.index]:nullptr;}
    Obj *get_dynamic_object(unsigned i){return i<current_size && !ids[i].is_null()?&rows[i]:nullptr;}
    static ObjectTable &get_object_table();
} table;
ObjectTable &ObjectTable::get_object_table(){return table;}
ULONGLONG clock_ms=10000;
ULONGLONG GetTickCount64(){return clock_ms;}
bool alive=true,gameplay_available=true;
Obj actor;
Obj *local_unit(){return alive?&actor:nullptr;}
bool gameplay_cheats_available(){return gameplay_available && alive;}
TagDataHeader &get_tag_data_header(){return header;}
const void *get_tag_data_address(){return &header;}
bool copy_memory(const void *from,void *to,std::size_t size){if(!from)return false;std::memcpy(to,from,size);return true;}
struct {unsigned generation=1;} world;
std::string action_result;
std::vector<std::string> events;
void log(const std::string &s){events.push_back(s);}
unsigned create_calls=0,salt=10;
bool wraith_effect_suppressed=false;
ID spawn_object(TagID tag,float x,float y,float z,ID) {
    if(tag==tags[3].id){ID effect;std::memcpy(&effect,data[3].data()+0xAC,4);wraith_effect_suppressed=effect.is_null();}
    ++create_calls;unsigned i=0;while(i<table.current_size && !table.ids[i].is_null())++i;
    if(i>=table.max_elements)return {};
    ID id;id.index.index=i;id.index.id=++salt;
    auto &o=table.rows[i];o={};o.definition_index=tag;o.object.position={x,y,z};
    o.object.type=tags[tag.index.index].primary_class==TAG_CLASS_VEHICLE?OBJECT_TYPE_VEHICLE:
        tags[tag.index.index].primary_class==TAG_CLASS_WEAPON?OBJECT_TYPE_WEAPON:OBJECT_TYPE_EQUIPMENT;
    o.object.bounding_sphere_radius=.3F;table.ids[i]=id;table.current_size=std::max(table.current_size,i+1);++table.count;return id;
}
#include "../source/chimera/src/chimera/settings_panels/spawn.inc"
unsigned checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
void setup() {
    static_assert(sizeof(void*)==4);
    spawn_forget();table={};actor={};alive=gameplay_available=true;create_calls=0;events.clear();clock_ms+=10000;world.generation=1;header={};
    for(unsigned i=0;i<tags.size();++i) {
        data[i].fill({});paths[i].fill(0);TagID id;id.whole_id=0x12340000+i;
        tags[i]={TAG_CLASS_GLOBALS,id,paths[i].data(),data[i].data()};
    }
    const char *names[]={"globals\\globals","vehicles\\warthog\\warthog","vehicles\\ghost\\ghost","vehicles\\wraith\\wraith",
        "weapons\\pistol\\pistol","weapons\\assault rifle\\assault rifle","powerups\\over shield","powerups\\health pack"};
    for(unsigned i=0;i<8;++i)std::strcpy(paths[i].data(),names[i]);
    for(unsigned i=1;i<4;++i){tags[i].primary_class=TAG_CLASS_VEHICLE;float r=.5F;std::memcpy(data[i].data()+4,&r,4);}
    for(unsigned i=4;i<6;++i)tags[i].primary_class=TAG_CLASS_WEAPON;
    for(unsigned i=6;i<8;++i){tags[i].primary_class=TAG_CLASS_EQUIPMENT;std::uint16_t type=i-5;std::memcpy(data[i].data()+0x308,&type,2);}
    tags[8].primary_class=TAG_CLASS_GBXMODEL;tags[9].primary_class=TAG_CLASS_MODEL_ANIMATIONS;
    for(unsigned i=4;i<6;++i){std::memcpy(data[i].data()+0x468,&tags[8].id,4);std::memcpy(data[i].data()+0x478,&tags[9].id,4);}
    unsigned count=2;auto *ptr=weapon_list.data();std::memcpy(data[0].data()+0x14C,&count,4);std::memcpy(data[0].data()+0x150,&ptr,4);
    for(unsigned i=0;i<count;++i)std::memcpy(weapon_list.data()+16*i+12,&tags[4+i].id,4);
}
void drain() {for(unsigned tick=0;tick<100 && spawn_busy();++tick){auto before=create_calls;spawn_step();check(create_calls-before<=1,"at most one native creation per tick");clock_ms+=34;}check(!spawn_busy(),"bounded queue completes");}
bool logged(const char *reason){return std::any_of(events.begin(),events.end(),[&](const auto &s){return s.find(reason)!=s.npos;});}
int main() {
    setup();tags[8].primary_class=TAG_CLASS_EFFECT;
    std::strcpy(paths[8].data(),"vehicles\\wraith\\effects\\burning");
    std::memcpy(data[3].data()+0xAC,&tags[8].id,4);
    spawn_loaded(3);drain();
    check(wraith_effect_suppressed,"stock Wraith creation explosion absent during native spawn");
    ID restored;std::memcpy(&restored,data[3].data()+0xAC,4);
    check(restored==tags[8].id,"creation effect restored immediately for mission objects");
    check(logged("suppressed=stock_wraith_burning"),"scoped suppression recorded");
    setup();tags[8].primary_class=TAG_CLASS_EFFECT;std::strcpy(paths[8].data(),"custom_effect");
    std::memcpy(data[3].data()+0xAC,&tags[8].id,4);spawn_loaded(3);drain();
    check(!wraith_effect_suppressed,"unrecognized custom creation effect preserved");

    setup();spawn_loaded(3);check(create_calls==0 && spawn_busy(),"request only queues work");
    spawn_step();check(create_calls==1,"first tick creates one object");
    spawn_step();spawn_step();check(create_calls==1,"cooldown ticks do no creation");drain();check(create_calls==3,"each eligible vehicle created once");
    clock_ms+=2000;spawn_loaded(3);drain();check(create_calls==3 && logged("nearby_duplicate"),"repeated nearby request cannot pile duplicate vehicles");
    for(unsigned i=0;i<20;++i){actor.object.position.x+=40;clock_ms+=2000;spawn_loaded(3);drain();}
    check(create_calls==12 && spawn_ledger.count(SpawnKind::Vehicle)==12,"global owned vehicle quota despite moving around");
    setup();spawn_loaded(1);drain();check(create_calls==2 && spawn_ledger.count(SpawnKind::Weapon)==2,"weapons use bounded native globals list");
    for(unsigned i=0;i<100;++i){actor.object.position.x+=40;clock_ms+=2000;spawn_loaded(1);drain();}
    check(create_calls==32,"weapon quota survives repeated requests");
    setup();spawn_loaded(2);drain();check(create_calls==2,"loaded powerups retained");
    auto consumed=table.ids[0];table.ids[0]={};--table.count;clock_ms+=2000;spawn_loaded(2);drain();
    check(create_calls==3 && spawn_ledger.count(SpawnKind::Powerup)==2,"consumed powerup can be replenished without duplicate unconsumed item");
    setup();spawn_loaded(3);spawn_step();spawn_cancel();check(create_calls==1 && !spawn_busy(),"checkpoint cancels pending batch");
    check(spawn_ledger.count(SpawnKind::Vehicle)==1,"checkpoint cannot erase ownership budget");
    auto old=table.ids[0];table.ids[0].index.id++;spawn_prune();check(spawn_ledger.count(SpawnKind::Vehicle)==0,"salted recycled slot is pruned");
    setup();spawn_loaded(1);gameplay_available=false;spawn_step();check(create_calls==0 && !spawn_busy(),"disallowed session cannot start a queued batch");
    setup();spawn_loaded(1);spawn_step();gameplay_available=false;spawn_step();
    check(create_calls==1 && !spawn_busy() && spawn_ledger.count(SpawnKind::Weapon)==1,
        "peer arrival cancels queued spawns while completed creations retain their receipts");
    setup();spawn_loaded(1);++world.generation;spawn_step();check(create_calls==0 && !spawn_busy(),"old map cannot finish queued spawn");
    setup();spawn_loaded(1);alive=false;spawn_step();check(create_calls==0,"dead player cancels spawn");
    setup();actor.object.parent_object_index.whole_id=3;spawn_loaded(3);check(!spawn_busy(),"inside vehicle request denied");
    setup();table.count=1800;spawn_loaded(2);drain();check(create_calls==0 && logged("engine_headroom"),"reserve engine capacity");
    setup();table.count=1033;spawn_loaded(2);drain();check(create_calls==2,"stock campaign above 1024 retains legitimate spawn headroom");
    setup();spawn_loaded(4);drain();check(create_calls==1,"Warthog only action preserved");spawn_loaded(4);check(!spawn_busy(),"button spam cooldown");
    setup();unsigned empty=0;std::memcpy(data[0].data()+0x14C,&empty,4);spawn_loaded(1);drain();check(create_calls==2,"empty stock globals list uses loaded first person weapons");
    setup();std::memcpy(data[0].data()+0x14C,&empty,4);ID missing;std::memcpy(data[4].data()+0x468,&missing,4);spawn_loaded(1);drain();check(create_calls==1,"NPC weapon without first person model excluded");
    setup();unsigned invalid=21;std::memcpy(data[0].data()+0x14C,&invalid,4);spawn_loaded(1);check(!spawn_busy(),"malformed weapon list rejected");
    setup();spawn_loaded(1);tags[4].primary_class=TAG_CLASS_GLOBALS;drain();check(create_calls==1 && logged("tag_changed"),"revalidate tag before native creation");
    setup();spawn_loaded(4);drain();spawn_forget();check(spawn_ledger.count(SpawnKind::Vehicle)==0,"map unload forgets receipts");
    std::cout<<"PASS "<<checks<<" actual spawn runtime fixture checks (mock engine, not Halo)\n";
}
