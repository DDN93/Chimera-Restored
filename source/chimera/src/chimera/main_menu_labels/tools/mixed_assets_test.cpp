// SPDX-License-Identifier: GPL-3.0-only
#include "compiled.hpp"
#include "mixed.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include "bilinear_reference.hpp"
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <windows.h>
using namespace Chimera::MainMenuLabels;
unsigned checks=0;
void require(bool test,const char *why){++checks;if(!test)throw std::runtime_error(why);}
int main(int argc,char **argv){try{
    Image source{1024,512,std::vector<std::uint32_t>(1024*512)},sentinel{1,1,{0x12345678}};
    CompiledFrameInfo info{};
    require(!compiled_mixed_frame_info("en",41,0,info),"pure ID rejected");
    require(!compiled_mixed_frame_info("xx",42,0,info),"unknown locale rejected");
    require(!compiled_mixed_frame_info("en",42,1,info),"extra frame rejected");
    LabelImageRequest invalid{42,0,0,source,2048,1024};
    require(!render_compiled_mixed(invalid,"en",sentinel),"unknown original rejected");
    require(sentinel.width==1 && sentinel.height==1 && sentinel.argb==std::vector<std::uint32_t>{0x12345678},"failure preserves output");
    if(argc==1){std::cout<<"MIXED_ASSETS_PASS checks="<<checks<<" local_fixtures=0\n";return 0;}
    std::ifstream manifest(argv[1]);require(bool(manifest),"open fixture manifest");
    std::string language,path;unsigned label,frames=0;LARGE_INTEGER freq{},before{},after{};QueryPerformanceFrequency(&freq);
    std::uint64_t maximum=0;
    while(manifest>>language>>label>>std::quoted(path)){
        require(compiled_mixed_frame_info(language.c_str(),label,0,info),"valid info");
        require(info.native_width==1024 && info.native_height==512 && info.target_width==2048 && info.target_height==1024,"dimensions");
        std::ifstream f(path,std::ios::binary);require(bool(f),"fixture open");
        f.read(reinterpret_cast<char*>(source.argb.data()),1024*512*4);require(f.gcount()==1024*512*4,"fixture size");
        require(reference_fingerprint(source)==info.reference,"canonical reference fingerprint");
        LabelImageRequest request{label,0,0,source,2048,1024};Image restored;
        QueryPerformanceCounter(&before);
        require(render_compiled_mixed(request,language.c_str(),restored),"render plate");
        QueryPerformanceCounter(&after);maximum=std::max(maximum,static_cast<std::uint64_t>((after.QuadPart-before.QuadPart)*1000000/freq.QuadPart));
        require(restored.width==2048 && restored.height==1024 && restored.argb.size()==2048*1024,"output shape");
        unsigned clear=label==42?70:68;bool unchanged=true;
        for(unsigned y=clear*2;y<1024;++y)for(unsigned x=0;x<2048;++x){
            if(restored.argb[y*2048+x]!=NativeBitmapTest::bilinear_pixel(source,x,y))unchanged=false;
        }
        require(unchanged,"every panel pixel below title matches independent bilinear/native edge reference");
        auto saved=restored.argb;source.argb[1000]^=1;
        require(!render_compiled_mixed(request,language.c_str(),restored),"mutated reference rejected");
        require(restored.argb==saved,"mutated input preserves result");source.argb[1000]^=1;
        auto bad=request;bad.target_width=1024;require(!render_compiled_mixed(bad,language.c_str(),restored),"wrong target rejected");
        ++frames;
    }
    require(frames==16,"sixteen local originals");
    std::cout<<"MIXED_ASSETS_PASS checks="<<checks<<" local_fixtures="<<frames<<" maximum_generator_us="<<maximum<<'\n';return 0;
}catch(const std::exception&e){std::cerr<<"MIXED_ASSETS_FAIL "<<e.what()<<'\n';return 1;}}
