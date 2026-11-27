// SPDX-License-Identifier: GPL-3.0-only
#include "../source/chimera/src/chimera/halo_data/multiplayer_labels.hpp"
#include <cassert>
#include <iostream>
using namespace Chimera::MultiplayerLabels;
int main() {
    for(auto language:{"en","it","es","de","fr","ja","ko","zh"}) {
        const std::wstring heading=motd_heading(language);
        assert(!heading.empty() && heading.size()<64);
        assert(heading.find(L'\n')==heading.npos && heading.find(L'\t')==heading.npos);
        if(std::string_view(language)!="en")assert(heading!=motd_heading("en"));
    }
    assert(std::wstring_view(motd_heading("unknown"))==motd_heading("en"));
    assert(japanese_column_header(L"\tRANK\tNAME\tSCORE\tKILL\tASSIST\tDEATH\tPing")==L"\t順位\t名前\tスコア\tキル\tアシスト\tデス\tPing");
    assert(japanese_column_header(L"\tRANK\tNAME\tTIME\tKILL\tASSIST\tDEATH\tPing").find(L"時間")!=std::wstring::npos);
    assert(japanese_column_header(L"\tRANK\tNAME\tフラッグ\tKILL\tASSIST\tDEATH\tPing").find(L"フラッグ")!=std::wstring::npos);
    for(auto text:{L"",L"NAME",L"Server Message of the Day",L"\t1\tNAME\t0\t0\t0\t0\t0",L"\tRANK\tNAME\tSCORE\tKILL\tASSIST\tDEATH",L"\tRANK\tNAME\tSCORE\tKILL\tASSIST\tDEATH\tPing\textra"})assert(japanese_column_header(text).empty());
    assert(japanese_column_header(std::wstring(256,L'A')).empty());
    std::cout<<"PASS: 8 localized headings, fallback, Japanese header structure, mode labels and non-header rejection\n";
}
