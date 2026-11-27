// SPDX-License-Identifier: GPL-3.0-only
#include "runtime.hpp"
#include "map_manager_config.hpp"
#include "focus_audio.hpp"
#include "focus_mixer.inc"
#include "spartan_shield_model.hpp"
#include "../chimera.hpp"
#include "../console/console.hpp"
#include "../fix/hud_bitmap_scale.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../fix/map_hacks/map_hacks.hpp"
#include "../halo_data/map.hpp"
#include "../halo_data/multiplayer.hpp"
#include "../halo_data/player.hpp"
#include "../halo_data/server.hpp"
#include "../halo_data/object.hpp"
#include "../halo_data/damage.hpp"
#include "../signature/hook.hpp"
#include "../signature/signature.hpp"
#include "../halo_data/script.hpp"
#include "../halo_data/tag.hpp"
#include "../event/frame.hpp"
#include "../event/damage.hpp"
#include "../event/revert.hpp"
#include "../event/camera.hpp"
#include "../halo_data/camera.hpp"
#include "../halo_data/cutscene.hpp"
#include <cmath>
#include <cstring>
#include "action_policy.hpp"
#include "spawn_policy.hpp"
#include "../halo_data/pause.hpp"
namespace Chimera::SettingsPanels { namespace {
    WorldLifecycle world;
    bool campaign_session() noexcept {
        if(!world.ready)return false;
        const auto &map=get_map_header();
        return map.is_valid() && map.game_type==MAP_SINGLE_PLAYER && server_type()==SERVER_NONE;
    }
    bool player_table_valid(const PlayerTable &table) noexcept {
        return valid_table(table.first_element!=nullptr,table.element_size,sizeof(Player),
            table.current_size,table.count,table.max_elements,16);
    }
    Player *local_player() noexcept {
        if(!world.ready)return nullptr;
        auto &table=PlayerTable::get_player_table();
        return player_table_valid(table)?table.get_client_player():nullptr;
    }
    bool private_lan_host() noexcept {
        struct HostVisibility {
            const std::uint8_t *setting=nullptr,*advertised=nullptr;
        };
        static const auto visibility=[] {
            HostVisibility flags;
            if(get_chimera().feature_present("client_solo_lan")) {
                const auto *code=get_chimera().get_signature("solo_lan_visibility_sig").data();
                std::memcpy(&flags.setting,code+2,sizeof(flags.setting));
                std::memcpy(&flags.advertised,code+8,sizeof(flags.advertised));
            }
            return flags;
        }();
        return visibility.setting && visibility.advertised && *visibility.setting==0 && *visibility.advertised==0;
    }
    bool solo_lan_session() noexcept {
        if(!world.ready)return false;
        const auto &map=get_map_header();
        if(!map.is_valid() || map.game_type!=MAP_MULTIPLAYER || server_type()!=SERVER_LOCAL || !private_lan_host())return false;
        auto &table=PlayerTable::get_player_table();
        if(!player_table_valid(table) || table.count!=1)return false;
        const auto id=get_client_player_id();
        const auto *local=table.get_player(id);
        if(!local || local->player_id==0xFFFF)return false;
        unsigned players=0;
        for(unsigned i=0;i<table.current_size;++i) {
            if(table.first_element[i].player_id!=0xFFFF)++players;
        }
        auto *listed=ServerInfoPlayerList::get_server_info_player_list();
        return listed && solo_lan_allowed(true,MAP_MULTIPLAYER,SERVER_LOCAL,true,
            listed->get_player(id)!=nullptr,players,listed->player_count);
    }
}}
#include "exploration.inc"
#include "../text_calibration/widget_bridge.hpp"
#include <map>
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <algorithm>
#include <utility>
#include <optional>

