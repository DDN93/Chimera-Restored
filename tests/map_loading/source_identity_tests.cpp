// SPDX-License-Identifier: GPL-3.0-only
#include "../../source/chimera/src/chimera/map_loading/source_identity.hpp"
#include "../../source/chimera/src/chimera/map_loading/map_loading.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
    unsigned checks=0;
    void require(bool condition,const char *what) {
        ++checks;
        if(!condition)throw std::runtime_error(what);
    }
    void write_header(const std::filesystem::path &path,const std::array<unsigned char,2048> &header) {
        std::ofstream file(path,std::ios::binary|std::ios::trunc);
        file.write(reinterpret_cast<const char *>(header.data()),header.size());
        if(!file)throw std::runtime_error("fixture write failed");
    }
}

int main(int argc,char **argv) {
    namespace fs=std::filesystem;
    using namespace Chimera::MapSourceIdentity;
    try {
        require(cache_key(nullptr).front()=='\0',"null map name");
        require(cache_key("").back()=='\0',"empty map name");
        require(std::strcmp(cache_key("B30").data(),"b30")==0,"case folding");
        require(std::strcmp(cache_key("custom_map-1").data(),"custom_map-1")==0,"ASCII punctuation retained");
        const std::string maximum(31,'A');
        const auto maximum_key=cache_key(maximum.c_str());
        require(maximum_key.back()=='\0',"31-character name terminated");
        require(std::strlen(maximum_key.data())==31,"31-character name length");
        require(std::all_of(maximum_key.begin(),maximum_key.end()-1,[](char c){return c=='a';}),"31-character name lowercase");
        require(cache_key(std::string(64,'B').c_str()).back()=='\0',"oversized caller remains bounded");

        require(reusable(true,2048,2048,true),"unchanged source reused");
        require(!reusable(false,2048,2048,true),"different source with equal size/mtime refused");
        require(!reusable(true,2048,2049,true),"changed size with equal mtime refused");
        require(!reusable(true,2048,2048,false),"changed mtime refused");
        require(!reusable(false,2048,2049,false),"all source properties changed");

        std::array<unsigned char,2048> raw{};
        raw[0]=0x68;raw[1]=0x65;raw[2]=0x61;raw[3]=0x64;
        raw[4]=0x61;raw[5]=0x02;raw[6]=0x1a;raw[7]=0x86;
        const auto compressed_hash=header_fingerprint(raw.data(),raw.size());
        require(compressed_hash!=0,"original header identity present");
        require(header_fingerprint(raw.data(),raw.size())==compressed_hash,"header fingerprint stable");
        require(header_fingerprint(nullptr,2048)==0,"null header refused");
        require(header_fingerprint(raw.data(),2047)==0,"short header refused");
        auto decompressed=raw;decompressed[6]=0;decompressed[7]=0;
        require(header_fingerprint(decompressed.data(),decompressed.size())!=compressed_hash,"original compressed header differs from rewritten temporary header");
        auto edited=raw;edited.back()^=1;
        require(header_fingerprint(edited.data(),edited.size())!=compressed_hash,"last header byte participates");
        Chimera::CachedMapSource invalid;
        require(!invalid.identity_valid && !invalid.is_current,"default present identity fails closed");

        if(argc!=2)throw std::runtime_error("expected dedicated fixture directory argument");
        const auto fixture=fs::absolute(argv[1]);
        require(fs::create_directory(fixture),"new dedicated fixture directory");
        const auto primary=fixture/"primary.map";
        const auto download=fixture/"download.map";
        const auto alias=fixture/".."/fixture.filename()/"primary.map";
        write_header(primary,raw);write_header(download,raw);
        const auto stamp=fs::last_write_time(download);
        fs::last_write_time(primary,stamp);
        require(fs::file_size(primary)==fs::file_size(download),"duplicate fixture equal sizes");
        require(fs::last_write_time(primary)==fs::last_write_time(download),"duplicate fixture equal timestamps");
        require(!fs::equivalent(primary,download),"same bytes and mtime are distinct source files");
        require(!reusable(fs::equivalent(primary,download),fs::file_size(primary),fs::file_size(download),
                          fs::last_write_time(primary)==fs::last_write_time(download)),"primary shadowing download refused");
        require(primary!=alias,"equivalent paths have distinct spellings");
        require(fs::equivalent(primary,alias),"same physical file through another path recognized");
        require(reusable(fs::equivalent(primary,alias),fs::file_size(primary),fs::file_size(alias),
                         fs::last_write_time(primary)==fs::last_write_time(alias)),"equivalent file may be reused");
        fs::last_write_time(primary,stamp+std::chrono::seconds(2));
        require(!reusable(fs::equivalent(primary,alias),2048,2048,fs::last_write_time(primary)==stamp),"cached timestamp change refused on same file");
        {
            std::ofstream out(primary,std::ios::binary|std::ios::app);out.put('x');
        }
        fs::last_write_time(primary,stamp);
        require(!reusable(fs::equivalent(primary,alias),2048,fs::file_size(primary),fs::last_write_time(primary)==stamp),"size change refused even when timestamp restored");
        require(fs::remove(primary),"remove primary fixture");
        require(fs::remove(download),"remove download fixture");
        require(fs::remove(fixture),"remove empty fixture directory");
        std::cout<<"PASS "<<checks<<" source identity checks\n";
        return 0;
    }
    catch(const std::exception &e) {
        std::cerr<<"FAIL after "<<checks<<" checks: "<<e.what()<<"\n";
        return 1;
    }
}
