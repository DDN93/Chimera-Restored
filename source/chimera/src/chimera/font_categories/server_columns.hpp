// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <string>
#include <string_view>
namespace Chimera::FontCategories {
    // Prefixes end on UTF-16 scalar boundaries. Complex/control runs retain the
    // existing text and rely on the hard cell clip; no engine string is edited.
    inline bool server_plain_text(std::wstring_view text) noexcept {
        if(text.empty() || text.size()>1024)return false;
        for(std::size_t i=0;i<text.size();++i) {
            const auto c=static_cast<unsigned>(text[i]);
            if(c<32 || c==127 || (c>=0x300&&c<=0x36f) || c==0x200d || (c>=0xfe00&&c<=0xfe0f))return false;
            if(c>=0xd800&&c<=0xdbff) {
                if(++i==text.size() || text[i]<0xdc00 || text[i]>0xdfff)return false;
            } else if(c>=0xdc00&&c<=0xdfff)return false;
        }
        return true;
    }
    struct ServerFit { std::wstring text; unsigned measurements=0; bool shortened=false; };
    template<class Measure> ServerFit fit_server_text(std::wstring_view text,int available,Measure measure) {
        ServerFit result{std::wstring(text)};
        if(!server_plain_text(text))return result;
        auto fits=[&](std::wstring_view value) {
            if(result.measurements>=12)return false;
            ++result.measurements;const int width=measure(value);return width>=0&&width<=available;
        };
        if(fits(text))return result;
        if(!fits(L"...")) {result.text.clear();result.shortened=true;return result;}
        std::size_t low=0,high=text.size();result.text=L"...";result.shortened=true;
        while(low+1<high && result.measurements<12) {
            auto middle=low+(high-low)/2,cut=middle;
            if(cut && text[cut-1]>=0xd800 && text[cut-1]<=0xdbff)--cut;
            std::wstring trial(text.substr(0,cut));trial+=L"...";
            if(fits(trial)){low=middle;result.text=std::move(trial);}else high=middle;
        }
        return result;
    }
}
