// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/settings_panels/model.hpp"
#include "../source/chimera/src/chimera/settings_panels/input_signature.hpp"
#include "../source/chimera/src/chimera/settings_panels/help.hpp"
#include "../source/chimera/src/chimera/settings_panels/action_policy.hpp"
#include "../source/chimera/src/chimera/settings_panels/spartan_model.hpp"
#include "../source/chimera/src/chimera/settings_panels/spartan_help.hpp"
#include <limits>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <filesystem>
#include <set>
#include <algorithm>
#include <utility>
#include "../source/chimera/src/chimera/settings_panels/exploration_help.hpp"
using namespace Chimera::SettingsPanels;
static unsigned checks=0;
static void require(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
namespace SoloLanFixture {
    WorldLifecycle world;
    bool solo_lan_active=false,private_host=true,host_alive=true,campaign=false;
    unsigned players=1;
    std::array<bool,2> owned{};
    int pending_action=-1;
    std::string action_result;
    bool spawn_pending=false;
    unsigned restores=0,ended=0;
    SpartanConfig spartan_config;
    bool solo_lan_session(){return solo_lan_allowed(true,1,2,private_host,true,players,players);}
    bool campaign_session(){return campaign;}
    bool spawn_busy(){return spawn_pending;}
    void clear_owned(){owned.fill(false);++restores;}
    void spawn_cancel(){spawn_pending=false;++restores;}
    void focus_world_changed(){++restores;}
    void focus_restore_speed(){++restores;}
    void reset_exploration(){++restores;}
    void restore_camouflage(){++restores;}
    void spartan_restore(){++restores;}
    void log(const char *){++ended;}
    #include "../source/chimera/src/chimera/settings_panels/cheat_session.inc"
    void run() {
        spartan_config=books_spartan();
        pretick_cheats();
        require(solo_lan_active && restores==0 && spartan_config.mode==SpartanMode::Original,
            "solo LAN session starts Original before native tick");
        owned[0]=true;
        pending_action=2;
        spawn_pending=true;
        spartan_config=books_spartan();
        host_alive=false;
        refresh_cheat_session();
        require(!host_alive && solo_lan_active && restores==0 && owned[0],"respawn downtime is still the solo session");
        players=2;
        pretick_cheats();
        require(!solo_lan_active && restores==7 && ended==1,"second player triggers all reversible cleanup before native tick");
        require(!owned[0] && pending_action<0 && !spawn_pending && !action_result.empty(),"revocation clears queued work and panel-owned flags");
        require(spartan_config.mode==SpartanMode::Original,"revocation clears active profile");
        refresh_cheat_session();
        require(restores==7 && ended==1,"revocation runs once");
        players=1;
        host_alive=true;
        refresh_cheat_session();
        require(solo_lan_active && restores==7 && !owned[0] && spartan_config.mode==SpartanMode::Original,
            "peer departure lets the host choose again without reviving old cheats");
        owned[1]=true;
        private_host=false;
        world.loading();
        pretick_cheats();
        require(owned[1] && restores==7,"load barrier defers script and table cleanup");
        world.tick_complete(0);
        refresh_cheat_session();
        require(!solo_lan_active && !owned[1] && restores==14 && ended==2,"public host stops active LAN settings");
        campaign=true;
        owned[0]=true;
        pretick_cheats();
        require(owned[0] && ended==2,"campaign settings are retained while campaign remains loaded");
    }
}
int main(int argc,char **argv) {
    SoloLanFixture::run();
    require(living_unit(0,false),"deathless player at zero health remains actionable");
    require(living_unit(1,false),"healthy player remains actionable");
    require(!living_unit(0,true) && !living_unit(1,true),"native death flag rejects even positive-health corpses");
    require(!living_unit(-1,false) && !living_unit(std::numeric_limits<float>::quiet_NaN(),false) &&
        !living_unit(std::numeric_limits<float>::infinity(),false),"invalid vitality is rejected");
    {
        const std::string original="\xef\xbb\xbf; keep\r\n[font_override]\r\nlarge=unchanged\r\n[other]\r\nx=42";
        auto c=custom_spartan();c.speed=1.35F;c.melee=1.7F;c.incoming=.65F;c.jump=1.07F;c.melee_push=false;c.push_amount=1.75F;c.launch_on_kill=false;c.launch_always=true;c.instant_kill=true;c.overshield={true,true,true,true,true,true,1.45F,3,.55F,1.1F,1.25F,true,true,true,true};
        std::string out,error,second;SpartanConfig loaded;
        require(patch_spartan_custom(original,c,out,error),"Custom INI creation");
        require(out.starts_with(original),"unrelated INI bytes preserved");
        require(parse_spartan_custom(out,loaded,error) && loaded==c,"every base and overshield flag/value survives reload");
        require(patch_spartan_custom(out,c,second,error) && second==out,"repeat save is idempotent");
        require(SpartanConfig{}.mode==SpartanMode::Original,"startup mode is not loaded from Custom");
        const std::string partial="[spartan_custom]\r\nspeed = 1.1 ; retain comment\r\nunknown=keep\r\n[next]\r\nx=9\r\n";
        require(patch_spartan_custom(partial,c,out,error),"partial Custom section completed");
        require(out.find("speed = 1.35 ; retain comment")!=out.npos && out.ends_with("[next]\r\nx=9\r\n") && out.find("unknown=keep")!=out.npos,"comments and following sections stay intact");
        for(const auto bad:{"speed=nan","speed=5","melee_push=true","jump=1.1bad","speed=1\nspeed=1.2","push_amount=0"})
            require(!parse_spartan_custom(std::string("[spartan_custom]\n")+bad,loaded,error),"invalid/duplicate Custom input rejected");
        require(!parse_spartan_custom("[spartan_custom]\n[spartan_custom]",loaded,error),"duplicate section rejected");
        require(parse_spartan_custom("[spartan_custom]\nmode=books",loaded,error) && loaded.mode==SpartanMode::Custom,"INI mode key cannot activate Books at startup");
        for(int i=1;i<argc;++i){std::ifstream f(argv[i],std::ios::binary);std::string raw((std::istreambuf_iterator<char>(f)),{});require(patch_spartan_custom(raw,c,out,error) && out.starts_with(raw),"language calibration INI remains byte-identical prefix");}
    }

    for(auto raw:{"[spartan_custom]\nspeed=1.35\nmelee=2.5\npush_amount=.25\nos_push_amount=.75\n",
                  "[spartan_custom]\neffects_version=2\nspeed=1.35\nmelee=2.5\npush_amount=.5\nos_push_amount=.25\n"}) {
        SpartanConfig migrated;std::string error,out;
        require(parse_spartan_custom(raw,migrated,error),"legacy weak push accepted for migration");
        require(migrated.push_amount==1 && migrated.overshield.push_amount==1 && migrated.speed==1.35F && migrated.melee==2.5F,"migration changes only weak push values");
        require(patch_spartan_custom(raw,migrated,out,error),"migrated values save without reset");
        SpartanConfig roundtrip;require(parse_spartan_custom(out,roundtrip,error) && migrated==roundtrip,"new floor survives save/reload");
    }
    for(bool mobile:{false,true}) {
        float x=0,y=mobile?.49F:.115F,z=-.01F;const float native_y=y;
        const MeleeImpulse extra{.2F,0};
        require(mobile?mobile_impact_velocity(1,0,extra,x,y,z):impact_velocity(1,0,extra,x,y,z),"bounded extra push accepted");
        require(x>0 && y==native_y && z==-.01F,"only added delta is capped; native sideways/falling velocity preserved");
    }
    for(float amount:{1.0F,1.25F,1.5F,1.75F,2.0F}) {
        auto c=custom_spartan();c.melee_push=false;c.push_amount=amount;const auto t=toggle_spartan_push(c);
        require(t.push_amount==amount && t.mode==c.mode && t.melee==c.melee,"toggle retains intensity and damage");
        require(valid_spartan(c),"slider range valid");
        for(float response:{.5F,.6F,.9F}) {
            const auto a=melee_impulse(response,amount),b=melee_impulse(response);
            require(std::abs(a.horizontal-b.horizontal*amount)<.000001F,"intensity scales impulse");
            float x=0,y=0,z=0;require(impact_velocity(1,0,a,x,y,z) && x<=.120001F && z<=.060001F,"slider respects physics caps");
        }
    }
    for(float amount:{0.0F,.25F,.5F,-1.0F,3.0F,std::numeric_limits<float>::quiet_NaN()})
        require(melee_impulse(.9F,amount).horizontal==0,"invalid intensity cannot push");
    for(auto mode:{SpartanMode::Original,SpartanMode::Books,SpartanMode::Custom})for(bool enabled:{false,true}) {
        SpartanConfig c{mode,1.35F,1.7F,.65F,1.07F,enabled};c.launch_on_kill=false;const auto toggled=toggle_spartan_push(c);
        require(toggled.mode==(mode==SpartanMode::Original?mode:SpartanMode::Custom) && toggled.speed==c.speed && toggled.melee==c.melee && toggled.incoming==c.incoming && toggled.jump==c.jump,"push toggle preserves mode and all four manual values");
        require(toggled.melee_push==(mode==SpartanMode::Original?enabled:!enabled),"Original cannot enable push");
        require(spartan_push_enabled(toggled)==(mode!=SpartanMode::Original && !enabled),"effective push follows independent switch");
        require(books_spartan().melee_push && books_spartan().push_amount==1,"Books always restores push ON at 1x");
        for(unsigned category=0;category<20;++category)
            require(spartan_damage_factor(c,category,false,true)==spartan_damage_factor(toggled,category,false,true),"push OFF does not change melee damage");
    }
    for(auto language:{"en","it","de","es","fr","jp","kr","tw"})
        require(std::string_view(spartan_hint(613,language))!=spartan_hint(611,language),"toggle has distinct localized explanation");
    require(melee_impulse(.9F).horizontal>melee_impulse(.6F).horizontal &&
            melee_impulse(.6F).horizontal>melee_impulse(.5F).horizontal,"light biped gets stronger push than heavy biped");
    for(int source=-1;source<10;++source)for(int target=-1;target<10;++target)
        require(impact_enemy(source,target)==((source==1 || source==2) && (target==3 || target==4)),"exclude allies, neutral, unknown and sentinel allegiance");
    for(float response:{0.0F,-1.0F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
        require(melee_impulse(response).horizontal==0,"invalid/immovable target never pushed");
    for(float response:{.01F,.5F,.6F,.9F,1.0F,10000.0F})for(int angle=0;angle<360;angle+=10) {
        const float dx=std::cos(angle*.0174532925F),dy=std::sin(angle*.0174532925F);
        float vx=dx*.1F,vy=dy*.1F,vz=.05F;
        require(impact_velocity(dx,dy,melee_impulse(response),vx,vy,vz),"bounded impulse accepted");
        require(std::hypot(vx,vy)<=.120001F && vz<=.06F,"horizontal and vertical hard caps at every angle");
        require(vx*dx+vy*dy>0,"push away from attacker");
    }
    for(float dx:{0.0F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
        float x=0,y=0,z=0;require(!impact_velocity(dx,0,melee_impulse(1),x,y,z) && x==0 && y==0 && z==0,"invalid direction leaves physics unchanged");
    }
    {float x=.2F,y=0,z=0;require(!impact_velocity(1,0,melee_impulse(1),x,y,z) && x==.2F,"already flying corpse not accelerated or slowed");}
    {
        auto c=custom_spartan();c.overshield={true,true,true,true,true,true,1.4F,3,.5F,1.1F,2,false,false,true,true};
        const auto base=c;
        for(bool campaign:{false,true})for(bool alive:{false,true})for(float shield:{-1.0F,0.0F,.5F,1.0F,1.001F,2.0F,3.0F}) {
            const bool active=overshield_active(c,campaign,alive,shield);
            require(active==(campaign && alive && shield>1),"only real overshield in live campaign activates overlay");
            const auto effective=effective_spartan(c,active);
            require(effective.melee==(active?3:c.melee) && effective.push_amount==(active?2:c.push_amount),"gain/loss changes absolute values, no stacking");
            require(effective.speed==(active?1.4F:c.speed) && effective.incoming==(active?.5F:c.incoming) && effective.jump==(active?1.1F:c.jump),"movement resistance jump restored from base");
            require(effective.melee_push && effective.launch_on_kill && effective.launch_always==active && effective.instant_kill==active,"base flags remain while overshield adds independent flags");
        }
        require(c==base,"computing effective values never mutates saved base");
        require(!overshield_active(c,true,true,std::nanf("")),"invalid shield fails closed");
        c.mode=SpartanMode::Original;require(!overshield_active(c,true,true,3),"Original ignores saved overlay");
        c=books_spartan();require(!c.overshield.enabled && !c.launch_always && !c.instant_kill && c.melee_push && c.launch_on_kill,"Books defaults: gentle and lethal launch only");
        c=base;c.overshield.speed=.8F;c.overshield.melee=1;c.overshield.incoming=1;c.overshield.jump=1;c.overshield.push_amount=1;
        auto e=effective_spartan(c,true);
        require(e.speed==c.speed && e.melee==c.melee && e.incoming==c.incoming && e.jump==c.jump && e.push_amount==c.push_amount,"weaker overlay cannot disable or weaken base");
        c=base;c.overshield.speed_on=c.overshield.melee_on=c.overshield.incoming_on=c.overshield.jump_on=c.overshield.push_on=false;
        e=effective_spartan(c,true);require(e.speed==c.speed && e.melee==c.melee && e.incoming==c.incoming && e.jump==c.jump && e.push_amount==c.push_amount,"unchecked scalar inherits base");
        for(bool gentle:{false,true})for(bool kill:{false,true})for(bool always:{false,true})for(bool lethal:{false,true}) {
            const auto response=push_response(gentle,kill,always,lethal);
            require((response==PushResponse::Launch)==(always || (kill && lethal)),"launch priority for all checkbox combinations");
            require((response==PushResponse::Gentle)==(gentle && !always && !(kill && lethal)),"gentle does not stack with launch");
        }
        c.instant_kill=true;
        for(unsigned category=0;category<20;++category)for(bool from:{false,true})for(bool to:{false,true})for(bool eligible:{false,true}) {
            require(lethal_melee(c,category,from,to,eligible)==(category==6 && from && !to && eligible),"instant kill applies only eligible player melee");
            auto og=c;og.mode=SpartanMode::Original;
            require(!lethal_melee(og,category,from,to,eligible),"Original never applies instant kill");
        }
        for(auto code:{"en","it","de","es","fr","jp","kr","tw"})for(int action:{613,614,615,616,617,618,619,630,631,632,633,634,640,641,642,643,644,645,646,647,648,649,651,652,653})
            require(std::string_view(spartan_hint(action,code))!=spartan_hint(611,code),"all effects controls have specific localized help");
    }
    {
        std::string error,out,out2;SpartanConfig c,reloaded;
        for(bool manual:{false,true})for(bool automatic:{false,true})for(bool push:{false,true}) {
            const std::string old="[spartan_custom]\nmelee_push="+std::to_string(push)+"\nhulk="+std::to_string(manual)+"\nhulk_overshield="+std::to_string(automatic)+"\nhulk_melee=2.7\nhulk_push=1.8\n";
            require(parse_spartan_custom(old,c,error),"legacy Hulk file migrates");
            require(!c.instant_kill && !c.overshield.instant_kill,"migration never enables lethal melee");
            require(c.overshield.enabled==automatic && c.launch_on_kill==push,"legacy master OFF and auto precedence preserved");
            if(automatic)require(c.overshield.melee==2.7F && c.overshield.push_amount==1.8F && c.overshield.launch_always==push,"old auto values migrate to overshield");
            else if(manual)require(c.melee==2.7F && c.push_amount==1.8F && c.launch_always==push,"old manual Hulk migrates to base effects");
            require(patch_spartan_custom(old,c,out,error) && parse_spartan_custom(out,reloaded,error) && c==reloaded,"migration roundtrip");
            require(out.find("; migrated to effects_version=2: hulk=")!=out.npos,"old keys retained as comments, no conflicting active settings");
            require(patch_spartan_custom(out,c,out2,error) && out==out2,"migrated save idempotent");
        }
        require(patch_spartan_custom("[spartan_custom]\n; Books resets all values, including melee_push=1 and push_amount=1.00.\n; speed .80-1.50; melee 1-2; incoming .50-1; jump 1-1.10; push_amount .25-2.\n",custom_spartan(),out,error) && out.find("melee 1-3")!=out.npos && out.find("Gentle + Launch on kill")!=out.npos,"known generated legacy comments updated without changing calibration");
        for(auto bad:{"effects_version=3","effects_version=2\nlaunch_always=2","os_speed=nan","os_speed_on=yes","os_melee=3.01","os_incoming=0","os_jump=1.31","jump=1.31","os_push_amount=4","os_enabled=1\nos_enabled=0"})
            require(!parse_spartan_custom(std::string("[spartan_custom]\n")+bad,c,error),"reject invalid new effects input");
    }
    {
        std::set<int> ids;
        const int base_ids[]={651,615,652,653,614};
        const float lower[]={.8F,1,.5F,1,1},upper[]={1.5F,3,1,1.3F,2},steps[]={.05F,.1F,.05F,.01F,.05F};
        for(std::size_t i=0;i<spartan_sliders.size();++i) {
            const auto &slider=spartan_sliders[i];const auto field=i%5;
            require(ids.insert(slider.action).second && spartan_slider(slider.action)==&slider,"one pointer route per unique Spartan slider");
            require(slider.action==(i<5?base_ids[field]:630+int(field)) && slider.overshield==(i>=5),"all Base and overshield rows have matching slider IDs");
            require(slider.low==lower[field] && slider.high==upper[field] && slider.step==steps[field],"shared frontend/backend bounds and increments");
            require(spartan_slider_value(slider,0)==slider.low && spartan_slider_value(slider,1)==slider.high,"exact endpoints are reachable");
            require(spartan_slider_value(slider,-.5F)==slider.low && spartan_slider_value(slider,1.5F)==slider.high,"drag outside track clamps endpoints");
            auto previous=slider.low;
            for(unsigned n=0;n<=200;++n) {
                const auto value=spartan_slider_value(slider,float(n)/200);
                auto c=custom_spartan();spartan_slider_field(c,slider)=value;
                require(valid_spartan(c) && value>=previous,"continuous drag remains valid and monotonic");
                const auto tick=(value-slider.low)/slider.step;
                require(std::abs(tick-std::round(tick))<.0001F,"drag values quantized to documented increment");
                previous=value;
            }
            auto before=custom_spartan(),after=before;
            spartan_slider_field(after,slider)=slider.high;
            require(spartan_slider_field(after,slider)==slider.high,"slider updates selected Base/overshield field");
            spartan_slider_field(after,slider)=spartan_slider_field(before,slider);
            require(after==before,"slider leaves every other numeric field and effect unchanged");
        }
        require(!spartan_slider(-1) && !spartan_slider(650) && !spartan_slider(620),"sentinel, checkbox and legacy +/- actions do not enter slider drag");
        for(int id:{653,633}) {
            const auto &slider=*spartan_slider(id);
            for(unsigned tick=0;tick<=30;++tick)
                require(std::abs(spartan_slider_value(slider,float(tick)/30)-(1+float(tick)*.01F))<.000001F,"every Custom jump hundredth through1.30 is reachable");
        }
        auto c=custom_spartan();c.jump=1.3F;c.overshield.enabled=c.overshield.jump_on=true;c.overshield.jump=1.3F;
        require(valid_spartan(c),"both Custom jump endpoints accepted");
        const auto base=c;
        for(unsigned i=0;i<10;++i) {
            require(effective_spartan(c,true).jump==1.3F && effective_spartan(c,false).jump==1.3F,"1.30 base and overshield never multiply");
            require(c==base,"temporary overlay never rewrites saved values");
        }
        c.jump=1.12F;
        require(effective_spartan(c,true).jump==1.3F && effective_spartan(c,false).jump==1.12F,"overshield loss restores exact configured base jump");
        std::string out,error,again;SpartanConfig parsed;
        require(patch_spartan_custom("[spartan_custom]\r\njump = 1.1 ; user calibration\r\nos_jump=1.05\r\n",c,out,error) &&
            parse_spartan_custom(out,parsed,error) && parsed==c,"new Base/overshield values persist through INI save/reload");
        require(out.find("; user calibration")!=out.npos && patch_spartan_custom(out,c,again,error) && again==out,"existing comments and save idempotence preserved");
        const std::string legacy="[spartan_custom]\n; speed .8-1.5; melee 1-3; incoming .5-1; jump 1-1.1; push_amount 1-2.\n; keep user note\njump=1.07\nos_jump=1.10\n";
        require(parse_spartan_custom(legacy,parsed,error) && parsed.jump==1.07F && parsed.overshield.jump==1.1F,"old calibrated jump values remain valid and unchanged");
        require(patch_spartan_custom(legacy,parsed,out,error) && out.find("jump 1-1.3")!=out.npos &&
            out.find("; keep user note")!=out.npos && parse_spartan_custom(out,c,error) && c==parsed,"only known generated range comment updated during old INI save");
    }
    const auto books=books_spartan();
    require(valid_spartan(books) && books.speed==1.2F && books.jump==1.05F,"Books values: modest speed and jump");
    require(books.jump*books.jump<1.11F,"jump ballistic height increase stays below eleven percent at same gravity");
    for(unsigned type=0;type<20;++type)for(bool target:{false,true})for(bool source:{false,true}) {
        require(spartan_damage_factor(SpartanConfig{},type,target,source)==1,"Original never changes damage");
        const float factor=spartan_damage_factor(books,type,target,source);
        require(factor>=.5F && factor<=2,"preset never cancels damage or becomes deathless");
        if(!source && !target)require(factor==1,"NPC to NPC unchanged");
        if(type==0 || type==1 || type==9 || type>12)require(factor==1,"script/falling/crush/unknown damage preserved");
        if(source && !target && type!=6)require(factor==1,"player gun damage unchanged");
    }
    require(spartan_damage_factor(books,6,false,true)==1.5F,"player melee enhanced");
    require(spartan_damage_factor(books,10,true,false)==.8F,"incoming plasma reduced but not blocked");
    for(float invalid:{0.0F,-1.0F,100.0F,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
        auto c=books;c.speed=invalid;require(!valid_spartan(c),"reject invalid speed");
        c=books;c.jump=invalid;require(!valid_spartan(c),"reject invalid jump");
        c=books;c.incoming=invalid;require(!valid_spartan(c),"reject zero/invalid damage multiplier");
    }
    WorldLifecycle lifecycle;
    require(lifecycle.request(),"accept one map request");
    require(!lifecycle.request() && !lifecycle.ready,"reject repeat map requests");
    require(!lifecycle.tick_complete(60000) && !lifecycle.ready,"old map tick cannot unlock undispatched load");
    lifecycle.dispatch_returned(60000);
    require(!lifecycle.tick_complete(64999) && !lifecycle.ready,"map request allows time for native transition");
    require(lifecycle.tick_complete(65000) && lifecycle.ready && !lifecycle.requested && lifecycle.generation==0,
            "canceled profile or load returns panel to existing world");
    require(lifecycle.request(),"panel can retry after a load that never started");
    lifecycle.dispatch_returned(65001);
    lifecycle.loading();require(!lifecycle.ready && lifecycle.generation==1,"load invalidates world");
    lifecycle.dispatch_returned(65002);
    require(!lifecycle.tick_complete(70002) && lifecycle.ready,"completed new map tick unlocks world without a timeout");
    require(!valid_table(false,512,512,1,1,16,16),"null player storage rejected before lookup");
    require(!valid_table(true,512,512,17,1,16,16),"oversized roster rejected");
    require(!valid_table(true,512,512,1,2,16,16),"count beyond size rejected");
    require(!valid_table(true,12,512,1,1,16,16),"wrong element size rejected");
    require(valid_table(true,512,512,1,1,16,16),"valid roster accepted");
    for(unsigned flags=0;flags<256;++flags) {
        auto v=static_cast<std::uint32_t>(flags);float amount=1,super=1;std::uint16_t timer=900;
        disable_camo(v,amount,super,timer);
        require(v==(flags&~camo_mask) && amount==0 && super==0 && timer==0,"camo OFF clears both flags, fade and timer only");
    }
    require(spawnable_vehicle("vehicles\\warthog\\warthog",true),"Warthog selected from loaded tags");
    require(!spawnable_vehicle("vehicles\\pelican\\pelican",false),"scripted dropship excluded");
    require(!spawnable_vehicle("vehicles\\ghost\\ghost",true),"Warthog action excludes Ghost");
    require(spawnable_vehicle("vehicles\\ghost\\ghost",false),"vehicle action accepts Ghost");
    for(unsigned type=0;type<10;++type)require(powerup_kind(type)==(type>=1 && type<=5),"exclude grenade/non-powerup equipment");
    unsigned char builder[96]{};
    const unsigned char prologue[]={0xa1,1,2,3,4,0x83,0xec,0x78,0x53,0x55,0x56,0x57,0xb9,0x0d,0,0,0,0xbe,0x78,0x56,0x34,0x12,0x8d,0x7c,0x24,0x54,0xf3,0xa5};
    std::memcpy(builder+10,prologue,sizeof(prologue));std::size_t location=0;
    require(controls_update_offset(builder,sizeof(builder),0x12345678,location)&&location==10,"resolve input builder by opcode and controls table");
    for(unsigned n=0;n<38;++n)require(!controls_update_offset(builder,n,0x12345678,location),"reject truncated controls builder");
    require(!controls_update_offset(builder,sizeof(builder),0x87654321,location),"reject unrelated controls table");
    std::memcpy(builder+50,prologue,sizeof(prologue));require(!controls_update_offset(builder,sizeof(builder),0x12345678,location),"reject ambiguous controls builder");
    std::memset(builder+50,0,sizeof(prologue));
    for(unsigned i=5;i<sizeof(prologue);++i)if(i<18||i>=22){builder[10+i]^=0xff;require(!controls_update_offset(builder,sizeof(builder),0x12345678,location),"reject modified input builder opcode");builder[10+i]^=0xff;}
    unsigned char code[96]{};std::uint32_t slot=0;
    const unsigned char pattern[]={0x8b,0x15,0x18,0x59,0x81,0,0x84,0xc9,0x0f,0x94,0xc1,0x88,0x4a,0x11};
    std::memcpy(code+46,pattern,sizeof(pattern));
    require(player_input_slot(code,sizeof(code),slot) && slot==0x815918,"resolve native input flag without fixed address");
    for(unsigned n=0;n<60;++n)require(!player_input_slot(code,n,slot),"truncated input evaluator rejected");
    std::memcpy(code+65,pattern,sizeof(pattern));require(!player_input_slot(code,sizeof(code),slot),"ambiguous input evaluator rejected");
    std::memset(code+65,0,sizeof(pattern));
    for(unsigned i=0;i<sizeof(pattern);++i)if(i<2 || i>=6){code[46+i]^=0xff;require(!player_input_slot(code,sizeof(code),slot),"modified input opcode rejected");code[46+i]^=0xff;}
    std::string error,out;HudConfig c;
    const std::string original="\xef\xbb\xbf; keep comments\r\n[font_override]\r\nsmall_font_size=13\r\n; matched face\r\nsmall_font_match=1\r\n[custom_chat]\r\nserver_message_x=360\r\n";
    require(parse_hud(original,c,error) && !c.present,"legacy INI imports without a HUD section");
    c.manual={32,24};c.mode=HudMode::Restored;
    require(patch_hud(original,c,out,error),"create HUD section");
    require(out.starts_with(original),"every previous byte preserved including BOM and CRLF");
    const std::string saved=out;HudConfig loaded;
    require(parse_hud(out,loaded,error),"reload saved HUD");
    require(effective(loaded)==Margins{32,24},"Restored values");
    for(auto mode:{HudMode::PC,HudMode::Restored,HudMode::Xbox,HudMode::Manual}) {
        c.mode=mode;c.manual={31,25};
        require(patch_hud(saved,c,out,error),"switch mode and save");
        require(parse_hud(out,loaded,error),"restart mode parsing");
        require(loaded.mode==mode && loaded.manual==c.manual,"mode and manual retained");
        require(effective(as_manual(loaded))==effective(loaded),"preset to Manual has no HUD jump");
        require(out.substr(0,original.size())==original,"font and chat settings unchanged");
    }
    require(effective(HudConfig{true,HudMode::Xbox,{8,8}})==Margins{48,36},"Xbox margins");
    require(effective(HudConfig{true,HudMode::PC,{32,24}})==Margins{8,8},"PC margins");
    const std::string positioned="[hud_layout]\n; horizontal\nmargin_x = 32 ; keep X note\nmode = restored # keep mode note\nmargin_y=24\nfuture_option=42\n[font_override]\nsmall_font_size=13\n";
    c.mode=HudMode::Manual;c.manual={48,36};
    require(patch_hud(positioned,c,out,error),"patch values in place");
    require(out=="[hud_layout]\n; horizontal\nmargin_x = 48 ; keep X note\nmode = manual # keep mode note\nmargin_y=36\nfuture_option=42\n[font_override]\nsmall_font_size=13\n","comments, key order and unrelated options exact");
    for(const std::string invalid:{
        "[hud_layout]\nmode=invalid\nmargin_x=32\nmargin_y=24\n",
        "[hud_layout]\nmode=manual\nmargin_x=49\nmargin_y=24\n",
        "[hud_layout]\nmode=manual\nmargin_x=8\nmargin_y=7\n",
        "[hud_layout]\nmode=manual\nmargin_x=32oops\nmargin_y=24\n",
        "[hud_layout]\nmode=manual\nmargin_x=32\nmargin_y=24\nmargin_x=33\n",
        "[hud_layout]\nmode=manual\nmargin_x=32\n",
        "[hud_layout]\nmode=manual\nmargin_x=32\nmargin_y=24\n[hud_layout]\n",
        "[hud_layout]\nmode=manual\nmargin_x=214748364800\nmargin_y=24\n"}) {
        require(!parse_hud(invalid,loaded,error),"reject malformed/duplicate/out of bounds HUD settings");
    }
    for(int map=0;map<3;++map)for(int connection=0;connection<3;++connection)
        for(bool valid_map:{false,true})for(bool alive:{false,true})
            require(cheats_allowed(valid_map,map,connection,alive)==(valid_map && alive && map==0 && connection==0),"campaign eligibility matrix");
    for(int map=0;map<4;++map)for(int connection=0;connection<4;++connection)
        for(bool valid_map:{false,true})for(bool alive:{false,true})for(bool roster:{false,true})
            for(unsigned count:{0U,1U,2U,16U,17U})
                require(exploration_allowed(valid_map,map,connection,alive,count,roster)==
                    (valid_map && alive && ((map==0 && connection==0) ||
                    (map==1 && connection==2 && roster && count==1))),"exploration denies remote/shared/invalid sessions");
    for(int map=0;map<4;++map)for(int connection=0;connection<4;++connection)
        for(bool valid_map:{false,true})for(bool private_host:{false,true})for(bool local_listed:{false,true})
            for(unsigned players:{0U,1U,2U,16U,17U})for(unsigned listed:{0U,1U,2U,16U,17U})
                require(solo_lan_allowed(valid_map,map,connection,private_host,local_listed,players,listed)==
                    (valid_map && map==1 && connection==2 && private_host && local_listed && players==1 && listed==1),
                    "solo LAN eligibility rejects remote, public, unlisted host and roster disagreement");
    {
        const unsigned char code[]={0x8a,0x00,0x8b,0x0d,0x12,0x34,0x56,0x78,0x88,0x01};
        std::uint32_t slot=0;
        require(hud_visible_slot(code,sizeof(code),slot) && slot==0x78563412,"HUD native state pointer");
        for(unsigned n=0;n<sizeof(code);++n)require(!hud_visible_slot(code,n,slot),"HUD truncated signature rejected");
        unsigned char doubled[20];std::memcpy(doubled,code,10);std::memcpy(doubled+10,code,10);
        require(!hud_visible_slot(doubled,20,slot),"ambiguous HUD signature rejected");
        for(unsigned n:{0U,1U,2U,3U,8U,9U}) {
            unsigned char changed[10];std::memcpy(changed,code,10);changed[n]^=1;
            require(!hud_visible_slot(changed,10,slot),"wrong HUD instruction rejected");
        }
    }
    {
        SpartanConfig preset=books_spartan(),roundtrip;std::string encoded,problem,twice;
        require(preset.shield_melee && !SpartanConfig{}.shield_melee,"shield Books ON / Original OFF");
        const std::string input="[font_override]\nsmall_font_size=10\n[spartan_custom]\neffects_version=2\nmelee=2\n; keep user comment\n[network]\nserver_port=2302\n";
        require(parse_spartan_custom(input,roundtrip,problem) && !roundtrip.shield_melee && roundtrip.melee==2,"old Custom retains shield OFF and damage");
        for(bool enabled:{false,true}) {
            auto custom=roundtrip;custom.shield_melee=enabled;
            require(patch_spartan_custom(input,custom,encoded,problem),"shield flag saved");
            require(parse_spartan_custom(encoded,roundtrip,problem) && roundtrip==custom,"shield flag roundtrip");
            require(encoded.starts_with("[font_override]\nsmall_font_size=10\n") && encoded.ends_with("[network]\nserver_port=2302\n"),"calibration and network untouched");
            require(encoded.find("; keep user comment")!=encoded.npos,"user comments retained");
            require(patch_spartan_custom(encoded,custom,twice,problem) && twice==encoded,"shield save idempotent");
        }
        require(!parse_spartan_custom("[spartan_custom]\nshield_melee=2\n",roundtrip,problem),"invalid shield flag rejected");
        require(!parse_spartan_custom("[spartan_custom]\nshield_melee=1\nshield_melee=0\n",roundtrip,problem),"duplicate shield flag rejected");
    }
    std::set<std::string> commands;
    for(const auto &entry:toggles)require(commands.insert(entry.command).second,"unique toggle command");
    for(const auto &entry:actions)require(commands.insert(entry.command).second,"actions distinct from toggles");
    for(auto lang:{"en","it","de","es","fr","ja","ko","zh"})
        for(int i=0;i<Help::Count;++i)require(std::string_view(Help::get(static_cast<Help::Key>(i),lang)).size()>5,"eight-language help complete");
    for(auto lang:{"en","it","de","es","fr","jp","kr","tw"})
        for(int i=0;i<ExploreHelp::Count;++i)require(std::string_view(ExploreHelp::get(static_cast<ExploreHelp::Key>(i),lang)).size()>5,"new exploration help available in eight languages");
    if(argc!=1 && argc!=2 && argc!=9){std::cerr<<"Expected an INI directory or eight explicit INI paths\n";return 2;}
    unsigned ini_index=1;
    if(argc>1)for(auto lang:{"en","it","de","es","fr","jp","kr","tw"}) {
        auto path=argc==9?std::filesystem::path(argv[ini_index++]):std::filesystem::path(argv[1])/lang/"chimera.ini";
        std::ifstream f(path,std::ios::binary);require(bool(f),"eight-language release INI exists");
        std::string bytes((std::istreambuf_iterator<char>(f)),{});
        require(patch_hud(bytes,c,out,error),"HUD roundtrip on real release INI");
        require(out.starts_with(bytes),"entire original multilingual calibration preserved");
        std::string second;require(patch_hud(out,c,second,error) && second==out,"Save is idempotent");
    }
    std::cout<<"PASS "<<checks<<" settings panel checks\n";
}
