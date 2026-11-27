// SPDX-License-Identifier: GPL-3.0-only
// Links the actual Chimera config/ini.cpp; only the message box is stubbed.
#include "../source/chimera/src/chimera/config/ini.hpp"
#include "../source/chimera/src/chimera/output/error_box.hpp"
#include <windows.h>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace Chimera {
    void show_error_box(const char *header,const char *text,const std::optional<bool> &,const std::optional<bool> &) noexcept {
        std::cerr<<"EXPECTED_ERROR_BOX "<<header<<": "<<text<<"\n";
    }
}
namespace {
    unsigned count=0;
    void check(bool value,const char *message) {++count;if(!value)throw std::runtime_error(message);}
    std::string get(const std::string &text,const char *key) {
        std::istringstream stream(text);Chimera::Ini ini(stream);auto value=ini.get_value_string(key);
        check(value.has_value(),"Expected key missing");return *value;
    }
}
int main(int argc,char **argv) {
    if(argc==2) {
        const std::string mode=argv[1];
        if(mode=="invalid-font-utf8") {get("[font_override]\nsmall_font_family=\xc0\xaf\n","font_override.small_font_family");return 90;}
        if(mode=="invalid-other-utf8") {get("[halo]\npath=\xc0\xaf\n","halo.path");return 91;}
        if(mode=="second-line-bom") {get(";first\n\xef\xbb\xbf[font_override]\nsmall_font_family=Arial\n","font_override.small_font_family");return 92;}
        return 2;
    }
    try {
        const std::string japanese=reinterpret_cast<const char *>(u8"游ゴシック");
        const std::string korean=reinterpret_cast<const char *>(u8"맑은 고딕");
        const std::string chinese=reinterpret_cast<const char *>(u8"微軟正黑體");
        for(const char *category:{"system","large","small","smaller","ticker","console"}) {
            const auto key=std::string(category)+"_font_family";
            for(const auto &family:{japanese,korean,chinese,std::string("Interstate-Bold")}) {
                const auto text=std::string("\xef\xbb\xbf[font_override]\r\n")+key+"="+family+"\r\n";
                const auto full=std::string("font_override.")+key;
                check(get(text,full.c_str())==family,"Actual parser changed UTF-8 font bytes");
            }
        }
        check(get("[font_override]\nsmall_font_family=Arial\n","font_override.small_font_family")=="Arial","No-BOM font changed");
        check(get("\xef\xbb\xbf; comment\n[font_override]\nlarge_font_family=Arial\n","font_override.large_font_family")=="Arial","BOM before first comment not stripped");
        check(get("\xef\xbb\xbf[FONT_OVERRIDE]\nSMALL_FONT_FAMILY="+japanese+"\n","FONT_OVERRIDE.SMALL_FONT_FAMILY")==japanese,"Family detection failed uppercase key");
        check(get("[font_override]\n small_font_family ="+japanese+"\n","font_override. small_font_family ")==japanese,"Family conversion failed whitespace accepted by category parser");
        check(get("\xef\xbb\xbf[halo]\npath=My Games/Halo CE\n","halo.path")=="My Games/Halo CE","Unrelated ASCII/BOM section changed");
        if(GetACP()==1252) {
            check(get("[halo]\npath=caf\xc3\xa9\n","halo.path")=="caf\xe9","Unrelated Windows-1252 conversion changed");
        } else if(GetACP()==CP_UTF8) {
            check(get("[halo]\npath="+japanese+"\n","halo.path")==japanese,"Existing UTF-8 ACP branch changed");
        }
        std::cout<<"PASS actual legacy INI parser: "<<count<<" assertions; ACP="<<GetACP()<<"; font UTF-8/BOM path only\n";
        return 0;
    }catch(const std::exception &e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
