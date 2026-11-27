// SPDX-License-Identifier: GPL-3.0-only
// Runs the actual impact/acceleration implementation against a tiny fake world.
#include "../source/chimera/src/chimera/settings_panels/spartan_model.hpp"
#include "../source/chimera/src/chimera/font_categories/panel_input.hpp"
#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <iostream>
#include <cstdlib>
#include <chrono>
using namespace Chimera::SettingsPanels;
struct ID {std::uint32_t whole_id=~0U;static ID null_id(){return {};};bool is_null()const{return whole_id==~0U;}bool operator==(const ID&)const=default;};
using ObjectID=ID;using TagID=ID;
enum {OBJECT_TYPE_BIPED=0,OBJECT_TYPE_VEHICLE=1,OBJECT_TYPE_WEAPON=2,OBJECT_TYPE_EQUIPMENT=3,OBJECT_TYPE_GARBAGE=4,TAG_CLASS_BIPED=1,TAG_CLASS_GLOBALS=2,TAG_CLASS_VEHICLE=3,TAG_CLASS_WEAPON=4,TAG_CLASS_EQUIPMENT=5,TAG_CLASS_GARBAGE=6,TAG_CLASS_DAMAGE_EFFECT=7};
enum {OBJECT_DATA_FLAGS_ON_GROUND_BIT=1,OBJECT_DATA_FLAGS_AT_REST_BIT=5};
struct Vec {float x=0,y=0,z=0;};
struct ObjectData {int type=0;float body_vitality=1;float bounding_sphere_radius=0;ObjectID parent_object_index{};int owner_team_index=3;Vec position,translational_velocity;bool network_at_rest=true;unsigned flags=34;};
struct Object {TagID definition_index{7};ObjectData object;};
using UnitDynamicObject=Object;
struct TestBiped:Object {std::uint32_t physics_flags=0;};
Object actor;TestBiped victim;bool present=true;
struct ObjectTable {static ObjectTable &get_object_table(){static ObjectTable t;return t;}Object *get_dynamic_object(ID id){return present && id.whole_id==42?&victim:nullptr;}};
struct Tag {ID id;int primary_class;std::byte *data;const char *path=nullptr;};
std::array<std::byte,512> biped{},globals{},info{},damage_data{};
Tag tags[]={{ID{7},TAG_CLASS_BIPED,biped.data()},{ID{8},TAG_CLASS_GLOBALS,globals.data()},{ID{9},TAG_CLASS_DAMAGE_EFFECT,damage_data.data()}};
struct Header {Tag *tag_array=tags;unsigned tag_count=3;} header;
struct {unsigned generation=1;} world;
bool object_table_ready(){return true;}Object *local_unit(){return &actor;}
Tag *checked_spartan_tag(ID id,int type){for(auto &t:tags)if(t.id==id && t.primary_class==type)return &t;return nullptr;}
Header &get_tag_data_header(){return header;}
unsigned memory_reads=0,effective_reads=0;
bool copy_memory(const void *p,void *to,std::size_t n){if(!p)return false;++memory_reads;std::memcpy(to,p,n);return true;}
bool writable_float(float *p){return p!=nullptr;}
bool spartan_trace_enabled(){return true;}
unsigned impacts=0,acceleration_writes=0;void log(const std::string &s){if(s.starts_with("SPARTAN_IMPACT"))++impacts;if(s.starts_with("SPARTAN_ACCEL_APPLIED"))++acceleration_writes;}
SpartanConfig spartan_config=books_spartan();
bool test_hulk=false;

