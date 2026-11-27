// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/font_categories/server_columns.hpp"
#include <iostream>
#include <stdexcept>
using namespace Chimera::FontCategories;
int main() {
    unsigned checks=0;
    auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("server column check "+std::to_string(checks));};
    auto measure=[](std::wstring_view t){return int(t.size()*7);};
    for(const auto &text:{std::wstring(L"Kurz"),std::wstring(L"[DEU] Mark V Gunmen (hangout/competitive arena)"),std::wstring(1024,L'W'),std::wstring(L"Name | literal pipe"),std::wstring(L"\x65e5\x672c\x8a9e"),std::wstring(L"\xd83d\xde00 langen Namen")}) {
        for(int available:{-1,0,20,21,28,80,120,300,8000}) {
            auto result=fit_server_text(text,available,measure);
            check(result.measurements<=12);
            check(result.text.empty() || measure(result.text)<=available);
            check(server_plain_text(result.text)||result.text.empty());
            if(measure(text)<=available)check(result.text==text && !result.shortened);
            else check(result.shortened && (result.text.empty() || result.text.ends_with(L"...")));
        }
    }
    for(auto text:{L"line\nline",L"e\x0301",L"\xd83d",L"\xde00",L"\x200d",L"\xfe0f"}) {
        auto result=fit_server_text(text,2,measure);check(result.text==text);check(result.measurements==0);
    }
    auto failed=fit_server_text(L"long name",20,[](auto){return -1;});check(failed.text.empty());
    const std::wstring source=L"a long original server name";auto copy=source;
    fit_server_text(source,30,measure);check(source==copy);
    std::cout<<"PASS server columns: "<<checks<<" checks; fitting budget, UTF-16, controls, immutable originals\n";
}
