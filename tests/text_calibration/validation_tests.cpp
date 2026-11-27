// SPDX-License-Identifier: GPL-3.0-only
#include "validation_cache.hpp"
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#endif
using namespace Chimera::TextCalibration;
static unsigned checks=0;
void check(bool value,const char *reason) { ++checks;if(!value)throw std::runtime_error(reason); }
int main() {
  try {
    ValidationCache<2> cache;
    unsigned queries=0;bool mapped=true;
    auto query=[&](std::uintptr_t p) noexcept {
        ++queries;
        if(!mapped || p<0x1000 || p>=0x4000 || (p>=0x2000 && p<0x3000))return MemoryRegion{};
        return p<0x2000?MemoryRegion{0x1000,0x2000,true}:MemoryRegion{0x3000,0x4000,true};
    };
    check(!cache.check(0,1,query),"null rejected");
    check(!cache.check(0x1000,0,query),"empty rejected");
    check(!cache.check(UINTPTR_MAX,2,query),"wrapping range rejected");
    check(queries==0,"invalid ranges never queried");
    check(cache.check(0x1000,64,query),"outside pass reads mapping");
    check(cache.check(0x1000,64,query) && queries==2,"outside pass never caches");
    cache.enter();
    check(cache.check(0x1100,64,query),"first dispatch lookup");
    auto before=queries;
    check(cache.check(0x1200,64,query) && queries==before,"same region reused inside dispatch");
    check(!cache.check(0x1fff,2,query),"range crossing inaccessible page rejected");
    cache.enter();
    check(cache.check(0x1400,64,query),"nested dispatch retains validation pass");
    before=queries;cache.leave();
    check(cache.check(0x1500,64,query) && queries==before,"nested return keeps outer pass");
    cache.leave();mapped=false;
    check(!cache.check(0x1500,64,query),"mapping change after dispatch observed");
    cache.enter();
    check(!cache.check(0x1000,64,query),"new dispatch never trusts previous mapping");
    mapped=true;
    check(cache.check(0x1000,64,query),"failed queries are not cached");
    cache.clear();before=queries;
    check(cache.check(0x1000,64,query) && queries==before+1,"map invalidation clears positives");
    cache.leave();
    ValidationCache<2> small;small.enter();
    auto many=[](std::uintptr_t p) noexcept { return MemoryRegion{p&~std::uintptr_t(4095),(p&~std::uintptr_t(4095))+4096,true}; };
    for(unsigned i=1;i<50;++i)check(small.check(i*4096,16,many),"bounded cache saturation still validates");
    small.leave();
#ifdef _WIN32
    SYSTEM_INFO si{};GetSystemInfo(&si);
    auto *memory=VirtualAlloc(nullptr,si.dwPageSize*2,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    check(memory!=nullptr,"native allocation");
    ValidationCache<> native;
    auto win_query=[](std::uintptr_t p) noexcept {
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQuery(reinterpret_cast<void*>(p),&info,sizeof(info)) || info.State!=MEM_COMMIT || (info.Protect&(PAGE_NOACCESS|PAGE_GUARD)) || !info.Protect)return MemoryRegion{};
        auto begin=reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        return MemoryRegion{begin,begin+info.RegionSize,true};
    };
    auto address=reinterpret_cast<std::uintptr_t>(memory);native.enter();
    check(native.check(address,si.dwPageSize*2,win_query),"native committed pages");
    native.leave();DWORD previous=0;
    check(VirtualProtect(static_cast<char*>(memory)+si.dwPageSize,si.dwPageSize,PAGE_NOACCESS,&previous)!=0,"native protection change");
    native.enter();
    check(native.check(address,16,win_query),"readable first page retained");
    check(!native.check(address,si.dwPageSize*2,win_query),"protected second page rejected after pass invalidation");
    native.leave();VirtualFree(memory,0,MEM_RELEASE);
#endif
    std::cout<<"PASS validation cache: "<<checks<<" assertions, dispatch lifetime and native page protection\n";
    return 0;
  } catch(const std::exception &e) { std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<'\n';return 1; }
}
