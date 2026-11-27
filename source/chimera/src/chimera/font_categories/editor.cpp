#include "../settings_panels/exploration_help.hpp"
// SPDX-License-Identifier: GPL-3.0-only
#include "editor.hpp"
#include "focus_hud.hpp"
#include "focus_text.hpp"
#include "highlight.hpp"
#include "panel_help.hpp"
#include "panel_layout.hpp"
#include "cheats_layout.hpp"
#include "cheats_text.hpp"
#include "panel_input.hpp"
#include "../settings_panels/runtime.hpp"
#include "../settings_panels/visual_text.hpp"
#include "../settings_panels/spartan_help.hpp"
#include "../settings_panels/help.hpp"
#include "../settings_panels/input_signature.hpp"
#include "../fix/widescreen_fix.hpp"
#include "../fix/hud_bitmap_scale.hpp"
#include "../fix/map_hacks/map_hacks.hpp"
#include "font_categories.hpp"
#include "font_policy.hpp"
#include "../settings_panels/custom_content_text.hpp"
#include "../settings_panels/custom_content_layout.hpp"
#include "../settings_panels/map_manager_layout.hpp"
#include "../settings_panels/map_manager_text.hpp"
#include "../../map_downloader/map_manager.hpp"
#include "../config/ini.hpp"
#include "../map_loading/map_loading.hpp"
#include "../halo_data/multiplayer.hpp"
#include "../chimera.hpp"
#include "../console/console.hpp"
#include "../event/frame.hpp"
#include "../event/tick.hpp"
#include "../halo_data/map.hpp"
#include "../halo_data/camera.hpp"
#include "../halo_data/script.hpp"
#include "../event/d3d9_end_scene.hpp"
#include "../event/map_load.hpp"
#include "../halo_data/controls.hpp"
#include "../halo_data/keyboard.hpp"
#include "../halo_data/hud_fonts.hpp"
#include "../halo_data/resolution.hpp"
#include "../output/draw_text.hpp"
#include "../output/output.hpp"
#include "../signature/signature.hpp"
#include "../signature/hook.hpp"
#include "../text_calibration/core.hpp"
#include "../text_calibration/render.hpp"
#include "../text_calibration/widget_bridge.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace Chimera::FontCategories {
namespace {
    using TextCalibration::Rect;
    constexpr double initial_width=480,initial_height=368,initial_compact_height=210;
    constexpr double minimum_width=480,minimum_height=240,minimum_compact_height=210;
    constexpr double property_top=PanelLayout::FontLayout::property_top;
    constexpr double tab_rail=44;
    enum class PanelTab {Fonts,HUD,Cheats,Content};
    bool visual_hud_page=true;
    enum class Property : unsigned { Size,Width,Weight,OffsetX,OffsetY,ShadowX,ShadowY,Count };
    constexpr unsigned property_count=static_cast<unsigned>(Property::Count);
    enum Action { Save=1,Cancel,ToggleMode,Reload,ToggleEnabled,PreviousCategory,NextCategory,
                  ToggleCategory,RestoreCategory,Family,Header,Compact,NextProperty,Resize,ScrollUp,ScrollDown,ScrollThumb,
                  ToggleHighlight,ExportPreset,ApplyFamily,CloseFamily,ListScroll,MatchFont,MatchAllFonts,
                  FontGame,FontReplacement,FontManual,FontPreset,
                  TabFonts=40,TabHud,TabCheats,HudPC,HudRestored,HudXbox,HudManual,HudGuides,CheatsOff,
                  NumberBase=100,SliderBase=200,FamilyRowBase=300,CheatToggleBase=500,CheatActionBase=520,
                  FocusToggle=671,FocusAssign,FocusClear,FocusDurationDown,FocusDurationUp,FocusSpeedDown,FocusSpeedUp,
                  FocusAudioToggle,FocusVignetteToggle,FocusWorldAudioToggle,
                  CheatsGeneral=681,CheatsSpartan,CheatsCamera,CheatsSlowMotion,
                  TabContent=690,ContentCampaigns=700,ContentFirefight,ContentLevels,ContentRefresh,ContentBack,
                  ContentLoad,ContentFonts,ContentRowBase=720,
                  ManagerLocal=800,ManagerCatalog,ManagerDownloads,ManagerSettings,ManagerFilter,ManagerRefresh,
                  ManagerDownload,ManagerCancel,ManagerRetry,ManagerP2P,ManagerRowBase=860 };
    constexpr int ManagerSearch=830,ManagerSort=831,ManagerClearSelection=832;
    constexpr int ManagerInstalled=833,ManagerVerify=834,ManagerRemove=835,ManagerShare=836,ManagerSharing=837,
        ManagerPause=838,ManagerResume=839,ManagerPriority=840;
    constexpr int ManagerCollections=841,ManagerCollectionsBack=842,ManagerCollectionsDownload=843,ManagerCollectionFilterBase=844;
    constexpr int ManagerShareScope=848, ManagerIdleDown=849, ManagerIdleUp=850, ManagerMultiDown=851, ManagerMultiUp=852;
    constexpr int ManagerVerifyBatch=853,ManagerStopVerifyBatch=854;
    static_assert(ContentRowBase+SettingsPanels::MapManagerUI::maximum_rows<=ManagerLocal);
    static_assert(ManagerStopVerifyBatch<ManagerRowBase);
    struct Control { Rect bounds;int action; };
    const char *action_hint(int id,std::string_view language) noexcept {
        using PanelHelp::Key;
        static_assert(static_cast<unsigned>(Key::ShadowY)+1==property_count);
        if(id==TabContent)return SettingsPanels::ContentText::get(SettingsPanels::ContentText::Help,language);
        if(id>=NumberBase && id<NumberBase+static_cast<int>(property_count))
            return PanelHelp::get(static_cast<Key>(id-NumberBase),language);
        if(id>=SliderBase && id<SliderBase+static_cast<int>(property_count))
            return PanelHelp::get(static_cast<Key>(id-SliderBase),language);
        if(id>=FamilyRowBase)return PanelHelp::get(Key::FontRow,language);
        switch(id) {
            case TabHud:return SettingsPanels::Help::get(SettingsPanels::Help::Hud,language);
            case TabCheats:return SettingsPanels::Help::get(SettingsPanels::Help::Cheats,language);
            case TabFonts:return PanelHelp::get(Key::Intro,language);
            case Save:return PanelHelp::get(Key::Save,language);
            case Cancel:return PanelHelp::get(Key::Cancel,language);
            case Reload:return PanelHelp::get(Key::Reload,language);
            case ToggleMode:return PanelHelp::get(Key::Mode,language);
            case FontManual:return PanelHelp::get(Key::Mode,language);
            case FontPreset:return PanelHelp::get(Key::Mode,language);
            case ExportPreset:return PanelHelp::get(Key::Preset,language);
            case RestoreCategory:return PanelHelp::get(Key::Reset,language);
            case ToggleEnabled:return PanelHelp::get(Key::All,language);
            case FontGame:return PanelHelp::get(Key::All,language);
            case FontReplacement:return PanelHelp::get(Key::All,language);
            case ToggleCategory:return PanelHelp::get(Key::Category,language);
            case MatchFont:return PanelHelp::get(Key::Match,language);
            case MatchAllFonts:return PanelHelp::get(Key::Match,language);
            case Family:return PanelHelp::get(Key::Family,language);
            case ToggleHighlight:return PanelHelp::get(Key::Highlight,language);
            case Compact:return PanelHelp::get(Key::Compact,language);
            case PreviousCategory:return PanelHelp::get(Key::Select,language);
            case NextCategory:return PanelHelp::get(Key::Select,language);
            case ApplyFamily:return PanelHelp::get(Key::ApplyFont,language);
            case CloseFamily:return PanelHelp::get(Key::CloseFont,language);
            case Resize:return PanelHelp::get(Key::Resize,language);
            case Header:return PanelHelp::get(Key::Move,language);
            case NextProperty:return PanelHelp::get(Key::Property,language);
            case ScrollUp:return PanelHelp::get(Key::Scroll,language);
            case ScrollDown:return PanelHelp::get(Key::Scroll,language);
            case ScrollThumb:return PanelHelp::get(Key::Scroll,language);
            case ListScroll:return PanelHelp::get(Key::ScrollList,language);
            default:return nullptr;
        }
    }
    struct Runtime {
        Config saved{},working{};
        std::array<bool,256> keys{},previous{};
        std::array<DWORD,256> repeat{};
        std::vector<Control> controls;
        Rect wheel_bounds{};
        PanelWheel wheel;
        SettingsPanels::MapManagerUI::ScrollBar list_scroll;
        double list_grab=0;
        bool list_drag=false;
        std::string status,number;
        std::wstring family;
        std::vector<std::wstring> font_names;
        std::vector<std::size_t> font_matches;
        std::size_t font_selection=0, font_first=0;
        unsigned category=0,property=0,drain=0,scroll_row=0;
        unsigned width=0,height=0;
        double panel_x=8,panel_y=8,panel_w=initial_width,full_height=initial_height,compact_h=initial_compact_height;
        double mouse_x=0,mouse_y=0,drag_x=0,drag_y=0,resize_x=0,resize_y=0;
        int slider=-1,numeric=-1;
        bool initialized=false,open=false,compact=false,panel_drag=false,panel_resize=false,scroll_drag=false,family_input=false,input_safe=false;
        bool family_select_all=false,focus_capture=false,focus_capture_wait_release=false;
        int focus_capture_modifier=0;
        bool highlight=true;
        bool console_highlight=false,highlight_armed=false;
        bool console_export_pending=false;
        PanelTab tab=PanelTab::Fonts;
        bool hud_guides=false;
        ULONGLONG export_notice_until=0;
        HighlightFrame highlights;
        std::array<std::string_view,8> native_tags{};
        std::size_t native_count=0;
    } r;

