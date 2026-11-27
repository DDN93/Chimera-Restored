// SPDX-License-Identifier: GPL-3.0-only
#ifndef CHIMERA_MULTIPLAYER_LABELS_HPP
#define CHIMERA_MULTIPLAYER_LABELS_HPP
#include <array>
#include <string>
#include <string_view>

namespace Chimera::MultiplayerLabels {
    // Client-owned heading only. The server's MOTD body is never translated.
    inline const wchar_t *motd_heading(std::string_view language) noexcept {
        if(language=="it")return L"Messaggio del giorno del server";
        if(language=="es")return L"Mensaje del día del servidor";
        if(language=="de")return L"Nachricht des Tages vom Server";
        if(language=="fr")return L"Message du jour du serveur";
        if(language=="ja")return L"サーバーからのお知らせ";
        if(language=="ko")return L"서버 공지사항";
        if(language=="zh")return L"伺服器每日訊息";
        return L"Server Message of the Day";
    }

    // Called only at the engine's column-header call site, never player rows.
    // Retain its seven tab stops and the game-mode-specific score heading.
    inline std::wstring japanese_column_header(std::wstring_view input) {
        if(input.empty() || input.size()>255 || input.front()!=L'\t')return {};
        std::array<std::wstring_view,7> fields{};
        std::size_t begin=1;
        for(std::size_t i=0;i<fields.size();++i) {
            auto end=input.find(L'\t',begin);
            if((i<6 && end==input.npos) || (i==6 && end!=input.npos))return {};
            fields[i]=input.substr(begin,end==input.npos?input.size()-begin:end-begin);
            begin=end+1;
        }
        if(fields[0]!=L"RANK" || fields[1]!=L"NAME" || fields[3]!=L"KILL" ||
           fields[4]!=L"ASSIST" || fields[5]!=L"DEATH" || fields[6]!=L"Ping")return {};
        const auto score=fields[2]==L"SCORE"?L"スコア":fields[2]==L"TIME"?L"時間":fields[2];
        std::wstring result=L"\t順位\t名前\t";
        result+=score;
        result+=L"\tキル\tアシスト\tデス\tPing";
        return result;
    }
}
#endif
