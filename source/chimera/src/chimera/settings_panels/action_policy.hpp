// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <cmath>
#include <optional>
#include <string_view>
namespace Chimera::SettingsPanels {
    // Native deathless mode allows zero health without setting the death flag.
    inline bool living_unit(float vitality,bool dead) noexcept {
        return !dead && std::isfinite(vitality) && vitality>=0;
    }
    // No runtime table may be traversed between the load hook and a completed tick.
    struct WorldLifecycle {
        static constexpr std::uint64_t dispatch_timeout_ms=5000;
        bool ready=true,requested=false;
        unsigned generation=0;
        std::optional<std::uint64_t> dispatched_at;
        bool request() noexcept {if(!ready || requested)return false;requested=true;ready=false;return true;}
        void dispatch_returned(std::uint64_t now) noexcept {
            if(requested) dispatched_at=now;
        }
        void cancel_request() noexcept {requested=false;ready=true;dispatched_at.reset();}
        void loading() noexcept {ready=false;requested=false;dispatched_at.reset();++generation;}
        // Only a valid completed game tick may release the input gate. Once
        // loading() fires, its normal first-tick barrier takes priority.
        bool tick_complete(std::uint64_t now) noexcept {
            if(!requested){ready=true;return false;}
            if(!dispatched_at || now<*dispatched_at || now-*dispatched_at<dispatch_timeout_ms)return false;
            cancel_request();
            return true;
        }
    };
    inline bool valid_table(bool present,unsigned element_size,unsigned expected,unsigned size,unsigned count,unsigned maximum,unsigned limit) noexcept {
        return present && element_size==expected && maximum>0 && maximum<=limit && size<=maximum && count<=size;
    }
    inline bool powerup_kind(unsigned type) noexcept {return type>=1 && type<=5;}
    inline bool spawnable_vehicle(std::string_view path,bool warthog_only) noexcept {
        const auto slash=path.find_last_of('\\');const auto name=path.substr(slash==path.npos?0:slash+1);
        if(name=="warthog" || name=="warthog_mp" || name=="rwarthog")return true;
        return !warthog_only && (name=="ghost" || name=="banshee" || name=="scorpion" || name=="wraith");
    }
    inline constexpr std::uint32_t camo_mask=(1U<<4)|(1U<<5);
    inline void disable_camo(std::uint32_t &flags,float &amount,float &super_amount,std::uint16_t &timer) noexcept {
        flags&=~camo_mask;amount=super_amount=0;timer=0;
    }
}
