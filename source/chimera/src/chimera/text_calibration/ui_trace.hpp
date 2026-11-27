// SPDX-License-Identifier: GPL-3.0-only
// Development tracing, opt-in ONLY through the process CHIMERA_UI_TRACE path.
// Draw paths perform bounded RAM operations only. F8 rising edge, map-change,
// and exit call flush(); no automatic size-triggered disk writes occur.
// The caller must redact sensitive editable-field contents before recording.
#pragma once
#include "geometry.hpp"
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Chimera::TextCalibration::UITrace {
    namespace Detail {
        inline constexpr std::size_t BUFFER_LIMIT=4*1024*1024;
        inline constexpr std::size_t DEDUP_LIMIT=4096;
        inline constexpr std::size_t DEDUP_BYTES_LIMIT=4*1024*1024;
        inline constexpr std::size_t KEY_LIMIT=4096, TEXT_LIMIT=4096;
        using Key=std::pair<std::string,std::wstring>;
        struct KeyView {std::string_view role;std::wstring_view text;};
        struct KeyLess {
            using is_transparent=void;
            static bool less(std::string_view ar,std::wstring_view at,std::string_view br,std::wstring_view bt) noexcept {
                return ar<br || (ar==br && at<bt);
            }
            bool operator()(const Key &a,const Key &b) const noexcept {return less(a.first,a.second,b.first,b.second);}
            bool operator()(const Key &a,KeyView b) const noexcept {return less(a.first,a.second,b.role,b.text);}
            bool operator()(KeyView a,const Key &b) const noexcept {return less(a.role,a.text,b.first,b.second);}
        };
        struct State {
            bool configured=false, previous_key=false;
            std::filesystem::path path;
            std::vector<char> buffer;
            std::size_t used=0, dedup_bytes=0;
            std::set<Key,KeyLess> seen;
            std::uint64_t dropped_record_attempts=0, dedup_limit_attempts=0;
            std::uint64_t buffer_limit_attempts=0, invalid_line_attempts=0;
            std::uint64_t invalid_key_attempts=0, write_failures=0;
            std::mutex mutex;
            State() noexcept {
                try {
                    const DWORD count=GetEnvironmentVariableW(L"CHIMERA_UI_TRACE",nullptr,0);
                    if(!count || count>32768) return;
                    std::wstring value(count,L'\0');
                    const DWORD length=GetEnvironmentVariableW(L"CHIMERA_UI_TRACE",value.data(),count);
                    if(!length || length>=count) return;
                    value.resize(length);
                    path=std::filesystem::path(value);
                    if(path.empty()) return;
                    buffer.resize(BUFFER_LIMIT); // exact upper bound, once at opt-in init
                    configured=true;
                } catch(...) { configured=false; buffer.clear(); }
            }
        };
        inline State &state() noexcept { static State s;return s; }
        inline void increment(std::uint64_t &n) noexcept {
            if(n!=(std::numeric_limits<std::uint64_t>::max)()) ++n;
        }
        inline void unit(std::string &out,std::uint16_t value) {
            static constexpr char hex[]="0123456789abcdef";
            switch(value) {
                case '\"':out+="\\\"";return;
                case '\\':out+="\\\\";return;
                case '\b':out+="\\b";return;
                case '\f':out+="\\f";return;
                case '\n':out+="\\n";return;
                case '\r':out+="\\r";return;
                case '\t':out+="\\t";return;
                default:break;
            }
            if(value>=0x20 && value<0x7f) {out.push_back(static_cast<char>(value));return;}
            out+="\\u";
            for(int shift=12;shift>=0;shift-=4) out.push_back(hex[(value>>shift)&15]);
        }
        inline void scalar(std::string &out,std::uint32_t value) {
            if(value<=0xffff) {unit(out,static_cast<std::uint16_t>(value));return;}
            if(value>0x10ffff) {unit(out,0xfffd);return;}
            value-=0x10000;
            unit(out,static_cast<std::uint16_t>(0xd800+(value>>10)));
            unit(out,static_cast<std::uint16_t>(0xdc00+(value&1023)));
        }
        inline void clear_batch(State &s) noexcept {
            s.used=0;s.seen.clear();s.dedup_bytes=0;
            s.dropped_record_attempts=s.dedup_limit_attempts=s.buffer_limit_attempts=0;
            s.invalid_line_attempts=s.invalid_key_attempts=0;s.write_failures=0;
        }
    }
    inline bool enabled() noexcept { return Detail::state().configured; }

    // Every non-ASCII code unit is escaped; valid and lone UTF-16 surrogates
    // remain escaped code units, never invalid raw UTF-8 in a JSONL file.
    inline std::string quote(const std::wstring &value) {
        std::string out;out.reserve(value.size()+2);out.push_back('"');
        for(wchar_t c:value) {
            if constexpr(sizeof(wchar_t)==2) Detail::unit(out,static_cast<std::uint16_t>(c));
            else Detail::scalar(out,static_cast<std::uint32_t>(c));
        }
        out.push_back('"');return out;
    }
    // Narrow strings are interpreted as UTF-8. Malformed byte sequences become
    // U+FFFD explicitly, rather than making an unreadable/invalid JSON document.
    inline std::string quote(const std::string &value) {
        std::string out;out.reserve(value.size()+2);out.push_back('"');
        for(std::size_t i=0;i<value.size();) {
            const auto first=static_cast<unsigned char>(value[i]);
            if(first<0x80) {Detail::unit(out,first);++i;continue;}
            unsigned count=first>=0xc2 && first<=0xdf?2:first>=0xe0 && first<=0xef?3:first>=0xf0 && first<=0xf4?4:0;
            std::uint32_t cp=count?first&((1u<<(7-count))-1):0;
            bool valid=count && count<=value.size()-i;
            for(unsigned j=1;valid && j<count;++j) {
                auto next=static_cast<unsigned char>(value[i+j]);
                if((next&0xc0)!=0x80) valid=false;else cp=(cp<<6)|(next&63);
            }
            if(valid && ((count==2 && cp<0x80) || (count==3 && cp<0x800) ||
                         (count==4 && cp<0x10000) || cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff))) valid=false;
            if(valid) {Detail::scalar(out,cp);i+=count;}
            else {Detail::unit(out,0xfffd);++i;}
        }
        out.push_back('"');return out;
    }
    inline std::string rect_json(Rect r) {
        std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17)<<'[';
        bool first=true;
        for(double v:{r.left,r.top,r.right,r.bottom}) {
            if(!first) out<<',';
            first=false;
            if(std::isfinite(v)) out<<v;else out<<"null";
        }
        out<<']';return out.str();
    }

    inline bool want(const std::string &role_key,const std::wstring &text) noexcept {
        auto &s=Detail::state();if(!s.configured) return false;
        try {
            const std::lock_guard<std::mutex> lock(s.mutex);
            if(role_key.empty() || role_key.size()>Detail::KEY_LIMIT || text.size()>Detail::TEXT_LIMIT) {
                Detail::increment(s.invalid_key_attempts);Detail::increment(s.dropped_record_attempts);return false;
            }
            if(s.seen.find(Detail::KeyView{role_key,text})!=s.seen.end()) return false;
            const std::size_t bytes=role_key.size()+text.size()*sizeof(wchar_t);
            if(s.seen.size()>=Detail::DEDUP_LIMIT || bytes>Detail::DEDUP_BYTES_LIMIT-s.dedup_bytes) {
                Detail::increment(s.dedup_limit_attempts);Detail::increment(s.dropped_record_attempts);return false;
            }
            s.seen.emplace(role_key,text);s.dedup_bytes+=bytes;return true;
        } catch(...) {return false;}
    }
    inline void record(std::string jsonl) noexcept {
        auto &s=Detail::state();if(!s.configured) return;
        try {
            const std::lock_guard<std::mutex> lock(s.mutex);
            while(!jsonl.empty() && (jsonl.back()=='\n' || jsonl.back()=='\r')) jsonl.pop_back();
            if(jsonl.empty()) return;
            for(unsigned char c:jsonl) if(c<0x20) {
                Detail::increment(s.invalid_line_attempts);Detail::increment(s.dropped_record_attempts);return;
            }
            if(jsonl.size()>=Detail::BUFFER_LIMIT || jsonl.size()+1>Detail::BUFFER_LIMIT-s.used) {
                Detail::increment(s.buffer_limit_attempts);Detail::increment(s.dropped_record_attempts);return;
            }
            std::memcpy(s.buffer.data()+s.used,jsonl.data(),jsonl.size());s.used+=jsonl.size();
            s.buffer[s.used++]='\n';
        } catch(...) {}
    }
    inline void flush() noexcept {
        auto &s=Detail::state();if(!s.configured) return;
        try {
            const std::lock_guard<std::mutex> lock(s.mutex);
            if(!s.used && !s.dropped_record_attempts && !s.write_failures) {Detail::clear_batch(s);return;}
            // No directory creation, fallback location, or automatic overwrite.
            // The caller supplies a valid path in CHIMERA_UI_TRACE.
            std::ofstream out(s.path,std::ios::binary|std::ios::app);
            if(!out) {Detail::increment(s.write_failures);return;}
            out.imbue(std::locale::classic());
            if(s.used) out.write(s.buffer.data(),static_cast<std::streamsize>(s.used));
            if(s.dropped_record_attempts || s.write_failures) {
                out<<"{\"event\":\"ui_trace_limits\",\"dropped_record_attempts\":"<<s.dropped_record_attempts
                   <<",\"dedup_limit_attempts\":"<<s.dedup_limit_attempts
                   <<",\"buffer_limit_attempts\":"<<s.buffer_limit_attempts
                   <<",\"invalid_line_attempts\":"<<s.invalid_line_attempts
                   <<",\"invalid_key_attempts\":"<<s.invalid_key_attempts
                   <<",\"prior_write_failures\":"<<s.write_failures<<"}\n";
            }
            out.flush();
            if(!out) {Detail::increment(s.write_failures);return;}
            Detail::clear_batch(s); // next F8/map batch may capture the same roles again
        } catch(...) {}
    }
    inline void frame() noexcept {
        auto &s=Detail::state();if(!s.configured) return;
        // Unit tests replace this expression at compile time without injecting
        // keyboard events or reading desktop input.
#ifdef CHIMERA_UI_TRACE_TEST_KEY_DOWN
        const bool key=CHIMERA_UI_TRACE_TEST_KEY_DOWN();
#else
        const bool key=(GetAsyncKeyState(VK_F8)&0x8000)!=0;
#endif
        try {
            bool rising;
            {const std::lock_guard<std::mutex> lock(s.mutex);rising=key && !s.previous_key;s.previous_key=key;}
            if(rising) flush();
        } catch(...) {}
    }
}
