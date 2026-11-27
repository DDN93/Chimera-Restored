// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <string_view>

namespace Chimera::FontCategories::CheatsText {
    enum Key { GeneralHelp,SlowMotionHelp,CampaignContext,CameraContext,CameraLocked,
               CameraControls,CameraPanel,BaseContext,BoostRules,SlowMotionContext,Count };
    // The established primary control names stay English; context and help
    // follow the loaded game's language, including the archive locale aliases.
    inline const char *get(Key key,std::string_view language) noexcept {
        if(language=="jp")language="ja";
        if(language=="kr")language="ko";
        if(language=="tw")language="zh";
        constexpr std::array<std::string_view,8> codes{"en","it","de","es","fr","ja","ko","zh"};
        unsigned col=0;for(unsigned i=0;i<codes.size();++i)if(codes[i]==language)col=i;
        static constexpr const char *text[Count][8]={
            {"Campaign cheats. Spartan, Camera and Slow motion have their own pages.","Trucchi campagna. Spartan, Camera e Slow motion hanno pagine dedicate.","Kampagnen-Cheats. Spartan, Camera und Slow motion auf eigenen Seiten.","Trucos de campaña. Spartan, Camera y Slow motion en páginas separadas.","Codes de campagne. Spartan, Camera et Slow motion : pages séparées.","戦役チート。Spartan・Camera・Slow motionは個別ページ。","캠페인 치트. Spartan, Camera, Slow motion은 별도 페이지.","戰役作弊。Spartan、Camera、Slow motion 各有獨立頁面。"},
            {"Set the slow-motion key, charge duration, speed and effects.","Imposta tasto, durata, velocità ed effetti del rallentatore.","Taste, Ladungsdauer, Tempo und Effekte der Zeitlupe einstellen.","Ajusta tecla, duración, velocidad y efectos de cámara lenta.","Réglez la touche, la durée, la vitesse et les effets du ralenti.","スローのキー・持続時間・速度・効果を設定します。","슬로 모션 키, 지속 시간, 속도와 효과를 설정합니다.","設定慢動作按鍵、持續時間、速度與效果。"},
            {"Campaign only. Classic cheats last for this session.","Solo campagna. I trucchi classici valgono per la sessione.","Nur Kampagne. Klassische Cheats gelten für diese Sitzung.","Solo campaña. Los trucos clásicos duran esta sesión.","Campagne uniquement. Les codes classiques valent pour cette session.","キャンペーン専用。基本チートは現在のセッションのみ。","캠페인 전용. 기본 치트는 현재 세션에만 적용됩니다.","僅限戰役。基本作弊只在本次遊戲期間有效。"},
            {"Campaign / solo local host","Campagna / LAN locale da solo","Kampagne / allein lokal gehostet","Campaña / partida local en solitario","Campagne / partie locale seul","キャンペーン／単独のローカル対戦","캠페인 / 혼자 호스팅하는 로컬 게임","戰役／單人本機主機"},
            {"Requires campaign or a solo local host","Serve campagna o LAN locale da solo","Kampagne oder allein lokal gehostet erforderlich","Requiere campaña o partida local en solitario","Nécessite une campagne ou une partie locale seul","キャンペーンか単独ローカル対戦が必要","캠페인 또는 혼자 호스팅하는 로컬 게임 필요","需要戰役或單人本機主機"},
            {"WASD move | Q/E down/up | mouse look | Esc return","WASD muovi | Q/E scendi/sali | mouse ruota | Esc torna","WASD bewegen | Q/E ab/auf | Maus drehen | Esc zurück","WASD mover | Q/E bajar/subir | ratón mirar | Esc volver","WASD déplacer | Q/E descendre/monter | souris regarder | Échap retour","WASD移動 | Q/E上下 | マウス視点 | Esc復帰","WASD 이동 | Q/E 하강/상승 | 마우스 시점 | Esc 복귀","WASD 移動 | Q/E 下降/上升 | 滑鼠轉向 | Esc 返回"},
            {"Ctrl+F10 opens controls; player remains still","Ctrl+F10 apre il pannello; il giocatore resta fermo","Ctrl+F10 öffnet das Menü; der Spieler bleibt stehen","Ctrl+F10 abre el panel; el jugador permanece quieto","Ctrl+F10 ouvre le panneau ; le joueur reste immobile","Ctrl+F10で設定表示。プレイヤーは静止します。","Ctrl+F10으로 패널 열기. 플레이어는 정지합니다.","Ctrl+F10 開啟面板，玩家保持靜止。"},
            {"Base effects","Effetti base","Basiseffekte","Efectos base","Effets de base","基本効果","기본 효과","基礎效果"},
            {"Unchecked = keep base | Strongest value wins; no stacking","Senza spunta = base | Vale il più forte, senza accumulo","Nicht markiert = Basis | Stärkster Wert gilt, keine Stapelung","Sin marcar = base | Gana el valor mayor, sin acumular","Non coché = base | Le plus fort s'applique, sans cumul","未選択＝基本値 | 強い値を優先・重複加算なし","미체크 = 기본값 | 강한 값 우선, 중복 없음","未勾選＝基礎值 | 較強者優先，不疊加"},
            {"Key toggles slow motion; unused charge is kept. Autosave.","Il tasto attiva o ferma; conserva la carica. Salvataggio automatico.","Taste schaltet Zeitlupe; Restladung bleibt. Automatisch gespeichert.","La tecla activa o detiene; conserva la carga. Guardado automático.","La touche active ou arrête ; charge conservée. Sauvegarde auto.","キーで切替・残量維持。設定は自動保存。","키로 켜고 끄며 잔량 유지. 설정 자동 저장.","按鍵切換並保留剩餘電量。設定自動儲存。"}
        };
        return text[key][col];
    }
}
