// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>
namespace Chimera::SettingsPanels::VisualText {
enum Key {Title,FrameRate,Hud,Save,Load,Undo,Auto,Original,Normal,Center,Wide,Off,Weapon,ShowFPS,Limit,Horizontal,Vertical,Manual,Guides,Visible,Expand,Compact,Preview,Saved,Loaded,Failed,FovHelp,WideHelp,WeaponHelp,FpsHelp,SaveHelp,GameHelp,NumericHelp,Widescreen,NormalHelp,CenterHelp,Wide169Help,OffHelp,ReloadHelp,UndoHelp,Margins,FieldOfView,Count};
inline const char *get(Key k,std::string_view l) noexcept {
constexpr std::string_view codes[]={"en","it","de","es","fr","ja","ko","zh"};
if(l=="jp")l="ja";
if(l=="kr")l="ko";
if(l=="tw")l="zh";
unsigned c=0;for(unsigned i=0;i<8;++i)if(codes[i]==l)c=i;
static constexpr const char *texts[Count][8]={
{"Visual","Visuale","Anzeige","Visual","Affichage","表示","화면","顯示"},
{"Frame rate (FPS)","Frequenza fotogrammi (FPS)","Bildrate (FPS)","Fotogramas por segundo (FPS)","Fréquence d’images (FPS)","フレームレート（FPS）","프레임 속도(FPS)","影格率（FPS）"},
{"HUD","HUD","HUD","HUD","HUD","HUD","HUD","HUD"},
{"Save to INI","Salva in INI","INI speichern","Guardar en INI","Enregistrer INI","INIに保存","INI 저장","儲存至 INI"},
{"Reload INI","Ricarica INI","INI laden","Recargar INI","Recharger INI","INI再読込","INI 다시 읽기","重新載入 INI"},
{"Undo changes","Annulla modifiche","Änderungen zurück","Deshacer cambios","Annuler les changements","変更を戻す","변경 취소","復原變更"},
{"FOV Auto","FOV automatico","FOV automatisch","FOV automático","FOV automatique","FOV 自動","FOV 자동","FOV 自動"},
{"Game FOV","FOV del gioco","Spiel-FOV","FOV del juego","FOV du jeu","ゲームの FOV","게임 FOV","遊戲 FOV"},
{"Normal","Normale","Normal","Normal","Normal","標準","일반","標準"},
{"HUD 4:3","HUD 4:3","HUD 4:3","HUD 4:3","HUD 4:3","HUD 4:3","HUD 4:3","HUD 4:3"},
{"HUD 16:9","HUD 16:9","HUD 16:9","HUD 16:9","HUD 16:9","HUD 16:9","HUD 16:9","HUD 16:9"},
{"Off","Disattivato","Aus","Desactivado","Désactivé","オフ","끄기","關閉"},
{"Lock weapon FOV","Blocca FOV arma","Waffen-FOV fixieren","Fijar FOV del arma","Fixer FOV de l’arme","武器の FOV を固定","무기 FOV 고정","鎖定武器 FOV"},
{"Show FPS","Mostra FPS","FPS anzeigen","Mostrar FPS","Afficher les FPS","FPS表示","FPS 표시","顯示 FPS"},
{"FPS limit","Limite FPS","FPS-Limit","Límite FPS","Limite FPS","FPS制限","FPS 제한","FPS 上限"},
{"Horizontal (X)","Orizzontale (X)","Horizontal (X)","Horizontal (X)","Horizontal (X)","横方向 (X)","가로 (X)","水平 (X)"},
{"Vertical (Y)","Verticale (Y)","Vertikal (Y)","Vertical (Y)","Vertical (Y)","縦方向 (Y)","세로 (Y)","垂直 (Y)"},
{"Manual","Manuale","Manuell","Manual","Manuel","手動","수동","手動"},
{"Margin guides","Guide margini","Randhilfen","Guías de margen","Repères des marges","余白ガイド","여백 안내선","邊距輔助線"},
{"Show HUD (session)","Mostra HUD (sessione)","HUD anzeigen (Sitzung)","Mostrar HUD (sesión)","Afficher HUD (session)","HUD表示（今回のみ）","HUD 표시 (현재 세션)","顯示 HUD（本次）"},
{"Expand +","Espandi +","Erweitern +","Ampliar +","Agrandir +","拡大 +","확장 +","展開 +"},
{"Compact -","Compatto -","Kompakt -","Compacto -","Réduire -","縮小 -","축소 -","縮小 -"},
{"Live preview; Save keeps changes.","Anteprima attiva; Salva mantiene le modifiche.","Live-Vorschau; Speichern übernimmt Änderungen.","Vista previa; Guardar conserva los cambios.","Aperçu actif ; enregistrez pour conserver.","リアルタイム表示。保存で変更を保持。","실시간 미리보기. 저장하면 변경이 유지됩니다.","即時預覽；儲存後保留變更。"},
{"Visual and HUD saved.","Visuale e HUD salvati.","Anzeige und HUD gespeichert.","Visual y HUD guardados.","Affichage et HUD enregistrés.","表示とHUDを保存しました。","화면과 HUD를 저장했습니다.","顯示與 HUD 已儲存。"},
{"Saved values loaded.","Valori salvati caricati.","Gespeicherte Werte geladen.","Valores guardados cargados.","Valeurs enregistrées chargées.","保存済み設定を読み込みました。","저장된 설정을 불러왔습니다.","已載入儲存的設定。"},
{"Operation failed; check settings_panels.log.","Operazione non riuscita: controlla settings_panels.log.","Fehlgeschlagen: settings_panels.log prüfen.","Error: consulta settings_panels.log.","Échec : voir settings_panels.log.","失敗。settings_panels.log を確認。","실패: settings_panels.log를 확인하세요.","操作失敗，請查看 settings_panels.log。"},
{"Auto adapts to aspect ratio. Slider sets horizontal FOV, 30–150 degrees.","Auto adatta il FOV al formato. Slider: FOV orizzontale, 30–150 gradi.","Auto passt ans Bildformat an. Regler: horizontales FOV, 30–150 Grad.","Auto adapta al formato. Control: FOV horizontal, 30–150 grados.","Auto adapte au format. Curseur : FOV horizontal, 30–150 degrés.","自動は画面比率に対応。スライダーは水平FOV、30～150度。","자동은 화면 비율에 맞춥니다. 슬라이더: 가로 FOV 30–150도.","自動依畫面比例調整。滑桿設定水平 FOV，30–150 度。"},
{"HUD layout. Off requires native fonts; no font settings are changed.","Disposizione HUD. Off richiede font nativi; i font non vengono cambiati.","HUD-Anordnung. Aus benötigt native Schriften; Schriftwerte bleiben gleich.","Diseño HUD. Desactivar requiere fuentes nativas; no se cambian fuentes.","Disposition HUD. Désactivation réservée aux polices natives.","HUD配置。オフには標準フォントが必要。フォント設定は保持。","HUD 배치. 끄려면 기본 글꼴이 필요합니다. 글꼴 설정은 유지됩니다.","HUD 位置。關閉需使用原始字型；不會更改字型設定。"},
{"Keep the weapon model FOV stable when the camera FOV changes.","Mantiene stabile il FOV del modello arma quando cambia quello della camera.","Waffenmodell-FOV bei Änderungen des Kamera-FOV stabil halten.","Mantiene el FOV del arma al cambiar el FOV de la cámara.","Garde le FOV de l’arme stable quand celui de la caméra change.","カメラFOV変更時も武器モデルのFOVを固定。","카메라 FOV 변경 시 무기 모델 FOV를 유지합니다.","鏡頭 FOV 改變時，保持武器模型 FOV 穩定。"},
{"Show FPS and limit 30–1000 FPS. Uncheck the limit for unlimited FPS.","Contatore e limite 30–1000 FPS. Togli la spunta al limite per FPS illimitati.","FPS anzeigen und 30–1000 begrenzen. Ohne Haken unbegrenzte FPS.","Contador y límite de 30–1000 FPS. Desmarca el límite para FPS ilimitados.","Compteur et limite de 30–1000 FPS. Décochez la limite pour FPS illimités.","FPS表示と30～1000 FPS制限。チェックを外すと無制限。","FPS 표시 및 30–1000 제한. 제한 체크를 해제하면 무제한입니다.","顯示 FPS 並限制為 30–1000；取消上限勾選即為無上限。"},
{"Save Visual and HUD to chimera.ini with backup; fonts stay unchanged.","Salva Visuale e HUD in chimera.ini con backup; font invariati.","Anzeige und HUD mit Sicherung speichern; Schriften bleiben unverändert.","Guarda Visual y HUD con copia; fuentes sin cambios.","Enregistre Affichage et HUD avec sauvegarde ; polices inchangées.","表示とHUDをバックアップ付きで保存。フォントは保持。","화면과 HUD를 백업과 함께 저장합니다. 글꼴은 유지됩니다.","備份並儲存顯示與 HUD；字型設定不變。"},
{"Let Halo control the FOV (chimera_fov off). The manual value is inactive.","Lascia il FOV a Halo (chimera_fov off). Il valore manuale non è attivo.","Halo steuert das FOV (chimera_fov off). Der manuelle Wert ist inaktiv.","Halo controla el FOV (chimera_fov off). El valor manual está inactivo.","Halo gère le FOV (chimera_fov off). La valeur manuelle est inactive.","HaloのFOVを使用（chimera_fov off）。手動値は無効。","Halo의 FOV 사용 (chimera_fov off). 수동 값은 적용되지 않습니다.","由 Halo 控制 FOV（chimera_fov off）。手動值不生效。"},
{"Enter a whole number. Enter applies; Escape cancels this field.","Scrivi un numero intero. Invio applica; Esc annulla il campo.","Ganzzahl eingeben. Eingabe übernimmt; Escape verwirft das Feld.","Escribe un entero. Intro aplica; Esc cancela el campo.","Entrez un entier. Entrée applique ; Échap annule ce champ.","整数を入力。Enterで適用、Escで入力を取消。","정수 입력. Enter 적용, Esc 입력 취소.","輸入整數。Enter 套用，Esc 取消此欄位。"},
{"HUD widescreen layout","Disposizione HUD widescreen","HUD-Breitbildanordnung","Disposición HUD panorámica","Disposition HUD écran large","HUDのワイド配置","와이드 화면 HUD 배치","寬螢幕 HUD 配置"},
{"Normal: use the available screen width for the HUD.","Normale: distribuisce l’HUD sulla larghezza dello schermo.","Normal: HUD über die verfügbare Bildschirmbreite verteilen.","Normal: usa el ancho disponible de la pantalla para el HUD.","Normal : répartit le HUD sur la largeur de l’écran.","標準：画面の横幅に合わせてHUDを配置。","일반: 화면 너비에 맞게 HUD를 배치합니다.","標準：依螢幕可用寬度配置 HUD。"},
{"Keep the HUD inside a centered 4:3 area.","Mantiene l’HUD in una zona centrale 4:3.","HUD auf einen mittigen 4:3-Bereich begrenzen.","Mantiene el HUD en una zona central de 4:3.","Garde le HUD dans une zone centrale 4:3.","HUDを中央の4:3領域に配置。","HUD를 중앙 4:3 영역에 배치합니다.","將 HUD 保持在中央 4:3 區域。"},
{"Keep the HUD inside a centered 16:9 area on wider screens.","Sugli schermi più larghi mantiene l’HUD nella zona centrale 16:9.","Auf breiteren Bildschirmen HUD im mittigen 16:9-Bereich halten.","En pantallas más anchas, mantiene el HUD en una zona central 16:9.","Sur écran plus large, garde le HUD dans une zone centrale 16:9.","横長画面でもHUDを中央の16:9領域に配置。","더 넓은 화면에서 HUD를 중앙 16:9 영역에 배치합니다.","在更寬的螢幕上，將 HUD 保持在中央 16:9 區域。"},
{"Disable the widescreen fix. Unavailable while font overrides are active.","Disattiva il fix widescreen. Non disponibile con i font override attivi.","Breitbildkorrektur aus. Mit aktiven Ersatzschriften nicht verfügbar.","Desactiva la corrección panorámica. No disponible con fuentes sustituidas.","Désactive la correction écran large. Indisponible avec les polices remplacées.","ワイド補正を無効化。代替フォント使用中は選択不可。","와이드 보정 끄기. 글꼴 대체가 활성화되면 사용할 수 없습니다.","關閉寬螢幕修正。啟用替代字型時無法使用。"},
{"Read Visual and HUD from chimera.ini, discarding unsaved panel edits.","Rilegge Visuale e HUD da chimera.ini e scarta le modifiche non salvate.","Anzeige und HUD aus chimera.ini laden; ungespeicherte Änderungen verwerfen.","Lee Visual y HUD de chimera.ini y descarta cambios sin guardar.","Relit Affichage et HUD depuis chimera.ini, sans garder les modifications non enregistrées.","INIから表示とHUDを再読込。未保存の変更は破棄。","INI에서 화면과 HUD를 다시 읽고 저장하지 않은 변경을 취소합니다.","從 INI 重新載入顯示與 HUD，捨棄未儲存的變更。"},
{"Restore the last saved or loaded Visual and HUD values.","Ripristina gli ultimi valori Visuale e HUD salvati o caricati.","Zuletzt gespeicherte oder geladene Anzeige- und HUD-Werte wiederherstellen.","Restaura los últimos valores Visual y HUD guardados o cargados.","Rétablit les dernières valeurs Affichage et HUD enregistrées ou chargées.","最後に保存・読込した表示とHUDの値に戻す。","마지막으로 저장하거나 불러온 화면 및 HUD 값으로 복원합니다.","還原上次儲存或載入的顯示與 HUD 值。"},
{"HUD margins","Margini dell’HUD","HUD-Ränder","Márgenes del HUD","Marges du HUD","HUD の余白","HUD 여백","HUD 邊距"},
{"Field of view (FOV)","Campo visivo (FOV)","Sichtfeld (FOV)","Campo de visión (FOV)","Champ de vision (FOV)","視野角（FOV）","시야각(FOV)","視野範圍（FOV）"}};
return texts[k<Count?k:Title][c];
}
}
