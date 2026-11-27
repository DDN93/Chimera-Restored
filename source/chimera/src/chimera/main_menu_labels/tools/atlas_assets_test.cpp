// SPDX-License-Identifier: GPL-3.0-only
// Synthetic/default tests need no game. Optional fixtures are local-only ARGB.
#include "../atlas.hpp"
#include "../compiled.hpp"
#include "../runtime.hpp"
#include "../image.hpp"
#include "bilinear_reference.hpp"
#include <zstd.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>
using namespace Chimera::MainMenuLabels;
namespace {
    struct AtlasOverlay { std::uint32_t x,y,width,height,offset,bytes; };
    struct AtlasAsset { std::uint32_t language,label,frame,native_width,native_height,first_overlay,overlay_count; std::uint64_t reference; };
    #include "../atlas_data.inc"
    unsigned checks=0;
    void require(bool ok,const char *what) {++checks;if(!ok)throw std::runtime_error(what);}
    void unchanged(const Image &image) {require(image.width==1&&image.height==1&&image.argb==std::vector<std::uint32_t>{0x12345678},"rejection preserves output");}
    const AtlasAsset *find_asset(const char *language,unsigned label,unsigned frame) {
        constexpr const char *names[]={"de","en","es","fr","it","jp","kr","tw"};
        for(const auto &a:atlas_assets)if(a.label==label&&a.frame==frame&&!std::strcmp(language,names[a.language]))return &a;
        return nullptr;
    }
}
int main(int argc,char **argv) {
    try {
        require(compiled_atlas_label_count()==3,"three atlas descriptors");
        require(!compiled_atlas_label(43)&&!compiled_atlas_label(47),"descriptor bounds");
        require(compiled_atlas_label(44)->frame_count==1&&compiled_atlas_label(45)->frame_count==5&&compiled_atlas_label(46)->frame_count==2,"native bitmap frame counts");
        require(!compiled_atlas_frame_has_words(45,0)&&!compiled_atlas_frame_has_words(45,4),"native-only weapon frames excluded");
        require(!compiled_atlas_frame_has_words(44,1)&&!compiled_atlas_frame_has_words(46,2),"word frame bounds");
        CompiledFrameInfo info {1,2,3,4,5};
        require(!compiled_atlas_frame_info("unknown",44,0,info)&&info.reference==5,"unknown language preserves metadata");
        require(compiled_atlas_frame_info("ja",44,0,info)&&info.native_width==512,"Japanese alias");
        require(compiled_atlas_frame_info("ko",44,0,info)&&info.native_width==512,"Korean alias");
        require(compiled_atlas_frame_info("zh",44,0,info)&&info.native_width==512,"Taiwanese alias");
        require(compiled_atlas_frame_info("it",44,0,info)&&info.native_width==1024&&info.target_width==2048,"Italian wide warning atlas");
        Image empty {512,512,std::vector<std::uint32_t>(512*512)},sentinel {1,1,{0x12345678}};
        LabelImageRequest fake {44,0,0,empty,1024,1024};
        require(!render_compiled_atlas(fake,"en",sentinel),"unrecognized synthetic atlas remains native");unchanged(sentinel);
        if(argc<2){std::cout<<checks<<" default checks passed\n";return 0;}
        const bool benchmark=argc>2&&std::string(argv[2])=="--benchmark";
        std::ifstream manifest(argv[1]);std::string line;unsigned frames=0;std::uint64_t untouched_pixels=0;
        if(benchmark)std::cout<<"language,label,frame,median_us,max_us\n";
        while(std::getline(manifest,line)) {
            std::istringstream fields(line);std::string language,path;unsigned label,frame,width,height;
            if(!(fields>>language>>label>>frame>>width>>height>>path))throw std::runtime_error("fixture manifest");
            const auto *asset=find_asset(language.c_str(),label,frame);require(asset,"fixture matches metadata");
            Image native {width,height,std::vector<std::uint32_t>(static_cast<std::size_t>(width)*height)};
            std::ifstream input(path,std::ios::binary);input.read(reinterpret_cast<char*>(native.argb.data()),native.argb.size()*4);
            require(input&&input.peek()==std::char_traits<char>::eof(),"exact local fixture size");
            require(reference_fingerprint(native)==asset->reference,"native numeric ARGB compatibility fingerprint");
            require(compiled_atlas_frame_info(language.c_str(),label,frame,info),"frame info");
            LabelImageRequest request {label,frame,0,native,info.target_width,info.target_height};
            Image result;require(render_compiled_atlas(request,language.c_str(),result),"render own atlas words");
            require(result.width==width*2&&result.height==height*2,"integer atlas scale");
            if(benchmark) {
                std::vector<double> times;
                for(unsigned run=0;run<11;run++) {
                    Image measured;const auto before=std::chrono::steady_clock::now();
                    require(render_compiled_atlas(request,language.c_str(),measured),"repeat compositor");
                    times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count());
                }
                std::sort(times.begin(),times.end());std::cout<<language<<','<<label<<','<<frame<<','<<times[5]<<','<<times.back()<<'\n';
                frames++;continue;
            }
            std::vector<unsigned char> changed(static_cast<std::size_t>(width)*height);
            Image expected_words {width*2,height*2,std::vector<std::uint32_t>(static_cast<std::size_t>(width)*height*4)};
            for(unsigned i=0;i<asset->overlay_count;i++) {
                const auto &word=atlas_overlays[asset->first_overlay+i];
                require(word.width%2==0&&word.height%2==0,"integer word ROI");
                std::vector<std::uint32_t> expected(static_cast<std::size_t>(word.width)*word.height);
                const auto size=ZSTD_decompress(expected.data(),expected.size()*4,atlas_data+word.offset,word.bytes);
                require(!ZSTD_isError(size)&&size==expected.size()*4,"word data decode");
                for(unsigned y=0;y<word.height;y++)for(unsigned x=0;x<word.width;x++){
                    const auto p=expected[y*word.width+x];const auto a=p>>24;
                    auto &d=expected_words.argb[(word.y*2+y)*result.width+word.x*2+x];
                    if(!a)continue;
                    std::uint32_t merged=0;
                    for(unsigned shift=0;shift<32;shift+=8)merged|=std::min(255U,((p>>shift)&255)+((((d>>shift)&255)*(255-a)+127)/255))<<shift;
                    d=merged;
                }
                for(unsigned y=word.y;y<word.y+word.height/2;y++)for(unsigned x=word.x;x<word.x+word.width/2;x++)changed[y*width+x]=1;
            }
            bool preserved=true,own_words=true;std::uint64_t outside=0;
            for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++)if(!changed[y*width+x]) {
                for(unsigned dy=0;dy<2;dy++)for(unsigned dx=0;dx<2;dx++)preserved=preserved&&result.argb[(y*2+dy)*result.width+x*2+dx]==NativeBitmapTest::bilinear_pixel(native,x*2+dx,y*2+dy);
                outside++;
            }
            else for(unsigned dy=0;dy<2;dy++)for(unsigned dx=0;dx<2;dx++)own_words=own_words&&result.argb[(y*2+dy)*result.width+x*2+dx]==expected_words.argb[(y*2+dy)*result.width+x*2+dx];
            require(own_words,"only supplied vector crops compose inside word ROIs including padded overlaps");
            require(preserved,"all pixels outside words match independent bilinear native sampling");untouched_pixels+=outside;
            native.argb[0]^=1;
            require(!render_compiled_atlas(request,language.c_str(),sentinel),"altered native atlas rejected");unchanged(sentinel);
            native.argb[0]^=1;request.target_width++;
            require(!render_compiled_atlas(request,language.c_str(),sentinel),"wrong output size rejected");unchanged(sentinel);
            request.target_width--;request.frame=99;
            require(!render_compiled_atlas(request,language.c_str(),sentinel),"unknown frame rejected");unchanged(sentinel);
            frames++;
        }
        require(frames==48,"all eight locales/six word-bearing atlas frames");
        if(!benchmark)std::cout<<checks<<" checks passed; "<<frames<<" native frames; "<<untouched_pixels*4<<" outside-ROI pixels match independent bilinear reference\n";
        return 0;
    }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
