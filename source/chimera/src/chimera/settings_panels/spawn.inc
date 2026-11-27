// SPDX-License-Identifier: GPL-3.0-only
// Included after local_unit/copy_memory. Batches stop when gameplay cheats become unavailable.
struct SpawnItem {TagID tag;std::string name;};
SpawnLedger spawn_ledger;
std::vector<SpawnItem> spawn_batch;
SpawnKind spawn_kind=SpawnKind::Vehicle;
Point3D spawn_origin{};
float spawn_heading=0;
unsigned spawn_generation=0,spawn_index=0,spawn_created=0,spawn_skipped=0,spawn_delay=0;
ULONGLONG spawn_last_request=0;
bool spawn_requested=false;
void spawn_cancel() {spawn_batch.clear();spawn_delay=0;}
void spawn_forget() {spawn_cancel();spawn_ledger={};spawn_requested=false;}
bool spawn_busy() {return !spawn_batch.empty();}
void spawn_prune() {
    auto &table=ObjectTable::get_object_table();
    spawn_ledger.prune([&](const SpawnReceipt &r){
        ObjectID id;id.whole_id=r.id;const auto *o=table.get_dynamic_object(id);
        return o && o->definition_index.whole_id==r.tag;
    });
}
Tag *spawn_tag(TagID id) {
    const auto &h=get_tag_data_header();
    if(!h.tag_array || h.tag_count>65535 || id.is_null() || id.index.index>=h.tag_count)return nullptr;
    auto *t=h.tag_array+id.index.index;return t->id==id && t->data?t:nullptr;
}
bool spawn_add(TagID id,TagClassInt type) {
    const auto *tag=spawn_tag(id);
    if(!tag || tag->primary_class!=type || spawn_batch.size()>=20)return false;
    for(const auto &item:spawn_batch)if(item.tag==id)return false;
    char path[256]{};
    if(!tag->path || !copy_memory(tag->path,path,sizeof(path)) || !std::memchr(path,0,sizeof(path)))return false;
    spawn_batch.push_back({id,path});return true;
}
void spawn_loaded(unsigned action) {
    if(spawn_busy()){action_result="Spawn batch already running; wait for completion";return;}
    const auto now=GetTickCount64();
    if(spawn_requested && now-spawn_last_request<1500){action_result="Wait briefly before spawning again";return;}
    auto *unit=local_unit();
    if(!unit || !unit->object.parent_object_index.is_null()){action_result="Exit your vehicle before spawning objects";return;}
    spawn_origin=unit->object.position;
    spawn_heading=std::atan2(unit->unit.aiming_vector.y,unit->unit.aiming_vector.x);
    if(!std::isfinite(spawn_origin.x) || !std::isfinite(spawn_origin.y) || !std::isfinite(spawn_origin.z) || !std::isfinite(spawn_heading)) {
        action_result="Player position unavailable";return;
    }
    spawn_requested=true;spawn_last_request=now;
    spawn_prune();spawn_kind=action==1?SpawnKind::Weapon:action==2?SpawnKind::Powerup:SpawnKind::Vehicle;
    if(spawn_ledger.count(spawn_kind)>=spawn_limit(spawn_kind)) {
        action_result="Spawn limit reached (vehicles 12 / weapons 32 / powerups 12); existing objects retained";
        log("SPAWN_BLOCK reason=owned_limit kind="+std::to_string(unsigned(spawn_kind)));return;
    }
    TagDataHeader header{};
    if(!copy_memory(get_tag_data_address(),&header,sizeof(header)) || !header.tag_array || header.tag_count>65535) {
        action_result="Loaded tag catalog unavailable";return;
    }
    bool weapon_fallback=false;
    for(unsigned i=0;i<header.tag_count;++i) {
        Tag tag{};
        if(!copy_memory(header.tag_array+i,&tag,sizeof(tag)) || tag.id.is_null() || tag.id.index.index!=i || !tag.data)continue;
        if(action==1) {
            if(tag.primary_class!=TAG_CLASS_GLOBALS)continue;
            // HEK globals.weapon_list at 0x14C, <=20 dependencies of 16 bytes.
            // Use the map's native cheat list, never NPC-only weapon tags.
            std::uint32_t count=0;const std::byte *list=nullptr;
            if(!copy_memory(tag.data+0x14C,&count,4) || count>20)continue;
            if(count==0){weapon_fallback=true;break;}
            if(!copy_memory(tag.data+0x150,&list,4) || !list)continue;
            for(unsigned j=0;j<count;++j){TagID id;if(copy_memory(list+j*16+12,&id,4))spawn_add(id,TAG_CLASS_WEAPON);}
            break;
        }
        if(action==2) {
            if(tag.primary_class!=TAG_CLASS_EQUIPMENT)continue;
            std::uint16_t type=0;
            if(!copy_memory(tag.data+0x308,&type,2) || !powerup_kind(type))continue;
        } else {
            if(tag.primary_class!=TAG_CLASS_VEHICLE)continue;
            char path[256]{};
            if(!tag.path || !copy_memory(tag.path,path,sizeof(path)) || !std::memchr(path,0,sizeof(path)))continue;
            std::string name(path);for(auto &c:name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if(!spawnable_vehicle(name,action==4))continue;
        }
        spawn_add(tag.id,action==2?TAG_CLASS_EQUIPMENT:TAG_CLASS_VEHICLE);
        if(action==4 || spawn_batch.size()>=8)break;
    }
    if(action==1 && weapon_fallback) {
        // Stock campaign caches can strip globals.weapon_list. Require both
        // first-person dependencies: excludes turret/Hunter/sword NPC weapons.
        for(unsigned i=0;i<header.tag_count && spawn_batch.size()<20;++i) {
            const auto *tag=spawn_tag(header.tag_array[i].id);
            if(!tag || tag->primary_class!=TAG_CLASS_WEAPON)continue;
            TagID model,animations;
            if(!copy_memory(tag->data+0x468,&model,4) || !copy_memory(tag->data+0x478,&animations,4))continue;
            const auto *m=spawn_tag(model),*a=spawn_tag(animations);
            if(!m || !a || (m->primary_class!=TAG_CLASS_GBXMODEL && m->primary_class!=TAG_CLASS_MODEL) || a->primary_class!=TAG_CLASS_MODEL_ANIMATIONS)continue;
            spawn_add(tag->id,TAG_CLASS_WEAPON);
        }
        log("SPAWN_WEAPON_CATALOG first_person_fallback="+std::to_string(spawn_batch.size()));
    }
    if(spawn_batch.empty()) {
        action_result="No matching objects loaded in this map";log("SPAWN_UNAVAILABLE action="+std::to_string(action));return;
    }
    spawn_generation=world.generation;spawn_index=spawn_created=spawn_skipped=spawn_delay=0;
    action_result="Spawning gradually; nearby duplicates and crowding are skipped";
    log("SPAWN_BEGIN action="+std::to_string(action)+" candidates="+std::to_string(spawn_batch.size()));
}
// Stock b40 attaches a damaging burning/explosion effect to Wraith creation.
// Suppress only that known effect for this synchronous panel spawn. Restore the
// dependency immediately; map files, mission spawns and destruction stay native.
struct PanelSpawnCreationEffect {
    std::byte *slot=nullptr;
    TagID saved;
    explicit PanelSpawnCreationEffect(const Tag *tag) {
        if(!tag || tag->primary_class!=TAG_CLASS_VEHICLE || !tag->path ||
           std::strcmp(tag->path,"vehicles\\wraith\\wraith")!=0)return;
        TagID effect;
        if(!copy_memory(tag->data+0xAC,&effect,4))return;
        const auto *definition=spawn_tag(effect);
        char path[256]{};
        if(!definition || definition->primary_class!=TAG_CLASS_EFFECT || !definition->path ||
           !copy_memory(definition->path,path,sizeof(path)) || !std::memchr(path,0,sizeof(path)) ||
           std::strcmp(path,"vehicles\\wraith\\effects\\burning")!=0)return;
        saved=effect;slot=tag->data+0xAC;
        const auto missing=TagID::null_id();std::memcpy(slot,&missing,4);
    }
    ~PanelSpawnCreationEffect(){if(slot)std::memcpy(slot,&saved,4);}
};
void spawn_step() {
    if(!spawn_busy())return;
    const auto *unit=local_unit();
    if(spawn_generation!=world.generation || !gameplay_cheats_available() || !unit || !unit->object.parent_object_index.is_null()) {
        spawn_cancel();action_result="Spawn cancelled: player or map changed";return;
    }
    if(spawn_delay){--spawn_delay;return;}
    spawn_delay=spawn_interval_ticks-1;
    spawn_prune();
    auto &table=ObjectTable::get_object_table();
    const auto &item=spawn_batch[spawn_index];
    const auto *tag=spawn_tag(item.tag);
    const auto expected=spawn_kind==SpawnKind::Vehicle?TAG_CLASS_VEHICLE:spawn_kind==SpawnKind::Weapon?TAG_CLASS_WEAPON:TAG_CLASS_EQUIPMENT;
    std::string reason;
    if(!tag || tag->primary_class!=expected)reason="tag_changed";
    else if(!spawn_headroom(table.count,table.max_elements))reason="engine_headroom";
    else if(spawn_ledger.count(spawn_kind)>=spawn_limit(spawn_kind))reason="owned_limit";
    const bool vehicle=spawn_kind==SpawnKind::Vehicle;
    const float angle=spawn_heading+(float(spawn_index)-(spawn_batch.size()-1)*.5F)*(vehicle?.55F:.3F);
    const float distance=vehicle?5.0F+3.0F*(spawn_index%2):2.0F+.8F*(spawn_index%2);
    const Point3D point{spawn_origin.x+std::cos(angle)*distance,spawn_origin.y+std::sin(angle)*distance,spawn_origin.z+.5F};
    float radius=.2F;
    if(vehicle && tag) {
        if(!copy_memory(tag->data+4,&radius,4) || !std::isfinite(radius) || radius<=0 || radius>10)reason="invalid_radius";
    }
    unsigned nearby_vehicles=0,nearby_items=0;
    if(reason.empty())for(unsigned i=0;i<table.current_size;++i) {
        const auto *o=table.get_dynamic_object(i);if(!o)continue;
        const auto &p=o->object.position;const int type=o->object.type;
        if(o->definition_index==item.tag && o->object.parent_object_index.is_null() &&
           spawn_near(p.x-spawn_origin.x,p.y-spawn_origin.y,p.z-spawn_origin.z,vehicle?14.0F:5.0F)) {reason="nearby_duplicate";break;}
        if(spawn_near(p.x-spawn_origin.x,p.y-spawn_origin.y,p.z-spawn_origin.z,20)) {
            nearby_vehicles+=type==OBJECT_TYPE_VEHICLE;
            nearby_items+=type==OBJECT_TYPE_WEAPON || type==OBJECT_TYPE_EQUIPMENT;
        }
        // Do not place a vehicle inside another unit, or an item inside a vehicle.
        // A single bounded scan runs only for a spawn, never for ordinary frames.
        if((vehicle && (type==OBJECT_TYPE_VEHICLE || type==OBJECT_TYPE_BIPED)) || (!vehicle && type==OBJECT_TYPE_VEHICLE)) {
            const float r=o->object.bounding_sphere_radius;
            if(std::isfinite(r) && r>=0 && spawn_near(p.x-point.x,p.y-point.y,p.z-point.z,r+radius+.3F)){
                log("SPAWN_OCCUPIED object="+std::to_string(i)+" tag="+std::to_string(o->definition_index.whole_id)+" radius="+std::to_string(r)+" delta="+std::to_string(p.x-point.x)+","+std::to_string(p.y-point.y)+","+std::to_string(p.z-point.z));
                reason="occupied_position";break;
            }
        }
    }
    if(reason.empty() && (vehicle?nearby_vehicles>=12:nearby_items>=32))reason="local_density";
    if(reason.empty()) {
        ObjectID id;
        {
            PanelSpawnCreationEffect effect(tag);
            id=spawn_object(item.tag,point.x,point.y,point.z,ObjectID::null_id());
            if(effect.slot)log("SPAWN_CREATION_EFFECT suppressed=stock_wraith_burning");
        }
        const auto *made=id.is_null()?nullptr:table.get_dynamic_object(id);
        const bool verified=made && made->definition_index==item.tag;
        if(verified){spawn_ledger.remember(id.whole_id,item.tag.whole_id,spawn_kind);++spawn_created;}else ++spawn_skipped;
        log("SPAWN_RESULT tag="+item.name+" object="+std::to_string(id.whole_id)+" verified="+(verified?"1":"0")+" total="+std::to_string(table.count));
    }else {
        ++spawn_skipped;log("SPAWN_SKIP reason="+reason+" tag="+item.name+" total="+std::to_string(table.count));
    }
    if(++spawn_index==spawn_batch.size()) {
        action_result="Created "+std::to_string(spawn_created)+", skipped "+std::to_string(spawn_skipped)+"; move away from duplicates/crowding";
        log("SPAWN_END created="+std::to_string(spawn_created)+" skipped="+std::to_string(spawn_skipped));spawn_cancel();
    }
}
