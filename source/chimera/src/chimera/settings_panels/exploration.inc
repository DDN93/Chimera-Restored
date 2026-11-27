// SPDX-License-Identifier: GPL-3.0-only
// Runtime exploration uses Chimera's camera callback and native input lease.
#include "../event/tick.hpp"
namespace Chimera::SettingsPanels {
namespace {
    bool flying=false,nav_panel=true,nav_focus=false,wire_owned=false,wire_before=false;
    bool speed_owned=false,hud_owned=false,hud_before=true;
    float fly_speed=4.0F,speed_before=1.0F,yaw=0,pitch=0;
    CameraData fly_pose{};
    ULONGLONG fly_time=0;
    void camera_render() {
        if(flying)camera_data()=fly_pose;
    }
    bool set_bool(const char *name,bool next) {
        char cmd[80];std::snprintf(cmd,sizeof(cmd),"%s %u",name,next?1:0);execute_script(cmd);
        bool actual=false;return read_console_boolean(name,actual) && actual==next;
    }
    bool set_speed(float next) {
        char cmd[64];std::snprintf(cmd,sizeof(cmd),"game_speed %.8f",static_cast<double>(next));execute_script(cmd);
        return std::fabs(simulation_speed()-next)<.01F;
    }
    void reset_exploration() {
        stop_camera();
        if(wire_owned){set_bool("rasterizer_wireframe",wire_before);wire_owned=false;}
        if(speed_owned){set_speed(speed_before);speed_owned=false;}
        if(hud_owned){execute_script(hud_before?"show_hud true":"show_hud false");hud_owned=false;}
    }
    void exploration_frame() {
        const bool allowed=exploration_available();
        if(!allowed) {
            stop_camera();
            if(wire_owned){set_bool("rasterizer_wireframe",false);wire_owned=false;}
        }
        if(speed_owned && !campaign_available()){set_speed(speed_before);speed_owned=false;}
        if(!flying)return;
        const auto now=GetTickCount64();
        const float dt=std::min((now-fly_time)/1000.0F,.05F);fly_time=now;
        if(nav_panel || !nav_focus || get_console_open())return;
        auto down=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        if(down(VK_ESCAPE)){stop_camera();return;}
        const float forward=float(down('W'))-float(down('S'));
        const float side=float(down('D'))-float(down('A'));
        const float up=float(down('E'))-float(down('Q'));
        const float step=fly_speed*dt/(std::max(1.0F,std::sqrt(forward*forward+side*side+up*up)));
        auto &p=fly_pose.position;
        p.x+=step*(forward*std::cos(pitch)*std::cos(yaw)+side*std::sin(yaw));
        p.y+=step*(forward*std::cos(pitch)*std::sin(yaw)-side*std::cos(yaw));
        p.z+=step*(forward*std::sin(pitch)+up);
    }
}
    bool exploration_available() noexcept {
        if(!world.ready)return false;
        const auto &m=get_map_header();
        if(!m.is_valid() || m.game_type==MAP_USER_INTERFACE)return false;
        auto &t=PlayerTable::get_player_table();
        bool valid=valid_table(t.first_element!=nullptr,t.element_size,sizeof(Player),t.current_size,t.count,t.max_elements,16);
        const auto *local=valid?local_player():nullptr;
        unsigned n=0;
        if(valid)for(unsigned i=0;i<t.current_size;++i)if(t.first_element[i].player_id!=0xFFFF)++n;
        valid=valid && n==t.count;
        return exploration_allowed(true,m.game_type,server_type(),local && !local->object_id.is_null(),n,valid);
    }
    bool free_camera() noexcept {return flying;}
    float camera_speed() noexcept {return fly_speed;}
    float simulation_speed() noexcept {return tick_rate()>0?effective_tick_rate()/tick_rate():1.0F;}
    int wireframe_state() noexcept {bool v;return read_console_boolean("rasterizer_wireframe",v)?int(v):-1;}
    int hud_visible_state() noexcept {
        bool v;return read_hud_visible(v)?int(v):-1;
    }
    bool start_camera(std::string &status) noexcept {
        if(!exploration_available() || !has_console_function("camera_control")) {status="Camera requires campaign or a solo locally hosted game";return false;}
        if(flying)return true;
        if(camera_type()!=CAMERA_FIRST_PERSON && camera_type()!=CAMERA_VEHICLE){status="Camera already controlled by Halo/script";return false;}
        fly_pose=camera_data();
        yaw=std::atan2(fly_pose.orientation[0].y,fly_pose.orientation[0].x);
        pitch=std::asin(std::clamp(fly_pose.orientation[0].z,-1.0F,1.0F));
        execute_script("camera_control true");
        flying=true;fly_time=GetTickCount64();
        add_precamera_event(camera_render,EVENT_PRIORITY_AFTER);
        status="Free camera: W/A/S/D, Q/E down/up, mouse look. Esc returns.";return true;
    }
    void stop_camera() noexcept {
        if(!flying)return;
        flying=false;remove_precamera_event(camera_render);execute_script("camera_control false");
    }
    void navigation_state(bool panel,bool focus) noexcept {nav_panel=panel;nav_focus=focus;if(!focus)stop_camera();}
    void camera_controls(float dx,float dy) noexcept {
        if(!flying || nav_panel || !nav_focus || !std::isfinite(dx) || !std::isfinite(dy))return;
        yaw+=std::clamp(dx,-.2F,.2F);pitch=std::clamp(pitch+std::clamp(dy,-.2F,.2F),-1.5F,1.5F);
        fly_pose.orientation[0]={std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch)};
        fly_pose.orientation[1]={-std::sin(pitch)*std::cos(yaw),-std::sin(pitch)*std::sin(yaw),std::cos(pitch)};
    }
    void exploration_action(int id,std::string &status) noexcept {
        if(id==572){stop_camera();status="Returned to player; position unchanged";return;}
        if(id==573) {
            if(!flying || !campaign_available() || !has_console_function("cheat_teleport_to_camera")){status="Teleport requires free camera in campaign";return;}
            const auto before=camera_data();camera_data()=fly_pose;
            execute_script("cheat_teleport_to_camera");camera_data()=before;
            stop_camera();status="Teleport sent; returned to player";return;
        }
        if(id==574 || id==575){fly_speed=std::clamp(fly_speed*(id==574?.5F:2.0F),.25F,32.0F);status="Camera movement speed changed";return;}
        if(id==576) {
            if(!exploration_available()){status="Wireframe requires campaign or a solo locally hosted game";return;}
            bool before;if(!read_console_boolean("rasterizer_wireframe",before)){status="Wireframe unavailable";return;}
            if(!set_bool("rasterizer_wireframe",!before)){status="Halo rejected Wireframe";return;}
            if(!wire_owned)wire_before=before;
            wire_owned=true;
            status=before?"Wireframe OFF":"Wireframe ON";return;
        }
        if(id>=577 && id<=579) {
            if(!campaign_available() || !has_console_function("game_speed")){status="Game speed is campaign only";return;}
            const float actual=simulation_speed();
            const float next=id==579?1.0F:std::clamp(actual*(id==577?.5F:2.0F),.25F,2.0F);
            if(!speed_owned)speed_before=actual;
            if(!set_speed(next)){status="Halo rejected game speed";return;}speed_owned=true;
            status="Game speed changed; restored on map change";return;
        }
        if(id==580) {
            int before=hud_visible_state();
            if(before<0 || !has_console_function("show_hud")){status="HUD visibility unavailable";return;}
            execute_script(before?"show_hud false":"show_hud true");
            if(hud_visible_state()==before){status="Halo rejected HUD visibility";return;}
            if(!hud_owned)hud_before=before;
            hud_owned=true;
            status=before?"HUD hidden (session only)":"HUD visible (session only)";
        }
    }
}
