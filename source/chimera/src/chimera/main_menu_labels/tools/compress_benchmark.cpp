// SPDX-License-Identifier: GPL-3.0-only
// Local authored-vector asset compressor/benchmark. Never reads a game process.
#include <zstd.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

int main(int argc,char **argv) {
    namespace fs=std::filesystem;
    if(argc!=3)return 2;
    const fs::path input=argv[1],output=argv[2];
    fs::create_directories(output);
    std::vector<fs::path> paths;
    for(const auto &p:fs::directory_iterator(input)) {
        const auto name=p.path().filename().string();
        if(p.is_regular_file() && name.ends_with("-gdi.argb"))paths.push_back(p.path());
    }
    std::sort(paths.begin(),paths.end());
    if(paths.size()!=96 && paths.size()!=424){std::cerr<<"Expected96 or424 authored frames; got"<<paths.size()<<'\n';return 3;}
    std::cout<<"name,raw_bytes,compressed_bytes,median_us,p99_us,max_us\n";
    for(const auto &p:paths) {
        std::ifstream in(p,std::ios::binary);
        std::vector<unsigned char> raw((std::istreambuf_iterator<char>(in)),{});
        if(raw.empty() || raw.size()>16*1024*1024 || raw.size()%4)return 4;
        std::vector<unsigned char> compressed(ZSTD_compressBound(raw.size()));
        const auto size=ZSTD_compress(compressed.data(),compressed.size(),raw.data(),raw.size(),19);
        if(ZSTD_isError(size))return 5;
        compressed.resize(size);
        std::ofstream out(output/(p.stem().string()+".zst"),std::ios::binary);
        out.write(reinterpret_cast<const char *>(compressed.data()),compressed.size());
        if(!out)return 6;
        std::vector<unsigned char> decoded(raw.size());
        std::vector<double> times;
        for(unsigned i=0;i<101;i++) {
            const auto start=std::chrono::steady_clock::now();
            const auto got=ZSTD_decompress(decoded.data(),decoded.size(),compressed.data(),compressed.size());
            const auto end=std::chrono::steady_clock::now();
            if(got!=raw.size() || decoded!=raw)return 7;
            times.push_back(std::chrono::duration<double,std::micro>(end-start).count());
        }
        std::sort(times.begin(),times.end());
        std::cout<<p.filename().string()<<','<<raw.size()<<','<<compressed.size()<<','<<times[50]<<','<<times[99]<<','<<times.back()<<'\n';
    }
}