    bool foreground() noexcept {
        DWORD pid=0;
        return GetWindowThreadProcessId(GetForegroundWindow(),&pid) && pid==GetCurrentProcessId();
    }
    bool inside(Rect b,double x,double y) noexcept {
        return x>=b.left && x<=b.right && y>=b.top && y<=b.bottom;
    }
    double virtual_width() noexcept { return r.height?r.width*480.0/r.height:640; }
    double layout_width() noexcept {return PanelLayout::from_screen(virtual_width());}
    bool gameplay_input_owned=false,map_picker=false,map_confirm=false,camera_picker=false,spartan_picker=false,overshield_picker=false,slow_motion_picker=false;
    // The converter's first argument is passed in ECX by Halo. This tap runs
    // once per successful report, before Halo divides the wheel delta.
    void __attribute__((fastcall)) capture_panel_wheel(int *relative_axes) noexcept {
        if(!relative_axes[2] || !r.open || !r.input_safe || !foreground())return;
        // The panel owns mouse input while it is open. The preframe applies
        // the delta only over the painted list, using the same pointer as clicks.
        r.wheel.capture(relative_axes[2]);
    }
    void install_panel_wheel_hook() {
        if(auto *entry=get_chimera().get_signature("panel_mouse_state_sig").data()) {
            static Hook hook;
            // Leave the first mov in place. The trampoline preserves its EAX
            // result and ECX, and relocates push ebx/push ebp/mov ebp,[esp+12].
            write_jmp_call(entry+2,hook,reinterpret_cast<const void *>(capture_panel_wheel));
        }
    }
    bool controls_hook_ready=false;
    using ControlsUpdate=std::uint32_t (*)();
    ControlsUpdate native_controls_update=nullptr;
    std::uint32_t controls_update() {
        const auto result=native_controls_update();
        if(panel_blocks_gameplay(gameplay_input_owned,r.open,r.drain,SettingsPanels::free_camera(),foreground())) {
            auto &controls=get_custom_edition_controls();
            // Consume the completed input table, before Halo reads it for aim
            // and movement. Preframe/pretick clearing alone runs too early.
            SettingsPanels::camera_controls(controls.aim_left,controls.aim_up);
            std::memset(&controls,0,sizeof(controls));
            if(SettingsPanels::free_camera()) {
                std::memset(&get_keyboard_keys(),0,sizeof(get_keyboard_keys()));
                auto *count=*reinterpret_cast<std::int16_t **>(get_chimera().get_signature("on_key_press_sig").data()+10);
                if(count)*count=0;
            }
        }
        return result;
    }
    void install_controls_hook() {
        auto *anchor=get_chimera().get_signature("controls_sig").data();
        auto *start=anchor-0x2000;
        unsigned char bytes[0x2000];SIZE_T got=0;std::size_t offset=0;
        const auto table=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&get_custom_edition_controls()));
        if(!ReadProcessMemory(GetCurrentProcess(),start,bytes,sizeof(bytes),&got) || got!=sizeof(bytes) ||
           !SettingsPanels::controls_update_offset(bytes,sizeof(bytes),table,offset))return;
        static Hook hook;const void *original=nullptr;
        write_function_override(start+offset,hook,reinterpret_cast<const void *>(controls_update),&original);
        native_controls_update=reinterpret_cast<ControlsUpdate>(const_cast<void *>(original));
        controls_hook_ready=true;
    }
    using RenderCursor=void (*)();
    RenderCursor native_render_cursor=nullptr;
    void render_halo_cursor() {
        if(!(r.open && r.input_safe && foreground()))native_render_cursor();
    }
    void install_cursor_hook() {
        auto *entry=reinterpret_cast<std::byte *>(GetModuleHandleW(nullptr))+0x9A2E0;
        constexpr unsigned char expected[]={0x83,0xEC,0x08,0xA1,0x6C,0x9C,0x62,0,0x83,0xF8,0xFF,0x53,
            0x8B,0x1D,0x10,0x40,0x6B,0,0x56,0x8B,0x35,0x0C,0x40,0x6B,0,0x66,0x89,0x74,0x24,0x0A};
        unsigned char actual[sizeof(expected)]{};SIZE_T got=0;
        if(!ReadProcessMemory(GetCurrentProcess(),entry,actual,sizeof(actual),&got) || got!=sizeof(actual) ||
           std::memcmp(actual,expected,sizeof(actual)))return;
        static Hook hook;const void *original=nullptr;
        write_function_override(entry,hook,reinterpret_cast<const void *>(render_halo_cursor),&original);
        native_render_cursor=reinterpret_cast<RenderCursor>(const_cast<void *>(original));
    }
    unsigned map_page=0,map_selected=0;
    struct ContentRow {bool group=false;std::string id,title;unsigned map=0,installed=0,total=0;};
    CustomContent::Kind content_kind=CustomContent::Kind::Campaign;
    std::string content_group;
    std::vector<ContentRow> content_rows;
    unsigned content_page=0,content_selected=0;
    bool content_confirm=false;
    void content_view(bool rescan=false) {
        if(rescan)SettingsPanels::refresh_campaign_maps();
        content_rows.clear();content_page=content_selected=0;content_confirm=false;
        const auto &maps=SettingsPanels::campaign_maps();
        if(!content_group.empty()||content_kind==CustomContent::Kind::Other) {
            for(unsigned i=0;i<maps.size();++i)if(maps[i].kind==content_kind&&
                (content_kind==CustomContent::Kind::Other||maps[i].group_id==content_group))
                content_rows.push_back({false,{},maps[i].title,i,0,0});
            std::stable_sort(content_rows.begin(),content_rows.end(),[&](const auto &a,const auto &b) {
                return content_kind==CustomContent::Kind::Other?maps[a.map].code<maps[b.map].code:
                    maps[a.map].mission_order<maps[b.map].mission_order;
            });
        } else {
            for(const auto &map:maps)if(map.kind==content_kind) {
                auto row=std::find_if(content_rows.begin(),content_rows.end(),[&](const auto &r){return r.id==map.group_id;});
                if(row==content_rows.end()) {
                    content_rows.push_back({true,map.group_id,map.group_title,0,0,0});row=std::prev(content_rows.end());
                }
                ++row->total;if(map.available)++row->installed;
            }
            std::stable_sort(content_rows.begin(),content_rows.end(),[](const auto &a,const auto &b){
                if(a.id=="halo-original"||b.id=="halo-original")return a.id=="halo-original"&&b.id!="halo-original";
                return a.title<b.title;
            });
        }
    }
    void clamp_panel() noexcept;
    double panel_height() noexcept;
