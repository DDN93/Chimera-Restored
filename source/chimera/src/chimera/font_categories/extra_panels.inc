// SPDX-License-Identifier: GPL-3.0-only
// Included in the editor's anonymous namespace. Shares rendering/input with
// the established font panel; the font configuration itself is not modified.
#include "map_manager_panel_draw.inc"
    void draw_tabs() {
        const ColorARGB cyan{1,.2F,.9F,1},white{1,.95F,.95F,.95F};
        const int actions[]={TabFonts,TabHud,TabCheats,TabContent};
        for(unsigned i=0;i<4;++i) {
            const Rect bounds{r.panel_x-tab_rail,r.panel_y+i*30,r.panel_x-3,r.panel_y+i*30+26};
            const bool selected=static_cast<unsigned>(r.tab)==i;
            panel_rect(bounds,selected?ColorARGB{.98F,.06F,.22F,.3F}:ColorARGB{.96F,.02F,.035F,.06F});
            outline(bounds,selected?cyan:ColorARGB{.65F,.3F,.5F,.6F});
            panel_control(i==0?"Fonts":i==1?SettingsPanels::VisualText::get(SettingsPanels::VisualText::Title,TextCalibration::loaded_ui_language()):i==2?"Cheats":"Maps",static_cast<std::int16_t>(bounds.left+1),
                static_cast<std::int16_t>(bounds.top),static_cast<std::int16_t>(bounds.right-bounds.left-2),26,white,true);
            r.controls.push_back({bounds,actions[i]});
        }
    }
    const char *exploration_hint(int id,std::string_view language) {
        namespace H=SettingsPanels::ExploreHelp;
        switch(id) {
            case 570:return H::get(H::Explore,language);
            case 571:return H::get(H::Fly,language);
            case 572:return H::get(H::Return,language);
            case 573:return H::get(H::Teleport,language);
            case 574:case 575:return H::get(H::CameraSpeed,language);
            case 576:return H::get(H::Wire,language);
            case 577:case 578:case 579:return H::get(H::GameSpeed,language);
            case 580:return H::get(H::Visibility,language);
            default:return nullptr;
        }
    }
    const char *extra_hint(int id,std::string_view language) {
        using namespace SettingsPanels;
        if(id==ListScroll)return PanelHelp::get(PanelHelp::Key::ScrollList,language);
        if(id==CheatsLayout::general_action)return CheatsText::get(CheatsText::GeneralHelp,language);
        if(id==CheatsLayout::spartan_action)return spartan_hint(609,language);
        if(id==CheatsLayout::camera_action)return ExploreHelp::get(ExploreHelp::Explore,language);
        if(id==CheatsLayout::slow_motion_action)return CheatsText::get(CheatsText::SlowMotionHelp,language);
        if(r.tab==PanelTab::Content) {
            if(manager_view!=ManagerUI::View::Local || id>=ManagerLocal)
                return manager_hint(id,language);
            namespace C=ContentText;
            if(id==ContentLoad)return C::get(C::LoadHelp,language);
            if(id==ContentRefresh||id==Reload)return C::get(C::RefreshHelp,language);
            if(id==ContentFonts)return C::get(C::FontsHelp,language);
            if(id>=ContentRowBase&&id<ContentRowBase+static_cast<int>(ManagerUI::maximum_rows))return C::get(C::GroupHelp,language);
            return C::get(C::Help,language);
        }
        if(r.tab==PanelTab::HUD) {
            namespace V=VisualText;
            if(id==Save)return V::get(V::SaveHelp,language);
            if(id==Reload)return V::get(V::ReloadHelp,language);
            if(id==Cancel)return V::get(V::UndoHelp,language);
            if(id==663)return V::get(V::GameHelp,language);
            if(id==662 || id==NumberBase+2 || id==SliderBase+2)return V::get(V::FovHelp,language);
            if(id==664)return V::get(V::OffHelp,language);
            if(id==665)return V::get(V::NormalHelp,language);
            if(id==666)return V::get(V::CenterHelp,language);
            if(id==667)return V::get(V::Wide169Help,language);
            if(id==668)return V::get(V::WeaponHelp,language);
            if(id==669 || id==670 || id==NumberBase+3 || id==SliderBase+3)return V::get(V::FpsHelp,language);
            if(id==660 || id==661)return V::get(V::Preview,language);
        }
        if(id>=609 && id<=653)return spartan_hint(id,language);
        if(id==FocusToggle)return FocusText::get(FocusText::ToggleHelp,language);
        if(id==FocusAssign)return FocusText::get(FocusText::SelectFreeKey,language);
        if(id==FocusClear)return FocusText::get(FocusText::ClearHelp,language);
        if(id==FocusDurationDown || id==FocusDurationUp)return FocusText::get(FocusText::DurationHelp,language);
        if(id==FocusSpeedDown || id==FocusSpeedUp)return FocusText::get(FocusText::SpeedHelp,language);
        if(id==FocusAudioToggle)return FocusText::get(FocusText::AudioHelp,language);
        if(id==FocusVignetteToggle)return FocusText::get(FocusText::VignetteHelp,language);
        if(id==FocusWorldAudioToggle)return FocusText::get(FocusText::WorldAudioHelp,language);
        namespace H=SettingsPanels::Help;
        if(id>=CheatToggleBase && id<CheatToggleBase+static_cast<int>(toggles.size()))return H::get(static_cast<H::Key>(H::Deathless+id-CheatToggleBase),language);
        if(id==CheatActionBase+4)return SettingsPanels::ExploreHelp::get(SettingsPanels::ExploreHelp::Warthog,language);
        if(id>=570 && id<=580)return exploration_hint(id,language);
        if(id>=CheatActionBase && id<CheatActionBase+4)return H::get(static_cast<H::Key>(H::Camouflage+id-CheatActionBase),language);
        if((id>=NumberBase && id<NumberBase+2) || (id>=SliderBase && id<SliderBase+2))return H::get(H::Margins,language);
        switch(id) {
            case Save:return H::get(H::Save,language);
            case Reload:return H::get(H::Load,language);
            case Cancel:return H::get(H::Undo,language);
            case HudRestored:return H::get(H::Restored,language);
            case HudXbox:return H::get(H::Xbox,language);
            case HudPC:return H::get(H::PC,language);
            case HudManual:return H::get(H::Manual,language);
            case HudGuides:return H::get(H::Guides,language);
            case CheatsOff:return H::get(H::Off,language);
            default:return action_hint(id,language);
        }
    }
    void draw_extra_panel() {
        using namespace SettingsPanels;
        const ColorARGB cyan{1,.2F,.9F,1},white{1,.95F,.95F,.95F},yellow{1,1,.85F,.2F},muted{1,.55F,.62F,.68F};
        const double x=r.panel_x,y=r.panel_y,w=r.panel_w,h=panel_height(),inner=w-16;
        const auto language=TextCalibration::loaded_ui_language();
        const bool is_hud=r.tab==PanelTab::HUD;
        const bool is_content=r.tab==PanelTab::Content;
        const bool margins_available=!global_fix_flags.old_widescreen_fix ||
            (global_fix_flags.legacy_hud_margins && widescreen_fix_enabled());
        if(is_hud && visual_hud_page && r.hud_guides && margins_available) {
            const auto margins=effective(hud());
            const auto setting=get_widescreen_fix();
            double area=virtual_width();
            if(setting==WIDESCREEN_CENTER_HUD || setting==WIDESCREEN_OFF)area=std::min(area,640.0);
            else if(setting==WIDESCREEN_16_9_HUD)area=std::min(area,480.0*16/9);
            const double left=(virtual_width()-area)/2;
            outline({PanelLayout::from_screen(left+margins.x),PanelLayout::from_screen(margins.y),
                     PanelLayout::from_screen(left+area-margins.x),PanelLayout::from_screen(480-margins.y)},cyan);
        }
        panel_rect({x,y,x+w,y+h},{.96F,.02F,.035F,.06F});outline({x,y,x+w,y+h},cyan);
        r.controls.clear();r.wheel_bounds={};r.list_scroll={};draw_tabs();
        double section_offset=0;
        auto button=[&](std::string label,double left,double top,double width,int id,bool enabled=true,bool selected=false) {
            top+=section_offset;
            draw_panel_button(std::move(label),{x+left,y+top,x+left+width,y+top+18},id,enabled,selected);
        };
        line(is_hud?VisualText::get(VisualText::Title,language):is_content?ManagerText::get(ManagerText::Title,language):"CHEATS & EXPLORATION",x+8,y+3,w-112,cyan);
        r.controls.push_back({{x,y,x+w-105,y+21},Header});
        button(is_hud?VisualText::get(r.compact?VisualText::Expand:VisualText::Compact,language):(r.compact?"Expand +":"Compact -"),w-100,2,92,Compact);
        if(!is_hud && !is_content) {
            constexpr const char *titles[]={"General","Spartan","Camera","Slow motion"};
            const bool selected[]={!spartan_picker && !camera_picker && !slow_motion_picker,
                spartan_picker,camera_picker,slow_motion_picker};
            for(unsigned page=0;page<4;++page) {
                const auto box=CheatsLayout::navigation(page,inner);
                button(titles[page],box.left,box.top,box.width,CheatsLayout::general_action+page,true,selected[page]);
            }
            if(spartan_picker || camera_picker || map_picker)section_offset=CheatsLayout::section_offset;
        }
        if(is_content) {
            draw_manager_navigation(button,inner,language);
            if(manager_view!=ManagerUI::View::Local)draw_manager_content(button,x,y,w,language,white,muted,yellow);
            else {
            section_offset=ManagerUI::content_offset(ManagerUI::View::Local);
            const double y=r.panel_y+section_offset;
            namespace C=ContentText;auto tr=[&](C::Key k){return C::get(k,language);};
            const double third=(inner-8)/3;
            button(tr(C::Campaigns),8,48,third,ContentCampaigns,true,content_kind==CustomContent::Kind::Campaign);
            button(tr(C::Firefight),12+third,48,third,ContentFirefight,true,content_kind==CustomContent::Kind::Firefight);
            button(tr(C::Levels),16+third*2,48,third,ContentLevels,true,content_kind==CustomContent::Kind::Other);
            const double half=(inner-4)/2;
            button(tr(C::Refresh),8,72,half,ContentRefresh);
            if(!content_group.empty())button(tr(C::Back),12+half,72,half,ContentBack);
            const auto layout=SettingsPanels::content_layout(h);
            const double row_width=draw_list_scrollbar(x+8,y+layout.list_top,inner,content_page,content_rows.size(),layout.rows);
            std::string heading;
            if(!SettingsPanels::custom_content_scan().catalog_valid)heading=tr(C::CatalogError);
            else if(content_group.empty())heading=tr(content_kind==CustomContent::Kind::Other?C::Levels:C::GroupHelp);
            else if(content_group=="halo-original")heading=tr(C::Original);
            else if(!content_rows.empty())heading=SettingsPanels::campaign_maps()[content_rows.front().map].group_title;
            line(heading,x+8,y+96,inner,muted);
            const auto &maps=SettingsPanels::campaign_maps();
            for(unsigned i=0;i<layout.rows&&content_page+i<content_rows.size();++i) {
                const auto &row=content_rows[content_page+i];std::string label;
                if(row.group)label=(row.id=="halo-original"?std::string(tr(C::Original)):row.title)+
                    "  ("+std::to_string(row.installed)+"/"+std::to_string(row.total)+" "+tr(C::Installed)+")";
                else {
                    const auto &map=maps[row.map];label=std::to_string(map.mission_order+1)+". "+row.title;
                    if(content_kind==CustomContent::Kind::Other)label=row.title;
                    if(!map.available)label="["+std::string(tr(C::Missing))+"] "+label;
                }
                button(label,8,layout.list_top+i*ManagerUI::row_pitch,row_width,ContentRowBase+i,true,!row.group&&content_selected==content_page+i);
            }
            if(content_rows.empty())line(tr(C::Empty),x+8,y+140,inner,muted);
            const bool selected=content_selected<content_rows.size()&&!content_rows[content_selected].group;
            const bool can_load=selected&&maps[content_rows[content_selected].map].available&&world_ready()&&server_type()==SERVER_NONE;
            button(tr(content_confirm?C::Confirm:C::Load),8,layout.load_top,inner,ContentLoad,can_load,content_confirm);
            if(selected)line(maps[content_rows[content_selected].map].code+".map",x+8,y+layout.code_top,inner,muted);
            else line(tr(C::SelectMission),x+8,y+layout.code_top,inner,muted);
            const auto font_label=custom_font_context_trusted()?C::FontsVerified:
                custom_font_override_requested()?C::FontsOverride:C::FontsNative;
            button(tr(font_label),8,layout.font_top,inner,ContentFonts,!custom_font_context_trusted(),custom_font_override_requested());
            }
        } else if(is_hud) {
            namespace V=VisualText;auto tr=[&](V::Key k){return V::get(k,language);};
            using Layout=PanelLayout::VisualLayout;
            const bool ready=hud_ready();const auto &config=hud();const auto margins=effective(config);const auto &v=visual();
            draw_settings_footer(button,w,h,tr(V::Save),tr(V::Load),tr(V::Undo),ready);
            const double half=(inner-4)/2;
            button(tr(V::Hud),8,Layout::tabs,half,661,true,visual_hud_page);
            button(tr(V::FrameRate),12+half,Layout::tabs,half,660,true,!visual_hud_page);
            auto numeric=[&](unsigned i,double top,const char *label,int number,int low,int high) {
                panel_control(label,x+8,y+top,112,18,white,false);
                const bool automatic_fov=i==2 && (v.fov_mode==0 || v.fov_mode==3);
                const std::string shown=automatic_fov?(v.fov_mode==0?"Auto":"Halo"):std::to_string(number);
                button(r.numeric==static_cast<int>(i)?r.number+"_":shown,124,top,56,NumberBase+i,ready);
                Rect bar{x+192,y+top+5,x+w-12,y+top+13};panel_rect(bar,{1,.15F,.22F,.3F});
                const auto position=bar.left+(bar.right-bar.left)*std::clamp(double(number-low)/(high-low),0.0,1.0);
                if(!automatic_fov)panel_rect({position-2,bar.top-2,position+2,bar.bottom+2},ready?cyan:muted);
                r.controls.push_back({bar,SliderBase+static_cast<int>(i)});
            };
            auto check=[&](V::Key k,bool checked,double left,double top,double width,int id,bool enabled=true) {
                button(std::string(checked?"[x] ":"[ ] ")+tr(k),left,top,width,id,enabled,checked);
            };
            if(visual_hud_page) {
                line(tr(V::Margins),x+8,y+Layout::margin_heading,inner,cyan);
                const double choice=(inner-12)/4;
                button("Restored",8,Layout::hud_presets,choice,HudRestored,ready,config.mode==HudMode::Restored);
                button("OG Xbox",12+choice,Layout::hud_presets,choice,HudXbox,ready,config.mode==HudMode::Xbox);
                button("PC",16+2*choice,Layout::hud_presets,choice,HudPC,ready,config.mode==HudMode::PC);
                button(tr(V::Manual),20+3*choice,Layout::hud_presets,choice,HudManual,ready,config.mode==HudMode::Manual);
                numeric(0,Layout::margin_x,tr(V::Horizontal),margins.x,8,48);
                numeric(1,Layout::margin_y,tr(V::Vertical),margins.y,8,36);
                check(V::Guides,r.hud_guides,8,Layout::hud_options,half,HudGuides);
                const auto visible=hud_visible_state();
                check(V::Visible,visible>0,12+half,Layout::hud_options,half,580,visible>=0);
                line(tr(V::Widescreen),x+8,y+Layout::widescreen_heading,inner,cyan);
                const V::Key labels[]={V::Off,V::Normal,V::Center,V::Wide};
                for(int i=0;i<4;++i)button(tr(labels[i]),8+i*(choice+4),Layout::widescreen,choice,664+i,ready&&(i!=0||visual_widescreen_off_available()),v.widescreen==i);
                line(tr(V::FieldOfView),x+8,y+Layout::fov_heading,inner,cyan);
                numeric(2,Layout::fov_number,v.fov_mode==2?"FOV (V)":"FOV (H)",static_cast<int>(std::lround(v.fov)),30,150);
                button(tr(V::Auto),8,Layout::fov_modes,half,662,ready,v.fov_mode==0);
                button(tr(V::Original),12+half,Layout::fov_modes,half,663,ready,v.fov_mode==3);
                check(V::Weapon,v.weapon_fov,8,Layout::weapon_fov,inner,668,ready);
            } else {
                check(V::ShowFPS,v.show_fps,8,Layout::fps_options,half,669,ready);
                check(V::Limit,v.limit_fps,12+half,Layout::fps_options,half,670,ready);
                numeric(3,Layout::fps_number,"FPS",v.fps,30,1000);
            }
        } else if(spartan_picker) {
            const double y=r.panel_y+CheatsLayout::section_offset;
            const bool allowed=gameplay_cheats_available();const auto &c=spartan();
            const double part=(inner-8)/3;
            button("Original",8,24,part,610,true,c.mode==SpartanMode::Original);
            button("Books preset",12+part,24,part,611,allowed,c.mode==SpartanMode::Books);
            button("Custom",16+part*2,24,part,612,allowed,c.mode==SpartanMode::Custom);
            // Every numeric row shares the same label/value/control columns.
            // panel_control supplies the same vertical centering as buttons.
            const double value_x=8+inner*.42,value_w=64,control_x=value_x+value_w+8,control_end=8+inner;
            auto row_text=[&](std::string text,double left,double top,double width,const ColorARGB &color,bool centered=false) {
                panel_control(std::move(text),static_cast<std::int16_t>(x+left),static_cast<std::int16_t>(y+top),
                    static_cast<std::int16_t>(width),18,color,centered);
            };
            auto numeric_row=[&](const char *name,double row,float value) {
                row_text(name,8,row,value_x-14,white);
                char text[32];std::snprintf(text,sizeof(text),"%.2fx",value);
                const Rect box{x+value_x,y+row,x+value_x+value_w,y+row+18};
                panel_rect(box,{.95F,.1F,.16F,.23F});outline(box,{.65F,.3F,.5F,.6F});
                row_text(text,value_x+2,row,value_w-4,cyan,true);
            };
            auto slider=[&](const char *name,double row,int id,float value,float low,float high) {
                numeric_row(name,row,value);
                const Rect bar{x+control_x,y+row,x+control_end,y+row+18};
                panel_rect({bar.left,bar.top+7,bar.right,bar.top+11},muted);
                const double pos=bar.left+(bar.right-bar.left)*(value-low)/(high-low);
                panel_rect({pos-2,bar.top+2,pos+2,bar.bottom-2},allowed && c.mode!=SpartanMode::Original?cyan:muted);
                r.controls.push_back({bar,id});
            };
            const bool edit=allowed && c.mode!=SpartanMode::Original;
            const double half=(inner-6)/2;
            auto check=[&](const char *label,double left,double top,double width,int id,bool value) {
                button(std::string(value?"[x] ":"[ ] ")+label,left,top,width,id,edit,value);
            };
            const char *names[]={"Movement speed","Melee damage","Incoming damage","Jump impulse","Push strength"};
            if(overshield_picker) {
                const auto &o=c.overshield;
                button("< Base effects",8,49,half,616);
                check(spartan_overshield_active()?"Boosts ACTIVE":"Enable boosts",14+half,49,half,640,o.enabled);
                const float values[]={o.speed,o.melee,o.incoming,o.jump,o.push_amount};
                const bool flags[]={o.speed_on,o.melee_on,o.incoming_on,o.jump_on,o.push_on};
                for(int i=0;i<5;++i) {
                    const double row=74+i*22;
                    const auto &spec=spartan_sliders[5+i];
                    slider("",row,spec.action,values[i],spec.low,spec.high);
                    check(names[i],8,row,value_x-16,641+i,flags[i]);
                }
                check("Gentle push",8,188,half,646,o.melee_push);
                check("Launch on kill",14+half,188,half,647,o.launch_on_kill);
                check("Launch every hit",8,210,half,648,o.launch_always);
                check("Melee instant kill",14+half,210,half,649,o.instant_kill);
                row_text(CheatsText::get(CheatsText::BoostRules,language),8,230,inner,muted);
            } else {
                row_text(CheatsText::get(CheatsText::BaseContext,language),8,49,half,yellow);
                button(spartan_overshield_active()?"Overshield ACTIVE >":"Overshield boosts >",14+half,49,half,616);
                const float values[]={c.speed,c.melee,c.incoming,c.jump,c.push_amount};
                for(int i=0;i<5;++i) {
                    const double row=74+i*22;
                    const auto &spec=spartan_sliders[i];
                    slider(names[i],row,spec.action,values[i],spec.low,spec.high);
                }
                check("Gentle push",8,188,half,613,c.melee_push);
                check("Launch on kill",14+half,188,half,617,c.launch_on_kill);
                check("Launch every hit",8,210,half,618,c.launch_always);
                check("Melee instant kill",14+half,210,half,619,c.instant_kill);
                check("Melee energy shields",8,232,inner,650,c.shield_melee);
            }
        } else if(camera_picker) {
            const double y=r.panel_y+CheatsLayout::section_offset;
            const bool allowed=exploration_available(),campaign=campaign_available();
            line(free_camera()?"Camera: FREE":"Camera: PLAYER",x+8,y+24,inner,yellow);
            line("CAMERA & EXPLORATION",x+8,y+47,inner,cyan);
            const double half=(inner-6)/2;
            button("Free camera / Resume",8,68,half,571,allowed);
            button("Return to player",14+half,68,half,572,free_camera());
            button("Teleport player here",8,92,inner,573,campaign && free_camera());
            button("Speed -",8,116,80,574);button("Speed +",92,116,80,575);
            char camera_label[40];std::snprintf(camera_label,sizeof(camera_label),"Camera speed: %.2g",camera_speed());
            line(camera_label,x+180,y+116,inner-172,white);
            const auto wire=wireframe_state();
            button(wire<0?"Wireframe: N/A":wire?"Wireframe: ON":"Wireframe: OFF",8,140,148,576,allowed && wire>=0,wire==1);
            line(CheatsText::get(allowed?CheatsText::CameraContext:CheatsText::CameraLocked,language),x+164,y+140,inner-156,muted);
            line(CheatsText::get(CheatsText::CameraControls,language),x+8,y+163,inner,white);
            line(CheatsText::get(CheatsText::CameraPanel,language),x+8,y+183,inner,muted);
        } else if(map_picker) {
            const double y=r.panel_y+CheatsLayout::section_offset;
            const auto &list=campaign_maps();
            map_page=static_cast<unsigned>(ManagerUI::clamp_page(map_page,list.size(),5));
            button("< Cheats",8,24,90,560);
            line("Installed campaign maps",x+102,y+24,inner-94,muted);
            const double row_width=draw_list_scrollbar(x+8,y+54,inner,map_page,list.size(),5);
            for(unsigned i=0;i<5 && map_page+i<list.size();++i) {
                const auto &map=list[map_page+i];
                button(map.code+" | "+map.title,8,54+i*24,row_width,600+i,true,map_selected==map_page+i);
            }
            button(map_confirm?"Confirm load":"Load selected",8,180,130,563,!list.empty());
            line("map_name | campaign only | no server change",x+146,y+180,inner-138,muted);
        } else if(slow_motion_picker) {
            const double cell=(inner-6)/2;
            const auto &focus=focus_settings();
            const double toggle_w=(inner-12)*.29,assign_w=(inner-12)*.45;
            const double clear_w=inner-12-toggle_w-assign_w;
            button(FocusText::get(focus.enabled?FocusText::Disable:FocusText::Enable,language),8,CheatsLayout::slow_controls_top,toggle_w,FocusToggle,true,focus.enabled);
            const auto assign=r.focus_capture?std::string(FocusText::get(FocusText::PressKey,language)):
                std::string(FocusText::get(FocusText::Assign,language))+" · "+focus_key_name(focus.key,language);
            button(assign,14+toggle_w,CheatsLayout::slow_controls_top,assign_w,FocusAssign,true,r.focus_capture);
            button(FocusText::get(FocusText::Clear,language),20+toggle_w+assign_w,CheatsLayout::slow_controls_top,clear_w,FocusClear,focus.key!=0);
            char duration_label[28], factor_label[28];
            std::snprintf(duration_label,sizeof(duration_label),"%.3g s",focus.duration_ms/1000.0);
            std::snprintf(factor_label,sizeof(factor_label),"%.2f×",focus.speed_percent/100.0);
            const auto draw_setting=[&](double left, FocusText::Key label, const char *value,
                                        int less, int more, bool can_decrease, bool can_increase) {
                line(std::string(FocusText::get(label,language))+" "+value,x+left,y+CheatsLayout::slow_values_top,cell-60,white);
                button("-",left+cell-54,CheatsLayout::slow_values_top,25,less,can_decrease);
                button("+",left+cell-25,CheatsLayout::slow_values_top,25,more,can_increase);
            };
            draw_setting(8,FocusText::Duration,duration_label,FocusDurationDown,FocusDurationUp,
                         focus.duration_ms>focus_min_duration_ms,focus.duration_ms<focus_max_duration_ms);
            draw_setting(14+cell,FocusText::Speed,factor_label,FocusSpeedDown,FocusSpeedUp,
                         focus.speed_percent>focus_min_speed_percent,focus.speed_percent<focus_max_speed_percent);
            const double effect_width=(inner-12)/3;
            button(FocusText::get(focus.audio?FocusText::AudioOn:FocusText::AudioOff,language),
                   8,CheatsLayout::slow_effects_top,effect_width,FocusAudioToggle,true,focus.audio);
            button(FocusText::get(focus.vignette?FocusText::VignetteOn:FocusText::VignetteOff,language),
                   14+effect_width,CheatsLayout::slow_effects_top,effect_width,FocusVignetteToggle,true,focus.vignette);
            button(FocusText::get(focus.world_audio?FocusText::WorldAudioOn:FocusText::WorldAudioOff,language),
                   20+2*effect_width,CheatsLayout::slow_effects_top,effect_width,FocusWorldAudioToggle,true,focus.world_audio);
            line(CheatsText::get(CheatsText::SlowMotionContext,language),x+8,y+140,inner,muted);
        } else {
            const bool allowed=gameplay_cheats_available();
            const auto put=[&](unsigned index,std::string label,int id,bool enabled=true,bool selected=false) {
                const auto box=CheatsLayout::general_control(index,inner);
                button(std::move(label),box.left,box.top,box.width,id,enabled,selected);
            };
            put(0,"Disable cheats",CheatsOff,allowed);
            put(1,"Open map list",560);
            static_assert(toggles.size()==8 && actions.size()==5);
            for(unsigned i=0;i<toggles.size();++i) {
                const auto state=cheat_state(i);
                put(2+i,std::string(state>0?"[x] ":"[ ] ")+toggles[i].label+(state<0?" (N/A)":""),
                    CheatToggleBase+i,allowed && state>=0,state==1);
            }
            for(unsigned i=0;i<actions.size();++i)
                put(10+i,i==0?(camouflage_state()>0?"[x] Camouflage":"[ ] Camouflage"):actions[i].label,
                    CheatActionBase+i,allowed,i==0 && camouflage_state()>0);
            line("Game speed",x+8,y+244,(inner-6)/2,white);
            put(15,"-",577,allowed);
            char speed[32];std::snprintf(speed,sizeof(speed),"%.2gx",simulation_speed());
            put(16,speed,579,allowed);
            put(17,"+",578,allowed);
            line(CheatsText::get(CheatsText::CampaignContext,language),x+8,y+270,inner,muted);
        }
        const double status_top=is_hud?PanelLayout::Footer::status_y(h):h-40;
        const double help_top=is_hud?PanelLayout::Footer::help_y(h):h-22;
        panel_control(r.status,static_cast<std::int16_t>(x+8),static_cast<std::int16_t>(y+status_top),
            static_cast<std::int16_t>(inner-14),17,yellow,false);
        const char *hint=is_hud?VisualText::get(VisualText::Preview,language):is_content?manager_hint(0,language):
            spartan_picker?spartan_hint(609,language):camera_picker?ExploreHelp::get(ExploreHelp::Explore,language):
            CheatsText::get(slow_motion_picker?CheatsText::SlowMotionHelp:CheatsText::GeneralHelp,language);
        for(const auto &c:r.controls)if(inside(c.bounds,r.mouse_x,r.mouse_y)) {
            if(const auto *found=extra_hint(c.action,language))hint=found;
            break;
        }
        panel_control(hint,static_cast<std::int16_t>(x+8),static_cast<std::int16_t>(y+help_top),
            static_cast<std::int16_t>(inner-14),17,muted,false);
        const Rect resize{x+w-16,y+h-16,x+w,y+h};
        for(int i=0;i<3;++i)panel_rect({resize.right-4-i*4,resize.bottom-3-i*4,resize.right-2,resize.bottom-2-i*4},cyan);
        r.controls.push_back({resize,Resize});
        draw_panel_pointer();
    }
