// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/settings_panels/custom_content.hpp"
#include "../source/chimera/src/chimera/settings_panels/custom_content_text.hpp"
#include "../source/chimera/src/chimera/settings_panels/custom_content_layout.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <set>
using namespace Chimera::CustomContent;
namespace {
unsigned checks=0;
void check(bool value,const char *reason){++checks;if(!value)throw std::runtime_error(reason);}
void put(std::array<unsigned char,2048> &h,unsigned pos,std::uint32_t n){for(unsigned i=0;i<4;++i)h[pos+i]=(n>>(8*i))&255;}
std::array<unsigned char,2048> header(std::string code="test",std::uint32_t engine=0x261) {
    std::array<unsigned char,2048> h{};put(h,0,0x68656164);put(h,4,engine);put(h,8,2049);put(h,16,2048);put(h,20,1);
    std::copy(code.begin(),code.end(),h.begin()+32);put(h,2044,0x666f6f74);return h;
}
struct Files {
    std::filesystem::path base;std::vector<std::filesystem::path> owned;
    explicit Files(const std::filesystem::path &parent) {
        base=parent/("fixture-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if(!std::filesystem::is_directory(parent)||!std::filesystem::create_directory(base))throw std::runtime_error("explicit fixture parent required");
        owned.push_back(base);
    }
    std::filesystem::path directory(const char *name){auto p=base/name;std::filesystem::create_directory(p);owned.push_back(p);return p;}
    void map(const std::filesystem::path &p,const std::array<unsigned char,2048> &h) {
        std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char *>(h.data()),h.size());f.put(0);
        if(!f)throw std::runtime_error("fixture write failed");
        owned.push_back(p);
    }
    ~Files(){for(auto i=owned.rbegin();i!=owned.rend();++i){std::error_code ec;std::filesystem::remove(*i,ec);}}
};
}
int main(int argc,char **argv) {
 try {
    check(argc==2,"pass an existing explicit fixture directory");
    check(valid_code("a10")&&valid_code("ABC-1_test"),"valid map codes");
    for(const auto *s:{"","../map","a/b","a\\b","a.map","a b","a;quit","é"})check(!valid_code(s),"reject unsafe map code");
    check(!valid_code(std::string(32,'a'))&&valid_code(std::string(31,'a')),"map-name bound");
    check(lower_code("AbC_MAP.MAP")=="abc_map.map","ASCII normalization");
    std::string reason;Level out;auto h=header();
    check(inspect_header(h,"TeSt",2049,out,reason)&&out.code=="test"&&!out.verified_stock,"header valid/unknown/default");
    for(auto engine:{0x7U,0x261U,0x861a0007U,0x861a0261U})check(inspect_header(header("test",engine),"test",2049,out,reason),"engine type supported");
    for(auto engine:{0x5U,0x6U,0xDU,0x1A86U,0x861a0006U})check(!inspect_header(header("test",engine),"test",2049,out,reason),"wrong engine rejected");
    h=header();h[0]=0;check(!inspect_header(h,"test",2049,out,reason),"bad head");
    h=header();h[2044]=0;check(!inspect_header(h,"test",2049,out,reason),"bad foot");
    h=header();h[96]=1;check(!inspect_header(h,"test",2049,out,reason),"MP excluded");
    h[96]=2;check(!inspect_header(h,"test",2049,out,reason),"UI excluded");
    h=header();std::fill(h.begin()+32,h.begin()+64,'a');check(!inspect_header(h,"test",2049,out,reason),"missing internal NUL");
    check(!inspect_header(header("other"),"test",2049,out,reason),"internal filename mismatch");
    h=header();put(h,16,2047);check(!inspect_header(h,"test",2049,out,reason),"offset before header");
    h=header();put(h,20,2);check(!inspect_header(h,"test",2049,out,reason),"tag range outside logical map");
    check(!inspect_header(header(),"test",2048,out,reason),"truncated uncompressed map");
    h=header("test",0x861a0261);put(h,8,8192);check(inspect_header(h,"test",2049,out,reason),"compressed physical/logical sizes differ");
    check(!verified_stock_header("a10",0)&&!verified_stock_header("other",1),"stock identity not guessed from filename");
    std::vector<Definition> groups;
    const std::string catalog=R"({"schema_version":1,"groups":[{"id":"Story","title":"A story","kind":"campaign","missions":[{"code":"second","title":"Start here"},{"code":"first","title":"Then here"}]},{"id":"waves","title":"Arena","kind":"firefight","missions":[{"code":"arena","title":"Waves"}]}]})";
    check(parse_catalog(catalog,groups,reason)&&groups.size()==2,"valid catalog");
    check(groups[0].id=="story"&&groups[0].missions[0].code=="second"&&groups[0].missions[1].code=="first","explicit order, not alphabetic");
    check(groups[1].kind==Kind::Firefight,"FF only from catalog");
    for(const auto *input:{"", "[]", "{}", "{\"schema_version\":2,\"groups\":[]}",
        "{\"schema_version\":1,\"schema_version\":1,\"groups\":[]}",
        "{\"schema_version\":1,\"groups\":[],\"execute\":\"quit\"}",
        "{\"schema_version\":1,\"groups\":[{\"id\":\"HALO-ORIGINAL\",\"title\":\"X\",\"kind\":\"campaign\",\"missions\":[{\"code\":\"x\",\"title\":\"x\"}]}]}"})
        check(!parse_catalog(input,groups,reason)&&groups.empty(),"malformed catalog rejected transactionally");
    auto malformed=catalog;malformed.replace(malformed.find("firefight"),9,"multiplayer");
    check(!parse_catalog(malformed,groups,reason),"no unsupported type guessing");
    malformed=catalog;malformed.replace(malformed.find("arena\",\"title"),5,"first");
    check(!parse_catalog(malformed,groups,reason),"same mission in two groups rejected");
    malformed=catalog;malformed.replace(malformed.find("second"),6,"../bad");
    check(!parse_catalog(malformed,groups,reason),"catalog cannot inject paths");
    check(!parse_catalog(std::string(max_catalog_bytes+1,' '),groups,reason),"catalog byte budget");
    check(!parse_catalog(std::string(100,'[')+"0"+std::string(100,']'),groups,reason),"nested JSON bounded");
    Files files(argv[1]);auto primary=files.directory("primary"),download=files.directory("download");
    files.map(primary/"first.MAP",header("first"));files.map(primary/"arena.map",header("arena"));
    files.map(primary/"unknown.map",header("unknown"));files.map(primary/"mismatch.map",header("not_match"));
    h=header("ui");h[96]=2;files.map(primary/"ui.map",h);
    h=header("multi");h[96]=1;files.map(primary/"multi.map",h);
    h=header("first");put(h,100,123);files.map(download/"first.map",h);
    auto scan_result=scan({primary,download},catalog,true);
    check(scan_result.catalog_valid&&scan_result.levels.size()==4,"scan installed + missing catalog missions");
    const auto lookup=[&](std::string_view code)->const Level&{auto i=std::find_if(scan_result.levels.begin(),scan_result.levels.end(),[&](const auto &l){return l.code==code;});check(i!=scan_result.levels.end(),"expected row");return *i;};
    check(!lookup("second").available&&lookup("second").mission_order==0,"missing first stays missing");
    check(lookup("first").path==primary/"first.MAP"&&lookup("first").mission_order==1,"primary directory and uppercase extension");
    check(lookup("arena").kind==Kind::Firefight&&lookup("unknown").kind==Kind::Other,"known FF versus unknown SP");
    check(!scan_result.diagnostics.empty(),"mismatch logged");
    check(revalidate(lookup("first"),reason),"unchanged selected map revalidates");
    {std::fstream f(primary/"first.MAP",std::ios::binary|std::ios::in|std::ios::out);f.seekp(100);f.put(7);}
    check(!revalidate(lookup("first"),reason),"changed map rejected before load");
    check(!revalidate(lookup("second"),reason),"missing mission cannot load");
    auto shadow_primary=files.directory("shadow-primary"),shadow_download=files.directory("shadow-download");
    h=header("shadow_mp");h[96]=1;files.map(shadow_primary/"shadow_mp.map",h);
    files.map(shadow_download/"shadow_mp.map",header("shadow_mp"));
    h=header("shadow_ui");h[96]=2;files.map(shadow_primary/"shadow_ui.map",h);
    files.map(shadow_download/"shadow_ui.map",header("shadow_ui"));
    h=header("shadow_bad");h[0]=0;files.map(shadow_primary/"shadow_bad.map",h);
    files.map(shadow_download/"shadow_bad.map",header("shadow_bad"));
    files.map(shadow_primary/"shadow_name.map",header("wrong_name"));
    files.map(shadow_download/"shadow_name.map",header("shadow_name"));
    files.map(shadow_download/"fallback.map",header("fallback"));
    auto shadow=scan({shadow_primary,shadow_download},{},false);
    check(shadow.levels.size()==1&&shadow.levels[0].code=="fallback","MP/UI/invalid/name-mismatch primary all shadow fallback SP");
    check(revalidate(shadow.levels[0],reason,{shadow_primary,shadow_download}),"engine fallback source initially matches selection");
    h=header("fallback");h[96]=1;files.map(shadow_primary/"fallback.map",h);
    check(!revalidate(shadow.levels[0],reason,{shadow_primary,shadow_download})&&reason.find("shadows")!=std::string::npos,
          "new primary rejected between list and dispatch instead of loading a different scenario");
    const std::string blocked_catalog=R"({"schema_version":1,"groups":[{"id":"story","title":"Story","kind":"campaign","missions":[{"code":"shadow_mp","title":"Blocked mission"}]}]})";
    shadow=scan({shadow_primary,shadow_download},blocked_catalog,true);
    check(shadow.levels.size()==1&&!shadow.levels[0].available,"catalog cannot make shadowed fallback available");
    scan_result=scan({primary},"invalid",true);check(!scan_result.catalog_valid&&scan_result.levels.size()==3,"bad optional catalog leaves valid SP discoverable");
    check(std::all_of(scan_result.levels.begin(),scan_result.levels.end(),[](const auto &l){return l.kind==Kind::Other;}),"unknown maps not promoted by heuristic");
    using namespace Chimera::SettingsPanels::ContentText;
    for(auto language:{"en","it","de","es","fr","jp","kr","tw"})for(unsigned k=0;k<Count;++k)
        check(get(static_cast<Key>(k),language)[0]!=0,"localized content labels nonempty");
    for(auto language:{"en","it","de","es","fr","jp","kr","tw"})for(auto key:{Refresh,Back,Previous,Next,Load,Confirm})
        check(std::string(get(key,language))==get(key,"en"),"principal commands remain in English across eight languages");
    for(bool compact:{false,true}) {
        namespace UI=Chimera::SettingsPanels::MapManagerUI;
        const auto height=UI::minimum_height(compact);
        const auto layout=Chimera::SettingsPanels::content_layout(height);
        check(layout.list_top+(layout.rows-1)*UI::row_pitch+UI::row_height<layout.load_top,"rows never cover the load button");
        check(layout.load_top+18<=layout.code_top&&layout.code_top+16<=layout.font_top,"content rows do not overlap");
        check(layout.font_top+18+UI::content_offset(UI::View::Local)<=height-40,"compact/full controls do not cover footer");
        check(layout.rows<=UI::maximum_rows&&layout.rows>=1,"row action IDs fit reserved range");
    }
    std::cout<<"PASS "<<checks<<" checks: headers/catalog/discovery/load revalidation/eight-language labels\n";
    return 0;
 }catch(const std::exception &e){std::cerr<<"FAIL after "<<checks<<" checks: "<<e.what()<<"\n";return 1;}
}
