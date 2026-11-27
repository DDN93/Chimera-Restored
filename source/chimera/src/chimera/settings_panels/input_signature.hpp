// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace Chimera::SettingsPanels {
    inline bool hud_visible_slot(const unsigned char *code,std::size_t size,std::uint32_t &slot) noexcept {
        unsigned matches=0;
        for(std::size_t i=0;i+10<=size;++i)if(!std::memcmp(code+i,"\x8a\x00\x8b\x0d",4) &&
            code[i+8]==0x88 && code[i+9]==0x01){std::memcpy(&slot,code+i+4,4);++matches;}
        return matches==1 && slot!=0;
    }
    inline bool controls_update_offset(const unsigned char *code,std::size_t size,std::uint32_t table,std::size_t &offset) noexcept {
        unsigned matches=0;
        for(std::size_t j=0;j+28<=size;++j) {
            if(code[j]!=0xa1 || std::memcmp(code+j+5,"\x83\xec\x78\x53\x55\x56\x57\xb9\x0d\0\0\0\xbe",13) ||
               std::memcmp(code+j+22,"\x8d\x7c\x24\x54\xf3\xa5",6))continue;
            std::uint32_t found=0;std::memcpy(&found,code+j+18,4);
            if(found!=table || !table)continue;
            offset=j;++matches;
        }
        return matches==1;
    }
    inline bool player_input_slot(const unsigned char *code,std::size_t size,std::uint32_t &slot) noexcept {
        unsigned matches=0;
        for(std::size_t j=0;j+14<=size;++j)if(code[j]==0x8b && code[j+1]==0x15 &&
            !std::memcmp(code+j+6,"\x84\xc9\x0f\x94\xc1\x88\x4a\x11",8)) {
            std::memcpy(&slot,code+j+2,4);++matches;
        }
        return matches==1 && slot!=0;
    }
}
