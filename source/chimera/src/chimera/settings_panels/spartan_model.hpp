// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
namespace Chimera::SettingsPanels {
    enum class SpartanMode { Original, Books, Custom };
    struct OvershieldConfig {
        bool enabled=false;
        bool speed_on=false,melee_on=false,incoming_on=false,jump_on=false,push_on=false;
        float speed=1.2F,melee=1.5F,incoming=.8F,jump=1.05F,push_amount=1;
        bool melee_push=false,launch_on_kill=false,launch_always=false,instant_kill=false;
        bool operator==(const OvershieldConfig &) const=default;
    };
    struct SpartanConfig {
        SpartanMode mode=SpartanMode::Original;
        float speed=1,melee=1,incoming=1,jump=1;
        bool melee_push=false;
        float push_amount=1;
        bool launch_on_kill=false,launch_always=false,instant_kill=false;
        OvershieldConfig overshield{};
        bool shield_melee=false;
        bool operator==(const SpartanConfig &) const=default;
    };
    inline constexpr float spartan_jump_max=1.30F;
    enum class SpartanField { Speed, Melee, Incoming, Jump, Push };
    struct SpartanSlider {
        int action;
        SpartanField field;
        bool overshield;
        float low,high,step;
    };
    // Shared by drawing, pointer routing and runtime application. Retain the
    // existing melee/push and overshield IDs; new IDs replace Base +/- buttons.
    inline constexpr std::array<SpartanSlider,10> spartan_sliders{{
        {651,SpartanField::Speed,false,.8F,1.5F,.05F},
        {615,SpartanField::Melee,false,1,3,.1F},
        {652,SpartanField::Incoming,false,.5F,1,.05F},
        {653,SpartanField::Jump,false,1,spartan_jump_max,.01F},
        {614,SpartanField::Push,false,1,2,.05F},
        {630,SpartanField::Speed,true,.8F,1.5F,.05F},
        {631,SpartanField::Melee,true,1,3,.1F},
        {632,SpartanField::Incoming,true,.5F,1,.05F},
        {633,SpartanField::Jump,true,1,spartan_jump_max,.01F},
        {634,SpartanField::Push,true,1,2,.05F}
    }};
    constexpr const SpartanSlider *spartan_slider(int action) noexcept {
        for(const auto &slider:spartan_sliders)if(slider.action==action)return &slider;
        return nullptr;
    }
    inline float &spartan_slider_field(SpartanConfig &c,const SpartanSlider &slider) noexcept {
        auto &o=c.overshield;
        switch(slider.field) {
            case SpartanField::Speed:return slider.overshield?o.speed:c.speed;
            case SpartanField::Melee:return slider.overshield?o.melee:c.melee;
            case SpartanField::Incoming:return slider.overshield?o.incoming:c.incoming;
            case SpartanField::Jump:return slider.overshield?o.jump:c.jump;
            default:return slider.overshield?o.push_amount:c.push_amount;
        }
    }
    inline float spartan_slider_value(const SpartanSlider &slider,float fraction) noexcept {
        if(fraction<=0)return slider.low;
        if(fraction>=1)return slider.high;
        const float steps=std::round((slider.high-slider.low)/slider.step);
        const float tick=std::round(fraction*steps);
        if(tick<=0)return slider.low;
        if(tick>=steps)return slider.high;
        return std::clamp(slider.low+tick*slider.step,slider.low,slider.high);
    }
    inline SpartanConfig books_spartan() noexcept {SpartanConfig c{SpartanMode::Books,1.2F,1.5F,.8F,1.05F,true,1,true,false,false};c.shield_melee=true;return c;}
    inline SpartanConfig custom_spartan(SpartanConfig c=books_spartan()) noexcept {c.mode=SpartanMode::Custom;return c;}
    inline bool spartan_push_enabled(const SpartanConfig &c) noexcept {
        return c.mode!=SpartanMode::Original && (c.melee_push || c.launch_on_kill || c.launch_always);
    }
    inline SpartanConfig toggle_spartan_push(SpartanConfig c) noexcept {if(c.mode!=SpartanMode::Original){c.melee_push=!c.melee_push;c.mode=SpartanMode::Custom;}return c;}
    inline bool overshield_active(const SpartanConfig &c,bool campaign,bool alive,float shield) noexcept {
        return campaign && alive && c.mode==SpartanMode::Custom && c.overshield.enabled && std::isfinite(shield) && shield>1;
    }
    // Additive choices, strongest numeric value. Never multiply saved scalars
    // together or mutate the base on pickup, loss, death or checkpoint reload.
    inline SpartanConfig effective_spartan(SpartanConfig c,bool active) noexcept {
        if(active && c.mode==SpartanMode::Custom && c.overshield.enabled) {
            const auto &o=c.overshield;
            if(o.speed_on)c.speed=std::max(c.speed,o.speed);
            if(o.melee_on)c.melee=std::max(c.melee,o.melee);
            if(o.incoming_on)c.incoming=std::min(c.incoming,o.incoming);
            if(o.jump_on)c.jump=std::max(c.jump,o.jump);
            if(o.push_on)c.push_amount=std::max(c.push_amount,o.push_amount);
            c.melee_push|=o.melee_push;c.launch_on_kill|=o.launch_on_kill;
            c.launch_always|=o.launch_always;c.instant_kill|=o.instant_kill;
        }
        return c;
    }
    constexpr float spartan_jump_impulse(float baseline, const SpartanConfig &effective, bool super_jump) noexcept {
        return super_jump ? baseline : baseline * effective.jump;
    }
    enum class PushResponse { None, Gentle, Launch };
    inline PushResponse push_response(bool gentle,bool on_kill,bool always,bool lethal) noexcept {
        return always || (on_kill && lethal)?PushResponse::Launch:gentle?PushResponse::Gentle:PushResponse::None;
    }
    // Native damage is still applied: no direct vitality writes or bypass of
    // immunity/material/collision flags. Only eligible player melee can use it.
    inline bool lethal_melee(const SpartanConfig &c,unsigned category,bool source,bool target,bool eligible) noexcept {
        return c.mode!=SpartanMode::Original && c.instant_kill && category==6 && source && !target && eligible;
    }
    // HEK acceleration scale is an inverse inertia proxy, not mass in kg.
    // Only standard hostile Covenant/Flood teams: no neutral/human/sentinel allies.
    inline bool impact_enemy(int player_team,int target_team) noexcept {
        return (player_team==1 || player_team==2) && (target_team==3 || target_team==4);
    }
    // Player::speed is already a scalar, not a native movement speed.
    // Never derive a new baseline from a serialized checkpoint value.
    struct SpartanSpeedState {
        unsigned player=~0U;
        bool pending=true;
        void invalidate() noexcept {pending=true;player=~0U;}
        bool apply(float &value,const SpartanConfig &config,unsigned id) noexcept {
            if(config.mode==SpartanMode::Original && !pending && player==id)return false;
            const float desired=config.mode==SpartanMode::Original?1.0F:config.speed;
            if(!std::isfinite(desired) || desired<.8F || desired>1.5F)return false;
            const bool changed=value!=desired;
            value=desired;player=id;pending=false;return changed;
        }
    };
    struct SpartanSpeedLease {
        unsigned player=~0U;
        float original=1.0F,applied=1.0F;
        bool apply(float &value,float desired,unsigned id) noexcept {
            if(!std::isfinite(value) || !std::isfinite(desired) || desired<.8F || desired>1.5F)return false;
            if(player!=id || value!=applied)original=value;
            player=id;
            applied=desired;
            const bool changed=value!=desired;
            value=desired;
            return changed;
        }
        bool restore(float &value,unsigned id) noexcept {
            if(player!=id || value!=applied || value==original)return false;
            value=original;
            return true;
        }
    };
    struct VehicleMeleeCredit {
        std::array<unsigned,32> targets{};unsigned count=0;bool active=false,overflow=false;
        void begin() noexcept {count=0;overflow=false;active=true;}
        void record(unsigned id) noexcept {
            if(!active)return;
            if(count<targets.size())targets[count++]=id;else overflow=true;
        }
        bool permits(unsigned id) const noexcept {
            if(overflow)return false;
            for(unsigned i=0;i<count;++i)if(targets[i]==id)return false;
            return true;
        }
    };
    // HEK damage_effect, independently checked against loaded stock melee tags.
    inline bool vehicle_melee_effect(std::array<std::byte,0x2A0> &effect) noexcept {
        std::uint16_t category=0;std::memcpy(&category,effect.data()+0x1C6,2);
        if(category!=6)return false;
        // Only the three metal materials gain a response; retain flags/damage.
        for(auto offset:{0x214,0x218,0x21C}) {
            float scale=0;std::memcpy(&scale,effect.data()+offset,4);
            if(!std::isfinite(scale) || scale<0 || scale>100)return false;
        }
        for(auto offset:{0x214,0x218,0x21C}) {
            float scale=0;std::memcpy(&scale,effect.data()+offset,4);
            if(scale==0){scale=1;std::memcpy(effect.data()+offset,&scale,4);}
        }
        return true;
    }
    struct MeleeImpulse {float horizontal=0,vertical=0;};
    inline MeleeImpulse melee_impulse(float response,float amount=1) noexcept {
        if(!std::isfinite(response) || response<=0 || !std::isfinite(amount) || amount<1.0F || amount>2)return {};
        const float ratio=std::clamp(response/.7F,0.0F,1.2F);
        const float scale=ratio*ratio*amount;
        return {.065F*scale,.028F*scale};
    }
    // Mobile props/vehicles: independent envelope; 2x gives a noticeable launch.
    inline MeleeImpulse mobile_melee_impulse(float response,float amount) noexcept {
        if(!std::isfinite(response) || response<=0 || !std::isfinite(amount) || amount<1.0F || amount>2)return {};
        const float scale=std::clamp(std::sqrt(response/.3F),.25F,1.5F)*amount*amount;
        return {.08F*scale,.075F*scale};
    }
    inline MeleeImpulse vehicle_push_impulse(float response,float amount,bool hulk,bool lethal) noexcept {
        auto impulse=mobile_melee_impulse(response,amount);
        // Books/balanced: an intact vehicle jolts horizontally, without lift.
        if(!hulk && !lethal){impulse.horizontal*=.18F;impulse.vertical=0;}
        return impulse;
    }
    // A heavy wreck's contact solver absorbs much of the 1x launch. This
    // envelope is only for confirmed lethal vehicle hits, never gentle/Hulk.
    inline MeleeImpulse lethal_vehicle_impulse(float response,float amount) noexcept {
        auto impulse=mobile_melee_impulse(response,amount);
        if(impulse.vertical>0 && response<=.1F) {
            const float mass_scale=std::min(std::sqrt(response/.05F),1.2F);
            impulse.horizontal=std::max(impulse.horizontal,.07F*mass_scale);
            impulse.vertical=std::max(impulse.vertical,.075F*mass_scale);
        }
        return impulse;
    }
    // Limit only our added horizontal delta. Never rescale the native velocity
    // vector (that used to reduce its sideways component at the speed cap).
    inline void add_horizontal_impulse(float ux,float uy,float impulse,float cap,float &vx,float &vy) noexcept {
        const double along=double(vx)*ux+double(vy)*uy;
        const double room=std::max(0.0,double(cap)*cap-double(vx)*vx-double(vy)*vy);
        const float extra=std::min(impulse,float(std::max(0.0,-along+std::sqrt(along*along+room))));
        vx+=ux*extra;vy+=uy*extra;
    }
    inline bool mobile_impact_velocity(float dx,float dy,MeleeImpulse impulse,float &vx,float &vy,float &vz) noexcept {
        const float length=std::hypot(dx,dy),before=std::hypot(vx,vy);
        if(!std::isfinite(length) || length<.001F || !std::isfinite(before) || !std::isfinite(vz) ||
           before>.5F || std::abs(vz)>.4F || !std::isfinite(impulse.horizontal) ||
           !std::isfinite(impulse.vertical) || impulse.horizontal<=0 || impulse.vertical<0)return false;
        add_horizontal_impulse(dx/length,dy/length,impulse.horizontal,.5F,vx,vy);
        if(impulse.vertical>0)vz=std::min(.4F,std::max(0.0F,vz)+impulse.vertical);
        return true;
    }
    inline bool impact_velocity(float dx,float dy,MeleeImpulse impulse,float &vx,float &vy,float &vz) noexcept {
        const float length=std::hypot(dx,dy),before=std::hypot(vx,vy);
        if(!std::isfinite(length) || length<.001F || !std::isfinite(before) || !std::isfinite(vz) ||
           before>.12F || std::abs(vz)>.06F || !std::isfinite(impulse.horizontal) ||
           !std::isfinite(impulse.vertical) || impulse.horizontal<=0 || impulse.vertical<0)return false;
        add_horizontal_impulse(dx/length,dy/length,impulse.horizontal,.12F,vx,vy);
        if(impulse.vertical>0)vz=std::min(.06F,std::max(0.0F,vz)+impulse.vertical);
        return true;
    }
    inline bool valid_spartan_values(float speed,float melee,float incoming,float jump,float push) noexcept {
        return std::isfinite(speed) && speed>=.8F && speed<=1.5F &&
            std::isfinite(melee) && melee>=1 && melee<=3 &&
            std::isfinite(incoming) && incoming>=.5F && incoming<=1 &&
            std::isfinite(jump) && jump>=1 && jump<=spartan_jump_max &&
            std::isfinite(push) && push>=1.0F && push<=2;
    }
    inline bool valid_spartan(const SpartanConfig &c) noexcept {
        const auto &o=c.overshield;
        return valid_spartan_values(c.speed,c.melee,c.incoming,c.jump,c.push_amount) &&
            valid_spartan_values(o.speed,o.melee,o.incoming,o.jump,o.push_amount);
    }
    // HEK damage category: preserve falling, vehicle crush and script/none.
    inline float spartan_damage_factor(const SpartanConfig &c,unsigned category,bool player_target,bool player_source) noexcept {
        if(c.mode==SpartanMode::Original || !valid_spartan(c))return 1;
        if(player_target && ((category>=2 && category<=8) || (category>=10 && category<=12)))return c.incoming;
        if(!player_target && player_source && category==6)return c.melee;
        return 1;
    }
}
