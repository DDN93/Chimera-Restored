// SPDX-License-Identifier: GPL-3.0-only
#include "image.hpp"
#include "runtime.hpp"
#include "vector.hpp"
#include "../event/event.hpp"
#include <windows.h>
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace Chimera {
    void add_game_exit_event(EventFunction, EventPriority) {}
    void add_map_load_event(EventFunction, EventPriority) {}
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
static void check(bool value, const char *message) {
    ++checks;
    if(!value) { std::cerr << "FAIL " << message << '\n'; std::exit(1); }
}
struct Body { unsigned left=1024, top=256, right=0, bottom=0; };
static Body body(const Image &image) {
    std::vector<unsigned> counts(image.height);
    for(unsigned y=0;y<image.height;y++) for(unsigned x=0;x<image.width;x++) {
        const auto p=image.argb[y*image.width+x];
        if((p>>24)>=128 && ((p>>16)&255)>=224 && ((p>>8)&255)>=224 && (p&255)>=224) counts[y]++;
    }
    const auto maximum=*std::max_element(counts.begin(),counts.end());
    Body b;
    for(unsigned y=0;y<image.height;y++) {
        if(counts[y]*100<maximum*15) continue;
        for(unsigned x=0;x<image.width;x++) {
            const auto p=image.argb[y*image.width+x];
            if((p>>24)<128 || ((p>>16)&255)<224 || ((p>>8)&255)<224 || (p&255)<224) continue;
            b.left=std::min(b.left,x);b.right=std::max(b.right,x+1);
            b.top=std::min(b.top,y);b.bottom=std::max(b.bottom,y+1);
        }
    }
    return b;
}
int main() {
    const auto initial_gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    Image plain{256,64,std::vector<std::uint32_t>(256*64)};
    // Entirely synthetic palette and rectangles: no Halo bitmap is embedded.
    for(unsigned y=2;y<33;y++) for(unsigned x=54;x<202;x++) plain.argb[y*256+x]=0x802996FF;
    for(unsigned y=9;y<26;y++) for(unsigned x=60;x<196;x++) plain.argb[y*256+x]=0xFFFFFFFF;
    Image accented=plain;
    accented.argb[4*256+100]=0xFFD6EBFF; // visible pale accent, outside strict r>=224
    LabelImageRequest request{4,1,0,plain,1024,256};
    Image before,after,other_before,other_after;
    const auto attempts=vector_generation_attempts();
    check(render_vector_label(request,"fr",before),"French baseline renders");
    LabelImageRequest corrected{4,1,0,accented,1024,256};
    check(render_vector_label(corrected,"fr",after),"French pale accent renders");
    const auto b=body(before),a=body(after);
    check(a.top>=35 && a.top<=38,"capital body starts at native nine-pixel baseline geometry");
    check(a.top+10<=b.top,"accent no longer compresses capital body");
    check(a.bottom==b.bottom,"vertical baseline preserved");
    check(a.left==b.left && a.right==b.right,"horizontal anchor and width preserved");
    corrected.label=request.label=3;
    check(render_vector_label(request,"fr",other_before) && render_vector_label(corrected,"fr",other_after),"French settings renders both references");
    check(other_before.argb==other_after.argb,"other French label unaffected by pale accent exception");
    corrected.label=request.label=4;
    check(render_vector_label(request,"en",other_before) && render_vector_label(corrected,"en",other_after),"English credits renders both references");
    check(other_before.argb==other_after.argb,"other language unaffected");
    check(vector_generation_attempts()==attempts+6,"generation-attempt diagnostics count real calls");
    check(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)==initial_gdi,"GDI objects released");
    std::cout << "FRENCH_ACCENT_TEST_PASS checks=" << checks << '\n';
}