#include "map_manager_panel_state.inc"
    void release_gameplay_input() noexcept {
        if(!SettingsPanels::free_camera())gameplay_input_owned=false;
    }
    bool acquire_gameplay_input() noexcept {
        if(gameplay_input_owned)return true;
        if(get_map_header().game_type==MAP_USER_INTERFACE || category_editor_safe())return true;
        if(!controls_hook_ready)return false;
        if(*reinterpret_cast<const std::uint8_t *>(get_chimera().get_signature("key_press_mov_sig").data()+6)!=1)return false;
        bool enabled=false;
        if(!read_player_input_enabled(enabled) || !enabled)return false;
        // Suppress only the input table in controls_update. Never serialize a
        // player_enable_input=false flag into a campaign checkpoint.
        gameplay_input_owned=true;return true;
    }
    double panel_height() noexcept {
        const double height=r.compact?r.compact_h:r.full_height;
        if(r.tab==PanelTab::Fonts)return std::max(height,PanelLayout::fonts(r.compact).minimum_height());
        if(r.family_input)return std::max(height,282.0);
        if(r.tab==PanelTab::HUD)return std::max(height,PanelLayout::VisualLayout::minimum_height(visual_hud_page));
        if(r.tab==PanelTab::Content)return std::max(height,ManagerUI::minimum_height(r.compact));
        if(r.tab==PanelTab::Cheats) {
            return std::max(height,CheatsLayout::minimum_height(spartan_picker,camera_picker,slow_motion_picker));
        }
        return height;
    }
    unsigned visible_rows() noexcept {
        return property_count;
    }
    void clamp_panel() noexcept {
        const double width=layout_width();
        r.panel_w=std::clamp(r.panel_w,std::min(minimum_width,width-tab_rail),width-tab_rail);
        r.full_height=std::clamp(r.full_height,minimum_height,PanelLayout::height);
        r.compact_h=std::clamp(r.compact_h,minimum_compact_height,PanelLayout::height);
        r.panel_x=std::clamp(r.panel_x,tab_rail,std::max(tab_rail,width-r.panel_w));
        r.panel_y=std::clamp(r.panel_y,0.0,PanelLayout::height-panel_height());
        r.scroll_row=std::min(r.scroll_row,property_count-visible_rows());
        if(r.tab==PanelTab::Content) {
            manager_clamp_pages();
            const auto page=ManagerUI::clamp_page(content_page,content_rows.size(),SettingsPanels::content_layout(panel_height()).rows);
            if(page!=content_page)content_confirm=false;
            content_page=static_cast<unsigned>(page);
        }
    }
    void reveal_property() noexcept {
        const auto rows=visible_rows();
        if(r.property<r.scroll_row)r.scroll_row=r.property;
        else if(r.property>=r.scroll_row+rows)r.scroll_row=r.property-rows+1;
        r.scroll_row=std::min(r.scroll_row,property_count-rows);
    }
    Category category() noexcept { return static_cast<Category>(r.category); }
    bool manual() noexcept { return r.working.mode==Mode::Manual; }
    const FontSpec &shown_spec() {
        return manual()?r.working.manual[r.category]:effective_config().fonts[r.category];
    }
    void clear_input() noexcept {
        std::memset(&get_keyboard_keys(),0,sizeof(get_keyboard_keys()));
        auto &controls=get_custom_edition_controls();
        if(gameplay_input_owned)std::memset(&controls,0,sizeof(controls));
        else controls.menu_forward=controls.menu_back=0;
        auto *count=*reinterpret_cast<std::int16_t **>(get_chimera().get_signature("on_key_press_sig").data()+10);
        if(count)*count=0;
    }
    bool pressed(int key,bool repeat=false) noexcept {
        if(!r.keys[key]) { r.repeat[key]=0;return false; }
        auto now=GetTickCount();
        if(!r.previous[key]) { r.repeat[key]=now+350;return true; }
        if(repeat && static_cast<LONG>(now-r.repeat[key])>=0) { r.repeat[key]=now+65;return true; }
        return false;
    }
    bool preview(Config next,const char *message) {
        std::string error;
        r.export_notice_until=GetTickCount64()+5000;
        if(!preview_config(next,error)) { r.status=error;return false; }
        r.working=std::move(next);
        r.status=message;
        return true;
    }
    void hide_panel() noexcept {
        manager_search_active=false;
        manager_remove_confirmation.clear();
        SettingsPanels::save_spartan_custom(r.status);
        r.highlights.clear();
        r.open=false;r.panel_drag=r.panel_resize=r.scroll_drag=false;r.slider=r.numeric=-1;r.family_input=false;
        r.wheel={};r.wheel_bounds={};r.list_scroll={};r.list_drag=false;
        r.family_select_all=r.focus_capture=false;r.controls.clear();r.drain=2;release_gameplay_input();
    }
    void block_gameplay_tick() {
        if(panel_blocks_gameplay(gameplay_input_owned,r.open,r.drain,SettingsPanels::free_camera(),foreground()))clear_input();
    }
    void cancel_panel() noexcept {
        r.highlight_armed=false;
        cancel_preview();
        SettingsPanels::undo_hud(r.status);
        try { r.saved=saved_config();r.working=r.saved; } catch(...) {}
        hide_panel();
    }
    const char *property_name(unsigned property) noexcept {
        if(r.tab==PanelTab::HUD)return property==0?"Horizontal margin":property==1?"Vertical margin":property==2?"FOV":"FPS";
        if(shown_spec().native_menu) {
            if(property==static_cast<unsigned>(Property::Size))return "Scale (%)";
            if(property==static_cast<unsigned>(Property::Width))return "Width (%)";
        }
        static constexpr const char *names[]={"Size","Character width","Font weight","Horizontal offset","Vertical offset","Shadow horizontal","Shadow vertical"};
        return property<property_count?names[property]:"";
    }
    int value(const FontSpec &font,unsigned property) noexcept {
        switch(static_cast<Property>(property)) {
            case Property::Size:return font.native_menu?font.native_size:font.size;
            case Property::Width:return font.native_menu?font.native_width:font.width;
            case Property::Weight:return font.weight;
            case Property::OffsetX:return font.native_menu?font.native_offset_x:font.offset_x;
            case Property::OffsetY:return font.native_menu?font.native_offset_y:font.offset_y;
            case Property::ShadowX:return font.shadow_x;
            case Property::ShadowY:return font.shadow_y;
            default:return 0;
        }
    }
    void limits(unsigned property,int &low,int &high,int &step) noexcept {
        step=1;
        if(r.tab==PanelTab::HUD){low=property<2?8:30;high=property==0?48:property==1?36:property==2?150:1000;return;}
        switch(static_cast<Property>(property)) {
            case Property::Size:low=shown_spec().native_menu?25:1;high=shown_spec().native_menu?200:96;break;
            case Property::Width:low=0;high=shown_spec().native_menu?200:96;break;
            case Property::Weight:low=0;high=1000;step=100;break;
            case Property::ShadowX:case Property::ShadowY:low=-32;high=32;break;
            default:low=-128;high=128;break;
        }
    }
    bool editable() {
        if(r.tab==PanelTab::HUD)return SettingsPanels::hud_ready();
        if(manual())return true;
        r.status="Select Manual to edit the preset; Apply & save preset also saves it.";
        r.export_notice_until=GetTickCount64()+5000;
        return false;
    }
    bool property_editable(const FontSpec &font,unsigned property) noexcept {
        const auto field=static_cast<Property>(property);
        if(font.match_family && field==Property::Weight)return false;
        return !font.native_menu || (field!=Property::Weight && field!=Property::ShadowX && field!=Property::ShadowY);
    }
    bool set_value(unsigned property,int next) {
        if(r.tab==PanelTab::HUD) {
            if(property>=2) {
                if(property>3)return false;
                auto v=SettingsPanels::visual();
                if(property==2){v.fov=next;v.fov_mode=1;}else{v.fps=next;v.limit_fps=true;}
                const bool ok=SettingsPanels::preview_visual(v,r.status);
                if(!ok)SettingsPanels::visual_report_failure(r.status);
                r.status=SettingsPanels::VisualText::get(ok?SettingsPanels::VisualText::Preview:SettingsPanels::VisualText::Failed,TextCalibration::loaded_ui_language());return ok;
            }
            auto config=SettingsPanels::as_manual(SettingsPanels::hud());
            (property==0?config.manual.x:config.manual.y)=next;
            return SettingsPanels::preview_hud(config,r.status);
        }
        if(property>=property_count || !editable())return false;
        int low,high,step;limits(property,low,high,step);
        if(next<low || next>high) { r.status="Value outside the displayed range";return false; }
        Config updated=r.working;auto &font=updated.manual[r.category];
        if(!property_editable(font,property)) {
            r.status="Halo native glyphs keep their own weight and shadow.";
            return false;
        }
        switch(static_cast<Property>(property)) {
            case Property::Size:(font.native_menu?font.native_size:font.size)=next;break;
            case Property::Width:(font.native_menu?font.native_width:font.width)=font.native_menu && next>0 && next<25?25:next;break;
            case Property::Weight:font.weight=next;break;
            case Property::OffsetX:(font.native_menu?font.native_offset_x:font.offset_x)=next;break;
            case Property::OffsetY:(font.native_menu?font.native_offset_y:font.offset_y)=next;break;
            case Property::ShadowX:font.shadow_x=next;break;
            case Property::ShadowY:font.shadow_y=next;break;
            default:return false;
        }
        if(font==r.working.manual[r.category])return true;
        return preview(std::move(updated),"Live preview; Save writes chimera.ini");
    }
    void adjust(unsigned property,int direction,bool large_step) {
        if(r.tab==PanelTab::HUD) {
            auto margins=SettingsPanels::effective(SettingsPanels::hud());
            int low,high,step;limits(property,low,high,step);
            set_value(property,std::clamp((property==0?margins.x:property==1?margins.y:property==2?static_cast<int>(SettingsPanels::visual().fov):SettingsPanels::visual().fps)+direction*(large_step?5:1),low,high));
            return;
        }
        if(!editable())return;
        int low,high,step;limits(property,low,high,step);
        const auto &font=r.working.manual[r.category];
        const int current=value(font,property);
        const int target=std::clamp(current+direction*step*(large_step?5:1),low,high);
        set_value(property,font.native_menu && property==static_cast<unsigned>(Property::Width) && target<25 && direction<0?0:target);
    }
    std::wstring widen(const std::string &input) {
        if(input.empty())return {};
        int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,input.data(),static_cast<int>(input.size()),nullptr,0);
        if(count<=0)return {};
        std::wstring result(static_cast<std::size_t>(count),L'\0');
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,input.data(),static_cast<int>(input.size()),result.data(),count);
        return result;
    }
    std::string narrow(const std::wstring &input) {
        if(input.empty())return {};
        int count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,input.data(),static_cast<int>(input.size()),nullptr,0,nullptr,nullptr);
        if(count<=0)return {};
        std::string result(static_cast<std::size_t>(count),'\0');
        WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,input.data(),static_cast<int>(input.size()),result.data(),count,nullptr,nullptr);
        return result;
    }
    const char *focus_text(FocusText::Key key) {
        return FocusText::get(key,TextCalibration::loaded_ui_language());
    }
    std::string focus_key_name(int key,std::string_view language) {
        if(!key)return FocusText::get(FocusText::Unassigned,language);
        const auto scan=MapVirtualKeyExW(static_cast<UINT>(key),MAPVK_VK_TO_VSC_EX,GetKeyboardLayout(0));
        if(scan) {
            LONG code=static_cast<LONG>((scan&0xFFU)<<16);
            if(scan&0xFF00U)code|=1L<<24;
            wchar_t name[64]{};
            const int length=GetKeyNameTextW(code,name,64);
            if(length>0) {
                auto result=narrow(std::wstring(name,static_cast<std::size_t>(length)));
                if(!result.empty())return result;
            }
        }
        char label[12]{};
        std::snprintf(label,sizeof(label),"VK %02X",static_cast<unsigned>(key));
        return label;
    }
    void save_focus(SettingsPanels::FocusSettings next) {
        const bool ok=SettingsPanels::save_focus_settings(next,r.status);
        r.status=focus_text(ok?FocusText::Saved:FocusText::SaveFailed);
    }
    void focus_key_input() {
        if(pressed(VK_ESCAPE)) {
            r.focus_capture=false;
            r.status=focus_text(FocusText::Cancelled);
            return;
        }
        int key=0;
        bool chord=false;
        for(int candidate=VK_BACK;candidate<255;++candidate) {
            if(!r.keys[candidate])continue;
            // Win32 also reports the aggregate VK when a physical modifier is down.
            if((candidate==VK_SHIFT && (r.keys[VK_LSHIFT] || r.keys[VK_RSHIFT])) ||
               (candidate==VK_CONTROL && (r.keys[VK_LCONTROL] || r.keys[VK_RCONTROL])))continue;
            if(key) {
                chord=true;
                break;
            }
            key=candidate;
        }
        if(chord || (key && (!SettingsPanels::valid_focus_key(key) ||
                             (r.focus_capture_modifier && !SettingsPanels::focus_modifier_alias(r.focus_capture_modifier,key))))) {
            r.focus_capture_modifier=0;
            r.focus_capture_wait_release=true;
            r.status=focus_text(FocusText::Reserved);
            return;
        }
        if(r.focus_capture_wait_release) {
            if(!key)r.focus_capture_wait_release=false;
            return;
        }
        if(r.focus_capture_modifier) {
            if(key)return;
            key=std::exchange(r.focus_capture_modifier,0);
        }
        else {
            if(!key || r.previous[key])return;
            if(SettingsPanels::focus_modifier_key(key)) {
                r.focus_capture_modifier=key;
                return;
            }
        }
        auto next=SettingsPanels::focus_settings();
        next.key=key;
        r.focus_capture=false;
        save_focus(next);
    }
    void start_number(unsigned property) {
        if(!editable() || (r.tab==PanelTab::Fonts && !property_editable(shown_spec(),property)))return;
        r.property=property;r.numeric=static_cast<int>(property);r.number.clear();r.family_input=false;r.slider=-1;
        r.status=r.tab==PanelTab::HUD?SettingsPanels::VisualText::get(SettingsPanels::VisualText::NumericHelp,TextCalibration::loaded_ui_language()):"Type an integer; Enter applies, Escape cancels the field";
    }
    struct FontNameLess {
        bool operator()(const std::wstring &a,const std::wstring &b) const noexcept {
            return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;
        }
    };
    using FontNames=std::set<std::wstring,FontNameLess>;
    int CALLBACK collect_font_name(const LOGFONTW *font,const TEXTMETRICW *,DWORD,LPARAM context) noexcept {
        try {
            auto &names=*reinterpret_cast<FontNames *>(context);
            if(font->lfFaceName[0] && font->lfFaceName[0]!=L'@')names.emplace(font->lfFaceName);
            return names.size()<4096;
        }catch(...){return 0;}
    }
    void filter_fonts() {
        r.font_matches.clear();
        for(std::size_t i=0;i<r.font_names.size();++i) {
            const auto &name=r.font_names[i];
            if(r.family.empty() || FindNLSStringEx(LOCALE_NAME_INVARIANT,FIND_FROMSTART|NORM_IGNORECASE,
                 name.c_str(),-1,r.family.c_str(),-1,nullptr,nullptr,nullptr,0)>=0)
                r.font_matches.push_back(i);
        }
        r.font_selection=r.font_first=0;
    }
    std::size_t family_rows() noexcept {
        return static_cast<std::size_t>(std::clamp(std::floor((panel_height()-property_top-72)/22),3.0,10.0));
    }
    void reveal_family_selection() noexcept {
        const auto rows=family_rows();
        if(r.font_selection<r.font_first)r.font_first=r.font_selection;
        else if(r.font_selection>=r.font_first+rows)r.font_first=r.font_selection-rows+1;
    }
    void move_family_selection(int step) noexcept {
        if(r.font_matches.empty())return;
        const auto last=static_cast<int>(r.font_matches.size()-1);
        r.font_selection=static_cast<std::size_t>(std::clamp(static_cast<int>(r.font_selection)+step,0,last));
        reveal_family_selection();
    }
    const std::wstring &selected_family() noexcept {
        return r.font_matches.empty()?r.family:r.font_names[r.font_matches[r.font_selection]];
    }
    void close_family() noexcept {
        r.family_input=r.family_select_all=false;
        clamp_panel();
    }
    void start_family() {
        if(!editable())return;
        const auto current=widen(r.working.manual[r.category].family);
        FontNames names;
        if(auto dc=CreateCompatibleDC(nullptr)) {
            LOGFONTW filter{};filter.lfCharSet=DEFAULT_CHARSET;
            EnumFontFamiliesExW(dc,&filter,collect_font_name,reinterpret_cast<LPARAM>(&names),0);
            DeleteDC(dc);
        }
        if(!current.empty())names.insert(current);
        r.font_names.assign(names.begin(),names.end());
        r.family.clear();
        filter_fonts();
        const auto entry=std::lower_bound(r.font_names.begin(),r.font_names.end(),current,FontNameLess{});
        if(entry!=r.font_names.end())r.font_selection=static_cast<std::size_t>(entry-r.font_names.begin());
        r.family_select_all=false;r.family_input=true;r.numeric=r.slider=-1;
        clamp_panel();
        reveal_family_selection();
        r.status="Type to filter. Enter applies the selected font.";
    }
    bool commit_number() {
        if(r.numeric<0)return true;
        int n=0;auto result=std::from_chars(r.number.data(),r.number.data()+r.number.size(),n);
        if(r.number.empty() || result.ec!=std::errc{} || result.ptr!=r.number.data()+r.number.size()) { r.status="Invalid integer";return false; }
        if(!set_value(static_cast<unsigned>(r.numeric),n))return false;
        r.numeric=-1;r.number.clear();return true;
    }
    bool commit_family() {
        if(!r.family_input)return true;
        auto next=r.working;next.manual[r.category].family=narrow(selected_family());
        next.manual[r.category].native_menu=false;
        next.manual[r.category].match_family=false;
        if(!preview(std::move(next),"Font family preview"))return false;
        close_family();return true;
    }
    bool export_preset() {
        const auto &res=get_resolution();
        auto preset=resolve_preset(TextCalibration::loaded_ui_language(),
                                   TextCalibration::aspect_bucket(res.width,res.height),r.working);
        r.export_notice_until=GetTickCount64()+5000;
        if(!preset.found) {
            r.status=preset.status;
            return false;
        }
        preset.config.mode=Mode::Manual;
        if(!save_config(preset.config,r.status)) {
            // Save can fail after trying the new fonts. Restore the live preview
            // so it still agrees with the panel and its unsaved manual values.
            std::string ignored;
            preview_config(r.working,ignored);
            return false;
        }
        r.saved=saved_config();
        r.working=r.saved;
        r.slider=r.numeric=-1;
        r.family_input=r.family_select_all=false;
        r.status="Preset saved to chimera.ini. Edit in Manual.";
        return true;
    }
    void action(int id) {
        r.wheel={};r.list_drag=false;
        if(r.focus_capture && id!=FocusAssign) {
            r.focus_capture=false;
            r.status=focus_text(FocusText::Cancelled);
        }
        if(id==TabFonts || id==TabHud || id==TabCheats || id==TabContent) {
            manager_search_active=false;
            manager_remove_confirmation.clear();
            if(!commit_number())return;
            r.tab=id==TabFonts?PanelTab::Fonts:id==TabHud?PanelTab::HUD:id==TabContent?PanelTab::Content:PanelTab::Cheats;
                        r.family_input=r.family_select_all=r.panel_drag=r.panel_resize=r.scroll_drag=false;
            r.numeric=r.slider=-1;r.property=r.tab==PanelTab::HUD && !visual_hud_page?3:0;r.controls.clear();r.highlights.clear();
            const auto language=TextCalibration::loaded_ui_language();
            r.status=r.tab==PanelTab::Fonts?PanelHelp::get(PanelHelp::Key::Intro,language):
                r.tab==PanelTab::HUD?SettingsPanels::VisualText::get(SettingsPanels::VisualText::Preview,language):
                r.tab==PanelTab::Content?SettingsPanels::ContentText::get(SettingsPanels::ContentText::Help,language):SettingsPanels::Help::get(SettingsPanels::Help::Cheats,language);
            if(r.tab==PanelTab::Content){initialize_client_map_manager();manager_sync();content_view(true);}
            clamp_panel();return;
        }
        if(r.tab==PanelTab::Content) {
            namespace C=SettingsPanels::ContentText;
            const auto language=TextCalibration::loaded_ui_language();
            if(manager_action(id,language))return;
            if(manager_view!=SettingsPanels::MapManagerUI::View::Local)return;
            if(id>=ContentCampaigns&&id<=ContentLevels) {
                content_kind=id==ContentCampaigns?CustomContent::Kind::Campaign:id==ContentFirefight?CustomContent::Kind::Firefight:CustomContent::Kind::Other;
                content_group.clear();content_view();r.controls.clear();return;
            }
            if(id==ContentRefresh||id==Reload) {
                content_group.clear();content_view(true);r.controls.clear();
                r.status=C::get(SettingsPanels::custom_content_scan().catalog_valid?C::Ready:C::CatalogError,language);return;
            }
            if(id==ContentBack){content_group.clear();content_view();r.controls.clear();return;}
            const auto rows=SettingsPanels::content_layout(panel_height()).rows;
            if(id>=ContentRowBase&&id<ContentRowBase+static_cast<int>(rows)) {
                const auto selected=content_page+id-ContentRowBase;if(selected>=content_rows.size())return;
                const auto row=content_rows[selected];content_confirm=false;
                if(row.group){content_group=row.id;content_view();r.controls.clear();}
                else content_selected=selected;
                return;
            }
            if(id==ContentFonts) {
                if(!custom_font_context_trusted())set_custom_font_override_allowed(!custom_font_override_requested());
                r.status=C::get(custom_font_override_requested()?C::FontsSessionHint:C::FontsProtectedHint,language);return;
            }
            if(id==ContentLoad) {
                if(content_selected>=content_rows.size()||content_rows[content_selected].group)return;
                const auto index=content_rows[content_selected].map;
                const auto &maps=SettingsPanels::campaign_maps();
                if(index>=maps.size()||!maps[index].available||!SettingsPanels::world_ready()||server_type()!=SERVER_NONE)return;
                if(!content_confirm){content_confirm=true;r.status=C::get(C::ConfirmHelp,language);return;}
                std::string result;
                if(!CustomContent::revalidate(maps[index],result)){r.status=C::get(C::Failed,language);content_confirm=false;return;}
                SettingsPanels::stop_camera();release_gameplay_input();hide_panel();content_confirm=false;
                SettingsPanels::load_campaign_map(index,r.status);return;
            }
            if(id==Compact){r.compact=!r.compact;content_confirm=false;r.controls.clear();clamp_panel();return;}
            if(id==Save||id==Cancel){r.status=C::get(C::NoSave,language);return;}
            return;
        }
        if(r.tab==PanelTab::HUD) {
            if(id==580){SettingsPanels::exploration_action(id,r.status);return;}
            if(id==660 || id==661) {
                if(!commit_number())return;
                visual_hud_page=id==661;r.numeric=r.slider=-1;r.property=visual_hud_page?0:3;
                r.controls.clear();clamp_panel();return;
            }
            if(id>=662 && id<=670) {
                if(!commit_number())return;
                auto v=SettingsPanels::visual();
                if(id==662)v.fov_mode=0;
                if(id==663)v.fov_mode=3;
                if(id>=664 && id<=667)v.widescreen=id-664;
                if(id==668)v.weapon_fov=!v.weapon_fov;
                if(id==669)v.show_fps=!v.show_fps;
                if(id==670)v.limit_fps=!v.limit_fps;
                const bool ok=SettingsPanels::preview_visual(v,r.status);
                if(!ok)SettingsPanels::visual_report_failure(r.status);
                r.status=SettingsPanels::VisualText::get(ok?SettingsPanels::VisualText::Preview:SettingsPanels::VisualText::Failed,TextCalibration::loaded_ui_language());return;
            }
            if(id==Save){if(commit_number()){const bool ok=SettingsPanels::save_hud(r.status);if(!ok)SettingsPanels::visual_report_failure(r.status);
                r.status=SettingsPanels::VisualText::get(ok?SettingsPanels::VisualText::Saved:SettingsPanels::VisualText::Failed,TextCalibration::loaded_ui_language());}return;}
            if(id==Reload){r.numeric=r.slider=-1;const bool ok=SettingsPanels::reload_hud(r.status);if(!ok)SettingsPanels::visual_report_failure(r.status);
                r.status=SettingsPanels::VisualText::get(ok?SettingsPanels::VisualText::Loaded:SettingsPanels::VisualText::Failed,TextCalibration::loaded_ui_language());return;}
            if(id==Cancel){r.numeric=r.slider=-1;const bool ok=SettingsPanels::undo_hud(r.status);if(!ok)SettingsPanels::visual_report_failure(r.status);r.status=SettingsPanels::VisualText::get(ok?SettingsPanels::VisualText::Loaded:SettingsPanels::VisualText::Failed,TextCalibration::loaded_ui_language());return;}
            if(id==HudGuides){r.hud_guides=!r.hud_guides;return;}
            if(id==HudPC || id==HudRestored || id==HudXbox || id==HudManual) {
                if(!commit_number())return;
                auto next=SettingsPanels::as_manual(SettingsPanels::hud());
                if(id==HudPC)next.mode=SettingsPanels::HudMode::PC;
                if(id==HudRestored)next.mode=SettingsPanels::HudMode::Restored;
                if(id==HudXbox)next.mode=SettingsPanels::HudMode::Xbox;
                SettingsPanels::preview_hud(next,r.status);return;
            }
        }
        if(r.tab==PanelTab::Cheats) {
            if(id>=CheatsGeneral && id<=CheatsSlowMotion) {
                if(spartan_picker==(id==CheatsSpartan) && camera_picker==(id==CheatsCamera) &&
                   slow_motion_picker==(id==CheatsSlowMotion) && !map_picker)return;
                spartan_picker=id==CheatsSpartan;camera_picker=id==CheatsCamera;
                slow_motion_picker=id==CheatsSlowMotion;map_picker=false;overshield_picker=false;
                r.focus_capture=r.focus_capture_wait_release=false;r.focus_capture_modifier=0;
                r.controls.clear();clamp_panel();return;
            }
            if(id==FocusAudioToggle || id==FocusVignetteToggle || id==FocusWorldAudioToggle) {
                auto next=SettingsPanels::focus_settings();
                if(id==FocusAudioToggle)next.audio=!next.audio;
                else if(id==FocusVignetteToggle)next.vignette=!next.vignette;
                else next.world_audio=!next.world_audio;
                save_focus(next);
                return;
            }
            if(id>=FocusDurationDown && id<=FocusSpeedUp) {
                using namespace SettingsPanels;
                auto next=focus_settings();
                if(id==FocusDurationDown || id==FocusDurationUp)
                    next.duration_ms=std::clamp(next.duration_ms+(id==FocusDurationUp?500:-500),
                                                focus_min_duration_ms,focus_max_duration_ms);
                else
                    next.speed_percent=std::clamp(next.speed_percent+(id==FocusSpeedUp?5:-5),
                                                  focus_min_speed_percent,focus_max_speed_percent);
                if(next!=focus_settings())save_focus(next);
                return;
            }
            if(id==FocusToggle || id==FocusAssign || id==FocusClear) {
                auto next=SettingsPanels::focus_settings();
                if(id==FocusAssign) {
                    r.focus_capture=!r.focus_capture;
                    r.focus_capture_modifier=0;
                    r.focus_capture_wait_release=false;
                    r.status=focus_text(r.focus_capture?FocusText::SelectFreeKey:FocusText::Cancelled);
                } else if(id==FocusToggle) {
                    next.enabled=!next.enabled;
                    save_focus(next);
                } else if(next.key) {
                    next.key=0;
                    save_focus(next);
                }
                return;
            }
            if(id==616){overshield_picker=!overshield_picker;r.controls.clear();clamp_panel();return;}
            if(id==609){spartan_picker=!spartan_picker;overshield_picker=false;camera_picker=map_picker=slow_motion_picker=false;r.controls.clear();clamp_panel();return;}
            if(id==650 || (id>=610 && id<=613) || (id>=617 && id<=619) || (id>=640 && id<=649) || (id>=620 && id<628)){SettingsPanels::spartan_action(id,r.status);return;}
            if(id==570){camera_picker=!camera_picker;map_picker=spartan_picker=slow_motion_picker=false;r.controls.clear();clamp_panel();return;}
            if(id==571){
                if(!gameplay_input_owned && !acquire_gameplay_input()){r.status="Player input cannot be acquired";return;}
                if(SettingsPanels::start_camera(r.status))hide_panel();
                return;
            }
            if(id>=572 && id<=579){SettingsPanels::exploration_action(id,r.status);return;}
            if(id==560){camera_picker=spartan_picker=map_picker=slow_motion_picker=false;action(TabContent);return;}
            if(id>=600 && id<605){map_selected=map_page+id-600;map_confirm=false;return;}
            if(id==563){
                if(map_selected>=SettingsPanels::campaign_maps().size())return;
                if(!map_confirm){map_confirm=true;r.status="Load selected campaign? Unsaved progress is lost.";return;}
                SettingsPanels::stop_camera();release_gameplay_input();hide_panel();map_confirm=false;
                SettingsPanels::load_campaign_map(map_selected,r.status);return;
            }
            if(id>=CheatToggleBase && id<CheatToggleBase+static_cast<int>(SettingsPanels::toggles.size())) {
                SettingsPanels::toggle_cheat(static_cast<unsigned>(id-CheatToggleBase),r.status);return;
            }
            if(id>=CheatActionBase && id<CheatActionBase+static_cast<int>(SettingsPanels::actions.size())) {
                SettingsPanels::run_cheat(static_cast<unsigned>(id-CheatActionBase),r.status);return;
            }
            if(id==CheatsOff){SettingsPanels::clear_cheats(r.status);return;}
            if(id==Save || id==Reload || id==Cancel)return;
        }
        if(id==Save) {
            if(!commit_number() || !commit_family())return;
            std::string error;
            const auto &res=get_resolution();
            const bool from_preset=!manual();
            const auto next=editable_config(r.working,TextCalibration::loaded_ui_language(),
                                            TextCalibration::aspect_bucket(res.width,res.height));
            if(save_config(next,error)) {
                r.saved=saved_config();r.working=r.saved;
                r.status=from_preset?"Preset saved to chimera.ini. Edit in Manual.":"Manual values saved to chimera.ini";
            }
            else {
                std::string ignored;preview_config(r.working,ignored);
                r.status=error;
            }
            r.export_notice_until=GetTickCount64()+5000;
        }
        else if(id==Cancel)cancel_panel();
        else if(id==MatchFont || id==MatchAllFonts) {
            r.export_notice_until=GetTickCount64()+5000;
            if(!editable())return;
            auto next=r.working;
            const bool all=id==MatchAllFonts;
            const bool match=all?std::any_of(next.manual.begin(),next.manual.end(),
                [](const auto &font){return font.enabled && !font.match_family;}):!next.manual[r.category].match_family;
            for(std::size_t i=0;i<next.manual.size();++i) {
                auto &font=next.manual[i];
                if(all?font.enabled:i==r.category) {
                    font.match_family=match;
                    font.native_menu=false;
                    if(match)font.enabled=true;
                }
            }
            if(match)next.enabled=true;
            preview(std::move(next),match?(all?"Match font enabled for active categories.":"Match font enabled."):
                                         "Manual families restored.");
        }
        else if(id==ApplyFamily && r.family_input)commit_family();
        else if(id==CloseFamily && r.family_input)close_family();
        else if(r.family_input && id>=FamilyRowBase && static_cast<std::size_t>(id-FamilyRowBase)<r.font_matches.size())
            r.font_selection=static_cast<std::size_t>(id-FamilyRowBase);
        else if(id==ExportPreset)export_preset();
        else if(id==ToggleHighlight) { r.highlight=!r.highlight;r.highlights.clear(); }
        else if(id==ToggleMode || id==FontManual || id==FontPreset) {
            if(!commit_number() || !commit_family())return;
            if((id==FontManual && manual()) || (id==FontPreset && !manual()))return;
            r.numeric=-1;r.family_input=false;r.family_select_all=false;
            auto next=r.working;
            if(manual())next.mode=Mode::Automatic;
            else {
                const auto &res=get_resolution();
                next=editable_config(next,TextCalibration::loaded_ui_language(),
                                     TextCalibration::aspect_bucket(res.width,res.height));
            }
            const bool to_manual=next.mode==Mode::Manual;
            preview(std::move(next),to_manual?"Preset copied to Manual; Save writes chimera.ini":"Preset preview; INI unchanged until Save");
            r.export_notice_until=GetTickCount64()+5000;
        }
        else if(id==ToggleEnabled || id==FontGame || id==FontReplacement) {
            auto next=r.working;next.enabled=id==FontGame?false:id==FontReplacement?true:!next.enabled;
            const bool enabled=next.enabled;
            preview(std::move(next),enabled?"Override preview; all category values retained":"Native game fonts; all category values retained");
        }
        else if(id==Reload) {
            std::string error;
            if(reload_config(error)) {
                r.saved=saved_config();r.working=r.saved;
                r.slider=r.numeric=-1;r.family_input=false;r.family_select_all=false;
                // Explicit Reload edits the actual INI values, even if its mode
                // says auto. Startup still honors the persisted mode normally.
                auto next=r.saved;next.mode=Mode::Manual;
                preview(std::move(next),"Reloaded INI values in Manual; Save keeps this mode");
            }
            else r.status=error;
            r.export_notice_until=GetTickCount64()+5000;
        }
        else if(id==PreviousCategory || id==NextCategory) {
            r.category=(r.category+(id==PreviousCategory?5:1))%6;r.slider=r.numeric=-1;r.family_input=false;
        }
        else if(id==ToggleCategory && editable()) {
            auto next=r.working;next.manual[r.category].enabled=!next.manual[r.category].enabled;
            preview(std::move(next),"Category enable preview");
        }
        else if(id==RestoreCategory && editable()) {
            auto next=r.working;next.manual[r.category]=r.saved.manual[r.category];
            preview(std::move(next),"This category restored to its saved INI values");
        }
        else if(id==Family) {
            if(!r.family_input)start_family();
        }
        else if(id==Compact) {
            if(!commit_number())return;
            // A layout switch exits the font picker and ends interactions
            // attached to the old rectangles. Keep the chosen category/value.
            r.family_input=r.family_select_all=false;
            r.panel_drag=r.panel_resize=r.scroll_drag=false;
            r.slider=-1;
            r.compact=!r.compact;
            r.controls.clear();r.numeric=-1;r.number.clear();
            r.scroll_row=0;
            clamp_panel();
            if(!r.compact)reveal_property();
        }
        else if(id==ScrollUp)r.scroll_row=r.scroll_row?r.scroll_row-1:0;
        else if(id==ScrollDown)r.scroll_row=std::min(r.scroll_row+1,property_count-visible_rows());
        else if(id==NextProperty) {
            r.property=(r.property+1)%property_count;r.numeric=r.slider=-1;r.family_input=false;
            reveal_property();
            r.status="Property selected; Tab or this property button cycles the values";
        }
        else if(id>=NumberBase && id<NumberBase+static_cast<int>(property_count))start_number(static_cast<unsigned>(id-NumberBase));
    }
    void number_input() {
        if(pressed(VK_ESCAPE)) { r.numeric=-1;r.number.clear();r.status="Numeric field cancelled";return; }
        if(r.keys[VK_CONTROL] && pressed('A')) { r.number.clear();return; }
        if(pressed(VK_RETURN)) {
            commit_number();return;
        }
        if(pressed(VK_BACK,true) && !r.number.empty())r.number.pop_back();
        if(r.number.size()>=12)return;
        for(int digit=0;digit<10;++digit)
            if(pressed('0'+digit,true) || pressed(VK_NUMPAD0+digit,true))r.number+=static_cast<char>('0'+digit);
        if((pressed(VK_OEM_MINUS) || pressed(VK_SUBTRACT)) && r.number.empty())r.number+='-';
    }
    void family_input() {
        if(pressed(VK_ESCAPE)) { close_family();r.status="Font selection cancelled";return; }
        if(pressed(VK_RETURN)) {
            commit_family();return;
        }
        if(pressed(VK_UP,true))move_family_selection(-1);
        if(pressed(VK_DOWN,true))move_family_selection(1);
        if(pressed(VK_PRIOR,true))move_family_selection(-static_cast<int>(family_rows()));
        if(pressed(VK_NEXT,true))move_family_selection(static_cast<int>(family_rows()));
        if(r.keys[VK_CONTROL] && pressed('A')) { r.family_select_all=true;return; }
        const auto previous=r.family;
        if(pressed(VK_BACK,true)) {
            if(r.family_select_all)r.family.clear();
            else if(!r.family.empty()) {
                auto last=r.family.back();r.family.pop_back();
                if(last>=0xdc00 && last<=0xdfff && !r.family.empty() && r.family.back()>=0xd800 && r.family.back()<=0xdbff)r.family.pop_back();
            }
            r.family_select_all=false;
        }
        if(r.keys[VK_CONTROL] || r.keys[VK_MENU]) {
            if(previous!=r.family)filter_fonts();
            return;
        }
        BYTE state[256]{};
        for(unsigned key=0;key<256;++key)if(r.keys[key])state[key]=0x80;
        state[VK_CAPITAL]|=static_cast<BYTE>(GetKeyState(VK_CAPITAL)&1);
        const auto layout=GetKeyboardLayout(0);
        for(int key=VK_SPACE;key<=VK_OEM_102;++key) {
            if(key==VK_DELETE || key==VK_PRIOR || key==VK_NEXT || (key>=VK_F1 && key<=VK_F24) ||
               (key>=VK_LWIN && key<=VK_APPS) || (key>=VK_LEFT && key<=VK_DOWN))continue;
            if(!pressed(key,true))continue;
            wchar_t chars[8]{};
            int count=ToUnicodeEx(static_cast<UINT>(key),MapVirtualKeyExW(static_cast<UINT>(key),MAPVK_VK_TO_VSC,layout),state,chars,8,4,layout);
            if(count<=0 || count>8)continue;
            bool allowed=true;
            for(int i=0;i<count;++i)if(chars[i]<32)allowed=false;
            if(!allowed)continue;
            if(r.family_select_all)r.family.clear();
            r.family_select_all=false;
            if(r.family.size()+static_cast<std::size_t>(count)<=128)r.family.append(chars,static_cast<std::size_t>(count));
        }
        if(previous!=r.family)filter_fonts();
    }
    PanelPointer panel_pointer;
