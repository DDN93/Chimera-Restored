// SPDX-License-Identifier: GPL-3.0-only
    bool spartan_damage(ObjectID &target,TagID &effect,float &multiplier,PlayerID &player,ObjectID &source) {
        DamageTimer timing;
        if(spartan_config.mode==SpartanMode::Original || !gameplay_cheats_available() || !std::isfinite(multiplier) || multiplier<0)return true;
        const auto *local=local_player();
        if(!local || local->object_id.is_null())return true;
        const bool to_player=target==local->object_id;
        const bool from_player=player==get_client_player_id() || source==local->object_id;
        for(auto &p:pending_impacts)if(p.target==target && p.type==OBJECT_TYPE_BIPED){trace_impact("damage_hook_superseded",target);p={};}
        // Ambient collisions/NPC damage need no tag read, policy resolution or
        // diagnostics formatting. Still cancel pending melee attribution first.
        if(!to_player && !from_player) {
            for(auto &p:pending_impacts)if(p.target==target && p.type==OBJECT_TYPE_VEHICLE && !p.confirmed_lethal)p.lethal_credit=false;
            ++damage_ambient_skipped;return true;
        }
        ++damage_category_reads;
        const auto *tag=checked_spartan_tag(effect,TAG_CLASS_DAMAGE_EFFECT);
        std::uint16_t category=0;
        if(!tag || !copy_memory(tag->data+damage_category_offset,&category,sizeof(category)))return true;
        if(auto *victim=ObjectTable::get_object_table().get_dynamic_object(target);victim && victim->object.type!=OBJECT_TYPE_BIPED) {
            if(category==6 && from_player && victim->object.type==OBJECT_TYPE_VEHICLE)vehicle_melee_credit.record(target.whole_id);
            static unsigned count=0;
            if((category==6 || from_player) && count++<128)log("SPARTAN_MOBILE_DAMAGE type="+std::to_string(victim->object.type)+" category="+std::to_string(category)+" player="+std::to_string(from_player)+" multiplier="+std::to_string(multiplier));
        }
        const auto effective=runtime_spartan();
        if(spartan_push_enabled(effective))observe_melee(target,category,from_player,multiplier);
        float factor=spartan_damage_factor(effective,category,to_player,from_player);
        const auto *victim=ObjectTable::get_object_table().get_dynamic_object(target);
        const auto *actor=local_unit();
        const bool eligible=victim && actor && std::isfinite(victim->object.body_vitality) && victim->object.body_vitality>0 &&
            victim->object.parent_object_index.is_null() &&
            (victim->object.type==OBJECT_TYPE_VEHICLE || (victim->object.type==OBJECT_TYPE_BIPED &&
            impact_enemy(actor->object.owner_team_index,victim->object.owner_team_index)));
        if(multiplier>0 && lethal_melee(effective,category,from_player,to_player,eligible)) {
            // Very high native melee damage; deliberately keep material, seat,
            // immunity and scripted protections. Never force vitality to zero.
            factor=10000.0F;
            log("SPARTAN_LETHAL_MELEE object="+std::to_string(target.whole_id)+" native_damage_only=1");
        }
        if(factor!=1 && std::isfinite(multiplier*factor)) {
            multiplier=std::min(multiplier*factor,1000000.0F);
            if(spartan_damage_logs++<32)log("SPARTAN_DAMAGE category="+std::to_string(category)+" factor="+std::to_string(factor)+" target_player="+(to_player?"1":"0"));
        }
        return true;
    }
