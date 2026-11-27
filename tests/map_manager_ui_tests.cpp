// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/settings_panels/map_manager_layout.hpp"
#include "../source/chimera/src/chimera/settings_panels/map_manager_text.hpp"
#include "../source/chimera/src/chimera/settings_panels/map_manager_config.hpp"
#include "../source/chimera/src/chimera/settings_panels/custom_content_layout.hpp"
#include "../source/chimera/src/chimera/font_categories/panel_input.hpp"
#include "../source/chimera/src/map_downloader/map_manager.hpp"
#include <iostream>
#include <limits>
#include <array>
#include <set>
#include <stdexcept>
using namespace Chimera::SettingsPanels;
static unsigned checks=0;
static void check(bool value,const char *reason){++checks;if(!value)throw std::runtime_error(reason);}
int main() {
    try {
        using namespace MapManagerUI;
        check(matches(false,false,Filter::All)&&matches(true,false,Filter::All),"all catalog entries remain discoverable");
        check(matches(true,false,Filter::Installed)&&!matches(false,true,Filter::Installed),"installed filter uses actual installed flag");
        check(matches(false,true,Filter::Available)&&!matches(true,true,Filter::Available)&&!matches(false,false,Filter::Available),"available excludes installed and unavailable");
        check(search_match("Blood Gulch","bloodgulch","BLOOD")&&!search_match("Blood Gulch","bloodgulch","sidewinder"),"catalog search matches title/map case-insensitively for ASCII");
        check(search_match("地圖目錄","custom_map","目錄")&&search_match("Title","custom_map","MAP"),"UTF-8 title and map code search");
        std::vector<Chimera::Maps::Entry> entries;
        for(auto [name,bytes]:std::array<std::pair<const char *,std::uint64_t>,4>{{{"Zulu",8},{"alpha",16},{"Beta",0},{"Gamma",4}}}) {
            Chimera::Maps::Entry entry;entry.id=name;entry.title=name;entry.bytes=bytes;entries.push_back(entry);
        }
        std::stable_sort(entries.begin(),entries.end(),[](const auto&a,const auto&b){return less_entry(a,b,Sort::Name);});
        check(entries.front().title=="alpha"&&entries.back().title=="Zulu","name sorting is deterministic and case-insensitive for ASCII");
        std::stable_sort(entries.begin(),entries.end(),[](const auto&a,const auto&b){return less_entry(a,b,Sort::SizeAscending);});
        check(entries.front().bytes==4&&entries.back().bytes==0,"size ascending leaves unknown last");
        std::stable_sort(entries.begin(),entries.end(),[](const auto&a,const auto&b){return less_entry(a,b,Sort::SizeDescending);});
        check(entries.front().bytes==16&&entries.back().bytes==0,"size descending leaves unknown last");
        std::set<std::string> selected;
        for(unsigned i=0;i<selection_limit;++i)check(toggle_selection(selected,std::to_string(i),true),"independent multiple selection");
        check(selected.size()==selection_limit&&!toggle_selection(selected,"overflow",true),"bounded selection cap rejects extra entries without losing existing");
        check(toggle_selection(selected,"0",true)&&selected.size()==selection_limit-1&&toggle_selection(selected,"new",true),"individual deselection frees capacity");
        check(!toggle_selection(selected,"installed",false)&&!toggle_selection(selected,"",true),"unavailable/empty IDs cannot be selected");
        RemoveConfirmation confirmation;
        check(!confirmation.matches("map-one",8),"recovery never initially confirmed");
        confirmation.arm("map-one",8);
        check(confirmation.matches("map-one",8)&&!confirmation.matches("map-two",8)&&!confirmation.matches("map-one",9),"recovery confirmation binds exact selected map and inventory revision");
        confirmation.clear();check(!confirmation.matches("map-one",8),"navigation/focus reset revokes recovery confirmation");
        check(sharing_control_enabled(false,true,true,false),"verified eligible map can grant consent");
        check(!sharing_control_enabled(false,true,false,false)&&!sharing_control_enabled(false,false,true,false)&&!sharing_control_enabled(false,true,true,true),"unverified protected and busy maps cannot grant consent");
        check(sharing_control_enabled(true,false,false,true),"existing consent can always be revoked even during revalidation");
        check(!remove_control_enabled(false,false)&&!remove_control_enabled(true,true)&&remove_control_enabled(true,false),"recovery action requires backend eligibility and no ongoing verification");
        check(next_priority(0)==1&&next_priority(1)==2&&next_priority(2)==0&&next_priority(-8)==1&&next_priority(9)==0,"priority cycles within supported queue bounds");
        for(unsigned count=0;count<320;++count)for(const auto visible:{3u,5u,10u,maximum_rows}) {
            std::set<unsigned> seen;std::size_t page=0;
            for(unsigned attempts=0;attempts<=count;++attempts) {
                for(unsigned row=0;row<visible&&page+row<count;++row)seen.insert(static_cast<unsigned>(page+row));
                const auto next=scroll_rows(page,count,visible,visible);if(next==page)break;
                check(next>page&&next<count,"next page stays within actual row data");page=next;
            }
            check(seen.size()==count,"all filtered entries accessible through bounded pages");
            check(clamp_page(10000,count,visible)==page,"snapshot shrink clamps to a valid final page");
            while(page){const auto old=page;page=scroll_rows(page,count,visible,-static_cast<int>(visible));check(page<old,"Page Up terminates at zero");}
        }
        check(clamp_page(2,0,0)==0&&scroll_rows(0,8,0,3)==0,"empty and zero-row bounds safe");
        Chimera::FontCategories::PanelWheel wheel;
        wheel.add_delta(-60);check(wheel.take_rows()==0,"partial wheel turn waits");
        wheel.add_delta(-60);check(wheel.take_rows()==3&&wheel.take_rows()==0,"down scrolls once after a whole wheel notch");
        wheel.add_delta(250);check(wheel.take_rows()==-6,"multiple wheel notches scroll up together");
        wheel.add_delta(110);check(wheel.take_rows()==-3,"high resolution wheel retains remaining delta");
        wheel.add_delta(-32768);check(wheel.take_rows()==36,"wheel bursts are bounded");
        int raw_mouse[]={42,-25,-120};
        wheel.capture(raw_mouse[2]);
        check(raw_mouse[0]==42&&raw_mouse[1]==-25&&raw_mouse[2]==0,"tap consumes only the relative wheel axis");
        wheel.capture(raw_mouse[2]);
        check(wheel.take_rows()==3&&wheel.take_rows()==0,"captured wheel report is delivered once");
        wheel.add_delta(40);wheel.add_delta(std::numeric_limits<int>::max());
        check(wheel.take_rows()==-36,"all native signed deltas saturate without integer overflow");
        check(scroll_rows(0,33,5,3)==3 && scroll_rows(3,33,5,-3)==0,"wheel scrolls by rows");
        check(scroll_rows(27,33,5,3)==28 && scroll_rows(28,33,5,3)==28,"last page fills its reserved rows");
        check(scroll_rows(28,33,12,-3)==18 && scroll_rows(5,3,12,3)==0,"resize or filter clamps, including short lists");
        check(scroll_rows(25,33,5,5)==28 && scroll_rows(3,33,5,-5)==0,"keyboard page moves accept wheel offsets");
        check(!scroll_bar(96,0,0,5).last && !scroll_bar(96,0,5,5).last && !scroll_bar(96,0,9,0).last,
            "short and empty lists do not expose a scrollbar hitbox");
        for(unsigned count:{2,5,19,33,20000})for(unsigned visible:{1,3,5,10,20}) {
            const auto last=last_page(count,visible);
            if(!last)continue;
            for(const auto first:{std::size_t(0),last/2,last,last+5}) {
                const auto bar=scroll_bar(96,first,count,visible);
                check(bar.rows==visible && bar.last==last && bar.bottom==96+(visible-1)*row_pitch+row_height,
                    "thumb uses the exact visible row span");
                check(bar.thumb_top>=bar.top && bar.thumb_bottom()<=bar.bottom+1e-8 && bar.thumb_height>=8,
                    "thumb stays visible and inside its track");
                check(bar.first_at(bar.thumb_top)==std::min(first,last),"dragging a stationary thumb preserves its first row");
                check(bar.first_at(-100)==0 && bar.first_at(10000)==last,"dragging beyond the track reaches both ends");
                check(bar.first_at(bar.top+(bar.bottom-bar.top-bar.thumb_height)/2)>=last/2,"track midpoint maps to middle of the list");
            }
        }
        check(label("line1\nline2\t\r")=="line1 line2  ","remote labels cannot add controls or extra lines");
        check(label("ééé",3)=="é..."&&label("地圖目錄",4)=="地...","UTF-8 truncation preserves complete glyphs");
        check(label("abc",3)=="abc"&&label("abcd",3)=="abc...","labels bounded with explicit truncation");
        for(auto language:{"en","it","de","es","fr","jp","kr","tw"})for(unsigned key=0;key<MapManagerText::Count;++key) {
            const std::string value=MapManagerText::get(static_cast<MapManagerText::Key>(key),language);
            check(!value.empty()&&value.find_first_of("\r\n\t")==value.npos,"all eight-language UI strings are nonempty single lines");
        }
        check(std::string(MapManagerText::get(MapManagerText::IPNotice,"jp"))==MapManagerText::get(MapManagerText::IPNotice,"ja"),"Japanese alias");
        check(std::string(MapManagerText::get(MapManagerText::IPNotice,"kr"))==MapManagerText::get(MapManagerText::IPNotice,"ko"),"Korean alias");
        check(std::string(MapManagerText::get(MapManagerText::IPNotice,"tw"))==MapManagerText::get(MapManagerText::IPNotice,"zh"),"Traditional Chinese alias");
        const auto check_list=[&](unsigned visible,double first,double controls) {
            check(visible>0&&visible<=maximum_rows,"all actionable rows fit their reserved IDs");
            check(first+(visible-1)*row_pitch+row_height+row_gap<=controls,"last visible row stays clear of actions");
            check(visible==maximum_rows||first+visible*row_pitch+row_height+row_gap>controls,"no extra row fits above actions");
            const auto bar=scroll_bar(first,42,100,visible);
            check(bar.bottom+row_gap<=controls && scroll_gutter>scroll_width,"scrollbar clears actions and row hitboxes");
        };
        for(bool compact:{false,true})for(double height=minimum_height(compact);height<=600;++height) {
            const auto local=content_layout(height);
            const auto catalog=catalog_layout(height);
            check_list(local.rows,local.list_top,local.load_top);
            check(local.font_top+18+content_offset(View::Local)<=height-40,"local custom-font control clears the footer");
            check_list(catalog.rows,catalog.list_top,catalog.action_top);
            check(catalog.rows==visible_rows(View::Catalog,height) && catalog.summary_top+17+content_offset(View::Catalog)<=height-40,
                "catalog hitboxes match the renderer and details clear the footer");
            for(bool installed:{false,true}) {
                const auto ops=operations_layout(height,installed);
                const auto view=installed?View::Installed:View::Downloads;
                check_list(ops.rows,ops.list_top,ops.primary_top);
                check(ops.rows==visible_rows(view,height) && ops.primary_top+18<ops.secondary_top &&
                    ops.secondary_top+18<ops.detail_top && ops.error_top+17+content_offset(view)<=height-40,
                    "inventory and transfer actions and status do not overlap or leave the panel");
            }
            for(bool members:{false,true}) {
                const auto collections=collections_layout(height,members);
                check_list(collections.rows,collections.list_top,members?collections.action_top:collections.detail_top);
                check(collections.rows==visible_rows(View::Collections,height,members) &&
                    collections.action_top+18<collections.detail_top && collections.detail_top+17+content_offset(View::Collections)<=height-40,
                    "collection actions and diagnostics clear the footer");
            }
        }
        for(auto view:{View::Catalog,View::Installed,View::Downloads,View::Collections})for(bool members:{false,true}) {
            const auto small=visible_rows(view,minimum_height(false),members);
            const auto large=visible_rows(view,600,members);
            check(large>small,"stretching the panel adds selectable rows");
            const auto resized=clamp_page(99,13,large);
            check(resized<13&&resized+large>=13,"last page remains reachable after resize");
            const auto smaller=clamp_page(resized,13,small);
            check(smaller<=resized && scroll_rows(smaller,13,small,small)<13,"offset remains valid when shrinking again");
        }
        check(map_nav_tabs==5&&map_nav_columns==3,"five main sections use readable three-column navigation");
        for(double inner:{464.0,544.0,624.0}) {
            for(unsigned i=0;i<map_nav_tabs;++i) {
                const auto a=map_navigation_bounds(i,inner);
                check(a.left>=8&&a.left+a.width<=inner+8.001&&a.top>=24&&a.top+18<=66,
                    "every section stays inside the navigation area");
                for(unsigned j=i+1;j<map_nav_tabs;++j) {
                    const auto b=map_navigation_bounds(j,inner);
                    check(a.left+a.width<=b.left || b.left+b.width<=a.left || a.top+18<=b.top || b.top+18<=a.top,
                        "main section hitboxes never overlap");
                }
            }
        }
        for(auto view:{View::Local,View::Catalog,View::Collections,View::Installed,View::Downloads,View::Settings}) {
            check(download_view(view)==(view==View::Catalog||view==View::Collections),"only catalog and collections belong to Download maps");
            check(48+content_offset(view)>=(download_view(view)?96:72),"section controls clear all visible navigation rows");
        }
        for(auto language:{"en","it","de","es","fr","jp","kr","tw"}) {
            check(std::string(MapManagerText::get(MapManagerText::LocalTab,language))=="Play maps"&&
                std::string(MapManagerText::get(MapManagerText::DownloadMaps,language))=="Download maps"&&
                std::string(MapManagerText::get(MapManagerText::Catalog,language))=="Single maps"&&
                std::string(MapManagerText::get(MapManagerText::InstalledTab,language))=="Installed maps"&&
                std::string(MapManagerText::get(MapManagerText::DownloadsTab,language))=="Download queue"&&
                std::string(MapManagerText::get(MapManagerText::Settings,language))=="P2P sharing",
                "approved section and subview names remain English in all UI languages");
        }
        check(std::string(MapManagerText::get(MapManagerText::CorrectVersion,"it"))=="Versione corretta"&&
            std::string(MapManagerText::get(MapManagerText::Paused,"it"))=="In pausa","collection and transfer states remain localized");
        std::string output,error;
        const std::string original="\xef\xbb\xbf[font_override]\r\nsystem_font=字体\r\n[map_p2p] ; own section\r\n  enabled = 0  ; retain comment\r\nunknown=yes\r\n[visual]\r\nfov=90\r\n";
        auto expected=original;expected.replace(expected.find("enabled = 0"),11,"enabled = 1");
        check(patch_map_p2p_enabled(original,true,output,error)&&output==expected,"patch preserves BOM Unicode comments spacing unrelated sections");
        std::string again;
        check(patch_map_p2p_enabled(output,true,again,error)&&again==output,"same setting patch is byte-identical");
        check(patch_map_p2p_enabled("[map_p2p]\nother=yes\n[next]\na=1",false,output,error)&&output=="[map_p2p]\nother=yes\nenabled=0\n[next]\na=1","missing key inserted only in target section");
        check(patch_map_p2p_enabled("[font_override]\nsize=20",true,output,error)&&output=="[font_override]\nsize=20\n\n[map_p2p]\nenabled=1\n","missing target section appended without replacing font data");
        check(patch_map_p2p_enabled("",false,output,error)&&output=="[map_p2p]\nenabled=0\n","empty INI gets minimal target section");
        const std::string separate="[font_override]\nsize=20\n[map_p2p]\nenabled=0 ; download disabled\nsharing_enabled=0 # upload disabled\nunknown=保留\n";
        auto sharing_expected=separate;sharing_expected.replace(sharing_expected.find("sharing_enabled=0"),17,"sharing_enabled=1");
        check(patch_map_sharing_enabled(separate,true,output,error)&&output==sharing_expected,"master sharing save preserves disabled P2P download, Unicode and font settings");
        check(patch_map_sharing_enabled(output,true,again,error)&&again==output,"sharing setting is idempotent");
        check(patch_map_p2p_enabled(output,true,again,error)&&again.find("sharing_enabled=1 # upload disabled")!=again.npos,"download setting change preserves independent sharing consent");
        check(patch_map_sharing_enabled("",false,output,error)&&output=="[map_p2p]\nsharing_enabled=0\n","an explicit sharing opt-out does not change P2P download settings");
        MapTransferSettings transfer;
        check(parse_map_transfer_settings("",transfer,error) && transfer.p2p && transfer.sharing && transfer.policy.share_all &&
            transfer.policy.idle_kib==2048 && transfer.policy.multiplayer_kib==1024,"fresh installation shares all eligible maps with both default caps");
        check(parse_map_transfer_settings(separate,transfer,error) && !transfer.sharing && !transfer.p2p && !transfer.policy.share_all,
            "existing opt-outs and old per-map scope survive migration");
        check(parse_map_transfer_settings("[map_p2p]\nsharing_enabled=true\n",transfer,error) && transfer.sharing && !transfer.policy.share_all,
            "older users who enabled selected maps keep that scope");
        const std::string caps="\xef\xbb\xbf[map_p2p]\r\n  upload_idle_kib = 700  ; total\r\nsharing_enabled=1\r\n[next]\r\nuser=保留\r\n";
        check(parse_map_transfer_settings(caps,transfer,error) && transfer.policy.idle_kib==700 && transfer.policy.multiplayer_kib==1024,
            "exact custom INI cap and comments parse");
        transfer.policy.share_all=true;transfer.policy.idle_kib=768;transfer.policy.multiplayer_kib=384;
        check(patch_map_sharing_policy(caps,transfer.policy,output,error) &&
            output=="\xef\xbb\xbf[map_p2p]\r\n  upload_idle_kib = 768  ; total\r\nsharing_enabled=1\r\nshare_all=1\r\nupload_multiplayer_kib=384\r\n[next]\r\nuser=保留\r\n",
            "saving both caps and scope preserves unrelated bytes and comments");
        check(patch_map_sharing_policy(output,transfer.policy,again,error) && again==output,"saving unchanged rates is byte-identical");
        check(patch_map_sharing_enabled(output,false,output,error) && parse_map_transfer_settings(output,transfer,error) &&
            !transfer.sharing && transfer.policy.share_all && transfer.policy.idle_kib==768 && transfer.policy.multiplayer_kib==384,
            "switching master sharing off retains explicit all-map scope and both caps after restart");
        for(const auto bad:{"upload_idle_kib=16385","upload_idle_kib=7","upload_multiplayer_kib=3k","share_all=perhaps",
                            "upload_idle_kib=1024\nupload_idle_kib=4096"}) {
            check(!parse_map_transfer_settings(std::string("[map_p2p]\n")+bad,transfer,error),"refuse malformed or duplicate map transfer settings");
        }
        check(step_upload_rate(8,false)==8 && step_upload_rate(16384,true)==16384 && step_upload_rate(512,true)==768 &&
            step_upload_rate(700,false)==512 && step_upload_rate(700,true)==768,"non-preset INI limits step in the expected direction");
        for(std::size_t i=1;i<upload_rates.size();++i)
            check(step_upload_rate(upload_rates[i-1],true)==upload_rates[i] && step_upload_rate(upload_rates[i],false)==upload_rates[i-1],
                "both upload limit controls can reach every offered rate");
        output="unchanged";check(!patch_map_sharing_enabled("[map_p2p]\nsharing_enabled=0\nsharing_enabled=1",true,output,error)&&output=="unchanged","ambiguous sharing consent rejected transactionally");
        for(const auto &invalid:std::array<std::string,4>{"[map_p2p]\nenabled=0\nenabled=1\n","[map_p2p]\nenabled=0\n[map_p2p]\n",std::string("abc\0def",7),std::string(1024*1024+1,'x')}) {
            output="unchanged";check(!patch_map_p2p_enabled(invalid,true,output,error)&&output=="unchanged"&&!error.empty(),"ambiguous or invalid INI rejected transactionally");
        }
        std::cout<<"PASS "<<checks<<" map manager UI/filter/paging/localization/INI checks; no game rendering claimed\n";
    }catch(const std::exception &e){std::cerr<<"FAIL "<<checks<<": "<<e.what()<<"\n";return 1;}
}
