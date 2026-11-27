// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "spartan_model.hpp"
#include <string_view>
namespace Chimera::SettingsPanels {
// Applied only by the ground-generator contact fallback, never globally by
// spartan_damage_factor or by editing the shared weapon/material damage tags.
inline constexpr float ground_shield_melee_scale=.70F;
inline bool shield_melee_allowed(const SpartanConfig &c,bool campaign,bool local,bool on_foot) noexcept {
    return campaign && local && on_foot && c.mode!=SpartanMode::Original && c.shield_melee && valid_spartan(c);
}
inline bool field_generator_path(std::string_view path) noexcept {
    return path=="scenery\\c_field_generator\\c_field_generator";
}
inline bool shield_needs_contact(float before,float after) noexcept {
    return std::isfinite(before) && std::isfinite(after) && before>0 && after>=before;
}
// No vitality writes, new damage magnitude, or generic scenery damage. Native
// shield effects/recharge remain authoritative. The weapon's damage is retained.
inline bool shield_melee_effect(std::array<std::byte,0x2A0> &effect) noexcept {
    std::uint16_t category=0;std::uint32_t flags=0;float material=0;
    std::memcpy(&category,effect.data()+0x1C6,2);
    std::memcpy(&flags,effect.data()+0x1C8,4);
    std::memcpy(&material,effect.data()+0x240,4); // jackal energy shield (16)
    if(category!=6 || (flags&(1U<<9)) || !std::isfinite(material) || material<=0)return false;
    for(auto offset:{0x1D0,0x1D4,0x1D8}) {
        float value=0;std::memcpy(&value,effect.data()+offset,4);
        if(!std::isfinite(value) || value<0)return false;
    }
    flags|=1U<<6; // only hurts shields; never damage the base/body
    std::memcpy(effect.data()+0x1C8,&flags,4);
    std::memset(effect.data()+0x1F4,0,12); // no added acceleration / Hulk
    return true;
}
}
