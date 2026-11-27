#include "../diagnostics/perf_trace.hpp"
// SPDX-License-Identifier: GPL-3.0-only
#include "runtime.hpp"
#include "render.hpp"
#include "reference_layout.hpp"
#include "ui_trace.hpp"
#include "widget_bridge.hpp"
#include "../font_categories/font_policy.hpp"
#include "../chimera.hpp"
#include "../console/console.hpp"
#include "../event/frame.hpp"
#include "../event/d3d9_end_scene.hpp"
#include "../event/map_load.hpp"
#include "../halo_data/controls.hpp"
#include "../halo_data/game_engine.hpp"
#include "../halo_data/keyboard.hpp"
#include "../halo_data/resolution.hpp"
#include "../signature/signature.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <locale>
#include <sstream>
#include <map>
#include <set>
#include <vector>
namespace Chimera {
namespace {
    using namespace TextCalibration;
    struct Visible {
        std::string key,language,role;
        Adjustment applied;
        std::wstring label;
        Binding binding;
        TextCalibrationRenderInfo render;
        unsigned long long frame=0;
    };
    enum Action { SAVE=1,CANCEL,AUTO,ENABLE,MODE,RESET,RESET_MENU,RESET_LANGUAGE,RESET_ALL,FAMILY_BUTTON,WEIGHT_BUTTON,H_ALIGN,V_ALIGN,NUM_X,NUM_Y,NUM_SIZE,SLIDER_X,SLIDER_Y,SLIDER_SIZE,HEADER,COMPACT };
    struct Control { Rect rect; int action; };
    struct Runtime {
        ProfileStore saved,working;
        std::filesystem::path path,log;
        std::map<std::string,Visible> visible;
        std::map<std::string,std::set<std::string>> role_slots;
        std::map<std::string,unsigned long long> role_first_seen;
        std::string selected,status,last_log,language;
        std::vector<Control> controls;
        std::set<std::string> warnings;
        std::array<bool,256> keys{},previous{};
        std::array<DWORD,256> repeat{};
        bool initialized=false,open=false,widget_mode=false,compact=false,drag=false,panel_drag=false;
        unsigned width=0,height=0,drain=0;
        unsigned long long frame=0;
        double mouse_x=0,mouse_y=0,drag_x=0,drag_y=0,start_x=0,start_y=0,panel_x=8,panel_y=8;
        int slider=0,numeric=0;
        std::string number;
    } r;
    const ProfileStore &store() noexcept { return r.open?r.working:r.saved; }
    bool foreground() noexcept { DWORD id=0; return GetWindowThreadProcessId(GetForegroundWindow(),&id) && id==GetCurrentProcessId(); }
    bool inside(Rect a,double x,double y) noexcept { return x>=a.left && x<=a.right && y>=a.top && y<=a.bottom; }
    void log(const std::string &s) noexcept {
        try {
            if(s.empty() || s==r.last_log) return;
            r.last_log=s;
            std::error_code ec;
            if(std::filesystem::exists(r.log,ec) && std::filesystem::file_size(r.log,ec)>1024*1024) return;
            std::ofstream out(r.log,std::ios::app); out<<GetTickCount()<<" "<<s.substr(0,2048)<<'\n';
        } catch(...) {}
    }
    void clear_input() noexcept {
        std::memset(&get_keyboard_keys(),0,sizeof(get_keyboard_keys()));
        auto &c=get_custom_edition_controls(); c.menu_forward=0; c.menu_back=0;
        auto *count=*reinterpret_cast<std::int16_t **>(get_chimera().get_signature("on_key_press_sig").data()+10);
        if(count) *count=0;
    }
    bool pressed(int key,bool repeat=false) noexcept {
        if(!r.keys[key]) { r.repeat[key]=0; return false; }
        auto now=GetTickCount();
        if(!r.previous[key]) { r.repeat[key]=now+350; return true; }
        if(repeat && static_cast<LONG>(now-r.repeat[key])>=0) { r.repeat[key]=now+65; return true; }
        return false;
    }
    const Visible *selected() noexcept {
        auto it=r.visible.find(r.selected);
        return it!=r.visible.end() && it->second.frame+1>=r.frame?&it->second:nullptr;
    }
    Adjustment *adjustment() {
        auto *v=selected(); if(!v) return nullptr;
        if(r.working.profiles.size()>=2048 && !r.working.profiles.count(v->key)) { r.status="Profile limit reached"; return nullptr; }
        auto [it,created]=r.working.profiles.try_emplace(v->key,v->applied);
        auto &a=it->second; a.manual=true;
        if(a.role.empty() && !(a.mask&SIZE))a.native_scale=true;
        a.role=v->role;
        a.language=v->language; a.menu=v->binding.menu; a.widget=v->binding.ancestry;
        return &a;
    }
    void close_panel() {
        r.open=false; r.working=r.saved; r.drag=r.panel_drag=false; r.slider=r.numeric=0; r.drain=2;
    }
    void cycle_selection(bool backwards) {
        std::vector<std::string> list;
        for(const auto &v:r.visible) if(v.second.frame+1>=r.frame) list.push_back(v.first);
        if(list.empty()) { r.selected.clear(); return; }
        auto it=std::find(list.begin(),list.end(),r.selected);
        std::size_t i=it==list.end()?0:std::size_t(it-list.begin());
        if(it!=list.end()) i=(i+(backwards?list.size()-1:1))%list.size();
        r.selected=list[i]; r.widget_mode=false;
    }
    void reset_scope(int action) {
        auto *v=selected();
        if(action==RESET && v) {
            Adjustment reset;reset.role=v->role;reset.native_scale=true;
            reset.language=v->language;reset.menu=v->binding.menu;reset.widget=v->binding.ancestry;
            r.working.profiles[v->key]=reset; // explicit reset suppresses a preserved legacy v2 fallback
            r.status="Automatic role values restored; legacy profile preserved";return;
        }
        if(action==RESET_ALL) { r.working.profiles.clear(); r.status="All profiles reset; Save to confirm"; return; }
        if(!v) return;
        for(auto it=r.working.profiles.begin();it!=r.working.profiles.end();) {
            const auto &a=it->second;
            bool erase=action==RESET?it->first==v->key:
                action==RESET_MENU?a.language==v->language && a.menu==v->binding.menu:a.language==v->language;
            if(erase) it=r.working.profiles.erase(it); else ++it;
        }
        r.status="Automatic values restored; Save to confirm";
    }
    void action(int id) {
        if(id==SAVE) { std::string error; if(r.working.save(r.path,error)) { r.saved=r.working; r.status="Saved"; } else r.status=error; log(r.status); return; }
        if(id==CANCEL) { close_panel(); return; }
        if(id==AUTO) { r.working.settings.automatic=!r.working.settings.automatic; return; }
        if(id==ENABLE) { r.working.settings.enabled=!r.working.settings.enabled; return; }
        if(id==COMPACT) { r.compact=!r.compact; return; }
        if(id>=RESET && id<=RESET_ALL) { reset_scope(id); return; }
        if(id==MODE) {
            const auto *v=selected();
            if(v && !r.widget_mode && r.role_slots[v->binding.ancestry].size()>1){r.status="Widget edit requires a single verified text role";return;}
            if(!r.widget_mode && (!v || !widget_edit_supported(v->binding,r.status))) return;
            r.widget_mode=!r.widget_mode; return;
        }
        auto *a=adjustment(); if(!a) return;
        if(id==FAMILY_BUTTON) {
            const auto &families=r.working.settings.font_families;
            auto it=std::find(families.begin(),families.end(),a->family);
            a->family=it==families.end()?families.front():it+1==families.end()?"":*(it+1);
            if(a->family.empty()) a->mask&=~FAMILY; else a->mask|=FAMILY;
        }
        if(id==WEIGHT_BUTTON) { a->weight=a->weight>=900?0:a->weight?a->weight+100:400; if(a->weight) a->mask|=WEIGHT; else a->mask&=~WEIGHT; }
        if(id==H_ALIGN) { a->horizontal=a->horizontal>=2?-1:a->horizontal+1; if(a->horizontal<0) a->mask&=~HORIZONTAL; else a->mask|=HORIZONTAL; }
        if(id==V_ALIGN) { a->vertical=a->vertical>=2?-1:a->vertical+1; if(a->vertical<0) a->mask&=~VERTICAL; else a->mask|=VERTICAL; }
        if(id==NUM_X || id==NUM_Y || id==NUM_SIZE) { r.numeric=id; r.number.clear(); r.status="Type number; Enter applies, Escape cancels"; }
    }
    void set_value(int id,double value) {
        auto *a=adjustment(); if(!a || !std::isfinite(value)) return;
        if(id==NUM_SIZE || id==SLIDER_SIZE) { a->size_scale=std::clamp(value,.5,2.0); a->mask|=SIZE; }
        else if(id==NUM_X || id==SLIDER_X) { if(r.widget_mode) { a->widget_dx=std::clamp(value,-256.0,256.0); a->mask|=WIDGET_X; } else { a->dx=std::clamp(value,-256.0,256.0); a->mask|=X; } }
        else { if(r.widget_mode) { a->widget_dy=std::clamp(value,-256.0,256.0); a->mask|=WIDGET_Y; } else { a->dy=std::clamp(value,-256.0,256.0); a->mask|=Y; } }
    }
    void numeric_input() {
        if(pressed(VK_ESCAPE)) { r.numeric=0; return; }
        if(pressed(VK_RETURN)) {
            try { std::istringstream input(r.number); input.imbue(std::locale::classic()); double n=0; input>>std::noskipws>>n; if(!input || input.peek()!=std::char_traits<char>::eof()) throw 0; set_value(r.numeric,n); r.numeric=0; }
            catch(...) { r.status="Invalid number"; } return;
        }
        if(pressed(VK_BACK,true) && !r.number.empty()) r.number.pop_back();
        if(r.number.size()>=12) return;
        for(int i=0;i<10;++i) if(pressed('0'+i,true) || pressed(VK_NUMPAD0+i,true)) r.number+=char('0'+i);
        if((pressed(VK_OEM_MINUS) || pressed(VK_SUBTRACT)) && r.number.empty()) r.number+='-';
        if((pressed(VK_OEM_PERIOD) || pressed(VK_DECIMAL) || pressed(VK_OEM_COMMA)) && r.number.find('.')==std::string::npos) r.number+='.';
    }
    void mouse_input() {
        if(!widget_cursor(r.mouse_x,r.mouse_y)) { r.status="Engine cursor unavailable; use Ctrl+Tab / keyboard"; return; }
        if(pressed(VK_LBUTTON)) {
            for(const auto &c:r.controls) if(inside(c.rect,r.mouse_x,r.mouse_y)) {
                if(c.action==HEADER) { r.panel_drag=true; r.drag_x=r.mouse_x-r.panel_x; r.drag_y=r.mouse_y-r.panel_y; }
                else if(c.action>=SLIDER_X && c.action<=SLIDER_SIZE) r.slider=c.action;
                else action(c.action);
                return;
            }
            if(inside({r.panel_x,r.panel_y,r.panel_x+324,r.panel_y+(r.compact?66:334)},r.mouse_x,r.mouse_y)) return;
            const Visible *best=nullptr; double smallest=1e30;
            for(const auto &v:r.visible) {
                if(v.second.frame+1<r.frame) continue;
                const auto box=usable(v.second.render.container)?v.second.render.container:v.second.binding.widget;
                if(!inside(box,r.mouse_x,r.mouse_y) && !inside(v.second.render.text,r.mouse_x,r.mouse_y)) continue;
                auto area=(box.right-box.left)*(box.bottom-box.top);
                if(area<smallest) { smallest=area; best=&v.second; }
            }
            if(best) {
                if(r.selected!=best->key) r.widget_mode=false;
                r.selected=best->key;
                if(auto *a=adjustment()) {
                    r.drag=true; r.drag_x=r.mouse_x; r.drag_y=r.mouse_y;
                    r.start_x=r.widget_mode?a->widget_dx:a->dx; r.start_y=r.widget_mode?a->widget_dy:a->dy;
                }
            }
        }
        if(!r.keys[VK_LBUTTON]) { r.drag=r.panel_drag=false; r.slider=0; return; }
        if(r.panel_drag) {
            double width=r.height?r.width*480.0/r.height:640;
            r.panel_x=std::clamp(r.mouse_x-r.drag_x,0.0,std::max(0.0,width-324)); r.panel_y=std::clamp(r.mouse_y-r.drag_y,0.0,130.0);
        }
        else if(r.drag) { set_value(NUM_X,r.start_x+r.mouse_x-r.drag_x); set_value(NUM_Y,r.start_y+r.mouse_y-r.drag_y); }
        else if(r.slider) for(const auto &c:r.controls) if(c.action==r.slider) {
            auto fraction=std::clamp((r.mouse_x-c.rect.left)/(c.rect.right-c.rect.left),0.0,1.0);
            set_value(r.slider,r.slider==SLIDER_SIZE?.5+fraction*1.5:-64+128*fraction); break;
        }
    }
    void apply_widgets() {
        restore_widget_edits();
        if(!store().settings.enabled || store().profiles.empty()) return;
        for(const auto &entry:r.visible) {
            const auto &v=entry.second; if(v.frame+1<r.frame) continue;
            auto it=store().profiles.find(v.key);
            if(it!=store().profiles.end() && it->second.widget==v.binding.ancestry && it->second.language==v.language && it->second.menu==v.binding.menu) {
                std::string reason;
                if(!apply_widget_edit(v.binding,it->second,reason) && r.selected==v.key) r.status=reason;
            }
        }
    }
    void preframe() noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::preframe);
        try {
            if(!r.initialized) return;
            r.previous=r.keys;
            if(r.open) for(unsigned i=0;i<256;++i) r.keys[i]=(GetAsyncKeyState(i)&0x8000)!=0;
            else {
                r.keys.fill(false);
                for(auto key:{VK_CONTROL,VK_F10,VK_LBUTTON,VK_RBUTTON,VK_RETURN,VK_SPACE})
                    r.keys[key]=(GetAsyncKeyState(key)&0x8000)!=0;
            }
            ++r.frame; widget_bridge_frame(); UITrace::frame();
            const auto lang=loaded_ui_language();
            if(lang!=r.language) { r.language=lang; log("Loaded UI fingerprint: "+lang); }
            for(auto it=r.visible.begin();it!=r.visible.end();) { if(it->second.frame+2<r.frame) it=r.visible.erase(it); else ++it; }
            auto res=get_resolution();
            if(r.width!=res.width || r.height!=res.height) { r.width=res.width; r.height=res.height; r.controls.clear(); r.drag=false; }
            if(!foreground() || get_console_open() || !widget_editor_safe()) {
                if(r.open) close_panel();
                r.drain=0; apply_widgets(); return;
            }
            bool ctrl=r.keys[VK_CONTROL],shift=r.keys[VK_SHIFT],alt=r.keys[VK_MENU];
            if(ctrl && pressed(VK_F10)) {
                if(r.open) close_panel();
                else { r.open=true; r.working=r.saved; if(!selected()) cycle_selection(false); r.status="Click a component, then drag or adjust controls"; }
            }
            if(!r.open) { if(r.drain) { clear_input(); if(!r.keys[VK_LBUTTON] && !r.keys[VK_RBUTTON] && !r.keys[VK_RETURN] && !r.keys[VK_SPACE]) --r.drain; } apply_widgets(); return; }
            clear_input();
            if(r.numeric) numeric_input();
            else {
                mouse_input();
                if(ctrl) {
                    if(pressed(VK_BACK)) close_panel();
                    if(pressed('S')) action(SAVE);
                    if(pressed('A')) action(AUTO);
                    if(pressed('E')) action(ENABLE);
                    if(pressed('H')) action(COMPACT);
                    if(pressed('M')) action(MODE);
                    if(pressed('F')) action(FAMILY_BUTTON);
                    if(pressed('W')) action(WEIGHT_BUTTON);
                    if(pressed('J')) action(H_ALIGN);
                    if(pressed('K')) action(V_ALIGN);
                    if(pressed('N')) action(shift?NUM_Y:NUM_X);
                    if(pressed('R')) action(alt?(shift?RESET_LANGUAGE:RESET_ALL):(shift?RESET_MENU:RESET));
                    if(pressed(VK_TAB)) cycle_selection(shift);
                    auto *v=selected();
                    bool left=pressed(VK_LEFT,true),right=pressed(VK_RIGHT,true),up=pressed(VK_UP,true),down=pressed(VK_DOWN,true);
                    bool bigger=pressed(VK_PRIOR,true),smaller=pressed(VK_NEXT,true);
                    if(v && (left || right || up || down || bigger || smaller)) if(auto *a=adjustment()) {
                        double step=shift?5:(alt && !r.widget_mode)?.25:1;
                        if(r.widget_mode && alt) {
                            if(left || right) { a->widget_dw=std::clamp(a->widget_dw+step*(int(right)-int(left)),-256.0,256.0); a->mask|=WIDGET_W; }
                            if(up || down) { a->widget_dh=std::clamp(a->widget_dh+step*(int(down)-int(up)),-256.0,256.0); a->mask|=WIDGET_H; }
                        } else {
                            if(left || right) set_value(NUM_X,(r.widget_mode?a->widget_dx:a->dx)+step*(int(right)-int(left)));
                            if(up || down) set_value(NUM_Y,(r.widget_mode?a->widget_dy:a->dy)+step*(int(down)-int(up)));
                        }
                        if(bigger || smaller) set_value(NUM_SIZE,a->size_scale+.025*(int(bigger)-int(smaller)));
                    }
                }
            }
            apply_widgets();
        } catch(...) { r.open=false; restore_widget_edits(); }
    }
    void outline(Rect box,const ColorARGB &color) noexcept {
        if(!usable(box)) return;
        draw_text_calibration_panel_rect({box.left,box.top,box.right,box.top+.7},color);
        draw_text_calibration_panel_rect({box.left,box.bottom-.7,box.right,box.bottom},color);
        draw_text_calibration_panel_rect({box.left,box.top,box.left+.7,box.bottom},color);
        draw_text_calibration_panel_rect({box.right-.7,box.top,box.right,box.bottom},color);
    }
    void line(std::string text,double x,double y,const ColorARGB &color) {
        if(text.size()>66) text.resize(66);
        for(auto &c:text) if(c=='|' || static_cast<unsigned char>(c)<32) c=' ';
        apply_text(text,static_cast<int>(x),static_cast<int>(y),310,17,color,GenericFont::FONT_SMALLER,ALIGN_LEFT,ANCHOR_TOP_LEFT,true);
    }
    void scene(LPDIRECT3DDEVICE9) noexcept {
        if(!r.open || !foreground()) return;
        try {
            struct FontState { FontData saved; FontState():saved(get_current_font_data()) { auto &f=get_current_font_data(); f.xy_offset=0; std::fill(std::begin(f.tabs),std::end(f.tabs),0); } ~FontState() { get_current_font_data()=saved; } } font_state;
            const ColorARGB white{1,.95F,.95F,.95F},cyan{1,.2F,.9F,1},green{1,.3F,1,.4F},yellow{1,1,.85F,.2F},purple{1,1,.3F,.9F};
            const auto *v=selected();
            if(v) { outline(v->render.native_text,{1,1,.55F,.1F}); outline(v->render.container,{1,.3F,.7F,1}); outline(v->binding.widget,cyan); outline(v->binding.visible,yellow); if(v->binding.clickable_available) outline(v->binding.clickable,purple); if(v->render.available) outline(v->render.text,green); }
            double x=r.panel_x,y=r.panel_y;
            draw_text_calibration_panel_rect({x,y,x+324,y+(r.compact?66:334)},{.93F,.02F,.035F,.06F});
            outline({x,y,x+324,y+(r.compact?66:334)},cyan); r.controls.clear();
            auto button=[&](std::string label,double bx,double by,double w,int id) {
                Rect rect{x+bx,y+by,x+bx+w,y+by+18};
                draw_text_calibration_panel_rect(rect,{.9F,.10F,.16F,.23F}); outline(rect,{.6F,.3F,.5F,.6F});
                line(label,rect.left+3,rect.top+1,white); r.controls.push_back({rect,id});
            };
            line("UI CALIBRATION  "+r.language+"  [drag title]",x+8,y+3,cyan); r.controls.push_back({{x,y,x+275,y+21},HEADER});
            button(r.compact?"+":"-",292,2,24,COMPACT);
            button("Save",8,24,54,SAVE); button("Cancel",67,24,58,CANCEL); button(r.working.settings.automatic?"Auto ON":"Auto OFF",130,24,81,AUTO); button(r.working.settings.enabled?"Enabled":"Disabled",216,24,100,ENABLE);
            if(r.compact) { line("Ctrl+H expand / Ctrl+F10 close",x+8,y+46,white); return; }
            if(v) {
                auto label=v->binding.path; auto at=label.find_last_of('\\'); if(at!=std::string::npos) label=label.substr(at+1);
                line(label,x+8,y+47,yellow);
                auto it=r.working.profiles.find(v->key); Adjustment a=it==r.working.profiles.end()?Adjustment{}:it->second;
                char buf[128];
                std::snprintf(buf,sizeof(buf),"X %+.2f",r.widget_mode?a.widget_dx:a.dx); button(buf,8,70,98,NUM_X);
                std::snprintf(buf,sizeof(buf),"Y %+.2f",r.widget_mode?a.widget_dy:a.dy); button(buf,112,70,98,NUM_Y);
                std::snprintf(buf,sizeof(buf),"Size %.2f",a.size_scale); button(buf,216,70,100,NUM_SIZE);
                auto slider=[&](int id,double bx,double value,double low,double high) {
                    Rect bar{x+bx,y+93,x+bx+98,y+103}; r.controls.push_back({bar,id});
                    draw_text_calibration_panel_rect(bar,{1,.15F,.22F,.3F}); double knob=bar.left+98*std::clamp((value-low)/(high-low),0.0,1.0);
                    draw_text_calibration_panel_rect({knob-2,bar.top-1,knob+2,bar.bottom+1},cyan);
                };
                slider(SLIDER_X,8,r.widget_mode?a.widget_dx:a.dx,-64,64); slider(SLIDER_Y,112,r.widget_mode?a.widget_dy:a.dy,-64,64); slider(SLIDER_SIZE,216,a.size_scale,.5,2);
                button(r.widget_mode?"Widget":"Text Only",8,112,98,MODE); button("H: "+std::to_string(a.horizontal),112,112,98,H_ALIGN); button("V: "+std::to_string(a.vertical),216,112,100,V_ALIGN);
                button("Font: "+(a.family.empty()?std::string("auto / inherit"):a.family),8,136,202,FAMILY_BUTTON);
                button("Weight "+std::to_string(a.weight),216,136,100,WEIGHT_BUTTON);
                line(v->render.reason,x+8,y+158,yellow); line(v->render.font_identity,x+8,y+174,white);
            } else line("No bound widget. Ctrl+Tab refreshes selection.",x+8,y+49,yellow);
            button("Reset",8,195,65,RESET); button("Menu",78,195,69,RESET_MENU); button("Language",152,195,85,RESET_LANGUAGE); button("All",242,195,74,RESET_ALL);
            line("Ctrl+arrows move; Alt fine; Shift step 5",x+8,y+218,white);
            line("Widget: Ctrl+Alt+arrows change width / height",x+8,y+234,white);
            line("Ctrl+PgUp/PgDn size; Tab select; M mode",x+8,y+250,white);
            line("Cyan widget / yellow visible / green text",x+8,y+270,cyan);
            line("Pink: textbox hit rect. H/V -1 inherit, 2 center",x+8,y+286,purple);
            line(r.numeric?"Number: "+r.number:r.status,x+8,y+309,yellow);
            // Cursor marker is drawn using the same virtual coordinate transform as selection.
            draw_text_calibration_panel_rect({r.mouse_x-3,r.mouse_y-.6,r.mouse_x+3,r.mouse_y+.6},white);
            draw_text_calibration_panel_rect({r.mouse_x-.6,r.mouse_y-3,r.mouse_x+.6,r.mouse_y+3},white);
        } catch(...) { r.open=false; }
    }
    void map_change() noexcept {
        UITrace::flush(); clear_native_menu_metrics(); widget_bridge_new_map(); r.role_slots.clear();r.role_first_seen.clear(); r.warnings.clear(); r.visible.clear(); r.selected.clear(); r.open=false; r.controls.clear(); r.drag=false; r.numeric=r.slider=0; r.drain=0;
    }
}
namespace TextCalibration { bool text_editor_owns_input() noexcept { return r.open || r.drain>0; } }
    void initialize_text_calibration() noexcept {
        if(r.initialized) return;
        try {
            if(game_engine()!=GameEngine::GAME_ENGINE_CUSTOM_EDITION) return;
            r.path=get_chimera().get_path()/"text_calibration.ini"; r.log=get_chimera().get_path()/"text_calibration.log";
            std::string diagnostic;
            if(!initialize_widget_bridge(diagnostic)) { log(diagnostic); return; }
            log(diagnostic);
            if(!r.saved.load(r.path,diagnostic)) { r.saved.settings.enabled=false; r.status="Profile rejected: "+diagnostic; log(r.status); }
            r.working=r.saved;
            add_preframe_event(preframe,EVENT_PRIORITY_BEFORE);
            add_d3d9_end_scene_event(scene,EVENT_PRIORITY_AFTER);
            add_map_load_event(map_change,EVENT_PRIORITY_BEFORE);
            r.initialized=true; if(UITrace::enabled()) std::atexit(UITrace::flush);
        } catch(...) { r.initialized=false; }
    }
    bool calibrate_menu_text(const std::wstring &text,const Rect &bounds,const Rect &original_bounds,const ColorARGB &color,
                             const std::variant<TagID,GenericFont> &font,FontAlignment alignment,int source) noexcept {
        PerfTrace::Scope perf_scope(PerfTrace::calibration);
        bool drawn=false;
        try {
            if(!FontCategories::custom_font_override_allowed())return false;
            if(!r.initialized || text.empty() || text.size()>1024) return false;
            const auto &s=store();
            const bool tracing=UITrace::enabled();
            if(!r.open && !tracing && (!s.settings.enabled || (!s.settings.automatic && s.profiles.empty()))) return false;
            Binding binding;
            const char *binding_reason="draw_source_not_adapted";
            if(source<1 || source>2 || !current_widget_binding(binding,tracing?&binding_reason:nullptr)) {
                if(tracing) {
                    // Opt-in diagnostics only: no adapter, text capture or draw
                    // policy is enabled by the presence of an outer dispatcher.
                    BindingTraceContext context;trace_widget_context(context);
                    using UITrace::quote;using UITrace::rect_json;
                    const auto &res=get_resolution();const auto &fd=get_current_font_data();
                    Rect native_bounds=bounds;
                    const double offset=static_cast<std::int16_t>(fd.xy_offset>>16);
                    native_bounds.left+=offset;native_bounds.right+=offset;
                    const std::string failure=binding_reason?binding_reason:"unclassified_binding_failure";
                    const auto trace_key="unbound/source="+std::to_string(source)+"/gate="+failure+"/menu="+context.known_menu+
                        "/scope="+context.text_scope_path+"/dispatch="+context.dispatch_scope_path+"/ancestry="+context.known_ancestry+
                        "/font="+std::to_string(fd.font.whole_id)+"/style="+std::to_string(fd.style)+"/align="+std::to_string(fd.alignment)+
                        "/bounds="+rect_json(original_bounds)+"/viewport="+std::to_string(res.width)+"x"+std::to_string(res.height);
                    // Unknown text may be a profile/input/server name. Do not
                    // retain it in trace dedup or serialize it to the log.
                    if(UITrace::want(trace_key,L""))UITrace::record("{\"event\":\"unsupported_role\",\"frame\":"+std::to_string(r.frame)+
                        ",\"generation\":"+std::to_string(context.generation)+",\"source\":"+std::to_string(source)+
                        ",\"reason\":\"No verified active DeLa role adapter\",\"binding_reason\":"+quote(failure)+
                        ",\"text\":\"<unbound redacted>\",\"text_utf16_length\":"+std::to_string(text.size())+
                        ",\"known_menu\":"+quote(context.known_menu)+",\"known_ancestry\":"+quote(context.known_ancestry)+
                        ",\"text_scope_path\":"+quote(context.text_scope_path)+",\"dispatch_scope_path\":"+quote(context.dispatch_scope_path)+
                        ",\"text_scope_present\":"+(context.text_scope_present?"true":"false")+
                        ",\"dispatch_scope_present\":"+(context.dispatch_scope_present?"true":"false")+
                        ",\"same_scope_widget\":"+(context.same_scope_widget?"true":"false")+
                        ",\"definition_matches_tag\":"+(context.definition_matches_tag?"true":"false")+
                        ",\"hierarchy_verified\":"+(context.hierarchy_verified?"true":"false")+
                        ",\"text_scope_source\":"+std::to_string(context.text_scope_source)+
                        ",\"text_scope_type\":"+std::to_string(context.text_scope_type)+
                        ",\"dispatch_scope_type\":"+std::to_string(context.dispatch_scope_type)+
                        ",\"viewport\":["+std::to_string(res.width)+","+std::to_string(res.height)+"],\"font_tag\":"+std::to_string(fd.font.whole_id)+
                        ",\"style\":"+std::to_string(fd.style)+",\"draw_alignment\":"+std::to_string(fd.alignment)+
                        ",\"source_bounds\":"+rect_json(original_bounds)+",\"transformed_bounds\":"+rect_json(bounds)+
                        ",\"native_bounds\":"+rect_json(native_bounds)+",\"dispatch_clip\":"+(context.dispatch_clip_available?rect_json(context.dispatch_clip):std::string("null"))+"}");
                }
                return false;
            }
            const auto language=loaded_ui_language();const auto &res=get_resolution();
            const bool multiline=text.find(L'\n')!=std::wstring::npos || text.find(L'\r')!=std::wstring::npos || text.find(L"|n")!=std::wstring::npos;
            const bool button=binding.background && binding.clickable_available;
            ReferenceRoleHints hints{source,binding.scope_source,binding.type,button,binding.editable,multiline,false,false,false};
            const auto role=classify_reference_role(hints);
            // The engine's draw rectangle is the verified cell adapter. Local
            // geometry distinguishes sibling label/value/column calls. It does
            // not depend on text, counters or screen coordinates.
            Rect cell{bounds.left-binding.widget.left,bounds.top-binding.widget.top,bounds.right-binding.widget.left,bounds.bottom-binding.widget.top};
            cell.right-=binding.widget.right-binding.widget.left-binding.canonical_width;
            cell.bottom-=binding.widget.bottom-binding.widget.top-binding.canonical_height;
            auto slot=reference_role_slot({role,source,binding.scope_source,binding.type,cell,usable(bounds)});
            if(slot.empty())return false;
            const auto *native_tag=get_tag(get_current_font_data().font);
            const auto native_font=std::string(native_tag&&native_tag->path?native_tag->path:"unresolved")+":"+std::to_string(get_current_font_data().style);
            const auto key=stable_key("role-v3/"+language+"/"+aspect_bucket(res.width,res.height)+"/"+binding.ancestry+"/"+slot,L"",{},native_font,source);
            if(r.role_slots.size()>=2048&&!r.role_slots.count(binding.ancestry)){r.role_slots.clear();r.role_first_seen.clear();}
            auto &roles=r.role_slots[binding.ancestry];if(roles.size()<32)roles.insert(slot);
            if(!r.role_first_seen.count(binding.ancestry))r.role_first_seen[binding.ancestry]=r.frame;
            auto found=s.profiles.find(key);Adjustment a;
            if(found!=s.profiles.end() && found->second.role==slot && found->second.widget==binding.ancestry && found->second.menu==binding.menu && found->second.language==language)a=found->second;
            else if(!s.profiles.empty() && roles.size()==1 && r.frame>r.role_first_seen[binding.ancestry]+2) {
                const auto legacy=widget_key(language,binding.ancestry,aspect_bucket(res.width,res.height),calibration_font_identity(font));
                auto old=s.profiles.find(legacy);
                if(old!=s.profiles.end() && old->second.role.empty() && old->second.widget==binding.ancestry && old->second.menu==binding.menu && old->second.language==language)a=old->second;
            }
            TextCalibrationRenderInfo info;
            bool automatic=s.settings.automatic && language!="unknown" && !binding.editable;
            // A stable native box is authoritative, rather than animated glow.
            Rect box=button?binding.widget:intersection(binding.widget,bounds);
            if(!usable(box))box=bounds;
            Rect native_bounds=bounds;
            const double offset=static_cast<std::int16_t>(get_current_font_data().xy_offset>>16);
            native_bounds.left+=offset;native_bounds.right+=offset;
            const auto dynamic_alignment=alignment==ALIGN_LEFT?Alignment::left:alignment==ALIGN_RIGHT?Alignment::right:Alignment::center;
            const ServerCellRoleProof dynamic_proof{binding.path,binding.menu,binding.ancestry,true,usable(bounds),
                                                    binding.editable,source,binding.scope_source,binding.type,dynamic_alignment};
            const bool label_component_proof=automatic && source==1 && role==ReferenceRole::label &&
                binding.verified_static_leaf_label && !button && !multiline &&
                text.find(L'|')==std::wstring::npos && roles.size()==1 &&
                r.frame>r.role_first_seen[binding.ancestry]+2 &&
                std::none_of(text.begin(),text.end(),[](wchar_t c){return c<32 ||
                    (c>=0xd800&&c<=0xdfff) || (c>=0xe000&&c<=0xf8ff);});
            if(s.settings.enabled && !binding.editable) {
                drawn=draw_calibrated_menu_text(text,automatic?box:bounds,color,font,alignment,automatic,button || binding.scope_source==2,a,info,native_bounds,binding.dispatch_clip,usable(binding.dispatch_clip),dynamic_proof,binding.generation,tracing,binding.widget,label_component_proof);
                if(automatic && button && !binding.alpha) info.reason+="; native box (optical alpha unavailable)";
            } else {
                info.reason=binding.editable?"INCOMPLETE editable adapter: caret/selection/hit testing unchanged":"Calibration disabled";
                info.container=box;info.native_bounds=native_bounds;
                NativeMetrics native;std::string reason;
                info.native_available=native_menu_metrics(text,font,native,reason);
                if(info.native_available && !native.empty_ink) {
                    auto align=alignment==ALIGN_CENTER?Alignment::center:alignment==ALIGN_RIGHT?Alignment::right:Alignment::left;
                    auto model=reference_layout({box,native_bounds,native.metrics,native.metrics,align,false,{},res.height/480.0,1});
                    info.native_text=model.native_ink;info.native_baseline=model.native_baseline;
                }
            }
            info.role=slot;
            if(info.reason.rfind("Missing",0)==0 && r.warnings.size()<512 && r.warnings.insert(key+info.reason).second) {log(info.reason+" ["+binding.path+"]");r.status=info.reason;}
            if(tracing) {
            const auto trace_key=key+"/enabled="+std::to_string(s.settings.enabled)+"/auto="+std::to_string(s.settings.automatic)+"/mask="+std::to_string(a.mask)+"/x="+std::to_string(a.dx)+"/y="+std::to_string(a.dy)+"/size="+std::to_string(a.size_scale)+"/family="+a.family+"/weight="+std::to_string(a.weight)+"/h="+std::to_string(a.horizontal)+"/v="+std::to_string(a.vertical);
            if(UITrace::want(trace_key+"/reason="+info.reason+"/font="+info.font_identity+"/pixel_height="+std::to_string(info.pixel_height),binding.editable?L"<editable redacted>":text)) {
                using UITrace::quote;using UITrace::rect_json;
                std::string explicit_line_proof="[";
                for(const auto &line:info.explicit_line_layout) {
                    if(explicit_line_proof.size()>1)explicit_line_proof+=',';
                    explicit_line_proof+="{\"origin\":"+rect_json(line.origin)+",\"baseline\":"+std::to_string(line.baseline)+
                        ",\"native_advance\":"+std::to_string(line.native_advance)+",\"native_ink_local\":"+rect_json(line.native_ink_local)+
                        ",\"candidate_ink_local\":"+rect_json(line.candidate_ink_local)+
                        ",\"native_empty\":"+(line.native_empty?"true":"false")+",\"candidate_empty\":"+(line.candidate_empty?"true":"false")+"}";
                }
                explicit_line_proof+=']';
                UITrace::record("{\"event\":\"menu_role\",\"frame\":"+std::to_string(r.frame)+",\"generation\":"+std::to_string(binding.generation)+",\"language\":"+quote(language)+",\"menu\":"+quote(binding.menu)+",\"widget\":"+quote(binding.path)+",\"ancestry\":"+quote(binding.ancestry)+",\"key\":"+quote(key)+",\"role\":"+quote(slot)+",\"text\":"+quote(binding.editable?std::wstring(L"<editable redacted>"):text)+",\"font_tag\":"+std::to_string(get_current_font_data().font.whole_id)+",\"style\":"+std::to_string(get_current_font_data().style)+",\"draw_alignment\":"+std::to_string(alignment)+",\"viewport\":["+std::to_string(res.width)+","+std::to_string(res.height)+"],\"source_bounds\":"+rect_json(original_bounds)+",\"native_bounds\":"+rect_json(info.native_bounds)+",\"dispatch_clip\":"+rect_json(binding.dispatch_clip)+",\"fit_bounds\":"+rect_json(info.fit_bounds)+",\"dynamic_cell_kind\":"+std::to_string(info.dynamic_kind)+",\"dynamic_truncated\":"+(info.dynamic_truncated?"true":"false")+",\"retained_code_units\":"+std::to_string(info.retained_code_units)+",\"dispatch_clip_verified\":"+(info.dispatch_clip_verified?"true":"false")+",\"native_left_envelope\":"+(info.native_left_envelope?"true":"false")+",\"label_component_verified\":"+(info.label_component_verified?"true":"false")+",\"label_vertical_envelope\":"+(info.label_vertical_envelope?"true":"false")+",\"label_component\":"+rect_json(info.label_component)+",\"widget_rect\":"+rect_json(binding.widget)+",\"content\":"+rect_json(box)+",\"visible_alpha\":"+rect_json(binding.visible)+",\"alpha_available\":"+(binding.alpha?"true":"false")+",\"clickable\":"+rect_json(binding.clickable)+",\"native_ink\":"+rect_json(info.native_text)+",\"candidate_ink\":"+rect_json(info.text)+",\"native_baseline\":"+std::to_string(info.native_baseline)+",\"baseline\":"+std::to_string(info.baseline)+std::string(",\"native_line_pitch\":")+std::to_string(info.native_line_pitch)+std::string(",\"explicit_line_count\":")+std::to_string(info.explicit_line_count)+std::string(",\"multiline_boxed\":")+(info.multiline_boxed?"true":"false")+std::string(",\"explicit_line_layout\":")+explicit_line_proof+",\"actual_font\":"+quote(info.font_identity)+",\"font_height_px\":"+std::to_string(info.pixel_height)+",\"native_available\":"+(info.native_available?"true":"false")+",\"rendered\":"+(drawn?"true":"false")+",\"fits\":"+(info.fits?"true":"false")+",\"reason\":"+quote(info.reason)+"}");
            }
            }
            if(r.visible.size()<1024 || r.visible.count(key))r.visible[key]={key,language,slot,a,text,std::move(binding),std::move(info),r.frame};
            return drawn;
        } catch(...) {return drawn;}
    }
}
