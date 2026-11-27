// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>
namespace Chimera::SettingsPanels::ContentText {
    enum Key {Title,Campaigns,Firefight,Levels,Refresh,Back,Previous,Next,Load,Confirm,
        ConfirmHelp,Missing,Empty,Help,GroupHelp,CatalogError,Original,FontsNative,FontsOverride,
        FontsVerified,FontsHelp,FontsProtectedHint,FontsSessionHint,Ready,Failed,NoSave,
        LoadHelp,RefreshHelp,Installed,SelectMission,Count};
    inline const char *get(Key key,std::string_view language) noexcept {
        unsigned i=0;
        if(language=="it")i=1;else if(language=="de")i=2;else if(language=="es")i=3;else if(language=="fr")i=4;
        else if(language=="jp"||language=="ja")i=5;else if(language=="kr"||language=="ko")i=6;else if(language=="tw"||language=="zh")i=7;
        static constexpr const char *texts[Count][8]={
            {"CUSTOM CONTENT","CONTENUTI PERSONALIZZATI","EIGENE INHALTE","CONTENIDO PERSONALIZADO","CONTENU PERSONNALISÉ","カスタムコンテンツ","사용자 콘텐츠","自訂內容"},
            {"Campaigns","Campagne","Kampagnen","Campañas","Campagnes","キャンペーン","캠페인","戰役"},
            {"Firefight","Firefight","Feuergefecht","Tiroteo","Baptême du feu","ファイアファイト","사생결단","槍林彈雨"},
            {"Other levels","Altri livelli","Andere Level","Otros niveles","Autres niveaux","その他のレベル","기타 레벨","其他關卡"},
            {"Refresh","Aggiorna","Aktualisieren","Actualizar","Actualiser","更新","새로 고침","重新整理"},
            {"< Groups","< Gruppi","< Gruppen","< Grupos","< Groupes","< グループ","< 그룹","< 群組"},
            {"Prev page","Pagina -","Seite -","Página -","Page préc.","前のページ","이전 페이지","上一頁"},
            {"Next page","Pagina +","Seite +","Página +","Page suiv.","次のページ","다음 페이지","下一頁"},
            {"Load selected","Carica selezione","Auswahl laden","Cargar selección","Charger la sélection","選択を読み込む","선택 항목 불러오기","載入選取項目"},
            {"Confirm load","Conferma avvio","Laden bestätigen","Confirmar carga","Confirmer","読み込みを確認","불러오기 확인","確認載入"},
            {"Load this mission? Unsaved progress will be lost.","Avviare la missione? I progressi non salvati saranno persi.","Mission laden? Ungespeicherter Fortschritt geht verloren.","¿Cargar misión? Se perderá el progreso sin guardar.","Charger ? La progression non sauvegardée sera perdue.","読み込みますか？未保存の進行状況は失われます。","불러올까요? 저장하지 않은 진행 상황은 사라집니다.","要載入嗎？未儲存的進度將會遺失。"},
            {"Not installed","Non installata","Nicht installiert","No instalado","Non installé","未インストール","설치되지 않음","尚未安裝"},
            {"No matching installed content or catalog groups.","Nessun contenuto installato o gruppo corrispondente.","Keine passenden Inhalte oder Kataloggruppen.","No hay contenido ni grupos correspondientes.","Aucun contenu ou groupe correspondant.","該当するコンテンツやグループがありません。","해당 콘텐츠나 그룹이 없습니다.","沒有符合的內容或群組。"},
            {"Catalog sets groups; the mod controls mission transitions.","Il catalogo raggruppa; la mod gestisce il cambio missione.","Der Katalog gruppiert; die Mod steuert Missionswechsel.","El catálogo agrupa; el mod controla los cambios de misión.","Le catalogue regroupe ; le mod gère les transitions.","分類はカタログ、ミッション移行はMODが管理します。","분류는 카탈로그가, 임무 전환은 모드가 관리합니다.","目錄負責分類；任務切換由模組控制。"},
            {"Select a group, then choose its first or another mission.","Scegli un gruppo, poi la prima missione o un'altra.","Gruppe wählen, dann die erste oder eine andere Mission.","Elige un grupo y después su primera misión u otra.","Choisissez un groupe, puis une mission.","グループを選び、最初または別のミッションを選択。","그룹을 고른 다음 첫 임무 또는 다른 임무를 선택하세요.","選取群組後，再選擇第一個或其他任務。"},
            {"Catalog rejected; unknown maps remain in Other levels.","Catalogo rifiutato; mappe sconosciute in Altri livelli.","Katalog abgelehnt; unbekannte Karten unter Andere Level.","Catálogo rechazado; mapas desconocidos en Otros niveles.","Catalogue refusé ; cartes inconnues dans Autres niveaux.","カタログは無効です。不明なマップはその他に表示。","카탈로그가 잘못되었습니다. 알 수 없는 맵은 기타에 표시됩니다.","目錄無效；未知地圖會列在其他關卡。"},
            {"Original campaign","Campagna originale","Originalkampagne","Campaña original","Campagne originale","オリジナルキャンペーン","오리지널 캠페인","原版戰役"},
            {"Custom fonts: Protected","Font custom: Protetti","Eigene Fonts: Geschützt","Fuentes custom: Protegidas","Polices custom : protégées","カスタムフォント：保護","사용자 글꼴: 보호","自訂字型：保護"},
            {"Custom fonts: Override ON","Font custom: Override ON","Eigene Fonts: Ersetzen AN","Fuentes custom: Cambio ON","Polices custom : remplacement ON","カスタムフォント：上書きON","사용자 글꼴: 교체 ON","自訂字型：替換開啟"},
            {"Fonts: verified original context","Font: contesto originale verificato","Fonts: Originalkontext geprüft","Fuentes: contexto original verificado","Polices : contexte original vérifié","フォント：検証済みの標準環境","글꼴: 검증된 원본 환경","字型：已驗證原版環境"},
            {"Unknown fonts stay native. Override lasts for this map only.","Font sconosciuti nativi. L'override vale solo in questa mappa.","Unbekannte Fonts bleiben nativ. Ersetzen gilt nur hier.","Fuentes desconocidas nativas. El cambio solo dura en este mapa.","Polices inconnues natives. Autorisation pour cette carte.","不明なフォントは元のまま。上書きは現在のマップのみ。","알 수 없는 글꼴은 유지됩니다. 교체는 현재 맵에만 적용됩니다.","未知字型保留原樣；替換僅適用目前地圖。"},
            {"Custom UI/map: native fonts protected. Enable in Maps.","UI/mappa custom: font nativi protetti. Abilita in Maps.","Eigene UI/Karte: Fonts geschützt. In Maps aktivieren.","UI/mapa custom: fuentes protegidas. Activa en Maps.","UI/carte custom : polices protégées. Activer dans Maps.","カスタムUI/マップ：元のフォントを保護。Mapsで変更。","사용자 UI/맵: 원본 글꼴 보호 중. Maps에서 변경하세요.","自訂UI/地圖：保護原字型。可在Maps啟用替換。"},
            {"Custom font override: current map only; INI unchanged.","Override custom: solo mappa attuale; INI invariato.","Eigene Fonts: nur aktuelle Karte; INI unverändert.","Cambio custom: solo este mapa; INI sin cambios.","Polices custom : carte actuelle ; INI inchangé.","上書きは現在のマップのみ。INIは変更しません。","교체는 현재 맵에만 적용됩니다. INI는 바뀌지 않습니다.","替換僅限目前地圖；INI保持不變。"},
            {"Content list refreshed","Elenco aggiornato","Inhaltsliste aktualisiert","Lista actualizada","Liste actualisée","一覧を更新しました","목록을 새로 고쳤습니다","清單已更新"},
            {"Could not load this mission; check settings_panels.log.","Avvio non riuscito; controlla settings_panels.log.","Mission nicht geladen; siehe settings_panels.log.","No se pudo cargar; consulta settings_panels.log.","Chargement impossible ; voir settings_panels.log.","読み込めません。settings_panels.logを確認してください。","불러오지 못했습니다. settings_panels.log를 확인하세요.","無法載入；請查看settings_panels.log。"},
            {"This browser does not save or alter font calibrations.","Questo menu non salva né modifica le calibrazioni font.","Dieser Browser ändert oder speichert keine Fontwerte.","Este menú no guarda ni cambia la calibración de fuentes.","Ce menu ne modifie pas les réglages des polices.","このメニューはフォント調整値を保存・変更しません。","이 메뉴는 글꼴 보정값을 저장하거나 변경하지 않습니다.","此選單不會儲存或修改字型校準。"},
            {"Load the selected installed single-player map.","Avvia la mappa single player installata selezionata.","Ausgewählte installierte Einzelspielerkarte laden.","Carga el mapa individual instalado seleccionado.","Charge la carte solo installée sélectionnée.","選択したインストール済みソロマップを読み込みます。","선택한 설치된 싱글 플레이 맵을 불러옵니다.","載入選取且已安裝的單人地圖。"},
            {"Rescan local maps and optional custom_content.json.","Rileggi mappe locali e custom_content.json facoltativo.","Lokale Karten und optionale custom_content.json neu lesen.","Revisa mapas locales y custom_content.json opcional.","Relit les cartes et le fichier custom_content.json facultatif.","ローカルマップと任意のcustom_content.jsonを再読込。","로컬 맵과 선택적 custom_content.json을 다시 읽습니다.","重新掃描本機地圖及選用的custom_content.json。"},
            {"installed","installate","installiert","instalados","installées","インストール済み","설치됨","已安裝"},
            {"Select mission","Scegli missione","Mission wählen","Elegir misión","Choisir une mission","ミッションを選択","임무 선택","選擇任務"}
        };
        // Keep the commands shared with the other tabs in English. Descriptions,
        // warnings, mission names and contextual status remain localized.
        if((key>=Campaigns&&key<=Confirm)||key==FontsNative||key==FontsOverride)i=0;
        return key<Count?texts[key][i]:"";
    }
}