#include "map_manager_search_input.inc"
    template<class Next> void move_panel_list(const Next &next_first) noexcept {
        auto scroll=[&](auto &first,std::size_t count,std::size_t visible) {
            const auto next=next_first(first,count,visible);
            if(first==next)return false;
            first=next;r.controls.clear();return true;
        };
        if(r.tab==PanelTab::Content) {
            if(manager_view==ManagerUI::View::Local) {
                if(scroll(content_page,content_rows.size(),SettingsPanels::content_layout(panel_height()).rows))
                    content_confirm=false;
            }
            else manager_move_list(next_first);
        }
        else if(r.tab==PanelTab::Fonts && r.family_input)scroll(r.font_first,r.font_matches.size(),family_rows());
        else if(r.tab==PanelTab::Cheats && map_picker) {
            if(scroll(map_page,SettingsPanels::campaign_maps().size(),5))map_confirm=false;
        }
    }
    void scroll_panel_list(int step) noexcept {
        move_panel_list([step](std::size_t first,std::size_t count,std::size_t visible) {
            return ManagerUI::scroll_rows(first,count,visible,step);
        });
    }
    void mouse_input() {
        // The panel uses the Windows pointer, independently of Halo's legacy
        // relative cursor. All three APIs use this thread's DPI context, so the
        // client-to-viewport ratio also works with Windows display scaling.
        auto window=GetForegroundWindow();DWORD window_pid=0;
        if(!window || !GetWindowThreadProcessId(window,&window_pid) || window_pid!=GetCurrentProcessId()) {
            r.wheel={};r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;r.slider=-1;return;
        }
        POINT pointer{};RECT client{};
        const bool windows_pointer=GetCursorPos(&pointer) && ScreenToClient(window,&pointer) && GetClientRect(window,&client) &&
            client.right>client.left && client.bottom>client.top;
        if(windows_pointer) {
            // Never reinterpret a pointer outside the client as a game cursor.
            // No capture, clipping, activation or visibility changes are made.
            if(pointer.x<client.left || pointer.x>=client.right || pointer.y<client.top || pointer.y>=client.bottom) {
                r.wheel={};r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;r.slider=-1;return;
            }
            double native_x=0,native_y=0;
            const bool native=category_editor_safe() && TextCalibration::widget_cursor(native_x,native_y);
            panel_pointer.update((pointer.x-client.left)*layout_width()/(client.right-client.left),
                (pointer.y-client.top)*PanelLayout::height/(client.bottom-client.top),native,
                PanelLayout::from_screen(native_x),PanelLayout::from_screen(native_y),layout_width(),PanelLayout::height,GetTickCount());
            r.mouse_x=panel_pointer.x;r.mouse_y=panel_pointer.y;
        }
        else if(!TextCalibration::widget_cursor(r.mouse_x,r.mouse_y)) {
            r.wheel={};r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;r.slider=-1;
            r.status="Engine cursor unavailable; use the keyboard shortcuts";return;
        }
        if(!windows_pointer) {
            r.mouse_x=PanelLayout::from_screen(r.mouse_x);
            r.mouse_y=PanelLayout::from_screen(r.mouse_y);
        }
        if(!r.controls.empty() && r.list_scroll.last && !r.keys[VK_LBUTTON] &&
            inside(r.wheel_bounds,r.mouse_x,r.mouse_y)) {
            if(const auto rows=r.wheel.take_rows();rows)scroll_panel_list(rows);
        }
        else r.wheel={};
        if(pressed(VK_LBUTTON)) {
            for(const auto &control:r.controls)if(inside(control.bounds,r.mouse_x,r.mouse_y)) {
                if(control.action==Header) { r.panel_drag=true;r.drag_x=r.mouse_x-r.panel_x;r.drag_y=r.mouse_y-r.panel_y; }
                else if(control.action==Resize) {
                    r.panel_resize=true;r.panel_drag=r.scroll_drag=false;r.slider=-1;
                    r.resize_x=r.panel_w-(r.mouse_x-r.panel_x);r.resize_y=panel_height()-(r.mouse_y-r.panel_y);
                }
                else if(control.action==ScrollThumb) { r.scroll_drag=true;r.panel_drag=r.panel_resize=false;r.slider=-1; }
                else if(control.action==ListScroll) {
                    r.list_drag=true;r.slider=-1;
                    const auto &bar=r.list_scroll;
                    r.list_grab=r.mouse_y>=bar.thumb_top && r.mouse_y<=bar.thumb_bottom()?
                        r.mouse_y-bar.thumb_top:bar.thumb_height/2;
                }
                else if(SettingsPanels::spartan_slider(control.action)) {
                    if(SettingsPanels::gameplay_cheats_available() && SettingsPanels::spartan().mode!=SettingsPanels::SpartanMode::Original)r.slider=control.action;
                }
                else if(control.action>=SliderBase && control.action<SliderBase+static_cast<int>(property_count)) {
                    if(editable()) { r.numeric=-1;r.family_input=false;r.family_select_all=false;r.slider=control.action-SliderBase;r.property=static_cast<unsigned>(r.slider); }
                }
                else action(control.action);
                break;
            }
        }
        if(!r.keys[VK_LBUTTON]) { if(SettingsPanels::spartan_slider(r.slider))SettingsPanels::save_spartan_custom(r.status);r.slider=-1;r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;return; }
        if(r.panel_resize) {
            r.panel_w=std::clamp(r.mouse_x-r.panel_x+r.resize_x,std::min(minimum_width,layout_width()-r.panel_x),layout_width()-r.panel_x);
            auto &height=r.compact?r.compact_h:r.full_height;
            height=std::clamp(r.mouse_y-r.panel_y+r.resize_y,r.compact?minimum_compact_height:minimum_height,PanelLayout::height-r.panel_y);
            clamp_panel();
        }
        else if(r.panel_drag) {
            r.panel_x=std::clamp(r.mouse_x-r.drag_x,tab_rail,std::max(tab_rail,layout_width()-r.panel_w));
            r.panel_y=std::clamp(r.mouse_y-r.drag_y,0.0,PanelLayout::height-panel_height());
        }
        else if(r.list_drag) {
            if(r.controls.empty() || !r.list_scroll.last)r.list_drag=false;
            else {
                const auto row=r.list_scroll.first_at(r.mouse_y-std::min(r.list_grab,r.list_scroll.thumb_height));
                move_panel_list([row](std::size_t,std::size_t count,std::size_t visible) {
                    return ManagerUI::clamp_page(row,count,visible);
                });
            }
        }
        else if(r.scroll_drag && !r.compact) {
            const double top=r.panel_y+property_top+18,bottom=r.panel_y+r.full_height-86;
            const auto rows=visible_rows();
            const double thumb=std::max(8.0,(bottom-top)*rows/property_count);
            const double travel=bottom-top-thumb;
            if(travel>0)r.scroll_row=static_cast<unsigned>(std::lround(std::clamp((r.mouse_y-top-thumb/2)/travel,0.0,1.0)*(property_count-rows)));
        }
        else if(SettingsPanels::spartan_slider(r.slider)) {
            for(const auto &control:r.controls)if(control.action==r.slider) {
                const double fraction=std::clamp((r.mouse_x-control.bounds.left)/(control.bounds.right-control.bounds.left),0.0,1.0);
                SettingsPanels::set_spartan_slider(r.slider,static_cast<float>(fraction),r.status);break;
            }
        }
        else if(r.slider>=0)for(const auto &control:r.controls)if(control.action==SliderBase+r.slider) {
            int low,high,step;limits(static_cast<unsigned>(r.slider),low,high,step);
            double fraction=std::clamp((r.mouse_x-control.bounds.left)/(control.bounds.right-control.bounds.left),0.0,1.0);
            int result=static_cast<int>(std::lround((low+fraction*(high-low))/step))*step;
            set_value(static_cast<unsigned>(r.slider),std::clamp(result,low,high));break;
        }
    }
    void preframe() noexcept {
        struct ClearReferences {
            ~ClearReferences(){r.native_count=0;}
        } clear_references;
        struct FocusFrame {
            bool input_safe=false,active_window=false;
            ~FocusFrame(){SettingsPanels::focus_frame(!input_safe || r.open || r.drain,active_window);}
        } focus;
        r.highlights.clear();
        try {
            focus.active_window=foreground();
            if(!r.initialized || !SettingsPanels::world_ready()){if(r.open)hide_panel();release_gameplay_input();r.drain=0;return;}
            SettingsPanels::take_action_result(r.status);
            const bool was_flying=SettingsPanels::free_camera();
            SettingsPanels::navigation_state(r.open || r.drain,focus.active_window);
            SettingsPanels::frame(r.open && r.tab==PanelTab::Cheats);
            if(was_flying && !SettingsPanels::free_camera())r.drain=2;
            if(std::exchange(r.console_export_pending,false)) {
                if(export_preset())console_output("%s",r.status.c_str());
                else console_error("%s",r.status.c_str());
            }
            r.previous=r.keys;
            if(r.open || r.drain)for(unsigned key=0;key<256;++key)r.keys[key]=(GetAsyncKeyState(key)&0x8000)!=0;
            else {
                r.keys.fill(false);
                for(int key:{VK_CONTROL,VK_SHIFT,VK_MENU,VK_F10,VK_LBUTTON,VK_RBUTTON,VK_RETURN,VK_SPACE,VK_BACK,VK_ESCAPE})
                    r.keys[key]=(GetAsyncKeyState(key)&0x8000)!=0;
            }
            const auto res=get_resolution();
            if(res.width!=r.width || res.height!=r.height) {
                r.width=res.width;r.height=res.height;panel_pointer.reset();r.controls.clear();r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;r.slider=-1;
                clamp_panel();
            }
            const bool active=focus.active_window,console_open=get_console_open();
            r.console_highlight=active && console_open && r.highlight_armed;
            const auto &loaded_map=get_map_header();
            r.input_safe=active && !console_open && loaded_map.is_valid() &&
                (loaded_map.game_type==MAP_SINGLE_PLAYER || loaded_map.game_type==MAP_MULTIPLAYER || category_editor_safe());
            focus.input_safe=r.input_safe;
            if(!r.input_safe) {
                if(r.open)hide_panel();
                release_gameplay_input();
                r.panel_drag=r.panel_resize=r.scroll_drag=r.list_drag=false;r.slider=-1;r.repeat.fill(0);
                return;
            }
            const bool ctrl=r.keys[VK_CONTROL],shift=r.keys[VK_SHIFT];
            if(ctrl && pressed(VK_F10)) {
                if(r.open)hide_panel();
                else {
                    if(!acquire_gameplay_input()) {r.status="Player input unavailable or controlled by a script";return;}
                    panel_pointer.reset();
                    // Re-enter with a usable desktop pointer after Esc/Alt-Tab.
                    // This is a one-shot reposition, never capture or confinement.
                    auto window=GetForegroundWindow();POINT point{};RECT bounds{};
                    if(GetCursorPos(&point) && ScreenToClient(window,&point) && GetClientRect(window,&bounds) &&
                       bounds.right>0 && bounds.bottom>0 &&
                       (point.x<0 || point.x>=bounds.right || point.y<0 || point.y>=bounds.bottom)) {
                        point={bounds.right/2,bounds.bottom/2};
                        if(ClientToScreen(window,&point))SetCursorPos(point.x,point.y);
                    }
                    r.mouse_x=std::clamp(r.mouse_x,4.0,layout_width()-4);
                    r.mouse_y=std::clamp(r.mouse_y,4.0,PanelLayout::height-4);
                    r.open=true;r.highlight_armed=true;r.numeric=r.slider=-1;
                    r.family_input=false;
                    const auto lang=TextCalibration::loaded_ui_language();
                    r.status=r.tab==PanelTab::Fonts?PanelHelp::get(PanelHelp::Key::Intro,lang):
                        r.tab==PanelTab::HUD?SettingsPanels::Help::get(SettingsPanels::Help::Hud,lang):
                        r.tab==PanelTab::Content?SettingsPanels::ContentText::get(SettingsPanels::ContentText::Help,lang):
                        SettingsPanels::ExploreHelp::get(SettingsPanels::ExploreHelp::Explore,lang);
                    if(r.tab==PanelTab::Content){initialize_client_map_manager();manager_sync();content_view(true);}
                }
            }
            if(!r.open) {
                if(r.drain) {
                    clear_input();
                    consume_panel_drain(r.drain); // bounded: holding movement or a controller key cannot lock the player
                }
                if(!r.drain)release_gameplay_input();
                return;
            }
            clear_input();
            if(r.tab==PanelTab::Content)manager_sync();
            const bool was_capturing=r.focus_capture;
            mouse_input();
            if(!r.open)return;
            if(was_capturing || r.focus_capture) {
                if(was_capturing && r.focus_capture)focus_key_input();
                return;
            }
            if(ctrl && pressed(VK_BACK)) {if(r.tab==PanelTab::HUD)action(Cancel);else if(r.tab==PanelTab::Content)hide_panel();else cancel_panel();return;}
            if(ctrl && pressed('S'))action(Save);
            if(ctrl && pressed('L'))action(Reload);
            const bool maps_search=manager_view==ManagerUI::View::Catalog || manager_view==ManagerUI::View::Installed;
            if(r.tab==PanelTab::Content && maps_search && manager_search_active)manager_search_input();
            else if(r.numeric>=0)number_input();
            else if(r.family_input)family_input();
            else if(r.tab!=PanelTab::Fonts) {
                if(pressed(VK_ESCAPE)){hide_panel();return;}
                if(ctrl && pressed('H'))action(Compact);
                if(r.tab==PanelTab::Content && maps_search && ctrl && pressed('F'))action(ManagerSearch);
                if(r.tab==PanelTab::Content && r.list_scroll.last && !r.list_drag && !ctrl) {
                    const auto page=static_cast<int>(r.list_scroll.rows);
                    if(pressed(VK_PRIOR,true))scroll_panel_list(-page);
                    if(pressed(VK_NEXT,true))scroll_panel_list(page);
                }
                if(r.tab==PanelTab::HUD) {
                    if(pressed(VK_TAB))r.property=visual_hud_page?(r.property+1)%3:3;
                    if(ctrl && pressed('N'))start_number(r.property);
                    if(ctrl && pressed(VK_LEFT,true))adjust(r.property,-1,shift);
                    if(ctrl && pressed(VK_RIGHT,true))adjust(r.property,1,shift);
                }
            }
            else {
                if(ctrl) {
                    if(pressed('A'))action(ToggleMode);
                    if(pressed('P'))action(ExportPreset);
                    if(pressed('O'))action(ToggleEnabled);
                    if(pressed('E'))action(ToggleCategory);
                    if(pressed('R'))action(RestoreCategory);
                    if(pressed('F'))action(Family);
                    if(pressed('J'))action(shift?MatchAllFonts:MatchFont);
                    if(pressed('H'))action(Compact);
                    if(pressed('I'))action(ToggleHighlight);
                    if(pressed('N'))start_number(r.property);
                    if(pressed(VK_TAB))action(shift?PreviousCategory:NextCategory);
                    if(pressed(VK_LEFT,true))adjust(r.property,-1,shift);
                    if(pressed(VK_RIGHT,true))adjust(r.property,1,shift);
                    if(pressed(VK_UP,true))r.property=(r.property+property_count-1)%property_count;
                    if(pressed(VK_DOWN,true))r.property=(r.property+1)%property_count;
                    if(pressed(VK_PRIOR,true))adjust(static_cast<unsigned>(Property::Size),1,shift);
                    if(pressed(VK_NEXT,true))adjust(static_cast<unsigned>(Property::Size),-1,shift);
                }
                else {
                    if(pressed(VK_ESCAPE)) { hide_panel();return; }
                    if(pressed(VK_TAB))r.property=(r.property+(shift?property_count-1:1))%property_count;
                    if(!r.compact && pressed(VK_PRIOR,true))action(ScrollUp);
                    if(!r.compact && pressed(VK_NEXT,true))action(ScrollDown);
                }
                if(pressed(VK_TAB) || (ctrl && (r.keys[VK_UP] || r.keys[VK_DOWN])))reveal_property();
            }
        } catch(...) { cancel_panel(); }
    }
    std::int16_t panel_coord(double value) noexcept {
        return static_cast<std::int16_t>(std::lround(PanelLayout::to_screen(value)));
    }
    void panel_rect(Rect rect,const ColorARGB &color) noexcept {
        draw_text_calibration_panel_rect({PanelLayout::to_screen(rect.left),PanelLayout::to_screen(rect.top),
            PanelLayout::to_screen(rect.right),PanelLayout::to_screen(rect.bottom)},color);
    }
    void draw_panel_pointer() noexcept {
        if(r.mouse_x < 0 || r.mouse_x >= layout_width() ||
           r.mouse_y < 0 || r.mouse_y >= PanelLayout::height) return;
        // The tip marks the very same position used for control hit testing.
        // The viewport clips the part of the arrow that extends off screen.
        const ColorARGB outline{1,0,0,0}, fill{1,1,.98F,.87F};
        draw_text_calibration_panel_arrow(PanelLayout::to_screen(r.mouse_x),
            PanelLayout::to_screen(r.mouse_y), PanelLayout::scale, fill, outline);
    }
    void panel_text(std::string text,std::int16_t x,std::int16_t y,std::int16_t width,std::int16_t height,
                    const ColorARGB &color,FontAlignment alignment) noexcept {
        apply_text_category_panel(std::move(text),panel_coord(x),panel_coord(y),panel_coord(width),panel_coord(height),color,alignment);
    }
    void panel_control(std::string text,std::int16_t x,std::int16_t y,std::int16_t width,std::int16_t height,
                       const ColorARGB &color,bool centered) noexcept {
        apply_text_category_panel_control(std::move(text),panel_coord(x),panel_coord(y),panel_coord(width),panel_coord(height),color,centered);
    }
    bool panel_font_sample(const std::string &family,int weight,std::wstring text,
                           std::int16_t x,std::int16_t y,std::int16_t width,std::int16_t height,const ColorARGB &color) noexcept {
        return draw_category_font_sample(family,weight,std::move(text),panel_coord(x),panel_coord(y),panel_coord(width),panel_coord(height),color);
    }
    void outline(Rect rect,const ColorARGB &color) noexcept {
        panel_rect({rect.left,rect.top,rect.right,rect.top+.6},color);
        panel_rect({rect.left,rect.bottom-.6,rect.right,rect.bottom},color);
        panel_rect({rect.left,rect.top,rect.left+.6,rect.bottom},color);
        panel_rect({rect.right-.6,rect.top,rect.right,rect.bottom},color);
    }
    FocusHud::MeterPlacement focus_meter_position(double screen_width) noexcept {
        using Canvas=FocusHud::Canvas;
        const auto mode=get_widescreen_fix();
        const auto canvas=mode==WIDESCREEN_CENTER_HUD?Canvas::CenteredFourThree:
                          mode==WIDESCREEN_16_9_HUD?Canvas::CenteredSixteenNine:
                          mode==WIDESCREEN_ON?Canvas::Wide:Canvas::Native;
        const auto &map=get_map_header();
        const bool stock=!global_fix_flags.old_widescreen_fix && camera_type()==CAMERA_FIRST_PERSON &&
                         map.name[3]=='\0' && FocusHud::has_stock_shield(std::string_view(map.name,3),map.crc32);
        const auto margin_x=std::min(safe_zone_x+HUD_MARGIN,static_cast<std::uint32_t>(XBOX_SAFE_ZONE_WIDTH));
        const auto margin_y=std::min(safe_zone_y+HUD_MARGIN,static_cast<std::uint32_t>(XBOX_SAFE_ZONE_HEIGHT));
        return FocusHud::meter_placement(screen_width,canvas,stock,margin_x,margin_y);
    }

    void draw_focus_hud() noexcept {
        const bool show_meter=SettingsPanels::focus_show_meter();
        const float vignette=SettingsPanels::focus_vignette_strength();
        if(!show_meter && !(vignette>0.0F))return;
        const double width=virtual_width(),height=480.0;
        if(width<FocusHud::meter_width+8.0)return;

        struct Point { double x,y; };
        // Four vignette quads, a 16-segment clock ring and disc, four
        // detail quads for the icon, and three meter quads.
        constexpr std::size_t clock_segments=16;
        constexpr std::size_t vertices_needed=4*6+clock_segments*9+4*6+3*6;
        static_assert(vertices_needed<=panel_triangle_vertex_limit);
        std::array<PanelTriangleVertex,vertices_needed> vertices;
        std::size_t count=0;
        const auto triangle=[&](Point a,Point b,Point c,const ColorARGB &first,const ColorARGB &second,
                                const ColorARGB &third) noexcept {
            vertices[count++]={a.x,a.y,first};
            vertices[count++]={b.x,b.y,second};
            vertices[count++]={c.x,c.y,third};
        };
        const auto quad=[&](Point a,Point b,Point c,Point d,const ColorARGB &front,const ColorARGB &back) noexcept {
            triangle(a,b,c,front,front,back);
            triangle(a,c,d,front,back,back);
        };
        if(vignette>0.0F) {
            // Four nonoverlapping gradients leave the central field clear.
            const ColorARGB rim{.24F*std::min(vignette,1.0F),.15F,.49F,.84F}, clear{0,.15F,.49F,.84F};
            const Point outer[]={{0,0},{width,0},{width,height},{0,height}};
            const double dx=width*.22,dy=height*.19;
            const Point inner[]={{dx,dy},{width-dx,dy},{width-dx,height-dy},{dx,height-dy}};
            for(unsigned i=0;i<4;++i) {
                const auto next=(i+1)%4;
                quad(outer[i],outer[next],inner[next],inner[i],rim,clear);
            }
        }

        if(!show_meter) {
            draw_text_calibration_panel_triangles({vertices.data(),count});
            return;
        }

        const auto position=focus_meter_position(width);
        const double x=position.x,y=position.y;
        const bool active=SettingsPanels::focus_active();
        const double fraction=std::clamp<double>(SettingsPanels::focus_fraction(),0.0,1.0);
        const ColorARGB outline_color{.93F,.62F,.87F,1}, track_color{.69F,.09F,.25F,.46F};
        const ColorARGB bright=active?ColorARGB{1,.69F,.94F,1}:ColorARGB{.90F,.42F,.72F,.93F};
        const ColorARGB dim=active?ColorARGB{1,.23F,.62F,.96F}:ColorARGB{.90F,.19F,.40F,.68F};
        const Point clock{x+10,y+9};
        constexpr Point circle[clock_segments]={{1,0},{.924,.383},{.707,.707},{.383,.924},{0,1},{-.383,.924},{-.707,.707},{-.924,.383},
                                  {-1,0},{-.924,-.383},{-.707,-.707},{-.383,-.924},{0,-1},{.383,-.924},{.707,-.707},{.924,-.383}};
        const auto on_circle=[&](Point unit,double radius) noexcept -> Point {
            return {clock.x+unit.x*radius,clock.y+unit.y*radius};
        };
        const ColorARGB clock_face{.70F,.08F,.29F,.49F};
        for(unsigned i=0;i<std::size(circle);++i) {
            const auto next=(i+1)%std::size(circle);
            const auto a=on_circle(circle[i],7.2), b=on_circle(circle[next],7.2);
            quad(on_circle(circle[i],8.3),on_circle(circle[next],8.3),b,a,outline_color,outline_color);
            triangle(clock,a,b,clock_face,clock_face,clock_face);
        }
        // Clock hands and short trailing dashes suggest speed without a sprint icon.
        const auto line_quad=[&](Point a,Point b,const ColorARGB &color) noexcept {
            const double length=std::hypot(b.x-a.x,b.y-a.y);
            const double dx=(b.y-a.y)*.55/length,dy=(a.x-b.x)*.55/length;
            quad({a.x+dx,a.y+dy},{b.x+dx,b.y+dy},{b.x-dx,b.y-dy},{a.x-dx,a.y-dy},color,color);
        };
        line_quad({clock.x,clock.y-4.1},clock,bright);
        line_quad(clock,{clock.x+3,clock.y+1.9},bright);
        line_quad({x,y+3.1},{x+3.7,y+3.1},outline_color);
        line_quad({x-1,y+6.2},{x+2.2,y+6.2},outline_color);

        constexpr double clock_inset=23.0,slant=2.2,track_half_height=2.5;
        const double left=x+clock_inset,right=x+FocusHud::meter_width-slant;
        const double top=clock.y-track_half_height,bottom=clock.y+track_half_height;
        const auto track=[&](double l,double t,double r,double b,const ColorARGB &upper,const ColorARGB &lower) noexcept {
            quad({l,t},{r,t},{r+slant,b},{l+slant,b},upper,lower);
        };
        track(left,top,right,bottom,outline_color,outline_color);
        track(left+.8,top+.75,right-.8,bottom-.75,track_color,track_color);
        if(fraction>0.0) {
            const double fill=left+.8+(right-left-1.6)*fraction;
            track(left+.8,top+.75,fill,bottom-.75,bright,dim);
        }
        draw_text_calibration_panel_triangles({vertices.data(),count});
    }
    std::string short_text(std::string text,std::size_t limit=70) {
        for(char &c:text)if(static_cast<unsigned char>(c)<32)c=' ';
        if(text.size()>limit) {
            // Inspect the first excluded byte in the original string: a UTF-8
            // continuation here means the cut would split a code point. A
            // complete final character must remain unchanged.
            std::size_t end=limit;
            while(end>0 && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;
            text.resize(end);
        }
        return text;
    }
    void line(std::string text,double x,double y,double width,const ColorARGB &color) {
        panel_text(short_text(std::move(text),256),static_cast<std::int16_t>(x),static_cast<std::int16_t>(y),
                                  static_cast<std::int16_t>(width),17,color,ALIGN_LEFT);
    }
    PanelLayout::ButtonRole button_role(int id) noexcept {
        using Role=PanelLayout::ButtonRole;
        switch(id) {
            case Save:case ExportPreset:return Role::Save;
            case Cancel:case CloseFamily:case CheatsOff:case FocusClear:case ManagerCancel:
            case ManagerRemove:case ManagerStopVerifyBatch:return Role::Cancel;
            case Reload:case RestoreCategory:case FontPreset:case HudPC:case HudRestored:case HudXbox:
                return Role::Preset;
            case ApplyFamily:case ContentRefresh:case ContentLoad:case ManagerRefresh:case ManagerDownload:
            case ManagerCollectionsDownload:case ManagerPause:case ManagerResume:case ManagerRetry:
            case ManagerVerify:case ManagerVerifyBatch:case FocusAssign:return Role::Action;
            default:break;
        }
        if(r.tab==PanelTab::HUD && (id==662 || id==663 || id==665))return Role::Preset;
        if(r.tab==PanelTab::Cheats) {
            if(id==579 || id==610 || id==611)return Role::Preset;
            if((id>=571 && id<=573) || id==563 ||
               (id>CheatActionBase && id<CheatActionBase+5))return Role::Action;
        }
        return Role::Control;
    }
    void draw_panel_button(std::string label,Rect bounds,int id,bool enabled,bool selected) {
        const bool fonts=r.tab==PanelTab::Fonts;
        const bool list_row=(fonts && r.family_input && id>=FamilyRowBase) ||
            (r.tab==PanelTab::Content && (manager_row_action(id) ||
                (id>=ContentRowBase && id<ContentRowBase+static_cast<int>(ManagerUI::maximum_rows)))) ||
            (r.tab==PanelTab::Cheats && map_picker && id>=600 && id<605);
        const auto colors=PanelLayout::button_colors(list_row?PanelLayout::ButtonRole::Control:button_role(id),enabled,selected);
        const auto rgb=[](std::uint32_t color) noexcept -> ColorARGB {
            return {1,((color>>16)&255)/255.0F,((color>>8)&255)/255.0F,(color&255)/255.0F};
        };
        panel_rect(bounds,rgb(colors.background));
        outline(bounds,rgb(colors.border));
        const int padding=fonts?3:2;
        const double width=bounds.right-bounds.left;
        if(fonts)label=short_text(std::move(label));
        panel_control(std::move(label),static_cast<std::int16_t>(bounds.left+padding),
            static_cast<std::int16_t>(bounds.top),static_cast<std::int16_t>(width-2*padding),18,
            rgb(colors.text),!fonts || id!=Family);
        r.controls.push_back({bounds,id});
    }
    double draw_list_scrollbar(double left,double top,double width,std::size_t first,
                               std::size_t count,std::size_t rows,double pitch=ManagerUI::row_pitch) {
        const auto bar=ManagerUI::scroll_bar(top,first,count,rows,pitch);
        if(!bar.last)return width;
        r.list_scroll=bar;
        r.wheel_bounds={left,bar.top,left+width,bar.bottom};
        const Rect track{left+width-ManagerUI::scroll_width,bar.top,left+width,bar.bottom};
        const ColorARGB edge{1,.32F,.48F,.56F};
        panel_rect(track,{1,.08F,.13F,.19F});outline(track,edge);
        panel_rect({track.left+2,bar.thumb_top+1,track.right-2,bar.thumb_bottom()-1},{1,.35F,.77F,.87F});
        r.controls.push_back({track,ListScroll});
        return width-ManagerUI::scroll_gutter;
    }
    template<class Button> void draw_settings_footer(const Button &button,double width,double height,
            const char *save,const char *reload,const char *undo,bool ready=true) {
        using PanelLayout::Footer;
        const auto y=Footer::actions_y(height),cell=Footer::width(width);
        button(save,Footer::left(0,width),y,cell,Save,ready);
        button(reload,Footer::left(1,width),y,cell,Reload);
        button(undo,Footer::left(2,width),y,cell,Cancel,ready);
    }
#include "extra_panels.inc"
    void scene(LPDIRECT3DDEVICE9) noexcept {
        if(!foreground())return;
        if(!r.open) {
            draw_focus_hud();
            if(selected_highlight_category(r.category,r.highlight,false,r.console_highlight,r.highlight_armed)>=0 && r.highlights.count)
                draw_category_highlight_outlines(r.highlights.boxes.data(),r.highlights.count);
            return;
        }
        try {
            const ColorARGB white{1,.95F,.95F,.95F},cyan{1,.2F,.9F,1},yellow{1,1,.85F,.2F},muted{1,.55F,.62F,.68F};
            const auto &effective=effective_config();const auto &font=shown_spec();
            clamp_panel();
            if(r.tab!=PanelTab::Fonts){draw_extra_panel();return;}
            const double x=r.panel_x,y=r.panel_y,width=r.panel_w,height=panel_height(),inner=width-16;
            const auto covered=r.highlights.covered({PanelLayout::to_screen(x),PanelLayout::to_screen(y),PanelLayout::to_screen(x+width),PanelLayout::to_screen(y+height)});
            std::string highlight_status;
            if(!r.highlight)highlight_status="Highlight OFF | Ctrl+I toggles";
            else if(!r.highlights.count)highlight_status=std::string(category_name(category()))+": no text on this screen";
            else highlight_status=std::string(category_name(category()))+": "+std::to_string(r.highlights.count)+
                (r.highlights.truncated?"+":"")+" texts | panel covers "+std::to_string(covered);
            if(r.highlight && r.highlights.count)draw_category_highlight_outlines(r.highlights.boxes.data(),r.highlights.count);
            panel_rect({x,y,x+width,y+height},{.96F,.02F,.035F,.06F});
            outline({x,y,x+width,y+height},cyan);r.controls.clear();r.wheel_bounds={};r.list_scroll={};draw_tabs();
            auto button=[&](std::string label,double left,double top,double width,int id,bool enabled=true,bool selected=false) {
                draw_panel_button(std::move(label),{x+left,y+top,x+left+width,y+top+18},id,enabled,selected);
            };
            const auto layout=PanelLayout::fonts(r.compact);
            line("FONT SETTINGS",x+8,y+3,width-112,cyan);r.controls.push_back({{x,y,x+width-104,y+21},Header});
            button(r.compact?"Expand +":"Compact -",width-100,2,92,Compact);
            line("All text preview",x+8,y+layout.general_top,104,cyan);
            const double global_width=(inner-108-4)/2;
            button("Game fonts",116,layout.general_top,global_width,FontGame,true,!r.working.enabled);
            button("Replacement fonts",120+global_width,layout.general_top,global_width,FontReplacement,true,r.working.enabled);
            line("Mode",x+8,y+layout.mode_top,42,cyan);
            button("Manual",54,layout.mode_top,70,FontManual,true,manual());
            button("Language preset",128,layout.mode_top,132,FontPreset,true,!manual());
            button("Apply & save preset",264,layout.mode_top,width-272,ExportPreset);
            panel_rect({x+8,y+75,x+width-8,y+76},{.65F,.3F,.5F,.6F});
            const double category_width=inner-180;
            button("<",8,layout.category_top,22,PreviousCategory);
            button(std::string("Category: ")+category_name(category()),34,layout.category_top,category_width-52,NextCategory);
            button(">",category_width-14,layout.category_top,22,NextCategory);
            button(r.highlight?"[x] Highlight":"[ ] Highlight",category_width+12,layout.category_top,176,ToggleHighlight,true,r.highlight);
            const double half=(inner-4)/2;
            button(font.enabled?"[x] Replace this category":"[ ] Replace this category",8,layout.options_top,half,ToggleCategory,manual(),font.enabled);
            button(font.match_family?"[x] Auto-match font family":"[ ] Auto-match font family",12+half,layout.options_top,half,MatchFont,manual(),font.match_family);
            const auto &actual_face=effective.actual_faces[r.category];
            const auto actual=!custom_font_override_allowed()?std::string("Native game font (protected)"):
                !r.working.enabled || !effective.enabled || !effective.fonts[r.category].enabled?std::string("Native game font"):
                font.native_menu?"Halo native (menus)":
                actual_face.empty()?std::string("pending"):actual_face;
            line(effective.language+" | "+effective.aspect+" | Loaded: "+actual,x+8,y+layout.info_top,inner,yellow);
            std::string source=effective.preset_name;
            if(auto hash=source.find(" SHA256");hash!=std::string::npos)source.resize(hash);
            std::string native_reference;
            if(r.native_count) {
                native_reference="Native tag: "+std::string(r.native_tags[0]);
                if(r.native_count>1)native_reference+=" + "+std::to_string(r.native_count-1);
            }
            const auto language=TextCalibration::loaded_ui_language();
            line(!custom_font_context_trusted()?SettingsPanels::ContentText::get(custom_font_override_requested()?
                 SettingsPanels::ContentText::FontsSessionHint:SettingsPanels::ContentText::FontsProtectedHint,language):
                 !native_reference.empty()?native_reference:
                  manual()?"Source: chimera.ini | stock INI units":"Source: "+short_text(std::move(source),56),x+8,y+layout.source_top,inner,muted);
            if(r.family_input) {
                const auto count=r.font_matches.size(),rows=family_rows();
                r.font_first=ManagerUI::clamp_page(r.font_first,count,rows);
                button(r.family.empty()?"Search fonts...":"Search: "+narrow(r.family)+"_",8,layout.family_top,inner-74,Family);
                button("Close",width-78,layout.family_top,70,CloseFamily);
                const double row_width=draw_list_scrollbar(x+8,y+property_top,inner,r.font_first,count,rows,22);
                for(std::size_t i=r.font_first;i<std::min(count,r.font_first+rows);++i) {
                    const double top=property_top+(i-r.font_first)*22;
                    button(narrow(r.font_names[r.font_matches[i]]),8,top,row_width,FamilyRowBase+static_cast<int>(i),true,i==r.font_selection);
                }
                if(!count)line("No matching font names",x+8,y+property_top,inner,muted);
                const double preview_top=height-64;
                const auto &family=selected_family();
                std::wstring sample=L"Menu  Aa Ee  0123";
                if(effective.language=="ja")sample=L"メニュー  Aa 0123";
                else if(effective.language=="ko")sample=L"멀티 플레이  Aa 0123";
                else if(effective.language=="zh")sample=L"多人連線遊戲  Aa 0123";
                if(!panel_font_sample(narrow(family),font.weight,std::move(sample),
                    static_cast<std::int16_t>(x+8),static_cast<std::int16_t>(y+preview_top),
                    static_cast<std::int16_t>(inner-118),32,white))
                    line("Preview unavailable",x+8,y+preview_top,inner-118,muted);
                button("Preview font",width-108,preview_top,100,ApplyFamily,!family.empty());
                line(std::to_string(count)+" matches | "+r.status,x+8,y+height-26,inner-14,yellow);
            } else {
                button(font.match_family?"Font family: Automatic":"Font family: "+font.family,8,layout.family_top,inner-164,Family,manual());
                button("Reload this category",width-168,layout.family_top,160,RestoreCategory,manual());
                auto render_property=[&](unsigned i,double top) {
                    const bool selected=i==r.property;
                    const auto label_width=layout.label_width,number_left=layout.number_left;
                    const char *label=property_name(i);
                    const bool editable_property=manual() && property_editable(font,i);
                    panel_control(label,static_cast<std::int16_t>(x+8),static_cast<std::int16_t>(y+top),
                        static_cast<std::int16_t>(label_width),18,selected?cyan:manual()?white:muted,false);
                    char number[32];std::snprintf(number,sizeof(number),"%d",value(font,i));
                    button(font.match_family && i==static_cast<unsigned>(Property::Weight)?"Auto":number,
                           number_left,top,layout.number_width,NumberBase+static_cast<int>(i),editable_property);
                    int low,high,step;limits(i,low,high,step);
                    Rect bar{x+layout.slider_left,y+top+5,x+layout.slider_right(width),y+top+13};
                    panel_rect(bar,{1,.15F,.22F,.3F});
                    const double position=bar.left+(bar.right-bar.left)*std::clamp((value(font,i)-low)/static_cast<double>(high-low),0.0,1.0);
                    panel_rect({position-2,bar.top-2,position+2,bar.bottom+2},editable_property?cyan:muted);
                    r.controls.push_back({bar,SliderBase+static_cast<int>(i)});
                };
                std::string status=r.numeric>=0?std::string(property_name(static_cast<unsigned>(r.numeric)))+": "+r.number+"_":
                    r.family_input?"Family: "+narrow(r.family)+(r.family_select_all?" [selected]":"_"):r.status;
                static_assert(PanelLayout::FontLayout::properties==property_count);
                for(unsigned row=0;row<property_count;++row)render_property(row,layout.property_y(row));
                const bool show_status=r.numeric>=0 || GetTickCount64()<r.export_notice_until;
                line(show_status?status:highlight_status,x+8,y+PanelLayout::Footer::status_y(height),inner-14,yellow);
                line(PanelHelp::get(PanelHelp::Key::Intro,effective.language),x+8,y+PanelLayout::Footer::help_y(height),inner-14,muted);
                draw_settings_footer(button,width,height,"Save all fonts","Reload fonts from INI","Undo & close");
            }
            const Rect resize{x+width-16,y+height-16,x+width,y+height};
            for(int i=0;i<3;++i)panel_rect({resize.right-4-i*4,resize.bottom-3-i*4,resize.right-2,resize.bottom-2-i*4},cyan);
            r.controls.push_back({resize,Resize});
            // Resolve help after registering ALL controls, including sliders,
            // the font picker and resize handle, in both panel layouts.
            if(r.numeric<0)for(const auto &control:r.controls)if(inside(control.bounds,r.mouse_x,r.mouse_y)) {
                if(const auto *hint=action_hint(control.action,effective.language)) {
                    const double help_y=y+(r.family_input?height-26:PanelLayout::Footer::help_y(height));
                    panel_rect({x+8,help_y,x+width-22,help_y+17},{1,.02F,.035F,.06F});
                    // Hints are UTF-8: do not apply the general 70-byte status limit.
                    panel_control(hint,static_cast<std::int16_t>(x+8),
                        static_cast<std::int16_t>(help_y),static_cast<std::int16_t>(inner-14),17,yellow,false);
                }
            }
            draw_panel_pointer();
        } catch(...) { hide_panel(); }
    }
    void map_change() noexcept {
        SettingsPanels::map_changed();
        gameplay_input_owned=false;r.drain=0;map_picker=map_confirm=camera_picker=spartan_picker=overshield_picker=false;
        if(r.open)hide_panel();
        r.panel_drag=r.panel_resize=r.scroll_drag=r.focus_capture=false;r.slider=-1;
        r.controls.clear();r.keys.fill(false);r.previous.fill(false);r.repeat.fill(0);r.input_safe=false;
        r.native_count=0;
    }
}
    bool font_preset_export_command(int, const char **) noexcept {
        if(!r.initialized) {
            console_error("Font categories are unavailable.");
            return false;
        }
        // Run at the same preframe boundary as the panel's Save action.
        r.console_export_pending=true;
        return true;
    }
    void category_editor_sync_saved() noexcept {
        try {
            if(r.open)return;
            r.saved=saved_config();r.working=r.saved;
            r.status="Language defaults saved. Adjust values, then Save to INI.";
        } catch(...) {}
    }
    bool category_editor_owns_input() noexcept { return r.input_safe && (r.open || r.drain>0); }
    int category_editor_highlight_category() noexcept {
        if(r.tab!=PanelTab::Fonts)return -1;
        return selected_highlight_category(r.category,r.highlight,r.open && r.input_safe,r.console_highlight,r.highlight_armed);
    }
    void category_editor_record_highlight(const TextCalibration::Rect &bounds) noexcept {
        if(category_editor_highlight_category()>=0)r.highlights.add(bounds,virtual_width(),480);
    }
    void category_editor_record_native_font(const char *path) noexcept {
        const auto end=r.native_tags.begin()+r.native_count;
        if(end!=r.native_tags.end() && std::find(r.native_tags.begin(),end,path)==end)
            r.native_tags[r.native_count++]=path;
    }
    void initialize_category_editor() noexcept {
        if(r.initialized)return;
        try {
            r.saved=saved_config();r.working=r.saved;
            install_controls_hook();install_cursor_hook();install_panel_wheel_hook();
            add_preframe_event(preframe,EVENT_PRIORITY_BEFORE);
            add_pretick_event(block_gameplay_tick,EVENT_PRIORITY_AFTER);
            add_d3d9_end_scene_event(scene,EVENT_PRIORITY_AFTER);
            add_map_load_event(map_change,EVENT_PRIORITY_BEFORE);
            r.initialized=true;
        } catch(...) { r.initialized=false; }
    }
}
