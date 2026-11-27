// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>

namespace Chimera::FontCategories::FocusText {
    enum Key { Enable, Disable, Assign, Clear, PressKey, SelectFreeKey, ToggleHelp, ClearHelp,
               Reserved, Cancelled, Unassigned, Saved, SaveFailed, Duration, Speed, DurationHelp, SpeedHelp,
               AudioOn, AudioOff, VignetteOn, VignetteOff, WorldAudioOn, WorldAudioOff,
               AudioHelp, VignetteHelp, WorldAudioHelp, Count };

    inline const char *get(Key key, std::string_view language) noexcept {
        constexpr std::string_view codes[]={"en","it","de","es","fr","ja","ko","zh"};
        if(language=="jp")language="ja";
        if(language=="kr")language="ko";
        if(language=="tw")language="zh";
        unsigned locale=0;
        for(unsigned i=0;i<8;++i)if(codes[i]==language)locale=i;
        static constexpr const char *text[Count][8]={
            {"Slow motion: OFF","Rallentatore: NO","Zeitlupe: AUS","Cámara lenta: NO","Ralenti : NON","スロー：オフ","슬로 모션: 끔","慢動作：關"},
            {"Slow motion: ON","Rallentatore: SÌ","Zeitlupe: AN","Cámara lenta: SÍ","Ralenti : OUI","スロー：オン","슬로 모션: 켬","慢動作：開"},
            {"Assign key","Assegna tasto","Taste zuweisen","Asignar tecla","Attribuer la touche","キー割り当て","키 지정","設定按鍵"},
            {"Clear key","Cancella tasto","Taste entfernen","Borrar tecla","Effacer la touche","割り当て解除","키 해제","清除按鍵"},
            {"Press one key","Premi un tasto","Eine Taste drücken","Pulsa una tecla","Appuie sur une touche","キーを1つ押す","키 하나 누르기","按一個鍵"},
            {"Choose a key. Release Ctrl or Shift alone. Esc cancels.","Scegli un tasto. Rilascia Ctrl o Shift da solo. Esc annulla.","Taste wählen. Strg oder Umschalt allein loslassen. Esc bricht ab.","Elige una tecla. Suelta Ctrl o Mayús por separado. Esc cancela.","Choisis une touche. Relâche Ctrl ou Maj seule. Échap annule.","キーを選択。Ctrl・Shiftは単独で離す。Escで取消。","키를 선택하세요. Ctrl 또는 Shift만 눌렀다 떼세요. Esc로 취소.","選擇按鍵。單獨按下並放開 Ctrl 或 Shift。Esc 取消。"},
            {"Campaign only. Ctrl or Shift works on release, even while moving.","Solo campagna. Ctrl e Shift funzionano al rilascio, anche in movimento.","Nur Kampagne. Strg und Umschalt wirken beim Loslassen, auch beim Laufen.","Solo campaña. Ctrl y Mayús actúan al soltarlas, incluso en movimiento.","Campagne seule. Ctrl et Maj agissent au relâchement, même en mouvement.","キャンペーン専用。移動中でも Ctrl・Shift を離すと切り替えます。","캠페인 전용. 이동 중에도 Ctrl이나 Shift를 떼면 전환합니다.","限戰役。移動中也可放開 Ctrl 或 Shift 來切換。"},
            {"Removes the assigned key.","Rimuove il tasto assegnato.","Zuweisung der Taste entfernen.","Quita la tecla asignada.","Supprime la touche attribuée.","キーの割り当てを解除します。","지정된 키를 해제합니다.","移除已設定的按鍵。"},
            {"Choose one available key. Esc cancels.","Scegli un solo tasto disponibile. Esc annulla.","Eine verfügbare Taste wählen. Esc bricht ab.","Elige una sola tecla disponible. Esc cancela.","Choisis une seule touche disponible. Échap annule.","使用できるキーを1つ選択。Escで取消。","사용 가능한 키 하나를 선택하세요. Esc로 취소.","選擇一個可用的按鍵。Esc 取消。"},
            {"Key assignment cancelled.","Assegnazione annullata.","Tastenbelegung abgebrochen.","Asignación cancelada.","Attribution annulée.","割り当てを取り消しました。","키 지정을 취소했습니다.","已取消按鍵設定。"},
            {"No key","Nessun tasto","Keine Taste","Sin tecla","Aucune touche","未割り当て","키 없음","未設定"},
            {"Slow motion settings saved.","Impostazioni del rallentatore salvate.","Zeitlupeneinstellungen gespeichert.","Ajustes de cámara lenta guardados.","Réglages du ralenti enregistrés.","スロー設定を保存しました。","슬로 모션 설정을 저장했습니다.","已儲存慢動作設定。"},
            {"Could not save slow motion settings.","Impossibile salvare le impostazioni del rallentatore.","Zeitlupeneinstellungen konnten nicht gespeichert werden.","No se pudieron guardar los ajustes de cámara lenta.","Échec de l’enregistrement du ralenti.","スロー設定を保存できませんでした。","슬로 모션 설정을 저장하지 못했습니다.","無法儲存慢動作設定。"},
            {"Duration","Durata","Dauer","Duración","Durée","持続時間","지속 시간","持續時間"},
            {"Speed","Velocità","Tempo","Velocidad","Vitesse","速度","게임 속도","遊戲速度"},
            {"Full charge lasts 2.5–10 real seconds.","Carica piena: da 2,5 a 10 secondi reali.","Volle Ladung: 2,5 bis 10 echte Sekunden.","Carga completa: de 2,5 a 10 segundos reales.","Charge complète : de 2,5 à 10 secondes réelles.","満充電時は実時間で2.5〜10秒です。","완전 충전 시 실제 시간으로 2.5~10초입니다.","充滿時可使用現實時間 2.5 至 10 秒。"},
            {"0.10–0.95×. Entire game, including the player.","0,10–0,95×. Tutto il gioco, giocatore incluso.","0,10–0,95×. Ganzes Spiel samt Spielfigur.","0,10–0,95×. Todo el juego, incluido el jugador.","0,10–0,95×. Tout le jeu, joueur compris.","0.10〜0.95倍。プレイヤーを含むゲーム全体。","0.10~0.95배. 플레이어를 포함한 게임 전체.","0.10 至 0.95 倍。整個遊戲，包含玩家。"},
            {"Cues: ON","Segnali: SÌ","Signale: AN","Señales: SÍ","Signaux : OUI","効果音：オン","신호음: 켬","提示音：開"},
            {"Cues: OFF","Segnali: NO","Signale: AUS","Señales: NO","Signaux : NON","効果音：オフ","신호음: 끔","提示音：關"},
            {"Vignette: ON","Sfumatura: SÌ","Randlicht: AN","Bordes: SÍ","Bords bleus : OUI","青い縁：オン","화면 테두리: 켬","藍色邊緣：開"},
            {"Vignette: OFF","Sfumatura: NO","Randlicht: AUS","Bordes: NO","Bords bleus : NON","青い縁：オフ","화면 테두리: 끔","藍色邊緣：關"},
            {"World FX: Soft","Suoni mondo: Attenua","Weltklang: Leise","Entorno: Suave","Ambiance : Douce","環境音：抑える","환경음: 낮게","環境聲：較輕"},
            {"World FX: Normal","Suoni mondo: Normali","Weltklang: Normal","Entorno: Normal","Ambiance : Normale","環境音：通常","환경음: 기본","環境聲：正常"},
            {"Electronic start, sustain and exit sounds for slow motion.","Suoni elettronici di avvio, mantenimento e uscita.","Elektronischer Ton beim Start, währenddessen und am Ende.","Sonidos electrónicos de inicio, actividad y salida.","Sons électroniques au début, pendant et à la fin.","開始中・動作中・終了時の電子音。","시작, 유지, 종료 시 전자음이 재생됩니다.","播放啟動、持續與結束電子音。"},
            {"Fades blue around the edges of the screen.","Sfumatura blu ai bordi dello schermo.","Lässt die Bildschirmränder blau aufleuchten.","Suaviza los bordes de la pantalla en azul.","Liseré bleu progressif au bord de l’écran.","画面の縁を青くぼかします。","화면 가장자리에 푸른 효과를 표시합니다.","畫面邊緣顯示藍色漸層。"},
            {"Experimental. Softens selected world sounds during slow motion.","Sperimentale. Attenua alcuni effetti del mondo durante il rallentatore.","Experimentell. Dämpft ausgewählte Weltgeräusche in Zeitlupe.","Experimental. Suaviza algunos sonidos del mundo en cámara lenta.","Expérimental. Atténue certains sons du monde au ralenti.","試験機能。スロー中に一部の環境音を抑えます。","실험 기능. 슬로 모션 중 일부 환경음을 줄입니다.","實驗功能。慢動作時降低部分環境音效。"}
        };
        return text[key][locale];
    }
}
