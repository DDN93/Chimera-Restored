// SPDX-License-Identifier: GPL-3.0-only
// Opt-in diagnostics. QPC engine-frame intervals are NOT GPU/display present times.
// Set CHIMERA_PERF_FILE and press F9 once in the observed target menu.
// Collection is buffered; disk I/O happens only after the capture has ended.
#ifndef CHIMERA_LOCAL_PERF_TRACE_HPP
#define CHIMERA_LOCAL_PERF_TRACE_HPP
#include <windows.h>
#include <array>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string>
#include <vector>
namespace Chimera::PerfTrace {
enum Metric { calibration, binding, identify, readable, measure, render, font_identity,
              state_block, sprite, text_draw, widget_frame, preframe, native_measure, reference_fit, server_cell, metric_count };
enum Counter { virtual_queries, measure_hits, measure_misses, font_creates,
               state_blocks, sprite_begins, native_hits, native_misses, server_cell_draws, server_fit_hits, server_fit_misses, counter_count };
inline constexpr const char *metric_names[] = {
    "calibration","binding","identify","readable","measure","render",
    "font_identity","state_block","sprite","text_draw","widget_frame","preframe","native_measure","reference_fit","server_cell"};
inline constexpr const char *counter_names[] = {
    "virtual_queries","measure_hits","measure_misses","font_creates","state_blocks","sprite_begins","native_hits","native_misses","server_cell_draws","server_fit_hits","server_fit_misses"};
struct Totals {
    std::array<long long,metric_count> ticks{};
    std::array<unsigned,metric_count> calls{};
    std::array<unsigned,counter_count> counts{};
};
struct Row { double elapsed,frame_ms; bool foreground; Totals totals; };
inline Totals totals;
inline std::vector<Row> rows;
inline bool configured=false,enabled=false,active=false,finished=false,previous_key=false;
inline DWORD owner=0;
inline long long frequency=0,start=0,last=0;
inline double seconds=20;
inline std::string output;
inline long long now() noexcept { LARGE_INTEGER q;QueryPerformanceCounter(&q);return q.QuadPart; }
inline bool collecting() noexcept { return active && GetCurrentThreadId()==owner; }
struct Scope {
    Metric metric;
    long long begin;
    explicit Scope(Metric m) noexcept:metric(m),begin(collecting()?now():0) {}
    ~Scope() { if(begin) { totals.ticks[metric]+=now()-begin;++totals.calls[metric]; } }
};
inline void count(Counter c) noexcept { if(collecting())++totals.counts[c]; }
inline void write() noexcept {
    try {
        std::ofstream file(output,std::ios::trunc);file.imbue(std::locale::classic());
        file<<"sample,elapsed_ms,engine_frame_ms,foreground";
        for(auto name:metric_names)file<<','<<name<<"_us,"<<name<<"_calls";
        for(auto name:counter_names)file<<','<<name;
        file<<'\n'<<std::fixed<<std::setprecision(6);
        for(std::size_t i=0;i<rows.size();++i) {
            const auto &r=rows[i];file<<i<<','<<r.elapsed<<','<<r.frame_ms<<','<<r.foreground;
            for(unsigned j=0;j<metric_count;++j)file<<','<<r.totals.ticks[j]*1e6/frequency<<','<<r.totals.calls[j];
            for(auto value:r.totals.counts)file<<','<<value;
            file<<'\n';
        }
    } catch(...) {}
}
inline void frame() noexcept {
    try {
        if(!configured) {
            configured=true;
            if(const char *path=std::getenv("CHIMERA_PERF_FILE")) {
                output=path;enabled=!output.empty();
                if(const char *duration=std::getenv("CHIMERA_PERF_SECONDS"))seconds=std::clamp(std::atof(duration),5.0,60.0);
                LARGE_INTEGER q;QueryPerformanceFrequency(&q);frequency=q.QuadPart;
            }
        }
        if(!enabled || finished)return;
        const bool key=(GetAsyncKeyState(VK_F9)&0x8000)!=0;
        if(key && !previous_key && !active) {
            rows.reserve(60000);totals={};owner=GetCurrentThreadId();
            start=last=now();active=true;previous_key=key;return;
        }
        previous_key=key;
        if(!active)return;
        auto current=now();
        DWORD foreground_pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground_pid);
        rows.push_back({(current-start)*1000.0/frequency,(current-last)*1000.0/frequency,foreground_pid==GetCurrentProcessId(),totals});
        last=current;totals={};
        if((current-start)/double(frequency)>=seconds || rows.size()>=60000) {
            active=false;finished=true;write();
        }
    } catch(...) { active=false;finished=true; }
}
}
#endif
