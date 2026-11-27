// SPDX-License-Identifier: GPL-3.0-only
// Synthetic maps/archives only. RAR stored blocks follow the published format;
// no proprietary map, archiver or RAR compression implementation is required.
#include "../source/chimera/src/map_downloader/fallback/payload.hpp"
#include "../source/chimera/src/map_downloader/fallback/diagnostics.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <zlib.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
using namespace ChimeraFallback;
void require(bool value,const char *reason) { if(!value)throw std::runtime_error(reason); }
void put(Bytes &b,std::size_t p,unsigned v,unsigned n=4) { for(unsigned i=0;i<n;++i)b.at(p+i)=v>>(8*i); }
void integer(Bytes &b,unsigned v,unsigned n=4) { auto p=b.size();b.resize(p+n);put(b,p,v,n); }
void append(Bytes &b,const Bytes &data) { b.insert(b.end(),data.begin(),data.end()); }
void vint(Bytes &b,std::uint64_t v) { while(v>=128) { b.push_back((v&127)|128);v>>=7; }b.push_back(v); }
void text(Bytes &b,const std::string &s) { b.insert(b.end(),s.begin(),s.end()); }
void write(const fs::path &p,const Bytes &b) { std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());require(bool(f),"fixture write"); }
Bytes read(const fs::path &p) { std::ifstream f(p,std::ios::binary);return Bytes(std::istreambuf_iterator<char>(f),{}); }
unsigned checksum(const Bytes &b) { return crc32(0,b.data(),b.size()); }
Bytes map_fixture() {
    Bytes b(0x2000);for(unsigned i=0x1800;i<b.size();++i)b[i]=(i*131+(i>>8)*97)%251;
    for(auto [p,v]:std::vector<std::pair<unsigned,unsigned>>{{0,0x68656164},{4,0x261},{8,0x2000},{0x10,0x800},{0x14,0x1000},{0x7fc,0x666f6f74},{0x800,0x40440040},{0x80c,1},{0x814,0x1900},{0x820,0x100},{0x824,0x74616773},{0x840,0x73636e72},{0x854,0x40440100},{0xea4,1},{0xea8,0x40440700},{0xf00,0x1800},{0xf04,0x100}})put(b,p,v);
    std::memcpy(b.data()+0x20,"Test_Map",8);put(b,0x60,1,2);return b;
}
struct Member { std::string name;Bytes data;unsigned type=0100000; };
Bytes rar4(const std::vector<Member> &members,unsigned bad_crc=0) {
    Bytes out={'R','a','r','!',0x1a,7,0};
    auto block=[&](const Bytes &body) { integer(out,checksum(body)&65535,2);append(out,body); };
    Bytes main={0x73,0,0,13,0,0,0,0,0,0,0};block(main);
    for(const auto &m:members) {
        Bytes h={0x74};integer(h,0x8000,2);integer(h,32+m.name.size(),2);
        integer(h,m.data.size());integer(h,m.data.size());h.push_back(3);
        integer(h,bad_crc==2?0:checksum(m.data)^(bad_crc?1:0));integer(h,0);h.push_back(20);h.push_back(0x30);
        integer(h,m.name.size(),2);integer(h,m.type|0644);text(h,m.name);block(h);append(out,m.data);
    }
    block(Bytes{0x7b,0,0,7,0});return out;
}
Bytes rar5(const std::vector<Member> &members,unsigned bad_crc=0) {
    Bytes out={'R','a','r','!',0x1a,7,1,0};
    auto block=[&](const Bytes &body) { Bytes h;vint(h,body.size());append(h,body);integer(out,checksum(h));append(out,h); };
    block(Bytes{1,0,0});
    for(const auto &m:members) {
        Bytes h={2,2};vint(h,m.data.size());vint(h,4|(m.type==0040000?1:0));vint(h,m.data.size());vint(h,m.type==0040000?0x10:0x20);
        integer(h,bad_crc==2?0:checksum(m.data)^(bad_crc?1:0));vint(h,0);vint(h,0);vint(h,m.name.size());text(h,m.name);
        block(h);append(out,m.data);
    }
    block(Bytes{5,0,0});return out;
}
void sevenzip(const fs::path &path,const std::vector<Member> &members) {
    auto *a=archive_write_new();require(a,"writer allocated");
    struct Owner { archive *a;~Owner(){archive_write_free(a);} } owner{a};
    require(archive_write_set_format_7zip(a)==ARCHIVE_OK,"7z writer enabled");
    require(archive_write_open_filename(a,path.string().c_str())==ARCHIVE_OK,"7z fixture open");
    for(const auto &m:members) {
        auto *entry=archive_entry_new();archive_entry_set_pathname(entry,m.name.c_str());
        archive_entry_set_filetype(entry,m.type);archive_entry_set_perm(entry,0644);archive_entry_set_size(entry,m.data.size());
        if(m.type==0120000)archive_entry_set_symlink(entry,"../outside");
        auto status=archive_write_header(a,entry);archive_entry_free(entry);require(status==ARCHIVE_OK,"7z fixture header");
        if(m.type==0100000)require(archive_write_data(a,m.data.data(),m.data.size())==static_cast<la_ssize_t>(m.data.size()),"7z fixture data");
    }
    require(archive_write_close(a)==ARCHIVE_OK,"7z fixture close");
}
int main(int argc,char **argv) {
    unsigned passed=0;
    try {
        require(argc==2,"provide fresh workspace test directory");fs::path root=argv[1];require(fs::create_directory(root),"test directory must be new");
        auto map=map_fixture();
        for(const auto &format:{"rar4","rar5","7z"}) {
            auto test=[&](const std::string &name,std::vector<Member> members,bool success,Limits limits=Limits{},unsigned bad_crc=0,bool cancel=false) {
                auto id=std::string(format)+"_"+name;auto input=root/(id+".archive"),output=root/(id+".map");
                if(std::string(format)=="7z") {
                    sevenzip(input,members);
                    if(bad_crc) { auto b=read(input);b.at(35)^=1;write(input,b); }
                } else write(input,std::string(format)=="rar4"?rar4(members,bad_crc):rar5(members,bad_crc));
                bool okay=false;std::string reason;unsigned checks=0;
                try { prepare_payload(input,output,"test_map","halom",limits,[&]{return cancel && ++checks>3;});okay=true; }
                catch(const std::exception &e) { reason=e.what(); }
                if(okay!=success)throw std::runtime_error(id+": "+reason);
                require(success?read(output)==map:!fs::exists(output),"validated content/failed-output cleanup");
                ++passed;std::cout<<"PASS "<<id<<(reason.empty()?"":" : "+diagnostic_line(reason))<<'\n';
            };
            test("valid",{{"maps/TEST_MAP.MAP",map},{"readme.txt",Bytes{'O','K'}}},true);
            test("directory",{{"maps/",{},0040000},{"maps/TEST_MAP.MAP",map}},true);
            test("traversal_ignored",{{"test_map.map",map},{"../outside.txt",Bytes{'x'}}},false);
            test("absolute_ignored",{{"test_map.map",map},{"/outside.txt",Bytes{'x'}}},false);
            test("ads_ignored",{{"test_map.map",map},{"readme.txt:evil",Bytes{'x'}}},false);
            test("reserved_ignored",{{"test_map.map",map},{"AUX.txt",Bytes{'x'}}},false);
            test("duplicate",{{"test_map.map",map},{"other/TEST_MAP.MAP",map}},false);
            test("wrong_filename",{{"other.map",map}},false);
            auto wrong=map;wrong[0x20]='x';test("wrong_internal_name",{{"test_map.map",wrong}},false);
            test("crc_corruption",{{"test_map.map",map}},false,{},true);
            if(std::string(format)!="7z")test("zero_crc_corruption",{{"test_map.map",map}},false,{},2);
            Limits small;small.max_map_bytes=4096;test("member_limit",{{"test_map.map",map}},false,small);
            Limits one;one.max_entries=1;test("entry_limit",{{"test_map.map",map},{"readme.txt",Bytes{'x'}}},false,one);
            test("cancel",{{"test_map.map",map}},false,{},false,true);
            if(std::string(format)!="rar5")test("symlink",{{"test_map.map",map},{"link",Bytes{'x'},0120000}},false);
            if(std::string(format)=="7z") { Limits ratio;ratio.max_ratio=1;test("ratio_limit",{{"test_map.map",map}},false,ratio); }
        }
        require(diagnostic_url("https://user:secret@host/a.map?token=secret#fragment")=="https://host/a.map?{redacted}","URL secrets redacted");
        require(diagnostic_url("https://download1.mediafire.com/"+std::string(120,'x')+"/id/map.zip")=="https://download1.mediafire.com/{redacted}/id/map.zip","opaque path tokens redacted");
        require(diagnostic_line("x\nforged\rlog")=="x forged log","log injection stripped");
        require(diagnostic_line(std::string(10000,'x')).size()==4096,"log lines bounded");
        std::cout<<"PASS archive security: "<<passed<<" native payload cases + 4 log privacy checks\n";return 0;
    } catch(const std::exception &e) { std::cerr<<"FAIL after "<<passed<<": "<<e.what()<<'\n';return 1; }
}
