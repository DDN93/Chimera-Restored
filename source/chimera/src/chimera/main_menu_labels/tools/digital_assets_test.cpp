// SPDX-License-Identifier: GPL-3.0-only
#include "digital.hpp"
#include "compiled.hpp"
#include "runtime.hpp"
#include "image.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace Chimera::MainMenuLabels;
static unsigned checks;
static void check(bool yes,const char *message) {++checks;if(!yes){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
static std::vector<unsigned char> read(const std::filesystem::path &path) {
    std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};
}
int main(int argc,char **argv) {
    CompiledFrameInfo info;
    check(compiled_digital_label(47) && !compiled_digital_label(48),"stable digital descriptor");
    check(compiled_digital_frame_info("en",47,0,info) && info.native_width==512 && info.target_width==1024,"fixed source geometry");
    check(!compiled_digital_frame_info(nullptr,47,0,info) && !compiled_digital_frame_info("en",47,1,info),"invalid metadata queries");
    check(compiled_label(47) && compiled_frame_has_words(47,0) && !compiled_frame_has_words(47,1),"main catalog routes digital descriptor");
    Image native{512,128,std::vector<std::uint32_t>(512*128)},output{1,1,{0x12345678}};
    LabelImageRequest request{47,0,0,native,1024,256};
    check(!render_compiled_digital(request,"en",output) && output.width==1 && output.argb[0]==0x12345678,"unknown bitmap stays native");
    if(argc!=3){std::cout<<"DIGITAL_SELFTEST_PASS checks="<<checks<<'\n';return 0;}
    const std::filesystem::path local=argv[1],authored=argv[2];
    constexpr const char *languages[]={"de","en","es","fr","it","jp","kr","tw"};
    for(const auto *language:languages) {
        const auto raw=read(local/(std::string(language)+"-reference.argb"));
        const auto expected=read(authored/(std::string(language)+"-digital.argb"));
        check(raw.size()==512*128*4 && expected.size()==1024*256*4,"local/native and own shapes");
        std::memcpy(native.argb.data(),raw.data(),raw.size());
        check(compiled_digital_frame_info(language,47,0,info) && info.reference==reference_fingerprint(native),"exact original compatibility reference");
        Image result;
        check(render_compiled_digital(request,language,result) && result.argb.size()*4==expected.size(),"known digital artwork ready");
        Image routed;check(render_compiled_label(request,language,routed) && routed.argb==result.argb,"main catalog routes exact digital pixels");
        check(std::equal(expected.begin(),expected.end(),reinterpret_cast<const unsigned char *>(result.argb.data())),"own digital pixels byte-exact");
        for(const auto pixel:result.argb)check(((pixel>>24)&255)==(pixel&255) && ((pixel>>16)&255)==(pixel&255) && ((pixel>>8)&255)==(pixel&255),"A8Y8-compatible antialias channels");
        native.argb[0]^=1;
        check(!render_compiled_digital(request,language,output) && output.width==1 && output.argb[0]==0x12345678,"custom bitmap mismatch preserves destination");
    }
    std::cout<<"DIGITAL_FIXTURES_PASS frames=8 checks="<<checks<<'\n';
}
