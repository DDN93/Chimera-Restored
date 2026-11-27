// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>
namespace Chimera::SettingsPanels::MapManagerText {
    enum Key {Local,Catalog,Downloads,Settings,All,Installed,Available,Refresh,Previous,Next,Download,
        Cancel,Retry,EmptyCatalog,EmptyDownloads,SelectEntry,RefreshRequested,Queued,Downloading,Complete,
        Failed,Canceled,Verifying,Installing,Canceling,P2POn,P2POff,IPNotice,Help,CatalogHelp,DownloadsHelp,
        SettingsHelp,RefreshHelp,DownloadHelp,CancelHelp,RetryHelp,UnknownSize,Title,Search,NameSort,SizeSort,SizeDescending,
        ClearSelection,SearchHelp,SelectionLimit,Verify,Remove,ConfirmRemove,RemoveHelp,ConfirmRemoveHelp,
        SharingOn,SharingOff,ConsentOn,ConsentOff,SharingHelp,SharingPrerequisites,Verified,Unverified,EmptyInstalled,
        InstalledHelp,Pause,Resume,PriorityLow,PriorityNormal,PriorityHigh,Paused,Peers,Seeds,PauseHelp,PriorityHelp,Duplicate,Seeding,
        LocalTab,InstalledTab,DownloadsTab,Collections,CollectionCampaign,CollectionFirefight,CollectionMultiplayer,CollectionBack,
        CollectionMissing,CollectionConflict,CollectionUnavailable,CollectionEmpty,CollectionNoMatches,
        CollectionGetMissing,CollectionHelp,CollectionSelect,CollectionSize,
        ShareAll,ShareSelected,UploadIdle,UploadMulti,UploadHelp,SharingPaused,P2PMasterHelp,
        DownloadMaps,ScanInstalled,RefreshCatalog,CollectionRefresh,CorrectVersion,LocalHelp,ScanHelp,
        CollectionRefreshHelp,SharingToggleHelp,ShareMapHelp,VerifyHelp,
        VerifyAll,StopVerify,VerifyAllHelp,StopVerifyHelp,VerifyScan,VerifyIssues,VerifySkipped,Count};
    inline const char *get(Key key,std::string_view language) noexcept {
        // Shared command names stay in English, as in Fonts and Cheats.
        // Descriptions, diagnostics and transfer/file states remain localized.
        switch(key) {
            case LocalTab:return "Play maps";
            case DownloadMaps:return "Download maps";
            case Catalog:return "Single maps";
            case Collections:return "Collections";
            case InstalledTab:return "Installed maps";
            case DownloadsTab:case Downloads:return "Download queue";
            case Settings:return "P2P sharing";
            case P2POn:return "P2P downloads: ON";
            case P2POff:return "P2P downloads: OFF";
            case SharingOn:return "Share maps: ON";
            case SharingOff:return "Share maps: OFF";
            case SharingPaused:return "Share maps: paused";
            case ConsentOn:return "Share this session: ON";
            case ConsentOff:return "Share this session: OFF";
            case ShareAll:return "Share: all eligible maps";
            case ShareSelected:return "Share: selected this session";
            case UploadIdle:return "Upload: menus / campaign";
            case UploadMulti:return "Upload: multiplayer";
            case ScanInstalled:return "Rescan files";
            case RefreshCatalog:return "Refresh catalog";
            case CollectionRefresh:return "Check updates";
            case Verify:return "Verify selected file";
            case VerifyAll:return "Verify all";
            case StopVerify:return "Stop verification";
            case Remove:return "Move to recovery";
            case ConfirmRemove:return "Confirm move to recovery";
            case All:return "All";
            case Available:return "Available";
            case Refresh:return "Refresh";
            case Previous:return "Prev page";
            case Next:return "Next page";
            case Download:return "Download selected";
            case Cancel:return "Cancel download";
            case Retry:return "Retry";
            case Search:return "Search";
            case NameSort:return "Name A-Z";
            case SizeSort:return "Size +";
            case SizeDescending:return "Size -";
            case ClearSelection:return "Clear selection";
            case Pause:return "Pause download";
            case Resume:return "Resume download";
            case PriorityLow:return "Priority: Low";
            case PriorityNormal:return "Priority: Normal";
            case PriorityHigh:return "Priority: High";
            case CollectionBack:return "Back";
            case CollectionGetMissing:return "Download missing maps";
            default:break;
        }
        unsigned i=0;
        if(language=="it")i=1;else if(language=="de")i=2;else if(language=="es")i=3;else if(language=="fr")i=4;
        else if(language=="jp"||language=="ja")i=5;else if(language=="kr"||language=="ko")i=6;else if(language=="tw"||language=="zh")i=7;
        static constexpr const char *text[Count][8]={
            {"Local levels","Livelli locali","Lokale Level","Niveles locales","Niveaux locaux","ローカル","로컬 레벨","本機關卡"},
            {"Catalog","Catalogo","Katalog","Catálogo","Catalogue","カタログ","카탈로그","目錄"},
            {"Downloads","Download","Downloads","Descargas","Téléchargements","ダウンロード","다운로드","下載"},
            {"Settings","Impostazioni","Einstellungen","Opciones","Paramètres","設定","설정","設定"},
            {"All","Tutte","Alle","Todos","Tous","すべて","전체","全部"},
            {"Installed","Installate","Installiert","Instalados","Installées","インストール済み","설치됨","已安裝"},
            {"Available","Disponibili","Verfügbar","Disponibles","Disponibles","入手可能","사용 가능","可下載"},
            {"Refresh","Aggiorna","Aktualisieren","Actualizar","Actualiser","更新","새로 고침","重新整理"},
            {"Prev page","Pagina -","Seite -","Página -","Page préc.","前のページ","이전 페이지","上一頁"},
            {"Next page","Pagina +","Seite +","Página +","Page suiv.","次のページ","다음 페이지","下一頁"},
            {"Download selected","Scarica selezione","Auswahl laden","Descargar selección","Télécharger","選択をダウンロード","선택 항목 다운로드","下載選取項目"},
            {"Cancel download","Annulla download","Download abbrechen","Cancelar descarga","Annuler","ダウンロードを中止","다운로드 취소","取消下載"},
            {"Retry","Riprova","Erneut versuchen","Reintentar","Réessayer","再試行","다시 시도","重試"},
            {"No catalog entries match this filter.","Nessuna voce corrisponde al filtro.","Keine Einträge für diesen Filter.","No hay entradas para este filtro.","Aucun élément pour ce filtre.","この条件の項目はありません。","필터에 맞는 항목이 없습니다.","沒有符合篩選的項目。"},
            {"No downloads in this session.","Nessun download in questa sessione.","Keine Downloads in dieser Sitzung.","No hay descargas en esta sesión.","Aucun téléchargement dans cette session.","このセッションのダウンロードはありません。","이 세션에 다운로드가 없습니다.","本次工作階段沒有下載。"},
            {"Select an entry to see its source and status.","Seleziona una voce per origine e stato.","Eintrag für Quelle und Status wählen.","Selecciona una entrada para ver su origen.","Sélectionnez un élément pour sa source.","項目を選択して配信元と状態を確認。","항목을 선택하여 출처와 상태를 확인하세요.","選取項目以查看來源和狀態。"},
            {"Catalog refresh requested.","Aggiornamento catalogo richiesto.","Katalogaktualisierung angefordert.","Actualización del catálogo solicitada.","Actualisation du catalogue demandée.","カタログ更新を要求しました。","카탈로그 업데이트를 요청했습니다.","已要求更新目錄。"},
            {"Queued","In coda","Wartend","En cola","En attente","待機中","대기 중","排隊中"},
            {"Downloading","Download in corso","Wird geladen","Descargando","Téléchargement","ダウンロード中","다운로드 중","下載中"},
            {"Complete","Completato","Abgeschlossen","Completado","Terminé","完了","완료","完成"},
            {"Failed","Non riuscito","Fehlgeschlagen","Fallido","Échec","失敗","실패","失敗"},
            {"Canceled","Annullato","Abgebrochen","Cancelado","Annulé","中止","취소됨","已取消"},
            {"Verifying","Verifica","Wird geprüft","Verificando","Vérification","検証中","검증 중","驗證中"},
            {"Installing","Installazione","Installation","Instalando","Installation","インストール中","설치 중","安裝中"},
            {"Canceling","Annullamento","Wird abgebrochen","Cancelando","Annulation","中止処理中","취소 중","取消中"},
            {"P2P: ON","P2P: ON","P2P: AN","P2P: SÍ","P2P : OUI","P2P：オン","P2P: 켜짐","P2P：開啟"},
            {"P2P: OFF","P2P: OFF","P2P: AUS","P2P: NO","P2P : NON","P2P：オフ","P2P: 꺼짐","P2P：關閉"},
            {"P2P exposes your IP to peers. Use trusted sources.","Il P2P mostra il tuo IP ai peer. Usa fonti fidate.","P2P zeigt Peers deine IP. Vertraute Quellen nutzen.","P2P muestra tu IP a otros pares. Usa fuentes fiables.","Le P2P expose votre IP aux pairs. Sources fiables.","P2Pは相手にIPを公開します。信頼できる配信元のみ。","P2P는 피어에게 IP를 공개합니다. 신뢰할 출처만 사용하세요.","P2P會向其他節點公開IP。請使用可信來源。"},
            {"Local levels, catalog and downloads share this Maps tab.","Livelli locali, catalogo e download nella scheda Maps.","Lokale Level, Katalog und Downloads unter Maps.","Niveles, catálogo y descargas en Maps.","Niveaux, catalogue et téléchargements dans Maps.","ローカル、カタログ、転送をMapsで管理。","Maps에서 로컬 레벨, 카탈로그와 다운로드를 관리합니다.","在Maps管理本機關卡、目錄和下載。"},
            {"Filter, select, then download an available entry.","Filtra, seleziona e scarica una voce disponibile.","Filtern, wählen und verfügbare Einträge laden.","Filtra, selecciona y descarga una entrada disponible.","Filtrez, sélectionnez puis téléchargez.","絞り込み、選択して入手可能な項目を取得。","필터링하고 선택한 사용 가능 항목을 다운로드하세요.","篩選並選取可下載的項目。"},
            {"Transfers continue while this panel is hidden.","I trasferimenti proseguono con il pannello nascosto.","Transfers laufen bei verborgenem Panel weiter.","Las transferencias siguen con el panel oculto.","Les transferts continuent si le panneau est masqué.","パネルを閉じても転送は続きます。","패널을 숨겨도 전송은 계속됩니다.","隱藏面板後傳輸會繼續。"},
            {"Download and sharing settings save automatically to chimera.ini.","Download e condivisione: impostazioni salvate automaticamente.","Download- und Freigabeeinstellungen werden automatisch gespeichert.","Los ajustes de descarga y uso compartido se guardan automáticamente.","Les réglages de téléchargement et partage sont enregistrés automatiquement.","ダウンロードと共有の設定は自動保存されます。","다운로드 및 공유 설정은 자동으로 저장됩니다.","下載與分享設定會自動儲存。"},
            {"Request an update; rendering stays responsive.","Richiedi un aggiornamento del catalogo.","Katalogaktualisierung anfordern.","Solicita actualizar el catálogo.","Demandez une mise à jour du catalogue.","カタログの更新を要求します。","카탈로그 업데이트를 요청합니다.","要求更新目錄。"},
            {"Download and validate; existing files are preserved.","Scarica e verifica; conserva i file esistenti.","Laden und prüfen; vorhandene Dateien bleiben.","Descarga y verifica; conserva archivos existentes.","Télécharge et vérifie ; conserve les fichiers existants.","取得して検証。既存ファイルは保持します。","다운로드와 검증을 수행하며 기존 파일을 보존합니다.","下載並驗證；保留既有檔案。"},
            {"Request cancellation without blocking the game.","Richiedi l'annullamento senza bloccare il gioco.","Abbruch anfordern, ohne das Spiel zu blockieren.","Solicita cancelar sin bloquear el juego.","Annule sans bloquer le jeu.","ゲームを止めずに中止を要求。","게임을 멈추지 않고 취소를 요청합니다.","要求取消而不阻塞遊戲。"},
            {"Retry only this failed or canceled transfer.","Riprova solo questo trasferimento non riuscito.","Nur diesen fehlgeschlagenen Transfer wiederholen.","Reintenta solo esta transferencia fallida.","Réessaie uniquement ce transfert.","この失敗または中止された転送のみ再試行。","실패하거나 취소된 이 전송만 재시도합니다.","只重試此失敗或取消的傳輸。"},
            {"Unknown size","Dimensione ignota","Größe unbekannt","Tamaño desconocido","Taille inconnue","サイズ不明","크기 미상","大小未知"},
            {"MAP MANAGER","GESTIONE MAPPE","KARTENVERWALTUNG","GESTOR DE MAPAS","GESTION DES CARTES","マップ管理","맵 관리자","地圖管理"},
            {"Search","Cerca","Suchen","Buscar","Rechercher","検索","검색","搜尋"},
            {"Name A-Z","Nome A-Z","Name A-Z","Nombre A-Z","Nom A-Z","名前 A-Z","이름 A-Z","名稱 A-Z"},
            {"Size +","Dimensione +","Größe +","Tamaño +","Taille +","サイズ +","크기 +","大小 +"},
            {"Size -","Dimensione -","Größe -","Tamaño -","Taille -","サイズ -","크기 -","大小 -"},
            {"Clear selection","Azzera selezione","Auswahl leeren","Borrar selección","Effacer sélection","選択を解除","선택 해제","清除選取"},
            {"Type to filter. Enter/Esc finish; Ctrl+A replaces.","Digita per filtrare. Invio/Esc chiudono; Ctrl+A sostituisce.","Zum Filtern tippen. Enter/Esc beenden; Strg+A ersetzt.","Escribe para filtrar. Intro/Esc termina; Ctrl+A reemplaza.","Tapez pour filtrer. Entrée/Échap termine ; Ctrl+A remplace.","入力で絞り込み。Enter/Escで終了、Ctrl+Aで置換。","입력하여 필터링합니다. Enter/Esc 종료, Ctrl+A 교체.","輸入以篩選。Enter/Esc結束，Ctrl+A取代。"},
            {"Select up to 16 available maps at once.","Seleziona fino a 16 mappe disponibili.","Bis zu 16 verfügbare Karten auswählen.","Selecciona hasta 16 mapas disponibles.","Sélectionnez jusqu'à 16 cartes disponibles.","入手可能なマップは一度に16個まで選択。","사용 가능한 맵을 한 번에 최대16개 선택하세요.","一次最多選取16張可下載地圖。"},
            {"Verify selected","Verifica selezione","Auswahl prüfen","Verificar selección","Vérifier sélection","選択を検証","선택 항목 검증","驗證選取項目"},
            {"Move to recovery","Sposta in recupero","In Wiederherstellung","Mover a recuperación","Déplacer en récupération","復元用フォルダーへ","복구 폴더로 이동","移至復原區"},
            {"Confirm move to recovery","Conferma spostamento","Verschieben bestätigen","Confirmar traslado","Confirmer déplacement","移動を確認","이동 확인","確認移至復原區"},
            {"Move this file to recovery; existing data is retained.","Sposta il file in recupero; i dati vengono conservati.","Datei zur Wiederherstellung verschieben; Daten bleiben.","Mueve el archivo a recuperación; conserva los datos.","Déplace le fichier en récupération ; données conservées.","ファイルを復元用フォルダーへ移動し保持します。","파일을 복구 폴더로 옮기고 데이터를 보존합니다.","將檔案移至復原區並保留資料。"},
            {"Confirm moving the selected map to recovery.","Conferma lo spostamento della mappa in recupero.","Gewählte Karte zur Wiederherstellung verschieben?","Confirma mover el mapa seleccionado a recuperación.","Confirmez le déplacement de la carte en récupération.","選択したマップの復元用フォルダーへの移動を確認。","선택한 맵의 복구 폴더 이동을 확인하세요.","確認將選取的地圖移至復原區。"},
            {"File sharing: ON","Condivisione file: ON","Dateifreigabe: AN","Compartir archivos: SÍ","Partage fichiers : OUI","ファイル共有：オン","파일 공유: 켜짐","檔案分享：開啟"},
            {"File sharing: OFF","Condivisione file: OFF","Dateifreigabe: AUS","Compartir archivos: NO","Partage fichiers : NON","ファイル共有：オフ","파일 공유: 꺼짐","檔案分享：關閉"},
            {"Allow sharing: ON","Consenso invio: ON","Freigabe erlaubt: AN","Permitir compartir: SÍ","Autoriser partage : OUI","共有を許可：オン","공유 허용: 켜짐","允許分享：開啟"},
            {"Allow sharing: OFF","Consenso invio: OFF","Freigabe erlaubt: AUS","Permitir compartir: NO","Autoriser partage : NON","共有を許可：オフ","공유 허용: 꺼짐","允許分享：關閉"},
            {"Only verified maps with a matching torrent can be shared.","Si condividono solo mappe verificate con un torrent corrispondente.","Nur geprüfte Karten mit passendem Torrent werden geteilt.","Solo se comparten mapas verificados con un torrent compatible.","Seules les cartes vérifiées avec un torrent correspondant sont partagées.","一致するトレントがある検証済みマップのみ共有できます。","일치하는 토렌트가 있는 검증된 맵만 공유합니다.","只分享已驗證且有對應種子的地圖。"},
            {"Choose Selected this session in P2P sharing to select individual files.","Scegli Selected this session in P2P sharing per selezionare i file.","In P2P sharing Selected this session wählen, um Dateien auszuwählen.","Elige Selected this session en P2P sharing para elegir archivos.","Choisissez Selected this session dans P2P sharing pour choisir les fichiers.","個別指定はP2P sharingでSelected this sessionを選択。","개별 파일 선택은 P2P sharing의 Selected this session을 선택하세요.","要個別選取檔案，請在 P2P sharing 選 Selected this session。"},
            {"Verified","Verificata","Geprüft","Verificado","Vérifiée","検証済み","검증됨","已驗證"},
            {"Not verified","Non verificata","Nicht geprüft","Sin verificar","Non vérifiée","未検証","검증 안 됨","未驗證"},
            {"No installed maps found.","Nessuna mappa installata trovata.","Keine installierten Karten gefunden.","No se encontraron mapas instalados.","Aucune carte installée trouvée.","インストール済みマップはありません。","설치된 맵을 찾지 못했습니다.","找不到已安裝地圖。"},
            {"Verify map files, choose sharing or move eligible files to recovery.","Verifica mappe, scegli la condivisione o sposta file idonei in recupero.","Karten prüfen, teilen oder geeignete Dateien zur Wiederherstellung bewegen.","Verifica mapas, elige compartir o mueve archivos aptos a recuperación.","Vérifiez les cartes, réglez le partage ou déplacez les fichiers en récupération.","マップを検証、共有を選択、対象ファイルを復元用フォルダーへ移動。","맵 검증, 공유 선택 또는 가능한 파일을 복구 폴더로 이동합니다.","驗證地圖、選擇分享，或將符合條件的檔案移至復原區。"},
            {"Pause","Pausa","Pause","Pausar","Pause","一時停止","일시 정지","暫停"},
            {"Resume","Riprendi","Fortsetzen","Reanudar","Reprendre","再開","재개","繼續"},
            {"Priority: Low","Priorità: Bassa","Priorität: Niedrig","Prioridad: Baja","Priorité : Basse","優先度：低","우선순위: 낮음","優先順序：低"},
            {"Priority: Normal","Priorità: Normale","Priorität: Normal","Prioridad: Normal","Priorité : Normale","優先度：通常","우선순위: 보통","優先順序：一般"},
            {"Priority: High","Priorità: Alta","Priorität: Hoch","Prioridad: Alta","Priorité : Haute","優先度：高","우선순위: 높음","優先順序：高"},
            {"Paused","In pausa","Pausiert","En pausa","En pause","一時停止中","일시 정지됨","已暫停"},
            {"Peers","Peer","Peers","Pares","Pairs","ピア","피어","節點"},
            {"Seeds","Seed","Seeds","Semillas","Sources","シード","시드","種子"},
            {"P2P keeps verified pieces. HTTP restarts on resume.","Il P2P conserva i pezzi verificati. L'HTTP riparte da zero.","P2P behält geprüfte Teile. HTTP beginnt von vorn.","P2P conserva las piezas verificadas. HTTP reinicia.","Le P2P garde les pièces vérifiées. HTTP redémarre.","P2Pは検証済みデータを保持。HTTPは再開時に最初から。","P2P는 검증한 조각을 보존합니다. HTTP는 다시 시작합니다.","P2P 保留已驗證區塊。HTTP 恢復時重新下載。"},
            {"Cycle queue priority: Low, Normal, High.","Cambia priorità in coda: Bassa, Normale, Alta.","Warteschlangenpriorität: Niedrig, Normal, Hoch.","Cambia prioridad de cola: Baja, Normal, Alta.","Priorité en file : Basse, Normale, Haute.","キューの優先度を低・通常・高に変更。","대기열 우선순위를 낮음, 보통, 높음으로 변경합니다.","切換佇列優先順序：低、一般、高。"},
            {"Duplicate","Duplicato","Duplikat","Duplicado","Doublon","重複","중복","重複"},
            {"Seeding","In condivisione","Wird geteilt","Compartiendo","En partage","配信中","공유 중","分享中"},
            {"Local","Locali","Lokal","Locales","Locaux","ローカル","로컬","本機"},
            {"Installed","Installate","Installiert","Instalados","Installées","導入済み","설치됨","已安裝"},
            {"Downloads","Download","Downloads","Descargas","Transferts","ダウンロード","다운로드","下載"},
            {"Collections","Collezioni","Sammlungen","Colecciones","Collections","コレクション","컬렉션","合集"},
            {"Campaign","Campagna","Kampagne","Campaña","Campagne","キャンペーン","캠페인","戰役"},
            {"Firefight","Firefight","Firefight","Tiroteo","Baptême du feu","ファイアファイト","총격전","槍林彈雨"},
            {"Multiplayer","Multiplayer","Mehrspieler","Multijugador","Multijoueur","マルチプレイ","멀티플레이","多人遊戲"},
            {"Back","Indietro","Zurück","Atrás","Retour","戻る","뒤로","返回"},
            {"Missing","Mancante","Fehlt","Falta","Manquante","未取得","미설치","缺少"},
            {"Version conflict","Versione diversa","Andere Version","Versión distinta","Autre version","別バージョン","다른 버전","版本不符"},
            {"Unavailable","Non disponibile","Nicht verfügbar","No disponible","Indisponible","入手不可","이용 불가","無法下載"},
            {"No collections available. Try Refresh.","Nessuna collezione disponibile. Premi Aggiorna.","Keine Sammlungen verfügbar. Bitte aktualisieren.","No hay colecciones. Pulsa Actualizar.","Aucune collection. Essayez Actualiser.","コレクションがありません。更新を押してください。","컬렉션이 없습니다. 새로 고침을 선택하세요.","沒有可用的合集。請重新整理。"},
            {"No collections of this type.","Nessuna collezione di questo tipo.","Keine Sammlungen dieses Typs.","No hay colecciones de este tipo.","Aucune collection de ce type.","この種類のコレクションはありません。","이 유형의 컬렉션이 없습니다.","沒有這類合集。"},
            {"Download missing maps","Scarica mappe mancanti","Fehlende Karten laden","Descargar mapas que faltan","Télécharger les cartes manquantes","未取得マップを取得","미설치 맵 다운로드","下載缺少的地圖"},
            {"Only missing maps of the required version enter the queue.","In coda vanno solo le mappe mancanti nella versione richiesta.","Nur fehlende Karten in der benötigten Version werden eingereiht.","Solo se encolan los mapas que faltan en la versión requerida.","Seules les cartes manquantes dans la version requise sont ajoutées.","必要なバージョンの未取得マップだけを待ち行列に追加。","필요한 버전의 미설치 맵만 대기열에 추가합니다.","只將缺少且符合指定版本的地圖加入佇列。"},
            {"Select a collection to see its maps in order.","Seleziona una collezione per vedere le mappe in ordine.","Sammlung wählen, um Karten der Reihe nach anzuzeigen.","Selecciona una colección para ver sus mapas en orden.","Choisissez une collection pour afficher ses cartes dans l'ordre.","コレクションを選ぶとマップが順番に表示されます。","컬렉션을 선택하면 맵이 순서대로 표시됩니다.","選擇合集以依序顯示地圖。"},
            {"To download","Da scaricare","Herunterladen","Por descargar","À télécharger","未取得分","다운로드 분량","待下載"},
            {"Share: all eligible maps","Condividi: tutte le mappe idonee","Freigabe: alle geeigneten Karten","Compartir: todos los mapas aptos","Partager : toutes les cartes admissibles","共有：対象マップすべて","공유: 대상 맵 전체","分享：所有符合資格的地圖"},
            {"Share: selected maps","Condividi: mappe selezionate","Freigabe: ausgewählte Karten","Compartir: mapas seleccionados","Partager : cartes sélectionnées","共有：選択したマップ","공유: 선택한 맵","分享：所選地圖"},
            {"Upload: menus & campaign","Upload: menu e campagna","Upload: Menüs und Kampagne","Subida: menús y campaña","Envoi : menus et campagne","送信：メニュー・キャンペーン","업로드: 메뉴 및 캠페인","上傳：選單與戰役"},
            {"Upload: multiplayer","Upload: multiplayer","Upload: Mehrspieler","Subida: multijugador","Envoi : multijoueur","送信：マルチプレイ","업로드: 멀티플레이","上傳：多人遊戲"},
            {"Total upload limit adjusts when you join or leave multiplayer.","Il limite totale cambia quando entri o esci dal multiplayer.","Das Gesamtlimit wechselt beim Beitritt oder Verlassen einer Partie.","El límite total cambia al entrar o salir del multijugador.","Le débit total change à l’entrée et à la sortie du multijoueur.","マルチプレイの参加・退出時に合計送信上限を切り替えます。","멀티플레이 참가 또는 종료 시 전체 업로드 한도가 바뀝니다.","進出多人遊戲時會自動切換總上傳上限。"},
            {"Sharing: paused","Condivisione: sospesa","Freigabe: pausiert","Compartir: en pausa","Partage : en pause","共有：一時停止中","공유: 일시 중지","分享：已暫停"},
            {"New downloads only. OFF stops sharing; pause active jobs in the queue.","Solo nuovi download. OFF ferma l'invio; usa Pausa per quelli attivi.","Nur neue Downloads. AUS stoppt Freigaben; laufende Aufträge pausieren.","Solo nuevas descargas. NO detiene el envío; pausa las activas en la cola.","Nouveaux transferts. NON arrête le partage ; mettez les autres en pause.","新規取得に適用。オフで共有停止。実行中の取得はキューで一時停止。","새 다운로드에 적용. 끄면 공유 중지. 진행 중인 전송은 대기열에서 일시 정지.","僅套用新下載。關閉即停止分享；進行中傳輸請在佇列暫停。"},
            {"Download maps","Download maps","Download maps","Download maps","Download maps","Download maps","Download maps","Download maps"},
            {"Rescan files","Rescan files","Rescan files","Rescan files","Rescan files","Rescan files","Rescan files","Rescan files"},
            {"Refresh catalog","Refresh catalog","Refresh catalog","Refresh catalog","Refresh catalog","Refresh catalog","Refresh catalog","Refresh catalog"},
            {"Check updates","Check updates","Check updates","Check updates","Check updates","Check updates","Check updates","Check updates"},
            {"Correct version","Versione corretta","Richtige Version","Versión correcta","Version correcte","対応バージョン","일치하는 버전","正確版本"},
            {"Choose an installed campaign or Firefight map to play.","Scegli una campagna o una mappa Firefight installata da avviare.","Installierte Kampagne oder Firefight-Karte zum Spielen wählen.","Elige una campaña o mapa Firefight instalado para jugar.","Choisissez une campagne ou carte Firefight installée à lancer.","インストール済みのキャンペーンやFirefightマップを選んで開始。","설치된 캠페인 또는 Firefight 맵을 선택하여 시작하세요.","選擇已安裝的戰役或 Firefight 地圖並開始。"},
            {"Rescan installed map files; existing files are preserved.","Rileggi i file delle mappe installate; i file esistenti restano intatti.","Installierte Kartendateien neu einlesen; Dateien bleiben erhalten.","Revisa los mapas instalados; conserva los archivos existentes.","Relit les cartes installées ; les fichiers sont conservés.","インストール済みマップを再検索。既存ファイルは保持します。","설치된 맵 파일을 다시 검색합니다. 기존 파일은 보존됩니다.","重新掃描已安裝地圖；保留既有檔案。"},
            {"Check signed collections now; lists also update automatically.","Controlla le raccolte firmate; gli elenchi si aggiornano anche da soli.","Signierte Sammlungen prüfen; Listen werden auch automatisch erneuert.","Comprueba las colecciones firmadas; también se actualizan solas.","Vérifie les collections signées ; les listes se mettent aussi à jour seules.","署名付きコレクションを今すぐ確認。一覧は自動更新もされます。","서명된 컬렉션을 확인합니다. 목록은 자동으로도 갱신됩니다.","立即檢查已簽章合集；清單也會自動更新。"},
            {"Share verified map files with other players. Requires P2P ON.","Invia mappe verificate ad altri giocatori. Richiede P2P ON.","Geprüfte Karten mit anderen Spielern teilen. Benötigt P2P AN.","Comparte mapas verificados con otros jugadores. Requiere P2P SÍ.","Partage les cartes vérifiées avec les autres joueurs. Nécessite P2P OUI.","検証済みマップを他のプレイヤーに共有。P2Pオンが必要です。","검증된 맵을 다른 플레이어와 공유합니다. P2P가 켜져 있어야 합니다.","與其他玩家分享已驗證地圖；須開啟 P2P。"},
            {"Allow this verified map to be shared for this session only.","Consenti l'invio di questa mappa verificata solo per questa sessione.","Diese geprüfte Karte nur für diese Sitzung zum Teilen erlauben.","Permite compartir este mapa verificado solo durante esta sesión.","Autorise le partage de cette carte vérifiée pour cette session seule.","この検証済みマップの共有を現在のセッションのみ許可します。","이번 세션에 한해 이 검증된 맵의 공유를 허용합니다.","僅在本次遊戲允許分享這張已驗證地圖。"},
            {"Verify the highlighted file before allowing it to be shared.","Verifica il file evidenziato prima di consentirne la condivisione.","Markierte Datei prüfen, bevor ihre Freigabe erlaubt wird.","Verifica el archivo resaltado antes de permitir compartirlo.","Vérifiez le fichier surligné avant d'autoriser son partage.","共有を許可する前に、強調表示されたファイルを検証します。","공유를 허용하기 전에 강조 표시된 파일을 검증하세요.","允許分享前，請先驗證反白的檔案。"},
            {"Verify all","Verify all","Verify all","Verify all","Verify all","Verify all","Verify all","Verify all"},
            {"Stop verification","Stop verification","Stop verification","Stop verification","Stop verification","Stop verification","Stop verification","Stop verification"},
            {"Check all installed gameplay maps, ignoring the search filter.","Verifica tutte le mappe giocabili installate, anche quelle filtrate.","Alle installierten spielbaren Karten ohne Suchfilter prüfen.","Verifica todos los mapas jugables instalados, sin filtrar.","Vérifie toutes les cartes jouables installées, sans filtre.","検索条件に関係なく、インストール済みのプレイ用マップを検証。","검색 필터와 관계없이 설치된 플레이용 맵을 모두 검증합니다.","檢查所有已安裝的可玩地圖，不受搜尋篩選限制。"},
            {"Stop the check and keep the results already obtained.","Ferma la verifica e conserva i risultati già ottenuti.","Prüfung stoppen und bisherige Ergebnisse behalten.","Detén la verificación y conserva los resultados obtenidos.","Arrête la vérification et garde les résultats obtenus.","検証を止め、完了した結果は保持します。","검증을 중단하고 완료된 결과는 유지합니다.","停止檢查並保留已完成的結果。"},
            {"Scanning installed files…","Lettura dei file installati…","Installierte Dateien werden erfasst…","Leyendo los archivos instalados…","Lecture des fichiers installés…","インストール済みファイルを検索中…","설치된 파일을 검색하는 중…","正在掃描已安裝的檔案…"},
            {"Issues","Problemi","Probleme","Problemas","Problèmes","問題","문제","問題"},
            {"Skipped","Saltati","Übersprungen","Omitidos","Ignorés","対象外","건너뜀","略過"}
        };
        return key<Count?text[key][i]:"";
    }
}
