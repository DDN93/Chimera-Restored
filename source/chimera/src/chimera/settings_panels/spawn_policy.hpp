// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <cstdint>
#include <cmath>
namespace Chimera::SettingsPanels {
    enum class SpawnKind : unsigned {Vehicle,Weapon,Powerup};
    inline constexpr unsigned spawn_limit(SpawnKind kind) noexcept {
        return kind==SpawnKind::Vehicle?12:kind==SpawnKind::Weapon?32:12;
    }
    // Deliberately counts, never deletes. Full salted IDs plus definitions reject
    // recycled slots. Keep receipts through checkpoint reloads; reset on map unload.
    struct SpawnReceipt {std::uint32_t id=~0U,tag=~0U;SpawnKind kind=SpawnKind::Vehicle;};
    struct SpawnLedger {
        std::array<SpawnReceipt,56> objects{};
        template<typename Exists> void prune(Exists exists) {
            for(auto &r:objects)if(r.id!=~0U && !exists(r))r={};
        }
        unsigned count(SpawnKind kind) const noexcept {
            unsigned n=0;for(const auto &r:objects)n+=r.id!=~0U && r.kind==kind;return n;
        }
        bool remember(std::uint32_t id,std::uint32_t tag,SpawnKind kind) noexcept {
            if(id==~0U || tag==~0U || count(kind)>=spawn_limit(kind))return false;
            for(auto &r:objects)if(r.id==~0U){r={id,tag,kind};return true;}
            return false;
        }
    };
    inline bool spawn_headroom(unsigned count,unsigned maximum) noexcept {
        // Leave capacity for AI, projectiles and scripted objects. This is a
        // conservative panel policy, not a claim about the engine's hard limit.
        return maximum>=256 && count<maximum-256;
    }
    inline bool spawn_near(float dx,float dy,float dz,float radius) noexcept {
        return std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz) &&
            dx*dx+dy*dy+dz*dz<radius*radius;
    }
    inline constexpr unsigned spawn_interval_ticks=3;
}
