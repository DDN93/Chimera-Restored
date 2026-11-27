// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
namespace ChimeraFallback {
inline std::string diagnostic_line(std::string text) {
    if(text.size()>4096)text.resize(4096);
    for(auto &c:text)if(static_cast<unsigned char>(c)<32 || c==127)c=' ';
    return text;
}
// Public archive paths are useful diagnostics. Credentials, fragments and query
// values (including signed download tokens) must not be recorded in local logs.
inline std::string diagnostic_url(std::string url) {
    url.erase(url.find('#')==url.npos?url.size():url.find('#'));
    const auto scheme=url.find("://");
    if(scheme!=url.npos) {
        const auto end=url.find_first_of("/?",scheme+3),at=url.rfind('@',end==url.npos?url.size():end);
        if(at!=url.npos && at>scheme+2)url.erase(scheme+3,at-scheme-2);
    }
    const auto query=url.find('?');
    if(query!=url.npos)url.replace(query,url.size()-query,"?{redacted}");
    // MediaFire also places temporary access tokens in path segments. Retain
    // the host and archive filename while removing opaque long segments.
    auto at=scheme==url.npos?std::string::npos:url.find('/',scheme+3);
    while(at!=url.npos) {
        auto end=url.find_first_of("/?",at+1);
        if(end==url.npos)end=url.size();
        if(end-at-1>=64) { url.replace(at+1,end-at-1,"{redacted}");end=at+11; }
        at=end<url.size() && url[end]=='/'?end:std::string::npos;
    }
    return diagnostic_line(url);
}
}
