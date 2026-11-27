// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <string_view>

namespace Chimera::FontCategories::PanelHelp {
enum class Key { Size, Width, Weight, X, Y, ShadowX, ShadowY, FontRow,
    Save, Cancel, Reload, Mode, Preset, Reset, All, Category, Match, Family,
    Highlight, Compact, Select, ApplyFont, CloseFont, Resize, Move, Property,
    Scroll, ScrollList, Intro, Count };
constexpr unsigned language_index(std::string_view language) noexcept {
    if(language=="it")return 1;
    if(language=="de")return 2;
    if(language=="es")return 3;
    if(language=="fr")return 4;
    if(language=="jp" || language=="ja")return 5;
    if(language=="kr" || language=="ko")return 6;
    if(language=="tw" || language=="zh")return 7;
    return 0;
}
constexpr const char *font_family(std::string_view language) noexcept {
    switch(language_index(language)) {
        case 5:return "Source Han Sans";
        case 6:return "Source Han Sans K";
        case 7:return "Source Han Sans TC";
        default:return "Segoe UI";
    }
}
// Columns: English, Italian, German, Spanish, French, Japanese, Korean, Traditional Chinese.
inline constexpr std::array<std::array<const char *,8>,static_cast<unsigned>(Key::Count)> text{{
    {{"Font size for the selected category.","Dimensione del font della categoria selezionata.","Schriftgröße der gewählten Kategorie.","Tamaño de letra de la categoría seleccionada.","Taille du texte de la catégorie sélectionnée.","選択中のカテゴリの文字サイズを変更します。","선택한 범주의 글자 크기를 조절합니다.","調整所選類別的文字大小。"}},
    {{"Character width for this category; 0 = automatic.","Larghezza dei caratteri di questa categoria; 0 = automatica.","Zeichenbreite dieser Kategorie; 0 = automatisch.","Ancho de los caracteres de esta categoría; 0 = automático.","Largeur des caractères de cette catégorie ; 0 = automatique.","このカテゴリの文字幅です。0 は自動です。","이 범주의 글자 너비입니다. 0은 자동입니다.","調整此類別的字寬；0 表示自動。"}},
    {{"Font weight; automatic with Auto-match. Font support varies.","Peso del font; automatico con Auto-match. Dipende dal font.","Schriftstärke; mit Auto-match automatisch. Schriftabhängig.","Grosor; automático con Auto-match. Depende de la fuente.","Graisse ; automatique avec Auto-match. Selon la police.","文字の太さです。Auto-match 有効時は自動です。","글꼴 굵기입니다. Auto-match가 켜져 있으면 자동입니다.","調整字重；啟用 Auto-match 時自動設定。"}},
    {{"Move this category's text horizontally.","Sposta in orizzontale i testi di questa categoria.","Text dieser Kategorie horizontal verschieben.","Desplaza horizontalmente el texto de esta categoría.","Déplace horizontalement le texte de cette catégorie.","このカテゴリの文字を左右に移動します。","이 범주의 글자를 좌우로 이동합니다.","水平移動此類別的文字。"}},
    {{"Move this category's text vertically.","Sposta in verticale i testi di questa categoria.","Text dieser Kategorie vertikal verschieben.","Desplaza verticalmente el texto de esta categoría.","Déplace verticalement le texte de cette catégorie.","このカテゴリの文字を上下に移動します。","이 범주의 글자를 위아래로 이동합니다.","垂直移動此類別的文字。"}},
    {{"Move this category's shadow horizontally.","Sposta in orizzontale l'ombra di questa categoria.","Schatten dieser Kategorie horizontal verschieben.","Desplaza horizontalmente la sombra de esta categoría.","Déplace horizontalement l'ombre de cette catégorie.","このカテゴリの影を左右に移動します。","이 범주의 그림자를 좌우로 이동합니다.","水平移動此類別的陰影。"}},
    {{"Move this category's shadow vertically.","Sposta in verticale l'ombra di questa categoria.","Schatten dieser Kategorie vertikal verschieben.","Desplaza verticalmente la sombra de esta categoría.","Déplace verticalement l'ombre de cette catégorie.","このカテゴリの影を上下に移動します。","이 범주의 그림자를 위아래로 이동합니다.","垂直移動此類別的陰影。"}},
    {{"Select a family, then press Preview font to preview it.","Seleziona una famiglia, poi premi Preview font per provarla.","Schrift wählen und mit Preview font ausprobieren.","Elige una fuente y pulsa Preview font para probarla.","Choisissez une police, puis Preview font pour l'essayer.","書体を選び、Preview font でプレビューします。","글꼴을 선택한 뒤 Preview font로 미리 봅니다.","選擇字型，再按 Preview font 預覽。"}},
    {{"Save all 6 font categories. Presets are saved as Manual values.","Salva tutte le 6 categorie. I preset sono salvati come valori Manual.","Alle 6 Schriftkategorien speichern. Presets werden manuelle Werte.","Guarda las 6 categorías. Los preajustes se guardan como Manual.","Enregistre les 6 catégories. Le préréglage devient manuel.","全6カテゴリを保存します。プリセットは手動値として保存します。","6개 글꼴 범주를 저장합니다. 프리셋은 수동 값으로 저장됩니다.","儲存全部六個字型類別；預設會儲存為手動值。"}},
    {{"Discard unsaved Fonts and Visual/HUD edits, then close.","Scarta le modifiche non salvate a Fonts e Visual/HUD e chiude.","Ungespeicherte Fonts- und Visual/HUD-Änderungen verwerfen, schließen.","Descarta cambios sin guardar de Fonts y Visual/HUD y cierra.","Annule les modifications Fonts et Visual/HUD non sauvées et ferme.","Fonts と Visual/HUD の未保存の変更を破棄して閉じます。","저장하지 않은 Fonts 및 Visual/HUD 변경을 버리고 닫습니다.","捨棄 Fonts 與 Visual/HUD 尚未儲存的變更，然後關閉。"}},
    {{"Discard preview; load saved INI values for manual editing.","Scarta l'anteprima e carica l'INI salvato in modifica manuale.","Vorschau verwerfen; gespeicherte INI zum Bearbeiten laden.","Descarta la vista previa y carga el INI para editarlo.","Abandonne l'aperçu et charge l'INI enregistré pour le modifier.","プレビューを破棄し、保存済み INI を編集用に読み込みます。","미리 보기를 취소하고 저장된 INI를 수동 편집합니다.","捨棄預覽，載入已儲存的 INI 供手動編輯。"}},
    {{"Preset previews the language defaults. Manual copies them for editing.","Preset mostra i valori della lingua. Manual li copia per modificarli.","Preset zeigt Sprachvorgaben. Manual kopiert sie zum Bearbeiten.","Preset muestra valores del idioma. Manual los copia para editarlos.","Preset affiche les valeurs de langue. Manual les copie pour édition.","Preset は言語の既定値を表示。Manual は編集用にコピーします。","Preset은 언어 기본값을 표시합니다. Manual은 편집용으로 복사합니다.","Preset 預覽語言預設；Manual 複製目前預設供編輯。"}},
    {{"Reset all 6 categories to this language's preset and save.","Ripristina le 6 categorie dal preset della lingua e salva.","Alle 6 Kategorien auf das Sprachpreset setzen und speichern.","Aplica el preajuste del idioma a las 6 categorías y guarda.","Rétablit les 6 catégories du préréglage de la langue et sauve.","全6カテゴリを現在の言語のプリセットに戻して保存します。","6개 범주를 현재 언어의 프리셋으로 복원하고 저장합니다.","將六個類別還原為目前語言的預設並儲存。"}},
    {{"Restore only this category from saved INI, not the preset.","Recupera questa categoria dall'INI salvato, non dal preset.","Nur diese Kategorie aus der INI laden, nicht aus dem Preset.","Restaura esta categoría desde el INI, no desde el preajuste.","Restaure cette catégorie depuis l'INI, pas le préréglage.","このカテゴリをプリセットではなく保存済み INI に戻します。","이 범주만 프리셋이 아닌 저장된 INI 값으로 복원합니다.","僅從已儲存的 INI 還原此類別，不套用預設。"}},
    {{"Game fonts bypasses replacements; category values stay unchanged.","Game fonts usa i font nativi; i valori delle categorie restano invariati.","Game fonts verwendet Originalschriften; Kategoriewerte bleiben erhalten.","Game fonts usa fuentes nativas; conserva los valores por categoría.","Game fonts utilise les polices natives et garde les valeurs des catégories.","Game fonts は元の書体を表示。各カテゴリの設定値は維持します。","Game fonts는 원본 글꼴을 사용하며 범주 설정값은 유지합니다.","Game fonts 使用原始字型，保留各類別的設定值。"}},
    {{"Replace this category only; requires Replacement fonts above.","Sostituisce solo questa categoria; richiede Replacement fonts sopra.","Nur diese Kategorie ersetzen; oben Replacement fonts aktivieren.","Sustituye solo esta categoría; requiere Replacement fonts arriba.","Remplace cette catégorie seule ; activez Replacement fonts ci-dessus.","このカテゴリのみ置換。上で Replacement fonts を選択してください。","이 범주만 대체합니다. 위에서 Replacement fonts를 선택해야 합니다.","只替換此類別；需先在上方選擇 Replacement fonts。"}},
    {{"Match the original font style; keep sizes and offsets.","Abbina lo stile al font nativo; conserva dimensioni e offset.","Originalschrift zuordnen; Größe und Versatz beibehalten.","Asocia el estilo al original; conserva tamaños y posiciones.","Associe le style d'origine ; conserve tailles et décalages.","元の書体に合わせます。サイズと位置は維持します。","원본 글꼴에 맞추되 크기와 위치는 유지합니다.","配對原生字型風格，保留大小與偏移。"}},
    {{"Search available font families and preview your choice.","Cerca le famiglie disponibili e visualizza l'anteprima.","Verfügbare Schriften suchen und Vorschau anzeigen.","Busca fuentes disponibles y muestra una vista previa.","Recherche les polices disponibles avec un aperçu.","利用可能な書体を検索し、プレビューします。","사용 가능한 글꼴을 검색하고 미리 봅니다.","搜尋可用字型並預覽。"}},
    {{"Outline visible text from the selected category only.","Evidenzia i testi visibili della sola categoria selezionata.","Sichtbaren Text nur der gewählten Kategorie markieren.","Resalta el texto visible solo de la categoría seleccionada.","Encadre le texte visible de la catégorie sélectionnée seule.","選択中のカテゴリの表示文字だけを枠で強調します。","선택한 범주의 화면에 보이는 글자만 강조합니다.","僅框選所選類別中目前可見的文字。"}},
    {{"Change spacing; all 7 font controls stay visible in both layouts.","Cambia la spaziatura; tutti i 7 parametri restano sempre visibili.","Abstände ändern; alle 7 Schriftregler bleiben in beiden Ansichten sichtbar.","Cambia el espaciado; los 7 controles siguen visibles en ambas vistas.","Change l'espacement ; les 7 réglages restent visibles dans les deux vues.","間隔を変更します。両方の表示で7項目すべてが表示されます。","간격을 변경합니다. 두 보기 모두 7개 글꼴 설정이 표시됩니다.","調整間距；兩種版面都會顯示全部七個字型設定。"}},
    {{"Select a font category to edit or highlight.","Scegli la categoria di font da modificare o evidenziare.","Schriftkategorie zum Bearbeiten oder Markieren wählen.","Elige la categoría que quieres editar o resaltar.","Choisissez la catégorie à modifier ou à mettre en évidence.","編集または強調表示するカテゴリを選びます。","편집하거나 강조할 글꼴 범주를 선택합니다.","選擇要編輯或標示的字型類別。"}},
    {{"Preview the chosen font; Save all fonts makes it permanent.","Prova il font scelto; Save all fonts lo rende permanente.","Gewählte Schrift testen; Save all fonts speichert sie dauerhaft.","Prueba la fuente elegida; Save all fonts la guarda.","Essaie la police choisie ; Save all fonts la conserve.","選んだ書体を試します。Save all fonts で保存します。","선택한 글꼴을 미리 봅니다. Save all fonts로 저장합니다.","預覽所選字型；按 Save all fonts 儲存。"}},
    {{"Close the list without applying the selected font.","Chiude la lista senza applicare il font selezionato.","Liste schließen, ohne die gewählte Schrift anzuwenden.","Cierra la lista sin aplicar la fuente seleccionada.","Ferme la liste sans appliquer la police sélectionnée.","選択した書体を適用せずに一覧を閉じます。","선택한 글꼴을 적용하지 않고 목록을 닫습니다.","關閉清單，不套用所選字型。"}},
    {{"Drag to resize the panel, not the game's fonts.","Trascina per ridimensionare il pannello, non i font del gioco.","Ziehen ändert die Fenstergröße, nicht die Spielschrift.","Arrastra para redimensionar el panel, no el texto del juego.","Redimensionne le panneau, sans changer les textes du jeu.","ドラッグでパネルの大きさを変更します。ゲームの文字は不変です。","드래그로 패널 크기를 바꿉니다. 게임 글자 크기는 유지됩니다.","拖曳調整面板大小，不影響遊戲字體大小。"}},
    {{"Drag the title to move the panel.","Trascina il titolo per spostare il pannello.","Zum Verschieben die Titelleiste ziehen.","Arrastra el título para mover el panel.","Faites glisser le titre pour déplacer le panneau.","タイトルをドラッグしてパネルを移動します。","제목을 드래그해 패널을 이동합니다.","拖曳標題以移動面板。"}},
    {{"Tab selects the next font property; Ctrl+N edits its value.","Tab seleziona il parametro successivo; Ctrl+N modifica il valore.","Tab wählt den nächsten Schriftwert; Ctrl+N bearbeitet ihn.","Tab selecciona el siguiente ajuste; Ctrl+N edita su valor.","Tab choisit le réglage suivant ; Ctrl+N modifie sa valeur.","Tab で次の項目を選択、Ctrl+N で値を編集します。","Tab으로 다음 속성을 선택하고 Ctrl+N으로 값을 편집합니다.","Tab 選擇下一個字型設定；Ctrl+N 編輯數值。"}},
    {{"Scroll this category's properties.","Scorri i parametri di questa categoria.","Parameter dieser Kategorie durchblättern.","Desplaza los parámetros de esta categoría.","Fait défiler les paramètres de cette catégorie.","このカテゴリの設定項目をスクロールします。","이 범주의 설정 항목을 스크롤합니다.","捲動此類別的設定項目。"}},
    {{"Scroll over the list or drag the scrollbar.","Usa la rotella sull’elenco o trascina la barra.","Mit dem Mausrad scrollen oder den Balken ziehen.","Usa la rueda sobre la lista o arrastra la barra.","Utilisez la molette sur la liste ou faites glisser la barre.","一覧でホイールを回すか、スクロールバーをドラッグします。","목록 위에서 휠을 돌리거나 스크롤바를 끄세요.","在清單上捲動滾輪，或拖曳捲軸。"}},
    {{"Hover for help. Save all fonts keeps changes to all 6 categories.","Passa sui comandi per aiuto. Save all fonts salva tutte le 6 categorie.","Für Hilfe auf einen Regler zeigen. Save all fonts speichert alle 6 Kategorien.","Pasa sobre un control. Save all fonts guarda las 6 categorías.","Survolez pour l'aide. Save all fonts enregistre les 6 catégories.","項目に重ねて説明を表示。Save all fonts は全6カテゴリを保存します。","항목에 마우스를 올려 도움말 보기. Save all fonts는 6개 범주를 저장합니다.","移至控制項以查看說明。Save all fonts 儲存全部六個類別。"}}
}};
constexpr const char *get(Key key,std::string_view language) noexcept {
    return text[static_cast<unsigned>(key)][language_index(language)];
}
}
