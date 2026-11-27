// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace Chimera::TextCalibration {
    struct MemoryRegion { std::uintptr_t begin=0,end=0; bool readable=false; };
    // Positive mappings may be reused ONLY within one synchronous outer UI
    // dispatch. No mapping or failed lookup survives that dispatch. Live widget
    // fields, tag IDs and hierarchy consistency are still checked by the caller.
    // Outside a dispatch every request goes to the supplied query function.
    template<std::size_t Capacity=64> class ValidationCache {
        std::array<MemoryRegion,Capacity> regions{};
        std::size_t count=0,replace=0,depth=0;
    public:
        void clear() noexcept { count=replace=0; }
        void enter() noexcept { if(!depth++) clear(); }
        void leave() noexcept { if(depth && !--depth) clear(); }
        template<class Query> bool check(std::uintptr_t p,std::size_t bytes,Query query) noexcept {
            if(!p || !bytes || bytes>std::numeric_limits<std::uintptr_t>::max()-p) return false;
            const auto end=p+bytes;
            while(p<end) {
                MemoryRegion region{};
                if(depth) for(std::size_t i=count;i>0;--i) {
                    if(regions[i-1].begin<=p && p<regions[i-1].end) { region=regions[i-1]; break; }
                }
                if(!region.end) {
                    region=query(p);
                    if(!region.readable || region.begin>p || region.end<=p) return false;
                    if(depth) {
                        if(count<Capacity) regions[count++]=region;
                        else { regions[replace]=region; replace=(replace+1)%Capacity; }
                    }
                }
                p=region.end;
            }
            return true;
        }
    };
}
