// SPDX-License-Identifier: GPL-3.0-only
#include "compiled.hpp"
#include "image.hpp"
#include "runtime.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <sstream>
#include <vector>

using namespace Chimera::MainMenuLabels;
static unsigned checks=0;
static void check(bool okay,const char *message){++checks;if(!okay){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
static std::vector<unsigned char> read(const std::filesystem::path &p){std::ifstream f(p,std::ios::binary);return{std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char **argv) {
    Image native{256,64,std::vector<std::uint32_t>(256*64)},output{1,1,{0x12345678}};
    LabelImageRequest req{0,0,0,native,1024,256};
    check(!render_compiled_label(req,"en",output),"unknown native artwork remains native");
    check(output.width==1 && output.height==1 && output.argb[0]==0x12345678,"failure preserves destination");
    check(!render_compiled_label(req,nullptr,output),"null language rejected");
    check(!render_compiled_label(req,"unknown",output),"unknown language rejected");
    req.label=compiled_label_count();check(!render_compiled_label(req,"en",output),"invalid label rejected");req.label=0;
    req.frame=2;check(!render_compiled_label(req,"en",output),"invalid state rejected");req.frame=0;
    req.target_width=512;check(!render_compiled_label(req,"en",output),"invalid target width rejected");req.target_width=1024;
    req.target_height=128;check(!render_compiled_label(req,"en",output),"invalid target height rejected");req.target_height=256;
    native.width=255;check(!reference_fingerprint(native),"invalid reference geometry rejected");native.width=256;
    native.argb.resize(1);check(!reference_fingerprint(native),"truncated reference rejected");
    check(compiled_label_count()==60,"all60 reviewed bitmap paths registered");
    check(!compiled_frame_has_words(45,0) && !compiled_frame_has_words(45,4) && compiled_frame_has_words(45,1),"icon-only atlas frames remain native");
    check(!compiled_label(compiled_label_count()),"invalid descriptor rejected");
    CompiledFrameInfo info;
    check(!compiled_frame_info(nullptr,0,0,info),"null metadata language rejected");
    check(compiled_frame_info("en",41,1,info) && info.native_width==512 && info.target_width==2048,"second blue header is a distinct caption");
    check(compiled_frame_info("en",7,0,info) && info.target_width==info.native_width*4,"variable title dimensions");
    if(argc==4 && std::string(argv[1])=="--expanded") {
        std::ifstream manifest(argv[2]);check(bool(manifest),"local expanded fixture manifest");
        const std::filesystem::path authored=argv[3];
        std::string line;unsigned frames=0;
        std::cout<<"asset,median_us,p99_us,max_us\n";
        while(std::getline(manifest,line)) {
            std::istringstream row(line);std::string lang,encoded,path,tag;unsigned label,frame,w,h,format,pitch;
            check(bool(row>>lang>>label>>frame>>w>>h>>format>>pitch>>encoded>>path>>tag),"canonical fixture row");
            if(label>=42)continue;
            const auto *descriptor=compiled_label(label);check(descriptor && tag==descriptor->path,"exact bitmap path descriptor");
            check(compiled_frame_info(lang.c_str(),label,frame,info),"all localized frame descriptors available");
            check(info.native_width==w && info.native_height==h,"native descriptor shape");
            const auto raw=read(path);check(raw.size()==static_cast<std::size_t>(w)*h*4,"canonical reference shape");
            native={w,h,std::vector<std::uint32_t>(static_cast<std::size_t>(w)*h)};
            std::memcpy(native.argb.data(),raw.data(),raw.size());
            const auto *last=std::strrchr(descriptor->path,'\\');
            const auto stem=lang+"-"+(last?last+1:descriptor->path)+"-"+std::to_string(frame);
            const auto expected=read(authored/(stem+"-gdi.argb"));
            check(expected.size()==static_cast<std::size_t>(info.target_width)*info.target_height*4,"authored output shape");
            LabelImageRequest expanded_req{label,frame,0,native,info.target_width,info.target_height};
            std::vector<double> times;
            for(unsigned i=0;i<7;i++) {
                Image result;const auto begin=std::chrono::steady_clock::now();
                const auto okay=render_compiled_label(expanded_req,lang.c_str(),result);
                const auto end=std::chrono::steady_clock::now();
                check(okay && result.width==info.target_width && result.height==info.target_height,"expanded compiled image ready");
                check(std::equal(expected.begin(),expected.end(),reinterpret_cast<const unsigned char *>(result.argb.data())),"expanded image byte-exact own vector");
                times.push_back(std::chrono::duration<double,std::micro>(end-begin).count());
            }
            std::sort(times.begin(),times.end());
            std::cout<<stem<<','<<times[3]<<','<<times.back()<<','<<times.back()<<'\n';
            native.argb[native.argb.size()/2]^=1;
            check(!render_compiled_label(expanded_req,lang.c_str(),output),"altered expanded artwork rejected");
            check(output.width==1 && output.height==1 && output.argb[0]==0x12345678,"expanded fallback preserves output");
            ++frames;
        }
        check(frames==424,"all424 pure authored outputs tested");
        std::cerr<<"COMPILED_EXPANDED_PASS frames="<<frames<<" checks="<<checks<<'\n';return 0;
    }
    if(argc!=3){std::cout<<"COMPILED_SELFTEST_PASS checks="<<checks<<'\n';return 0;}
    const std::filesystem::path fixtures=argv[1],authored=argv[2];
    constexpr const char *languages[]={"de","en","es","fr","it","jp","kr","tw"};
    constexpr const char *labels[]={"menu_load_campaign","menu_multiplayer","menu_profile","menu_settings","menu_credits","menu_quit"};
    std::cout<<"asset,median_us,p99_us,max_us\n";
    unsigned frames=0;
    for(const auto *lang:languages)for(unsigned label=0;label<6;label++)for(unsigned frame=0;frame<2;frame++) {
        const auto stem=std::string(lang)+"-"+labels[label]+"-"+std::to_string(frame);
        const auto compressed=read(fixtures/(stem+".dxt3")),expected=read(authored/(stem+"-gdi.argb"));
        check(decode_explicit_alpha(0x32545844,compressed.data(),compressed.size(),1024,256,64,native),"decode original reference");
        req.label=label; req.frame=frame;
        std::vector<double> times;
        for(unsigned i=0;i<21;i++) {
            Image result;
            const auto begin=std::chrono::steady_clock::now();
            const bool success=render_compiled_label(req,lang,result);
            const auto end=std::chrono::steady_clock::now();
            check(success && result.width==1024 && result.height==256 && result.argb.size()*4==expected.size(),"compiled image ready");
            check(std::equal(expected.begin(),expected.end(),reinterpret_cast<const unsigned char *>(result.argb.data())),"compiled image exact vector output");
            times.push_back(std::chrono::duration<double,std::micro>(end-begin).count());
        }
        std::sort(times.begin(),times.end());
        std::cout<<stem<<','<<times[10]<<','<<times[20]<<','<<times.back()<<'\n';
        native.argb[0]^=1;
        check(!render_compiled_label(req,lang,output),"altered native artwork rejected");
        check(output.width==1 && output.argb[0]==0x12345678,"native mismatch preserves output");
        ++frames;
    }
    std::cerr<<"COMPILED_FIXTURES_PASS frames="<<frames<<" checks="<<checks<<'\n';
}