#include "../fix/fp_model.hpp"
#include "../../map_downloader/map_manager.hpp"
#include "../../map_downloader/collections_documents.hpp"
#include "../halo_data/hud_fonts.hpp"
#include "../map_loading/map_loading.hpp"
namespace Chimera {
    void visual_read_fov(int &,float &) noexcept;
    bool visual_read_fps_visible() noexcept;
    int visual_read_fps_limit() noexcept;
    bool fov_command(int,const char **) noexcept;
    bool fov_fp_command(int,const char **);
    bool show_fps_command(int,const char **) noexcept;
    bool throttle_fps_command(int,const char **) noexcept;
    bool widescreen_fix_command(int,const char **);
}
namespace Chimera::SettingsPanels {
namespace {
    HudConfig saved{},working{},disk_saved{};
    VisualConfig visual_saved{},visual_working{},visual_disk{};
    VisualConfig current_visual() noexcept {
        VisualConfig c;visual_read_fov(c.fov_mode,c.fov);
        c.widescreen=get_widescreen_fix();c.weapon_fov=lock_fp_model_fov;
        c.show_fps=visual_read_fps_visible();int fps=visual_read_fps_limit();
        c.limit_fps=fps>0;c.fps=fps>0?fps:visual_working.fps;return c;
    }
    bool apply_visual(const VisualConfig &c,std::string &status) {
        if(!valid(c)){status="Visual values out of range";return false;}
        if(c.widescreen==0 && hud_text_mod_initialized()) {status="Widescreen Off requires native fonts";return false;}
        const auto before=current_visual();
        char number[64];const char *arg=number;
        if(c.widescreen!=before.widescreen) {std::snprintf(number,sizeof(number),"%d",c.widescreen);widescreen_fix_command(1,&arg);}
        if(c.fov_mode!=before.fov_mode || (c.fov_mode!=0 && c.fov!=before.fov)) {
            if(c.fov_mode==0)arg="auto";
            else if(c.fov_mode==3)arg="off";
            else {std::snprintf(number,sizeof(number),"%.6g%s",double(c.fov),c.fov_mode==2?"v":"");arg=number;}
            if(!fov_command(1,&arg))return false;
        }
        if(c.weapon_fov!=before.weapon_fov){arg=c.weapon_fov?"1":"0";fov_fp_command(1,&arg);}
        if(c.show_fps!=before.show_fps){arg=c.show_fps?"1":"0";show_fps_command(1,&arg);}
        if(c.limit_fps!=before.limit_fps || (c.limit_fps && c.fps!=before.fps)) {
            std::snprintf(number,sizeof(number),"%d",c.limit_fps?c.fps:0);arg=number;throttle_fps_command(1,&arg);
        }
        return true;
    }
    bool initialized=false,loaded=false;
    bool solo_lan_active=false;
    std::array<bool,toggles.size()> owned{};
    std::array<int,toggles.size()> states{-1,-1,-1,-1,-1,-1,-1,-1};
    ULONGLONG refreshed=0;
    CustomContent::ScanResult content_scan;
    std::map<std::string,std::string> titles;
    bool capture_titles=true;
    std::string pending_map;
    std::optional<CampaignMap> pending_level;
    int pending_action=-1;
    std::string action_result;
    bool restore_after_load=false;
    void action_tick();
    void clear_camouflage();
    void spartan_tick();
    void spawn_diagnostics_tick();
    bool spartan_trace_enabled();
    void spartan_forget();
    void spartan_restore();
    void focus_restore_speed() noexcept;
    void refresh_cheat_session();
    constexpr const char *campaign_codes[]={"a10","a30","a50","b30","b40","c10","c20","c40","d20","d40"};
    void read_titles() {
        if(!capture_titles || !get_map_header().is_valid() || get_map_header().game_type!=MAP_USER_INTERFACE ||
           TextCalibration::loaded_ui_language()=="unknown")return;
        capture_titles=false;
        const auto *tag=get_tag("ui\\shell\\main_menu\\map_list",TagClassInt::TAG_CLASS_UNICODE_STRING_LIST);
        if(!tag)return;
        std::uint32_t header[2];
        auto read=[](const void *p,void *out,SIZE_T n){SIZE_T got;return ReadProcessMemory(GetCurrentProcess(),p,out,n,&got)&&got==n;};
        if(!read(tag->data,header,8) || header[0]<10 || header[0]>128)return;
        for(unsigned i=0;i<10;++i) {
            std::uint32_t entry[5];
            if(!read(reinterpret_cast<void *>(header[1]+20*i),entry,20) || entry[0]<2 || entry[0]>1024 || entry[0]%2)continue;
            std::wstring text(entry[0]/2,L'\0');
            if(!read(reinterpret_cast<void *>(entry[3]),text.data(),entry[0]) || text.back()!=0)continue;
            text.pop_back();for(auto &c:text)if(c==L'\r'||c==L'\n'||c==L'\t')c=L' ';
            std::string utf8(WideCharToMultiByte(CP_UTF8,0,text.data(),text.size(),nullptr,0,nullptr,nullptr),0);
            WideCharToMultiByte(CP_UTF8,0,text.data(),text.size(),utf8.data(),utf8.size(),nullptr,nullptr);
            titles[campaign_codes[i]]=utf8;
        }
        capture_titles=false;
    }
    std::filesystem::path ini;
    Margins current() noexcept {
        std::uint32_t x,y;get_safe_zone_margins(x,y);
        return {static_cast<int>(x),static_cast<int>(y)};
    }
    void apply(const HudConfig &c) noexcept {
        const auto m=effective(c);set_safe_zone_margins(m.x,m.y);
    }
    void log(const std::string &text) {
        std::ofstream file(get_chimera().get_path()/"settings_panels.log",std::ios::app);
        file<<GetTickCount64()<<" "<<text<<"\n";
    }
    bool content_source_ready(const CampaignMap &level,std::string &reason) {
        if(!CustomContent::revalidate(level,reason,
            {get_chimera().get_map_path(),get_chimera().get_download_map_path()}))return false;
        if(const auto cached=get_cached_map_source(level.code.c_str())) {
            std::error_code ec;
            const bool same_path=std::filesystem::equivalent(cached->source_path,level.path,ec);
            if(ec||!cached->identity_valid||!same_path||cached->source_size!=level.physical_size||
               cached->source_header_fingerprint!=level.header_fingerprint) {
                reason="Cached map source changed; restart Halo before loading this mission";return false;
            }
            const auto timestamp=std::filesystem::last_write_time(level.path,ec);
            if(ec||timestamp!=cached->source_timestamp) {
                reason="Cached map source changed; restart Halo before loading this mission";return false;
            }
        }
        return true;
    }
    void dispatch_map() {
        if(pending_map.empty())return;
        const auto code=std::exchange(pending_map,{});
        if(server_type()!=SERVER_NONE){pending_level.reset();world.cancel_request();return;}
        std::string reason;
        if(!pending_level || !content_source_ready(*pending_level,reason)) {
            pending_level.reset();world.cancel_request();
            action_result="Selected map changed; refresh Custom Content";
            log("CONTENT_LOAD_REJECTED "+code+" "+reason);return;
        }
        pending_level.reset();
        log("MAP_NAME_BEGIN "+code);
        // CE rejects game_variant in this context. map_name alone is the
        // native campaign launch path; do not dispatch an unsupported reset.
        execute_script(("map_name \""+code+"\"").c_str());
        world.dispatch_returned(GetTickCount64());
        log("MAP_NAME_RETURNED "+code);
    }
    bool read(std::string &bytes,std::string &error) {
        const auto attributes=GetFileAttributesW(ini.c_str());
        std::error_code ec;
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT) ||
           !std::filesystem::is_regular_file(ini,ec) || std::filesystem::file_size(ini,ec)>1024*1024 || ec) {
            error="chimera.ini missing, redirected or over 1 MiB";return false;
        }
        std::ifstream f(ini,std::ios::binary);
        if(!f){error="Could not open chimera.ini";return false;}
        bytes.assign(std::istreambuf_iterator<char>(f),{});
        if(f.bad()){error="Could not read chimera.ini";return false;}
        return true;
    }
    bool atomic_save(const std::string &before,const std::string &after,std::string &error,const char *label="HUD") {
        const auto suffix=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
        auto backup=ini;backup+=L".hud-backup-"+suffix;
        auto temporary=ini;temporary+=L".hud-tmp-"+suffix;
        if(!CopyFileW(ini.c_str(),backup.c_str(),TRUE)){error="Could not create HUD INI backup";return false;}
        std::ifstream check(backup,std::ios::binary);
        const std::string copied((std::istreambuf_iterator<char>(check)),{});
        if(check.bad() || copied!=before){error="HUD backup verification failed";return false;}
        auto handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle==INVALID_HANDLE_VALUE){error="Could not create HUD temporary INI";return false;}
        DWORD written=0;
        bool ok=WriteFile(handle,after.data(),static_cast<DWORD>(after.size()),&written,nullptr) && written==after.size();
        ok=FlushFileBuffers(handle)&&ok;CloseHandle(handle);
        if(!ok){error="HUD write failed; original preserved";return false;}
        std::string latest;
        if(!read(latest,error) || latest!=before){error="INI changed during HUD Save; reload first";return false;}
        if(!MoveFileExW(temporary.c_str(),ini.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            error="HUD atomic replacement failed; backup preserved";return false;
        }
        log(std::string(label)+"_SAVE_OK "+std::string(mode_name(working.mode))+" backup="+backup.filename().string());
        return true;
    }
    void refresh() noexcept {
        for(std::size_t i=0;i<toggles.size();++i) {
            bool value=false;states[i]=read_console_boolean(toggles[i].command,value)?int(value):-1;
        }
        refreshed=GetTickCount64();
    }
    void dispatch_boolean(unsigned i,bool value) noexcept {
        char command[96];std::snprintf(command,sizeof(command),"%s %u",toggles[i].command,value?1:0);
        execute_script(command);
    }
    void clear_owned() noexcept {
        for(unsigned i=0;i<owned.size();++i)if(owned[i]) {
            bool value=false;
            if(!read_console_boolean(toggles[i].command,value))continue;
            if(value)dispatch_boolean(i,false);
            if(read_console_boolean(toggles[i].command,value) && !value)owned[i]=false;
        }
        refreshed=0;
    }
}
#include "actions.inc"
#include "focus.inc"
#include "spawn_diagnostics.inc"
#include "spartan.inc"
#include "cheat_session.inc"
    void visual_report_failure(const std::string &status) noexcept {try{log("VISUAL_ERROR "+status);}catch(...){} }
    const VisualConfig &visual() noexcept {return visual_working;}
    bool visual_widescreen_off_available() noexcept {return !hud_text_mod_initialized();}
    bool preview_visual(VisualConfig next,std::string &status) noexcept {
        if(!loaded || !apply_visual(next,status))return false;
        visual_working=next;status="Visual preview; Save to keep";return true;
    }
    const HudConfig &hud() noexcept {return working;}
    const std::vector<CampaignMap> &campaign_maps() noexcept {return content_scan.levels;}
    const CustomContent::ScanResult &custom_content_scan() noexcept {return content_scan;}
    void refresh_campaign_maps() noexcept {
        content_scan={};
        try {
            read_titles();
            const auto catalog_path=std::filesystem::absolute("custom_content.json");
            std::string catalog;bool present=false;std::error_code ec;
            const auto attributes=GetFileAttributesW(catalog_path.c_str());
            const auto open_error=attributes==INVALID_FILE_ATTRIBUTES?GetLastError():ERROR_SUCCESS;
            if(attributes!=INVALID_FILE_ATTRIBUTES) {
                present=true;
                if(!(attributes&FILE_ATTRIBUTE_REPARSE_POINT)&&std::filesystem::is_regular_file(catalog_path,ec)&&!ec&&
                   std::filesystem::file_size(catalog_path,ec)<=CustomContent::max_catalog_bytes&&!ec) {
                    std::ifstream file(catalog_path,std::ios::binary);
                    catalog.resize(CustomContent::max_catalog_bytes+1);
                    file.read(catalog.data(),static_cast<std::streamsize>(catalog.size()));
                    catalog.resize(static_cast<std::size_t>(file.gcount()));
                    if(file.bad())catalog.clear();
                }
            }
            else if(open_error!=ERROR_FILE_NOT_FOUND && open_error!=ERROR_PATH_NOT_FOUND) present=true;
            const auto snapshot=Maps::snapshot();
            const auto feed=snapshot?snapshot->signed_local_catalog:nullptr;
            const auto bundled=ChimeraCollections::FeedConfig::local_document;
            if(ChimeraCollections::use_distributed_local(present,catalog,static_cast<bool>(feed))) {
                catalog=feed?*feed:std::string(bundled);
                present=true;
            }
            content_scan=CustomContent::scan({get_chimera().get_map_path(),get_chimera().get_download_map_path()},catalog,present,titles);
            for(const auto &message:content_scan.diagnostics)log("CONTENT_SCAN "+message);
            log("CONTENT_SCAN_COMPLETE levels="+std::to_string(content_scan.levels.size())+" catalog="+
                (content_scan.catalog_present?(content_scan.catalog_valid?"valid":"invalid"):"absent"));
        }catch(...) {content_scan.diagnostics.push_back("cannot scan custom content");}
    }
    bool load_campaign_map(unsigned index,std::string &status) noexcept {
        const auto &maps=content_scan.levels;
        if(index>=maps.size() || !world.ready || server_type()!=SERVER_NONE || !has_console_function("map_name")) {
            status="Map loading unavailable while connected to multiplayer";return false;
        }
        std::string reason;
        if(!content_source_ready(maps[index],reason)){
            status=reason;log("CONTENT_LOAD_REJECTED "+maps[index].code+" "+reason);return false;
        }
        focus_suspend();focus_restore_speed();
        spartan_restore();reset_exploration();clear_owned();pending_action=-1;
        if(!world.request()){status="Map loading already in progress";return false;}
        pending_map=maps[index].code;
        pending_level=maps[index];
        status="Queued map_name "+pending_map;return true;
    }
    bool hud_ready() noexcept {return loaded;}
    bool save_map_p2p_enabled(bool enabled,std::string &status) noexcept {
        try {
            if(ini.empty())ini=std::filesystem::absolute("chimera.ini");
            std::string raw,updated;
            if(!read(raw,status) || !patch_map_p2p_enabled(raw,enabled,updated,status))return false;
            if(updated!=raw && !atomic_save(raw,updated,status,"MAP_P2P"))return false;
            status="Map P2P setting saved; font and other options preserved";return true;
        }catch(...){status="Map P2P Save failed; current setting retained";return false;}
    }
    bool load_map_transfer_settings(MapTransferSettings &settings,std::string &status) noexcept {
        try {
            if(ini.empty())ini=std::filesystem::absolute("chimera.ini");
            std::string raw;
            return read(raw,status) && parse_map_transfer_settings(raw,settings,status);
        }catch(...){status="Could not read map transfer settings";return false;}
    }
    bool save_map_sharing_settings(Maps::SharingPolicy policy,std::optional<bool> enabled,std::string &status) noexcept {
        try {
            if(ini.empty())ini=std::filesystem::absolute("chimera.ini");
            std::string raw,updated;
            if(!read(raw,status) || !patch_map_sharing_policy(raw,policy,updated,status))return false;
            if(enabled && !patch_map_sharing_enabled(updated,*enabled,updated,status))return false;
            if(updated!=raw && !atomic_save(raw,updated,status,"MAP_SHARING"))return false;
            status="Map sharing setting saved; download and font options preserved";return true;
        }catch(...){status="Map sharing Save failed; current setting retained";return false;}
    }
    bool reload_hud(std::string &status) noexcept {
        try {
            if(ini.empty())ini=std::filesystem::absolute("chimera.ini");
            std::string raw;HudConfig next;VisualConfig v;
            if(!read(raw,status) || !parse_hud(raw,next,status) || !parse_visual(raw,v,status))return false;
            const auto vd=v;
            if(!v.present)v=current_visual();
            if(!apply_visual(v,status))return false;
            visual_disk=vd;visual_saved=visual_working=v;
            disk_saved=next;
            if(!next.present)next.manual=current();
            saved=working=next;apply(next);loaded=true;
            status=next.present?"HUD loaded from chimera.ini":"Imported current HUD margins; Save creates [hud_layout]";
            return true;
        }catch(...){status="HUD load failed; current margins retained";return false;}
    }
    bool preview_hud(HudConfig next,std::string &status) noexcept {
        if(!loaded){status="Load a valid chimera.ini before editing HUD";return false;}
        if(!valid(next.manual)){status="HUD range: X 8..48, Y 8..36";return false;}
        working=next;apply(next);status="Live HUD preview; Save to INI keeps these margins";
        if(global_fix_flags.old_widescreen_fix)status=global_fix_flags.legacy_hud_margins && get_widescreen_fix()!=WIDESCREEN_OFF
            ?"Legacy HUD: margins apply to edge elements":"This map uses legacy HUD compatibility; margins are unavailable";
        return true;
    }
    bool save_hud(std::string &status) noexcept {
        try {
            if(!loaded){status="Load a valid chimera.ini first";return false;}
            std::string raw,output,combined;HudConfig external;VisualConfig external_visual;
            if(!read(raw,status) || !parse_hud(raw,external,status) || !parse_visual(raw,external_visual,status))return false;
            if(external!=disk_saved || external_visual!=visual_disk){status="HUD changed on disk; Load from INI before Save";return false;}
            if(!patch_hud(raw,working,output,status) || !patch_visual(output,visual_working,combined,status) || !atomic_save(raw,combined,status,"VISUAL"))return false;
            visual_working.present=true;visual_saved=visual_disk=visual_working;
            working.present=true;saved=disk_saved=working;
            status="HUD saved to [hud_layout]; font settings preserved";return true;
        }catch(...){status="HUD Save failed; inspect settings_panels.log";return false;}
    }
    bool undo_hud(std::string &status) noexcept {
        if(!loaded){status="No saved HUD to restore; current margins retained";return false;}
        if(!apply_visual(visual_saved,status))return false;
        visual_working=visual_saved;
        working=saved;apply(saved);status="HUD restored to last loaded/saved values";return true;
    }
    bool campaign_available() noexcept {
        if(!campaign_session())return false;
        const auto *player=local_player();
        return player && !player->object_id.is_null();
    }
    bool gameplay_cheats_available() noexcept {
        return (campaign_session() || solo_lan_session()) && local_unit();
    }
    int cheat_state(unsigned i) noexcept {return i<states.size()?states[i]:-1;}
    bool toggle_cheat(unsigned i,std::string &status) noexcept {
        if(i>=toggles.size() || !gameplay_cheats_available()){status="Cheats require campaign or a solo private LAN host";return false;}
        bool old=false;
        if(!read_console_boolean(toggles[i].command,old)){status="This Halo build does not expose that cheat";return false;}
        dispatch_boolean(i,!old);refresh();
        if(states[i]!=int(!old)){status="Halo rejected the command; check the console/developer mode";return false;}
        owned[i]=!old;
        status=std::string(toggles[i].label)+(old?" OFF":" ON");
        if(i==4 && !old)status="Super jump ON; enable No fall damage to survive the landing";
        try {log("CHEAT "+std::string(toggles[i].command)+"="+(!old?"1":"0"));}catch(...){}
        return true;
    }
    bool run_cheat(unsigned i,std::string &status) noexcept {
        if(i>=actions.size() || !gameplay_cheats_available()){status="Cheats require campaign or a solo private LAN host";return false;}
        if(pending_action>=0 || (i>0 && spawn_busy())){status="An action is already queued";return false;}
        pending_action=static_cast<int>(i);status="Action queued for next game tick";return true;
    }
    bool take_action_result(std::string &status) noexcept {
        if(action_result.empty())return false;
        status=std::exchange(action_result,{});return true;
    }
    bool world_ready() noexcept {return world.ready;}
    void clear_cheats(std::string &status) noexcept {
        if(!gameplay_cheats_available()){status="Cheats require campaign or a solo private LAN host";return;}
        if(campaign_session()) {
            for(unsigned i=0;i<toggles.size();++i) {
                bool value=false;if(read_console_boolean(toggles[i].command,value) && value)dispatch_boolean(i,false);
            }
            clear_camouflage();
        } else {
            clear_owned();
            restore_camouflage();
        }
        focus_suspend();focus_restore_speed();restore_game_speed();
        pending_action=-1;spawn_cancel();
        spartan_action(610,status);refresh();
        status="Cheat toggles reset; spawned objects remain in this session";
    }
    void initialize_after_legacy_config() noexcept {
        if(initialized)return;
        initialized=true;
        add_revert_event(spartan_reverting,EVENT_PRIORITY_AFTER);
        add_revert_event(spawn_cancel,EVENT_PRIORITY_AFTER);
        add_revert_event(focus_reverting,EVENT_PRIORITY_AFTER);
        add_frame_event(spawn_diagnostics_frame,EVENT_PRIORITY_AFTER);
        add_frame_event(dispatch_map,EVENT_PRIORITY_AFTER);
        add_pretick_event(pretick_cheats,EVENT_PRIORITY_BEFORE);
        add_tick_event(action_tick,EVENT_PRIORITY_AFTER);
        try {std::string status;reload_hud(status);log(status);load_spartan_custom();focus_load_settings();}catch(...){}
    }
    void frame(bool refresh_cheats) noexcept {
        try {
            flush_spartan_custom_if_due();
            if(!initialized || !world.ready)return;
            refresh_cheat_session();
            exploration_frame();
            read_titles();
            // Console changes remain visible. Saving in this panel explicitly
            // adopts them; a saved [hud_layout] wins on the next launch.
            const auto actual=current();
            if(loaded && actual!=effective(working)) {working=as_manual(working);working.manual=actual;}
            if(refresh_cheats && GetTickCount64()-refreshed>=100)refresh();
        }catch(...){}
    }
    void map_changed() noexcept {
        focus_world_changed();
        if(solo_lan_active)spartan_config={};
        solo_lan_active=false;camouflage_owner=ObjectID::null_id();
        spartan_forget();spawn_forget();world.loading();pending_map.clear();pending_level.reset();pending_action=-1;action_result.clear();
        // This hook runs BEFORE unloading. Do not call script evaluators here.
        flying=false;remove_precamera_event(camera_render);
        restore_after_load=true;states.fill(-1);capture_titles=true;
        try {log("MAP_LOADING generation="+std::to_string(world.generation));}catch(...){}
    }
}