SpartanConfig runtime_spartan(){++effective_reads;return effective_spartan(spartan_config,test_hulk);}
#include "../source/chimera/src/chimera/settings_panels/spartan_impact.inc"
using PlayerID=ID;
struct TestPlayer {ObjectID object_id{99};} test_player;
bool gameplay_available=true;
bool gameplay_cheats_available(){return gameplay_available;}
TestPlayer *local_player(){return &test_player;}
ID get_client_player_id(){return ID{3};}
struct DamageTimer {};
unsigned damage_ambient_skipped=0,damage_category_reads=0,spartan_damage_logs=0;
constexpr unsigned damage_category_offset=0x1C6;
VehicleMeleeCredit vehicle_melee_credit;
#include "../source/chimera/src/chimera/settings_panels/spartan_damage.inc"
#ifdef SPARTAN_DAMAGE_BASELINE
bool campaign_available(){return true;}
#define spartan_damage spartan_damage_before
#include SPARTAN_DAMAGE_BASELINE
#undef spartan_damage
#endif
unsigned checks=0;void check(bool x,const char *why){++checks;if(!x){std::cerr<<why<<'\n';std::exit(1);}}
void reset(){test_hulk=false;tags[0].primary_class=TAG_CLASS_BIPED;spartan_config=books_spartan();forget_impacts();world.generation=1;actor={};actor.object.owner_team_index=1;victim={};victim.object.position.x=1;present=true;impacts=0;float scale=.9F;std::memcpy(biped.data()+32,&scale,4);}
void hit(){observe_melee(ID{42},6,true,1.5F);}
int main(){
 {
  float scalar=.9F;
  SpartanSpeedLease lease;
  check(lease.apply(scalar,1.2F,7) && scalar==1.2F,"solo LAN owns its applied player scalar");
  check(!lease.apply(scalar,1.2F,7),"solo LAN repeated ticks never compound");
  check(!lease.restore(scalar,8) && scalar==1.2F,"LAN cleanup rejects reused player slot");
  check(lease.restore(scalar,7) && scalar==.9F,"LAN cleanup restores original custom map scalar");
  lease.apply(scalar,1.2F,7);
  scalar=.8F;
  check(!lease.restore(scalar,7) && scalar==.8F,"LAN cleanup preserves a newer native/script change");
  lease.apply(scalar,1.3F,7);
  check(lease.restore(scalar,7) && scalar==.8F,"next LAN application captures the changed original");
 }
 {
  reset();
  gameplay_available=false;
  auto target=ObjectID{42};
  auto effect=TagID{9};
  auto player=PlayerID{3};
  auto source=ObjectID{99};
  float native_multiplier=2.0F;
  const auto reads=memory_reads;
  check(spartan_damage(target,effect,native_multiplier,player,source) && native_multiplier==2.0F,
        "damage hook leaves native damage intact once session eligibility changes");
  check(memory_reads==reads,"blocked session damage does not inspect effect tags");
  gameplay_available=true;
 }
 {
  const auto books=books_spartan();
  auto custom=custom_spartan(books);
  custom.jump=1.2F;custom.overshield.enabled=true;custom.overshield.jump_on=true;custom.overshield.jump=1.3F;
  const auto powered=effective_spartan(custom,true);
  constexpr float baseline=.07F;
  check(std::fabs(spartan_jump_impulse(baseline,books,false)-baseline*books.jump)<1e-6F,"Books jump without native cheat");
  check(spartan_jump_impulse(baseline,books,true)==baseline,"Native Super jump without Books multiplier");
  check(spartan_jump_impulse(baseline,powered,true)==baseline,"Native Super jump without Custom overshield multiplier");
  check(std::fabs(spartan_jump_impulse(baseline,powered,false)-baseline*powered.jump)<1e-6F,"Custom jump returns after native cheat");
 }
 {using namespace Chimera::FontCategories;
  unsigned drain=2;
  PanelPointer pointer;
  pointer.update(100,100,true,20,20,640,480,0);
  pointer.update(110,105,true,30,25,640,480,200);
  check(pointer.x==110 && pointer.y==105,"desktop and native motion counted once");
  pointer.update(110,105,true,32,27,640,480,250);
  check(pointer.x==110 && pointer.y==105,"delayed native echo does not duplicate desktop movement");
  pointer.update(110,105,true,32,27,640,480,400);
  pointer.update(110,105,true,37,31,640,480,600);
  check(pointer.x==115 && pointer.y==109,"stationary desktop uses moving native UI cursor");
  pointer.update(112,106,true,37,30,640,480,800);
  check(pointer.x==117 && pointer.y==110,"desktop resumes without snapping to stale position");
  pointer.update(112,106,false,500,400,640,480,1000);
  pointer.update(112,106,true,500,400,640,480,1200);
  check(pointer.x==117 && pointer.y==110,"pause transition does not jump to native absolute position");
  pointer.reset();pointer.update(200,150,true,0,0,640,480,1400);
  check(pointer.x==200 && pointer.y==150,"reopen discards old cursor history");
  check(panel_blocks_gameplay(true,true,0,false,true),"open panel blocks gameplay");
  // Simulate W held throughout close: no dependency on key release.
  for(int i=0;i<2;++i){check(panel_blocks_gameplay(true,false,drain,false,true),"bounded close drain");consume_panel_drain(drain);}
  check(!panel_blocks_gameplay(true,false,drain,false,true),"stale lease with held movement cannot block closed panel");
  check(!panel_blocks_gameplay(true,true,2,false,false),"focus loss releases consumption");
  check(panel_blocks_gameplay(true,false,0,true,true),"free camera retains intentional input consumption");
  check(!panel_blocks_gameplay(true,false,0,false,true),"return from camera immediately frees input");
 }

 VehicleMeleeCredit credit;credit.begin();credit.record(42);credit.active=false;
 check(!credit.permits(42) && credit.permits(43),"native damaged vehicle never receives fallback twice");
 credit.begin();for(unsigned i=0;i<33;++i)credit.record(i);credit.active=false;
 check(!credit.permits(100),"credit overflow conservatively suppresses fallback");
 credit.begin();credit.active=false;credit.record(12);check(credit.permits(12),"fallback damage cannot pollute native credit");
 std::array<std::byte,0x2A0> damage{};std::uint16_t cat=6;std::memcpy(damage.data()+0x1C6,&cat,2);
 const auto original=damage;check(vehicle_melee_effect(damage),"melee effect clone accepted");
 for(unsigned i=0;i<damage.size();++i)if(i<0x214 || i>=0x220)check(damage[i]==original[i],"clone preserves damage flags and nonmetal materials");
 float metal=0;std::memcpy(&metal,damage.data()+0x21C,4);check(metal==1,"metal gains damage response");
 cat=2;std::memcpy(damage.data()+0x1C6,&cat,2);check(!vehicle_melee_effect(damage),"non melee effects rejected");
 SpartanSpeedState lease;
 float speed=1.5F;SpartanConfig config;
 check(lease.apply(speed,config,7) && speed==1,"startup Original repairs a Custom checkpoint scalar");
 config=books_spartan();lease.apply(speed,config,7);check(std::abs(speed-1.2F)<.00001F,"Books uses an absolute scalar, not saved speed");
 config=custom_spartan();config.speed=1.5F;lease.apply(speed,config,7);
 const float checkpoint=speed;
 for(int cycle=0;cycle<100;++cycle) {
  speed=checkpoint;lease.invalidate();lease.apply(speed,config,7);
  check(speed==1.5F,"Custom checkpoint restore never accumulates");
  config=books_spartan();lease.apply(speed,config,7);check(std::abs(speed-1.2F)<.00001F,"Books after restored Custom stays 1.2");
  config={};lease.invalidate();lease.apply(speed,config,7);check(speed==1,"Original always restores unit scalar");
  speed=checkpoint;lease.invalidate();lease.apply(speed,config,7);check(speed==1,"checkpoint while Original is reconciled");
  config=custom_spartan();config.speed=1.5F;
 }
 config={};lease.invalidate();lease.apply(speed,config,7);speed=.7F;
 check(!lease.apply(speed,config,7) && std::abs(speed-.7F)<.00001F,"Original does not continuously fight external scripts");
 lease.apply(speed,config,8);check(speed==1,"new player identity is normalized");
 static_assert(sizeof(void*)==4,"Run this fixture as i686, matching cached pointer layout");
 for(auto pair:std::array<std::array<int,2>,4>{{{OBJECT_TYPE_VEHICLE,TAG_CLASS_VEHICLE},{OBJECT_TYPE_WEAPON,TAG_CLASS_WEAPON},{OBJECT_TYPE_EQUIPMENT,TAG_CLASS_EQUIPMENT},{OBJECT_TYPE_GARBAGE,TAG_CLASS_GARBAGE}}}) {
  reset();victim.object.type=pair[0];tags[0].primary_class=pair[1];victim.physics_flags=0xDEADBEEF;
  spartan_config=custom_spartan();test_hulk=true;spartan_config.overshield.enabled=true;spartan_config.overshield.push_on=true;spartan_config.overshield.push_amount=2;spartan_config.overshield.launch_always=true;hit();observe_melee(ID{42},0,false,1);hit();finish_impacts();check(impacts==1 && victim.object.translational_velocity.z>.2F,"mobile object pushed without death");
  check(victim.physics_flags==0xDEADBEEF,"mobile object never writes biped extension");
  reset();victim.object.type=pair[0];tags[0].primary_class=pair[1];victim.object.parent_object_index={13};hit();finish_impacts();check(impacts==0,"attached mobile object excluded");
  reset();victim.object.type=pair[0];tags[0].primary_class=pair[1];float zero=0;std::memcpy(biped.data()+32,&zero,4);hit();finish_impacts();check(impacts==0,"immovable mobile tag excluded");
 }
 // Balanced live vehicle: no lift; lethal transition: launch. Non-melee death loses credit.
 for(float response:{.05F,.07F})for(bool lethal:{false,true})for(bool always:{false,true}) {
  reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
  std::memcpy(biped.data()+32,&response,4);spartan_config.launch_always=always;
  hit();if(lethal)victim.object.body_vitality=0;finish_impacts();
  const auto z=victim.object.translational_velocity.z;
  if(always)check(std::abs(z-mobile_melee_impulse(response,1).vertical)<.000001F,"heavy vehicle always-launch envelope unchanged");
  else if(lethal)check(z>=.075F && z<=.09F,"heavy lethal vehicle has bounded visible-launch envelope");
  else check(z==0,"heavy nonlethal gentle hit still adds no lift");
 }
 check(lethal_vehicle_impulse(0,1).vertical==0 && lethal_vehicle_impulse(.05F,0).vertical==0,"lethal envelope retains invalid/immovable rejection");
 check(lethal_vehicle_impulse(.05F,2).vertical==mobile_melee_impulse(.05F,2).vertical,"2x heavy launch maximum remains unchanged");
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
 hit();finish_impacts();check(impacts==1 && victim.object.translational_velocity.z==0 && victim.object.translational_velocity.x<.03F,"Books light vehicle jolt without lift");
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
 hit();victim.object.body_vitality=0;finish_impacts();check(victim.object.translational_velocity.z>.05F,"Books lethal vehicle launch");
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
 hit();observe_melee(ID{42},2,false,1);victim.object.body_vitality=0;finish_impacts();check(victim.object.translational_velocity.z==0,"unrelated damage cannot earn lethal launch");
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;victim.object.body_vitality=0;
 hit();finish_impacts();check(victim.object.translational_velocity.z==0,"pre-existing wreck is not a new lethal hit");
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
 hit();observe_melee(ID{42},0,false,1);victim.object.body_vitality=0;confirm_vehicle_kill(ID{42});finish_impacts();
 check(victim.object.translational_velocity.z>.05F,"synchronous melee explosion retains confirmed lethal launch");
 reset();victim.object.type=99;hit();finish_impacts();check(impacts==0,"unsupported scenery type excluded");
 reset();hit();victim.object.body_vitality=0;finish_impacts();check(impacts==1 && victim.object.translational_velocity.x>0,"lethal melee applies push");
 check(victim.physics_flags==3 && victim.object.flags==0,"wake corpse and select airborne physics without disabling collision");
 reset();spartan_config.push_amount=1.25F;hit();victim.object.body_vitality=0;finish_impacts();check(std::abs(victim.object.translational_velocity.x-melee_impulse(.9F,1.25F).horizontal)<.000001F,"runtime uses selected push amount");
 reset();victim.physics_flags=32;hit();victim.object.body_vitality=0;finish_impacts();check(impacts==0 && victim.physics_flags==32,"do not tamper with already active limp-body simulation");
 reset();hit();victim.object.body_vitality=0;finish_impacts();
 finish_impacts();check(impacts==1,"one push only");
 reset();spartan_config.melee_push=false;hit();finish_impacts();victim.object.body_vitality=0;finish_impacts();check(impacts==0,"nonlethal melee expires before later death");
 reset();victim.object.body_vitality=0;hit();finish_impacts();check(impacts==0,"corpse cannot be punched repeatedly");
 reset();hit();observe_melee(ID{42},2,false,1);victim.object.body_vitality=0;finish_impacts();check(impacts==0,"later non-melee damage cancels credit");
 reset();hit();present=false;finish_impacts();check(impacts==0,"removed object skipped");
 reset();hit();victim.definition_index={9};victim.object.body_vitality=0;finish_impacts();check(impacts==0,"changed definition skipped");
 reset();hit();world.generation=2;victim.object.body_vitality=0;finish_impacts();check(impacts==0,"map generation invalidates pending damage");
 reset();hit();forget_impacts();victim.object.body_vitality=0;finish_impacts();check(impacts==0,"Original/load clear pending impacts");
 for(int team:{0,1,2,5,6,-1}){reset();victim.object.owner_team_index=team;hit();victim.object.body_vitality=0;finish_impacts();check(impacts==0,"allies and unknown allegiance skipped");}
 reset();victim.object.parent_object_index={13};hit();victim.object.body_vitality=0;finish_impacts();check(impacts==0,"vehicle passenger skipped");
 reset();victim.object.position.x=20;hit();victim.object.body_vitality=0;finish_impacts();check(impacts==0,"remote melee event skipped");
 reset();observe_melee(ID{42},6,false,1);victim.object.body_vitality=0;finish_impacts();check(impacts==0,"NPC melee never enhanced");
 reset();observe_melee(ID{42},6,true,0);victim.object.body_vitality=0;finish_impacts();check(impacts==0,"zero damage never qualifies");
 // All base/overlay combinations run through the actual impact code.
 for(int type:{OBJECT_TYPE_BIPED,OBJECT_TYPE_VEHICLE,OBJECT_TYPE_WEAPON})
 for(bool gentle:{false,true})for(bool onkill:{false,true})for(bool always:{false,true})for(bool dead:{false,true}) {
  reset();victim.object.type=type;tags[0].primary_class=type==OBJECT_TYPE_BIPED?TAG_CLASS_BIPED:type==OBJECT_TYPE_VEHICLE?TAG_CLASS_VEHICLE:TAG_CLASS_WEAPON;
  spartan_config.melee_push=gentle;spartan_config.launch_on_kill=onkill;spartan_config.launch_always=always;
  hit();if(dead)victim.object.body_vitality=0;finish_impacts();
  const bool launch=always || (dead && onkill),push=gentle || launch;
  check(impacts==unsigned(push),"combining checkbox effects applies exactly one impulse");
  check((victim.object.translational_velocity.z>0)==launch,"only selected launch conditions lift target");
  if(!launch)check(victim.object.flags&(1U<<OBJECT_DATA_FLAGS_ON_GROUND_BIT),"gentle push does not force airborne state");
 }
 reset();spartan_config=custom_spartan();spartan_config.melee_push=false;spartan_config.launch_on_kill=false;
 spartan_config.overshield.enabled=true;spartan_config.overshield.launch_always=true;test_hulk=true;
 hit();test_hulk=false;finish_impacts();check(impacts==1 && victim.object.translational_velocity.z>0,"contact snapshot survives overshield expiration until end of tick");
 reset();spartan_config=custom_spartan();spartan_config.overshield={true,true,true,true,true,true,1.5F,3,.5F,1.1F,2,true,true,true,true};
 for(int i=0;i<100;++i) {
  auto active=effective_spartan(spartan_config,true);lease.apply(speed,active,7);check(speed==1.5F,"overshield speed absolute");
  auto base=effective_spartan(spartan_config,false);lease.apply(speed,base,7);check(std::abs(speed-1.2F)<.000001F,"expiration restores base instead of Original or stale speed");
  lease.invalidate();lease.apply(speed,active,7);check(speed==1.5F,"checkpoint with overshield never compounds");
 }
 std::uint32_t count=1;auto *ptr=info.data();std::memcpy(globals.data()+0x170,&count,4);std::memcpy(globals.data()+0x174,&ptr,4);
 auto *run=reinterpret_cast<float*>(info.data()+0x40),*sneak=reinterpret_cast<float*>(info.data()+0x50);*run=.5F;*sneak=.25F;
 forget_acceleration();apply_acceleration(1.2F);check(std::abs(*run-.6F)<.0001F && std::abs(*sneak-.3F)<.0001F,"acceleration scales with speed");
 for(int i=0;i<10000;++i)apply_acceleration(1.2F);
 check(std::abs(*run-.6F)<.0001F,"no tick accumulation");
 check(acceleration_writes==1,"no repeated writes/logging across 10000 unchanged ticks (x87)");
 apply_acceleration(1.5F);check(*run==.75F,"custom uses captured baseline");restore_acceleration();check(*run==.5F && *sneak==.25F,"Original restores exact values");
 apply_acceleration(1.2F);*run=.99F;std::uint32_t before=0,after=0;std::memcpy(&before,run,4);restore_acceleration();std::memcpy(&after,run,4);check(before==after,"do not overwrite another modifier's value");
 // Actual damage hook: unrelated collisions skip category reads and policy.
 reset();victim.object.type=OBJECT_TYPE_VEHICLE;tags[0].primary_class=TAG_CLASS_VEHICLE;
 std::uint16_t category=0;std::memcpy(damage_data.data()+0x1C6,&category,2);
 ID target{42},effect{9},player{},source{};float multiplier=1;
 memory_reads=effective_reads=damage_ambient_skipped=0;
 for(unsigned i=0;i<10000;++i)spartan_damage(target,effect,multiplier,player,source);
 check(memory_reads==0 && effective_reads==0 && damage_ambient_skipped==10000,"ambient flood performs no category reads or effective config queries");
 hit();spartan_damage(target,effect,multiplier,player,source);victim.object.body_vitality=0;finish_impacts();
 check(victim.object.translational_velocity.z==0,"ambient fast path cancels unconfirmed vehicle lethal credit");
 reset();hit();spartan_damage(target,effect,multiplier,player,source);victim.object.body_vitality=0;finish_impacts();
 check(impacts==0,"ambient fast path still cancels stale biped melee");
 reset();category=6;std::memcpy(damage_data.data()+0x1C6,&category,2);player=ID{3};source=ID{99};multiplier=1;
 spartan_damage(target,effect,multiplier,player,source);check(multiplier==1.5F,"player melee damage preserved");
 reset();spartan_config.instant_kill=true;multiplier=1;
 spartan_damage(target,effect,multiplier,player,source);check(multiplier==10000,"eligible melee instant kill preserved");
 reset();category=2;std::memcpy(damage_data.data()+0x1C6,&category,2);target=ID{99};player={};source={};multiplier=1;
 spartan_damage(target,effect,multiplier,player,source);check(std::abs(multiplier-.8F)<.000001F,"incoming combat protection preserved");
 // Exercise the actual hook, not only its policy helper. Increasing melee,
 // enabling shield melee, instant kill or an overshield must never amplify
 // another damage category from the player's weapons.
 const unsigned weapon_checks_before=checks;
 for(auto mode:{SpartanMode::Original,SpartanMode::Books,SpartanMode::Custom})
 for(float melee:{1.0F,1.5F,3.0F})for(bool shield_on:{false,true})
 for(bool lethal:{false,true})for(bool overshield:{false,true})
 for(int target_type:std::array<int,4>{OBJECT_TYPE_BIPED,OBJECT_TYPE_VEHICLE,OBJECT_TYPE_WEAPON,6})
 for(unsigned cat=0;cat<32;++cat)for(float native_factor:{.25F,1.0F,2.5F}) {
     reset();spartan_config.mode=mode;spartan_config.melee=melee;
     spartan_config.shield_melee=shield_on;spartan_config.instant_kill=lethal;
     spartan_config.overshield.enabled=overshield;
     spartan_config.overshield.melee_on=overshield;
     spartan_config.overshield.melee=3;test_hulk=overshield;
     victim.object.type=target_type;category=static_cast<std::uint16_t>(cat);
     std::memcpy(damage_data.data()+0x1C6,&category,2);
     target=ID{42};effect=ID{9};player=ID{3};source=ID{99};multiplier=native_factor;
     check(spartan_damage(target,effect,multiplier,player,source),"weapon event remains enabled");
     float expected=native_factor;
     if(cat==6 && mode!=SpartanMode::Original) {
         const float strength=mode==SpartanMode::Custom && overshield?3.0F:melee;
         expected*=lethal && (target_type==OBJECT_TYPE_BIPED || target_type==OBJECT_TYPE_VEHICLE)?10000.0F:strength;
     }
     check(multiplier==expected,"only player melee category may receive melee or lethal factor");
 }
 std::cout<<"WEAPON_DAMAGE_ISOLATION PASS "<<checks-weapon_checks_before<<" actual-hook checks (mock world)\n";
 reset();category=0;std::memcpy(damage_data.data()+0x1C6,&category,2);target=ID{42};player={};source={};multiplier=1;
 auto bench=[&](auto function,const char *name) {
     memory_reads=effective_reads=0;const auto start=std::chrono::steady_clock::now();
     for(unsigned i=0;i<1000000;++i)function(target,effect,multiplier,player,source);
     const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
     std::cout<<"MOCK_DAMAGE_BENCH "<<name<<" events=1000000 ms="<<elapsed<<" memory_reads="<<memory_reads<<" effective_queries="<<effective_reads<<"\n";
 };
#ifdef SPARTAN_DAMAGE_BASELINE
 bench(spartan_damage_before,"before");
#endif
 bench(spartan_damage,"after");
 std::cout<<"PASS "<<checks<<" actual Spartan runtime fixture checks (mock world, not Halo)\n";
}
