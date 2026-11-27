// SPDX-License-Identifier: GPL-3.0-only
#include "image.hpp"
#include "runtime.hpp"
#include "vector.hpp"
#include "../event/event.hpp"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace Chimera {
    void add_game_exit_event(EventFunction,EventPriority) {}
    void add_map_load_event(EventFunction,EventPriority) {}
    namespace TextCalibration {
        void widget_bridge_frame() noexcept {}
        std::string loaded_ui_language() { return "unknown"; }
    }
    namespace MainMenuLabels {
        void set_image_generator(LabelImageGenerator) noexcept {}
        void invalidate_images() noexcept {}
    }
}
using namespace Chimera::MainMenuLabels;
static unsigned checks=0;
static void check(bool value,const char *message) {
    ++checks;
    if(!value) {std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}
}
static void tests() {
    Image source{256,64,std::vector<std::uint32_t>(256*64)};
    for(unsigned y=9;y<26;y++) for(unsigned x=60;x<196;x++) source.argb[y*256+x]=0x992996FF;
    Image output{1,1,{0x12345678}};
    LabelImageRequest request{0,0,0x1234,source,1024,256};
    check(!render_vector_label(request,"unknown",output),"unknown language falls back");
    request.label=42;check(!render_vector_label(request,"en",output),"invalid label falls back");request.label=0;
    request.frame=2;check(!render_vector_label(request,"en",output),"invalid frame falls back");request.frame=0;
    request.target_width=512;check(!render_vector_label(request,"en",output),"wrong destination width falls back");request.target_width=1024;
    request.target_height=128;check(!render_vector_label(request,"en",output),"wrong destination height falls back");request.target_height=256;
    source.width=255;check(!render_vector_label(request,"en",output),"wrong native width falls back");source.width=256;
    check(configure_vector_font("en",6,L"Nonexistent Font 1234",L"fonts\\missing.ttf",400),"configure missing font accepted as explicit request");
    check(!render_vector_label(request,"en",output),"missing private font falls back");
    check(configure_vector_font("en",6,L"Nonexistent Font 1234",L"fonts\\ChupathingyTitles-Regular.ttf",400),"configure unavailable family");
    check(!render_vector_label(request,"en",output),"GDI font substitution rejected");
    check(configure_vector_font("en",6,L"Chupathingy Titles",L"fonts\\ChupathingyTitles-Regular.ttf",400),"restore English family");
    check(render_vector_label(request,"en",output),"real vector Latin rendering");
    check(output.width==1024 && output.height==256 && output.argb.size()==1024*256,"expected image extent");
    Image again;check(render_vector_label(request,"en",again) && output.argb==again.argb,"deterministic repeated rendering");
    check(configure_vector_font("kr",6,L"Chupathingy Titles",L"fonts\\ChupathingyTitles-Regular.ttf",400),"configure unsupported glyph family");
    check(!render_vector_label(request,"kr",output),"missing Hangul glyphs rejected");
    check(configure_vector_font("kr",6,L"Source Han Sans K",L"fonts\\SourceHanSansK-Bold.otf",700),"restore Korean family");
    check(!configure_vector_font("unknown",6,L"a",L"a",400),"unknown language configuration rejected");
    check(!configure_vector_font("en",7,L"a",L"a",400),"invalid category configuration rejected");
    check(!configure_vector_font("en",6,nullptr,L"a",400),"null family rejected");
    check(!configure_vector_font("en",6,L"a",nullptr,400),"null file rejected");
    check(!configure_vector_font("en",6,L"a",L"a",1001),"invalid weight rejected");
    std::fill(source.argb.begin(),source.argb.end(),0);
    check(!render_vector_label(request,"en",output),"transparent source rejected");
    std::cout<<"VECTOR_SELFTEST_PASS checks="<<checks<<'\n';
}
int main(int argc,char **argv) {
    tests();
    if(argc<2) return 0;
    const std::string mode=argc>2?argv[2]:"";
    if(mode=="heavy") check(configure_vector_font("kr",6,L"Source Han Sans K",L"fonts\\SourceHanSansK-Bold.otf",900),"diagnostic Korean weight900");
    const auto initial_gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    std::ifstream manifest(argv[1]); if(!manifest)return 2;
    unsigned w,h,pitch;std::string input,base;
    std::cout<<"input,render_ms,gdi_objects\n";
    while(manifest>>w>>h>>pitch>>std::quoted(input)>>std::quoted(base)) {
        std::ifstream stream(input,std::ios::binary);
        std::vector<unsigned char> data((std::istreambuf_iterator<char>(stream)),{});
        Image source,output;
        if(!decode_explicit_alpha(0x32545844,data.data(),data.size(),pitch,w,h,source)) return 3;
        const auto pos=input.find_last_of("/\\"); const auto name=input.substr(pos+1);
        const auto language=name.substr(0,2);
        const char *assets[]={"menu_load_campaign","menu_multiplayer","menu_profile","menu_settings","menu_credits","menu_quit"};
        unsigned label=6;
        for(unsigned i=0;i<6;i++) if(name.find(assets[i])!=std::string::npos)label=i;
        const unsigned frame=static_cast<unsigned>(name[name.find_last_of('-')+1]-'0');
        LabelImageRequest request{label,frame,0,source,w*4,h*4};
        const auto start=std::chrono::steady_clock::now();
        if(!render_vector_label(request,language.c_str(),output)) {
            std::cerr<<"FIXTURE_FAILED "<<name<<" label="<<label<<" frame="<<frame<<'\n';return 4;
        }
        const auto end=std::chrono::steady_clock::now();
        if(output.width!=1024 || output.height!=256 || output.argb.size()!=1024*256) return 5;
        std::ofstream out(base+"-gdi"+(mode.empty()?"":"-"+mode)+".argb",std::ios::binary);
        out.write(reinterpret_cast<const char *>(output.argb.data()),output.argb.size()*4);
        if(!out)return 6;
        std::cout<<input<<','<<std::chrono::duration<double,std::milli>(end-start).count()<<','<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<'\n';
    }
    const auto final_gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    std::cerr<<"GDI_OBJECTS_BEFORE="<<initial_gdi<<" AFTER="<<final_gdi<<'\n';
    return final_gdi>initial_gdi ? 7:0;
}
