// SPDX-License-Identifier: GPL-3.0-only
#include "vector.cpp"
#include <iostream>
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
static unsigned checks;
static void check(bool yes,const char *message) {
    ++checks;if(!yes){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}
}
int main() {
    Image image{64,32,std::vector<std::uint32_t>(64*32,0xCC001831U)};
    for(unsigned y=10;y<24;y++)for(unsigned x=8;x<51;x++)image.argb[y*64+x]=0xFF2196FFU;
    LabelImageRequest request{7,0,0,image,256,128};Reference reference;
    check(get_reference(request,reference,4,0),"new blue header reference available");
    check(reference.core.left==8 && reference.core.top==10 && reference.core.right==51 && reference.core.bottom==24,"high-alpha navy glow excluded");
    check(reference.blue==0x2196FF && reference.full.left==0 && reference.full.bottom==32,"colour/full-glow bounds retained");
    request.label=0;Reference legacy;
    check(get_reference(request,legacy,4,0) && legacy.core.left==0 && legacy.core.top==0 && legacy.core.right==64 && legacy.core.bottom==32,"approved main-six reference logic unchanged");
    request.label=41;request.frame=1;Reference second;
    check(get_reference(request,second,4,0) && second.core.top==10 && second.core.bottom==24,"second blue caption is not a white highlight");
    for(unsigned y=10;y<24;y++)for(unsigned x=8;x<51;x++)image.argb[y*64+x]=0xFFFFFFFFU;
    image.argb[4*64+40]=0xFFD6EBFFU;
    image.argb[24*64+8]=0xFF2196FFU;
    request.label=13;Reference selected;
    check(get_reference(request,selected,4,1) && selected.core.top==4 && selected.core.bottom==24,"new selected caption retains pale accent and excludes blue glow");
    std::fill(image.argb.begin(),image.argb.end(),0xCC001831U);Reference empty;
    request.frame=0;
    check(!get_reference(request,empty,4,0),"navy plate without letters rejected");
    check(vector_generation_attempts()==0,"reference tests do not rasterize fonts");
    unsigned header_count=0;
    for(unsigned label=0;label<60;label++) {
        const bool expected=label==6 || label==7 || label==10 || label==12 || (label>=14 && label<=41);
        if(expected)++header_count;
        for(unsigned language=0;language<8;language++) {
            const auto &font=font_choice_for(language,label);
            if(language==7 && expected)check(font.family==L"Noto Sans Mono CJK TC" && font.file==L"fonts\\NotoSansMonoCJKtc-Regular.otf" && font.weight==FW_NORMAL,"TW heading uses its own regular TC choice");
            else check(&font==&choices()[language][label<6?label:0],"non-TW-header font routing remains unchanged");
        }
    }
    check(header_count==32,"exactly32 header paths, excluding main and campaign actions");
    std::cout<<"HEADER_REFERENCE_PASS checks="<<checks<<'\n';
}
