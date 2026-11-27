// SPDX-License-Identifier: GPL-3.0-only
// Opt-in CHIMERA_SPARTAN_TRACE instrumentation, no per-frame disk writes.
namespace {
    struct GapStats {
        std::array<unsigned,251> bins{};unsigned count=0;double sum=0,max=0;
        void add(double ms) {
            if(ms<0 || !std::isfinite(ms))return;
            ++count;sum+=ms;max=std::max(max,ms);++bins[std::min(250U,unsigned(std::ceil(ms)))];
        }
        unsigned p95() const {
            unsigned total=0;for(unsigned i=0;i<bins.size();++i){total+=bins[i];if(total>=(count*95+99)/100)return i;}return 250;
        }
    };
    GapStats spawn_frames,spawn_ticks;
    std::int64_t spawn_last_frame=0,spawn_last_tick=0;
    ULONGLONG spawn_last_report=0;
    unsigned damage_calls=0,damage_ambient_skipped=0,damage_category_reads=0;
    double damage_ms=0;
    double qpc_ms(std::int64_t elapsed) {
        static const double scale=[](){LARGE_INTEGER f{};QueryPerformanceFrequency(&f);return 1000.0/double(f.QuadPart);}();
        return double(elapsed)*scale;
    }
    std::int64_t qpc_now() {LARGE_INTEGER now{};QueryPerformanceCounter(&now);return now.QuadPart;}
    struct DamageTimer {
        std::int64_t start=0;
        DamageTimer(){if(spartan_trace_enabled()){start=qpc_now();++damage_calls;}}
        ~DamageTimer(){if(start)damage_ms+=qpc_ms(qpc_now()-start);}
    };
    void spawn_diagnostics_tick() {
        if(!spartan_trace_enabled())return;
        if(!campaign_available() || game_paused()){spawn_last_tick=0;return;}
        const auto now=qpc_now();if(spawn_last_tick)spawn_ticks.add(qpc_ms(now-spawn_last_tick));spawn_last_tick=now;
    }
    void spawn_diagnostics_frame() {
        if(!spartan_trace_enabled())return;
        if(!campaign_available() || game_paused()){spawn_last_frame=spawn_last_tick=0;return;}
        const auto now=qpc_now();if(spawn_last_frame)spawn_frames.add(qpc_ms(now-spawn_last_frame));spawn_last_frame=now;
        const auto ms=GetTickCount64();if(ms-spawn_last_report<10000)return;spawn_last_report=ms;
        if(!object_table_ready())return;
        auto &t=ObjectTable::get_object_table();unsigned vehicles=0,weapons=0,equipment=0,bipeds=0;
        for(unsigned i=0;i<t.current_size;++i)if(const auto *o=t.get_dynamic_object(i)) {
            vehicles+=o->object.type==OBJECT_TYPE_VEHICLE;weapons+=o->object.type==OBJECT_TYPE_WEAPON;
            equipment+=o->object.type==OBJECT_TYPE_EQUIPMENT;bipeds+=o->object.type==OBJECT_TYPE_BIPED;
        }
        log("SPAWN_LOAD objects="+std::to_string(t.count)+" vehicles="+std::to_string(vehicles)+" weapons="+std::to_string(weapons)+
            " equipment="+std::to_string(equipment)+" bipeds="+std::to_string(bipeds)+
            " frame_count="+std::to_string(spawn_frames.count)+" frame_mean_ms="+std::to_string(spawn_frames.count?spawn_frames.sum/spawn_frames.count:0)+
            " frame_p95_ceil_ms="+std::to_string(spawn_frames.p95())+" frame_max_ms="+std::to_string(spawn_frames.max)+
            " tick_count="+std::to_string(spawn_ticks.count)+" tick_p95_ceil_ms="+std::to_string(spawn_ticks.p95())+" tick_max_ms="+std::to_string(spawn_ticks.max)+
            " damage_calls="+std::to_string(damage_calls)+" ambient_skipped="+std::to_string(damage_ambient_skipped)+
            " category_reads="+std::to_string(damage_category_reads)+" damage_total_ms="+std::to_string(damage_ms));
        spawn_frames={};spawn_ticks={};damage_calls=damage_ambient_skipped=damage_category_reads=0;damage_ms=0;
    }
}
