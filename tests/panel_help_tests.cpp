// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/font_categories/panel_help.hpp"
#include "../source/chimera/src/chimera/font_categories/panel_layout.hpp"
#include "../source/chimera/src/chimera/font_categories/cheats_text.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace Chimera::FontCategories;
static unsigned checks=0;
static void require(bool ok,const char *what){++checks;if(!ok){std::fprintf(stderr,"FAIL %s\n",what);std::exit(1);}}
static std::wstring wide(const char *s) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,nullptr,0);
    require(n>1,"valid nonempty UTF-8");
    std::wstring r(n,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,r.data(),n);r.pop_back();return r;
}
int main(int argc,char **argv) {
    require(argc==4,"three bundled CJK font paths required");
    std::vector<std::wstring> files;
    for(int i=1;i<argc;++i){files.push_back(wide(argv[i]));require(AddFontResourceExW(files.back().c_str(),FR_PRIVATE,nullptr)>0,"private font load");}
    require(PanelHelp::language_index("unknown")==0,"English fallback");
    require(PanelHelp::language_index("jp")==PanelHelp::language_index("ja"),"Japanese alias");
    require(PanelHelp::language_index("kr")==PanelHelp::language_index("ko"),"Korean alias");
    require(PanelHelp::language_index("tw")==PanelHelp::language_index("zh"),"Traditional Chinese alias");
    const char *languages[]={"en","it","de","es","fr","ja","ko","zh"};
    for(int viewport_width:{640,854,1120})for(double x:{0.0,8.0,60.0,252.0,480.0}) {
        const auto drawn=PanelLayout::to_screen(x);
        require(std::abs(PanelLayout::from_screen(drawn)-x)<1e-9,"screen/input inverse");
        require(std::abs(PanelLayout::to_screen(PanelLayout::from_screen(viewport_width))-viewport_width)<1e-9,"viewport width inverse");
    }
    require(PanelLayout::to_screen(PanelLayout::height)==480.0,"bottom edge maps to screen");
    HDC dc=CreateCompatibleDC(nullptr);require(dc!=nullptr,"GDI DC");
    bool fit=true;
    for(const char *lang:languages)for(int height:{480,720,1080,1440}) {
        const double scale=height/480.0*PanelLayout::scale;
        const auto family=wide(PanelHelp::font_family(lang));
        HFONT font=CreateFontW(static_cast<int>(13*scale),0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,family.c_str());
        require(font!=nullptr,"create font");auto old=SelectObject(dc,font);
        wchar_t actual[128]{};GetTextFaceW(dc,128,actual);
        require(family==actual,"correct panel face selected");
        for(unsigned k=0;k<static_cast<unsigned>(PanelHelp::Key::Count);++k) {
            auto text=wide(PanelHelp::get(static_cast<PanelHelp::Key>(k),lang));
            std::vector<WORD> glyphs(text.size());
            require(GetGlyphIndicesW(dc,text.data(),static_cast<int>(text.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR,"glyph lookup");
            require(std::none_of(glyphs.begin(),glyphs.end(),[](WORD g){return g==0xffff;}),"all localized glyphs available");
            SIZE size{};require(GetTextExtentPoint32W(dc,text.data(),static_cast<int>(text.size()),&size),"measure hint");
            if(size.cx>450*scale){fit=false;std::printf("OVERFLOW %s key=%u height=%d width=%ld budget=%.0f\n",lang,k,height,size.cx,450*scale);}
            ++checks;
        }
        auto check_control=[&](const char *label,double budget) {
            const auto text=wide(label);std::vector<WORD> glyphs(text.size());
            require(GetGlyphIndicesW(dc,text.data(),static_cast<int>(text.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR,"control glyph lookup");
            require(std::none_of(glyphs.begin(),glyphs.end(),[](WORD g){return g==0xffff;}),"control glyphs available");
            SIZE size{};require(GetTextExtentPoint32W(dc,text.data(),static_cast<int>(text.size()),&size),"measure control");
            if(size.cx>budget*scale){fit=false;std::printf("OVERFLOW %s label=%s height=%d width=%ld budget=%.0f\n",lang,label,height,size.cx,budget*scale);}
        };
        struct Label {const char *text;double width;};
        const Label labels[]={
            {"All text preview",104},{"Game fonts",170},{"Replacement fonts",170},
            {"Manual",64},{"Language preset",126},{"Apply & save preset",202},
            {"[x] Highlight",170},{"[x] Replace this category",224},{"[x] Auto-match font family",224},
            {"Font family: Automatic",294},{"Reload this category",154},
            {"Size",142},{"Character width",142},{"Font weight",142},
            {"Horizontal offset",142},{"Vertical offset",142},{"Shadow horizontal",142},{"Shadow vertical",142},
            {"Save all fonts",116},{"Reload fonts from INI",168},{"Discard & close",136},
            {"Preview font",94},{"General",109},{"Spartan",109},{"Camera",109},{"Slow motion",109},
            {"Disable cheats",225},{"Open map list",225}
        };
        for(const auto &label:labels)check_control(label.text,label.width);
        for(unsigned k=0;k<CheatsText::Count;++k) {
            const auto key=static_cast<CheatsText::Key>(k);
            const double budget=key==CheatsText::BaseContext?229:
                key==CheatsText::CameraContext || key==CheatsText::CameraLocked?308:450;
            check_control(CheatsText::get(key,lang),budget);
        }
        SelectObject(dc,old);DeleteObject(font);
    }
    DeleteDC(dc);for(auto &file:files)require(RemoveFontResourceExW(file.c_str(),FR_PRIVATE,nullptr),"private font unload");
    require(fit,"all hints fit minimum panel width at four viewport heights");
    std::printf("PASS scaled panel: %u checks; 8 languages, 29 font hints, 10 Cheats explanations, 28 English controls, 4 viewport heights, input transform; GDI only, no Halo renderer\n",checks);
}
