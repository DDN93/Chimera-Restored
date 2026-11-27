// SPDX-License-Identifier: GPL-3.0-only
// Native Windows structure/guard/cache test. No Halo, D3DX or renderer involved.
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <tuple>
#include <vector>
#include <native_metrics.hpp>
#include <validation_cache.hpp>
#include <../halo_data/font.hpp>
#include <../output/draw_text.hpp>

namespace {
    using namespace Chimera;
    struct Fixture {
        Font font{},generic{};
        FontData state{};
        Tag tags[2]{};
        TagDataHeader header{};
        std::vector<FontCharacter> characters;
        std::vector<unsigned char> pixels;
        std::array<FontCharacterTablesEntry,256> pages{};
        std::array<std::array<FontCharacterTableEntry,256>,256> lookup{};
        void append(std::uint16_t code,int width=4,int height=6,int origin_y=5) {
            FontCharacter glyph{};glyph.character=code;glyph.character_width=7;
            glyph.bitmap_width=width;glyph.bitmap_height=height;
            glyph.bitmap_origin={-1,static_cast<short>(origin_y)};glyph.pixels_offset=pixels.size();
            const auto index=characters.size();characters.push_back(glyph);
            for(int y=0;y<height;++y)for(int x=0;x<width;++x)
                pixels.push_back(x>0&&x<width-1&&y>0&&y<height-1?255:0);
            pages[code>>8].table.count=256;
            lookup[code>>8][code&255].character_index=index;
        }
        Fixture() {
            for(std::size_t high=0;high<lookup.size();++high) {
                for(auto &index:lookup[high])index.character_index=0xffff;
                pages[high].table.address=reinterpret_cast<std::byte *>(lookup[high].data());
            }
            for(auto c:{L'H',L'g',L'j',L'\u00c9',L'A',L'B',L'p'})append(c);
            append(0x4e2d,12,12,10);
            append(32,0,0,0);
            font.ascending_height=10;font.descending_height=3;font.leading_height=0;
            font.characters.count=characters.size();font.characters.address=reinterpret_cast<std::byte *>(characters.data());
            font.character_tables.count=pages.size();font.character_tables.address=reinterpret_cast<std::byte *>(pages.data());
            font.pixels.size=pixels.size();font.pixels.address=reinterpret_cast<std::byte *>(pixels.data());
            for(auto &style:font.style_fonts)style.tag_id=TagID::null_id();
            generic=font;generic.ascending_height=100;
            tags[0].id.whole_id=0x12340000;tags[1].id.whole_id=0x12340001;
            for(auto &tag:tags){tag.primary_class=TagClassInt::TAG_CLASS_FONT;tag.externally_loaded=1;}
            tags[0].data=reinterpret_cast<std::byte *>(&font);tags[1].data=reinterpret_cast<std::byte *>(&generic);
            header.tag_array=tags;header.tag_count=2;state.font=tags[0].id;
        }
        FontCharacter &glyph(std::uint16_t code) {
            return characters[lookup[code>>8][code&255].character_index];
        }
    };
    static Fixture *active=nullptr;
    static unsigned checks=0;
    static void check(bool value,const char *message){++checks;if(!value)throw std::runtime_error(message);}
    static bool eq(double a,double b){return std::abs(a-b)<1e-9;}
}
namespace Chimera {
    std::byte *get_tag_data_address() noexcept {return reinterpret_cast<std::byte *>(&active->header);}
    FontData &get_current_font_data() noexcept {return active->state;}
    const TagID &get_generic_font(GenericFont) noexcept {return active->tags[1].id;}
    namespace PerfTrace {
        enum Metric { native_measure };
        enum Counter { native_hits,native_misses,virtual_queries };
        static std::array<std::size_t,3> counters{};
        struct Scope {explicit Scope(Metric){}};
        inline void count(Counter c){++counters[c];}
    }
    static const TagID &get_generic_font_if_generic(const std::variant<TagID,GenericFont> &font) noexcept {
        if(const auto *g=std::get_if<GenericFont>(&font))return get_generic_font(*g);
        return std::get<TagID>(font);
    }
    #include "native_font.inc"
}
int main() {
    using namespace Chimera;using namespace Chimera::TextCalibration;
    try {
        Fixture fixture;active=&fixture;NativeMetrics a,b;std::string reason;
        check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,a,reason),"native snapshot initial measure");
        check(a.font_tag==fixture.tags[0].id.whole_id&&eq(a.metrics.line.ascent,10),"FontData tag beats replacement generic tag");
        fixture.state.style=-1;NativeMetrics regular;
        check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,regular,reason) && eq(regular.advance_width,a.advance_width),"live CE style minus one is regular, not an unavailable adapter");
        fixture.state.style=0;
        check(eq(a.metrics.ink.left,2)&&eq(a.metrics.ink.right,4),"native origin X negative-bearing convention");
        check(eq(a.metrics.ink.top,6)&&eq(a.metrics.ink.bottom,10),"native origin Y and tight bitmap crop");
        check(a.sizing_reference_available&&a.sizing_sample.find(u'\u4e2d')!=std::u16string::npos,"stable sample contains covered CJK alongside Latin");
        check(eq(a.reference_ink_height,10),"mixed representative captures larger CJK ink");
        const auto initial_queries=PerfTrace::counters[PerfTrace::virtual_queries];
        check(initial_queries>0,"native memory mapping queried and counted");
        check(native_menu_metrics(L"B",GenericFont::FONT_LARGE,b,reason),"second dynamic value");
        check(b.sizing_sample==a.sizing_sample&&eq(b.reference_ink_height,a.reference_ink_height),"dynamic value keeps font group target");
        check(PerfTrace::counters[PerfTrace::virtual_queries]==initial_queries,"owned snapshot avoids repeated VirtualQuery");
        check(native_menu_metrics(L"A",GenericFont::FONT_LARGE,b,reason)&&PerfTrace::counters[PerfTrace::native_hits]>0,"text cache independent of replacement generic choice");
        fixture.state.font=fixture.tags[1].id;
        check(native_menu_metrics(L"A",fixture.tags[0].id,b,reason)&&eq(b.metrics.line.ascent,100),"actual FontData tag remains authoritative");
        fixture.state.font=TagID::null_id();
        check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,b,reason)&&eq(b.metrics.line.ascent,100),"explicit generic fallback for null original tag");
        fixture.state.font=fixture.tags[0].id;
        std::fill(fixture.pixels.begin(),fixture.pixels.end(),255);fixture.glyph(L'p').character_width=17;
        check(native_menu_metrics(L"p",GenericFont::FONT_SMALL,b,reason)&&eq(b.advance_width,7)&&eq(b.metrics.ink.right-b.metrics.ink.left,2),"snapshot owns pixels and metadata without live pointer reads");
        clear_native_menu_metrics();
        check(native_menu_metrics(L"p",GenericFont::FONT_SMALL,b,reason)&&eq(b.advance_width,17)&&eq(b.metrics.ink.right-b.metrics.ink.left,4),"explicit generation invalidation observes new resource");
        fixture.state.style=1;clear_native_menu_metrics();
        check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,b,reason)&&b.style==1,"null style reference retains regular font model");
        fixture.font.style_fonts[0].tag_id=fixture.tags[1].id;clear_native_menu_metrics();
        check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,b,reason)&&b.font_tag==fixture.tags[1].id.whole_id,"valid style font reference");
        fixture.state.style=0;fixture.font.style_fonts[0].tag_id=TagID::null_id();
        auto reject=[&](const char *message){clear_native_menu_metrics();check(!native_menu_metrics(L"A",GenericFont::FONT_SMALL,b,reason)&&!b.valid,message);};
        fixture.glyph(32).bitmap_width=-2;fixture.glyph(32).bitmap_height=0;fixture.glyph(32).pixels_offset=0xffffffff;
        clear_native_menu_metrics();check(native_menu_metrics(L"A ",GenericFont::FONT_SMALL,b,reason)&&eq(b.advance_width,14),"empty glyph sentinel retains advance with no pixel offset access");
        auto count=fixture.font.characters.count;fixture.font.characters.count=0xffffffff;reject("oversized glyph block rejected before multiplication");fixture.font.characters.count=count;
        auto page_count=fixture.pages[0].table.count;fixture.pages[0].table.count=255;reject("malformed character page rejected");fixture.pages[0].table.count=page_count;
        auto index=fixture.lookup[0][L'A'].character_index;fixture.lookup[0][L'A'].character_index=count;reject("out-of-range glyph index rejected");fixture.lookup[0][L'A'].character_index=index;
        auto offset=fixture.glyph(L'A').pixels_offset;fixture.glyph(L'A').pixels_offset=fixture.font.pixels.size-1;reject("glyph pixel offset plus dimensions rejected");fixture.glyph(L'A').pixels_offset=offset;
        auto width=fixture.glyph(L'A').bitmap_width;fixture.glyph(L'A').bitmap_width=-1;reject("negative glyph bitmap width rejected");fixture.glyph(L'A').bitmap_width=width;
        auto size=fixture.font.pixels.size;fixture.font.pixels.size=8*1024*1024+1;reject("oversized native pixel blob rejected");fixture.font.pixels.size=size;
        auto pixel_address=fixture.font.pixels.address;fixture.font.pixels.address=nullptr;reject("missing native pixels rejected");fixture.font.pixels.address=pixel_address;
        auto data=fixture.tags[0].data;fixture.tags[0].indexed=1;fixture.tags[0].data=reinterpret_cast<std::byte *>(1);reject("unloaded indexed resource is unavailable, not valid zero");fixture.tags[0].data=data;fixture.tags[0].indexed=0;
        fixture.tags[0].primary_class=TagClassInt::TAG_CLASS_VECTOR_FONT;reject("vector font not misread as bitmap font");fixture.tags[0].primary_class=TagClassInt::TAG_CLASS_FONT;
        fixture.lookup[0][L'A'].character_index=0xffff;reject("missing native character explicitly rejected");fixture.lookup[0][L'A'].character_index=index;
        auto *memory=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        check(memory!=nullptr,"native protected-page allocation");std::memcpy(memory,&fixture.font,sizeof(Font));fixture.tags[0].data=static_cast<std::byte *>(memory);
        clear_native_menu_metrics();check(native_menu_metrics(L"A",GenericFont::FONT_SMALL,b,reason),"allocated font header readable");
        DWORD old;check(VirtualProtect(memory,4096,PAGE_NOACCESS,&old)!=0,"protect header page");reject("native unreadable font header rejected without dereference");
        DWORD unused;check(VirtualProtect(memory,4096,PAGE_READWRITE,&unused)!=0,"restore header protection");
        fixture.tags[0].data=data;clear_native_menu_metrics();VirtualFree(memory,0,MEM_RELEASE);
        std::cout<<"PASS native Windows font snapshots: "<<checks<<" assertions; real Font/Tag structures and VirtualQuery/VirtualProtect, mocked engine globals, no Halo renderer\n";
        return 0;
    }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
