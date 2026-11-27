// SPDX-License-Identifier: GPL-3.0-only
// Real Windows font metrics only; this test never opens Halo or installs fonts.
#include <windows.h>
#include "../source/chimera/src/chimera/font_categories/panel_help.hpp"
#include "../source/chimera/src/chimera/font_categories/panel_layout.hpp"
#include "../source/chimera/src/chimera/settings_panels/map_manager_layout.hpp"
#include "../source/chimera/src/chimera/settings_panels/map_manager_text.hpp"
#include "../source/chimera/src/chimera/settings_panels/visual_text.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace M=Chimera::SettingsPanels::MapManagerText;
namespace P=Chimera::FontCategories::PanelHelp;
namespace U=Chimera::SettingsPanels::MapManagerUI;
namespace V=Chimera::SettingsPanels::VisualText;
static unsigned checks=0;
static void require(bool value,const char *why){++checks;if(!value)throw std::runtime_error(why);}
static std::wstring wide(const std::string &text) {
    const auto size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0);
    require(size>0,"valid UTF-8 text");std::wstring result(size,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),result.data(),size);return result;
}
struct PrivateFonts {
    std::vector<std::wstring> paths;
    ~PrivateFonts(){for(const auto &path:paths)RemoveFontResourceExW(path.c_str(),FR_PRIVATE,nullptr);}
    void add(const char *path){auto name=wide(path);require(AddFontResourceExW(name.c_str(),FR_PRIVATE,nullptr)>0,"load existing font privately");paths.push_back(std::move(name));}
};
static double budget(M::Key key) {
    if(key==M::LocalTab||key==M::DownloadMaps||key==M::InstalledTab||key==M::DownloadsTab||key==M::Settings)
        return U::map_tab_width(464)-4;
    if(key==M::Catalog||key==M::Collections)return (464.0-4)/2-4;
    if(key==M::All||key==M::Available||key==M::Refresh||key==M::Previous||key==M::Next||key==M::Search||
        key==M::NameSort||key==M::SizeSort||key==M::SizeDescending||key==M::ClearSelection||key==M::CollectionCampaign||
        key==M::CollectionFirefight||key==M::CollectionMultiplayer||key==M::CollectionBack||key==M::ScanInstalled||
        key==M::RefreshCatalog||key==M::CollectionRefresh)return (464.0-12)/4-4;
    if(key==M::CollectionMissing||key==M::CollectionConflict||key==M::CollectionUnavailable||key==M::Verified||key==M::Queued||
        key==M::Verifying||key==M::CorrectVersion)return (464-U::scroll_gutter)*.34;
    if(key==M::Pause||key==M::Resume||key==M::PriorityLow||key==M::PriorityNormal||key==M::PriorityHigh||
        key==M::Verify||key==M::VerifyAll||key==M::StopVerify||key==M::ConsentOn||key==M::ConsentOff)return (464.0-8)/3-4;
    if(key==M::UploadIdle||key==M::UploadMulti)return 464-152-4;
    if(key==M::P2POn||key==M::P2POff||key==M::SharingOn||key==M::SharingOff||key==M::SharingPaused||
        key==M::Cancel||key==M::Retry||
        key==M::Remove||key==M::ConfirmRemove)return (464.0-4)/2-4;
    return 450;
}
int main(int argc,char **argv) {
    try {
        require(argc==4,"pass three existing bundled CJK font files");PrivateFonts fonts;for(int i=1;i<argc;++i)fonts.add(argv[i]);
        auto dc=CreateCompatibleDC(nullptr);require(dc!=nullptr,"GDI font measurement context");bool fits=true;
        for(const auto *language:{"en","it","de","es","fr","jp","kr","tw"})for(int height:{480,720,1080,1440}) {
            const double scale=height/480.0*Chimera::FontCategories::PanelLayout::scale;
            auto family=wide(P::font_family(language));
            auto font=CreateFontW(static_cast<int>(13*scale),0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,family.c_str());
            require(font!=nullptr,"create actual panel font");auto old=SelectObject(dc,font);
            wchar_t actual[128]{};GetTextFaceW(dc,128,actual);require(family==actual,"actual localized panel family selected");
            for(const auto value:U::upload_rates) {
                const auto speed=wide(std::to_string(value)+" KiB/s");
                SIZE size{};
                require(GetTextExtentPoint32W(dc,speed.c_str(),static_cast<int>(speed.size()),&size) && size.cx<=80*scale+1,
                    "upload rate and unit fit before the adjustment buttons");
            }
            const auto summary=wide(std::string(M::get(M::Verifying,language))+" 20000/20000 | "+
                M::get(M::VerifyIssues,language)+" 20000 | "+M::get(M::VerifySkipped,language)+" 20000");
            SIZE summary_size{};
            require(GetTextExtentPoint32W(dc,summary.c_str(),static_cast<int>(summary.size()),&summary_size) &&
                summary_size.cx<=464*scale+1,"verification progress fits with the maximum inventory size");
            struct VisualLabel {V::Key key; double width; bool checkbox;};
            constexpr auto footer_width=Chimera::FontCategories::PanelLayout::Footer::width(480)-4;
            constexpr VisualLabel visual_labels[]={
                {V::FrameRate,226,false},{V::Margins,464,false},{V::Widescreen,464,false},
                {V::FieldOfView,464,false},{V::Visible,226,true},{V::Guides,226,true},
                {V::Auto,226,false},{V::Original,226,false},{V::Weapon,460,true},
                {V::ShowFPS,226,true},{V::Limit,226,true},{V::Save,footer_width,false},
                {V::Load,footer_width,false},{V::Undo,footer_width,false}
            };
            for(const auto &label:visual_labels) {
                const auto text=wide(std::string(label.checkbox?"[x] ":"")+V::get(label.key,language));
                SIZE size{};
                require(GetTextExtentPoint32W(dc,text.c_str(),static_cast<int>(text.size()),&size),"measure Visual label");
                if(size.cx>label.width*scale+1) {
                    fits=false;std::cout<<"VISUAL OVERFLOW "<<language<<" key="<<label.key<<" height="<<height<<" width="<<size.cx<<"\n";
                }
            }
            for(const auto *label:{"Save all fonts","Reload fonts from INI","Undo & close"}) {
                const auto text=wide(label);SIZE size{};
                require(GetTextExtentPoint32W(dc,text.c_str(),static_cast<int>(text.size()),&size) &&
                    size.cx<=(footer_width-2)*scale+1,"font footer labels fit the shared columns");
            }
            for(unsigned key=0;key<M::Count;++key) {
                const auto suffix=key==M::Remove||key==M::ConfirmRemove?" (16)":key==M::CollectionGetMissing?" (32)":"";
                const auto text=wide(std::string(M::get(static_cast<M::Key>(key),language))+suffix);std::vector<WORD> glyphs(text.size());
                require(GetGlyphIndicesW(dc,text.data(),static_cast<int>(text.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR,"look up actual glyphs");
                require(std::none_of(glyphs.begin(),glyphs.end(),[](WORD g){return g==0xffff;}),"all eight-language labels have glyphs");
                SIZE size{};require(GetTextExtentPoint32W(dc,text.data(),static_cast<int>(text.size()),&size),"measure actual label");
                if(size.cx>budget(static_cast<M::Key>(key))*scale+1) {
                    fits=false;std::cout<<"OVERFLOW "<<language<<" key="<<key<<" height="<<height<<" width="<<size.cx<<" budget="<<budget(static_cast<M::Key>(key))*scale<<"\n";
                }
            }
            SelectObject(dc,old);DeleteObject(font);
        }
        DeleteDC(dc);require(fits,"all map-manager labels fit minimum controls");
        std::cout<<"PASS "<<checks<<" actual GDI checks: eight languages/four viewport heights/five sections and two download views; no game rendering claimed\n";
    }catch(const std::exception &e){std::cerr<<"FAIL "<<checks<<": "<<e.what()<<"\n";return 1;}
}
