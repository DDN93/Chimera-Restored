// SPDX-License-Identifier: GPL-3.0-only
#include "placeholders.hpp"
#include "compiled.hpp"
#include "image.hpp"
#include "runtime.hpp"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <iterator>
using namespace Chimera::MainMenuLabels;
unsigned checks=0;void require(bool ok,const char *s){++checks;if(!ok)throw std::runtime_error(s);}
int main(int argc,char**argv){try{
    CompiledFrameInfo info;require(!compiled_placeholder_label(47),"lower ID");require(!compiled_placeholder_label(60),"upper ID");
    require(!compiled_placeholder_frame_info("xx",48,0,info),"unknown locale");require(!compiled_placeholder_frame_info("it",48,1,info),"extra frame");
    if(argc==1){std::cout<<"PLACEHOLDER_PASS checks="<<checks<<" fixtures=0\n";return 0;}
    const std::filesystem::path dir=argv[1];
    for(unsigned label=48;label<60;++label){
        Image native{128,128,std::vector<std::uint32_t>(128*128)};
        std::ifstream f(dir/(std::to_string(label)+"-native.argb"),std::ios::binary);require(bool(f),"local ARGB fixture");
        f.read(reinterpret_cast<char*>(native.argb.data()),128*128*4);require(f.gcount()==128*128*4,"fixture size");
        std::ifstream dxt(dir/(std::to_string(label)+"-native.dxt"),std::ios::binary);require(bool(dxt),"local DXT1 fixture");
        std::vector<unsigned char> data((std::istreambuf_iterator<char>(dxt)),{});Image decoded;
        require(decode_texture(0x31545844,data.data(),data.size(),128*2,128,128,decoded),"canonical DXT1 decode");
        require(decoded.argb==native.argb,"independent PNG and native decoder agree");
        require(compiled_placeholder_frame_info("it",label,0,info),"metadata");require(info.reference==reference_fingerprint(native),"native fingerprint");
        LabelImageRequest req{label,0,0,native,512,512};Image output;
        require(render_compiled_placeholder(req,"it",output),"own artwork decode");require(output.width==512&&output.height==512,"target");
        bool opaque=true,ink=false;for(auto pixel:output.argb){opaque=opaque&&(pixel>>24)==255;ink=ink||((pixel&0xFFFFFF)>0);}
        require(opaque&&ink,"opaque black plate and visible white letters");
        auto before=output.argb;native.argb[3]^=1;require(!render_compiled_placeholder(req,"it",output),"altered input rejected");require(before==output.argb,"output unchanged");native.argb[3]^=1;
        for(auto lang:{"de","en","es","fr","it","jp","kr","tw"}){require(compiled_placeholder_frame_info(lang,label,0,info),"eight locale metadata");require(info.reference==reference_fingerprint(native),"same verified native reference");}
    }
    std::cout<<"PLACEHOLDER_PASS checks="<<checks<<" fixtures=12\n";return 0;
}catch(const std::exception&e){std::cerr<<"PLACEHOLDER_FAIL "<<e.what()<<'\n';return 1;}}
