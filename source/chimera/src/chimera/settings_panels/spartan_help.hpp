// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string_view>
namespace Chimera::SettingsPanels {
inline const char *spartan_hint(int action,std::string_view language) noexcept {
    unsigned key=0;
    if(action>=620 && action<628)key=1+(action-620)/2;
    if(action==651)key=1;
    if(action==652)key=3;
    if(action==653)key=4;
    if(action==613 || action==646)key=5;
    if(action==614 || action==634 || action==645)key=6;
    if(action==615 || action==631 || action==642)key=2;
    if(action==616 || action==640)key=7;
    if(action==617 || action==647)key=8;
    if(action==618 || action==648)key=9;
    if(action==619 || action==649)key=10;
    if(action==630 || action==641)key=11;
    if(action==632 || action==643)key=11;
    if(action==633 || action==644)key=11;
    if(action==650)key=12;
    unsigned col=0;constexpr std::string_view codes[]={"en","it","de","es","fr","jp","kr","tw"};
    if(language=="ja")language="jp";
    if(language=="ko")language="kr";
    if(language=="zh")language="tw";
    for(unsigned i=0;i<8;++i)if(codes[i]==language)col=i;
    static constexpr const char *text[13][8]={
        {"Books restores defaults. Edits become Custom and autosave to INI. Startup: Original.","Books ripristina i valori. Le modifiche diventano Custom e si salvano nell'INI. Avvio: Original.","Books setzt Standardwerte. Aenderungen werden Custom und im INI gespeichert. Start: Original.","Books restaura valores. Los cambios pasan a Custom y se guardan en INI. Inicio: Original.","Books restaure les valeurs. Les modifications passent en Custom et sont sauvegardees dans l'INI. Demarrage : Original.","Booksで既定値に戻ります。変更はCustomとしてINIに自動保存。起動時はOriginal。","Books는 기본값 복원. 변경 시 Custom으로 전환하여 INI 자동 저장. 시작은 Original.","Books 還原預設值。修改後切換 Custom 並自動儲存 INI。啟動時為 Original。"},
        {"Player movement multiplier; world simulation speed stays unchanged.","Moltiplicatore movimento del giocatore; non accelera il mondo.","Bewegung des Spielers; die Spielsimulation bleibt unveraendert.","Multiplica el movimiento del jugador, no la velocidad del mundo.","Multiplie le mouvement du joueur, sans accelerer le monde.","プレイヤーの移動倍率。ゲーム全体の速度は変更しません。","플레이어 이동 배율. 전체 게임 속도는 유지됩니다.","玩家移動倍率，不改變整體遊戲速度。"},
        {"Player melee damage only; gun damage stays unchanged.","Solo danno corpo a corpo del giocatore; armi da fuoco invariate.","Nur Nahkampfschaden des Spielers; Schusswaffen unveraendert.","Solo dano cuerpo a cuerpo del jugador; armas de fuego sin cambios.","Degats de melee du joueur uniquement ; armes a feu inchangees.","プレイヤーの近接ダメージのみ。銃の威力は変わりません。","플레이어 근접 피해만 변경합니다. 총기 피해는 유지됩니다.","僅調整玩家近戰傷害，槍械傷害不變。"},
        {"0.80x means 20% less combat damage. Falls and vehicle crush unchanged.","0.80x = 20% danni da combattimento in meno. Cadute e schiacciamento invariati.","0.80x bedeutet 20% weniger Kampfschaden. Sturz und Ueberfahren unveraendert.","0.80x = 20% menos dano de combate. Caidas y atropellos sin cambios.","0.80x = 20% de degats de combat en moins. Chutes et ecrasement inchanges.","0.80倍は戦闘ダメージ20%減。落下と車両による圧死は変更しません。","0.80배는 전투 피해 20% 감소입니다. 낙하와 차량 압사는 유지됩니다.","0.80 倍代表戰鬥傷害降低 20%。墜落與載具輾壓不變。"},
        {"Launch velocity only. Books +5%: about +10% height; gravity unchanged.","Solo impulso iniziale. Books +5%: circa +10% altezza; gravita invariata.","Nur Absprunggeschwindigkeit. Books +5%: etwa +10% Hoehe; Schwerkraft unveraendert.","Solo impulso inicial. Books +5%: altura aprox. +10%; gravedad sin cambios.","Impulsion initiale seule. Books +5% : hauteur env. +10% ; gravite inchangee.","跳び出し速度のみ。Booksは5%増、理論上の高さは約10%増。重力は不変。","초기 도약 속도만 변경. Books는 5% 증가, 높이는 약 10% 증가. 중력 유지.","僅調整起跳速度。Books 增加 5%，理論高度約增 10%。重力不變。"}

        ,{"Adds a ground shove when no launch applies. Launch takes priority; native push retained.","Aggiunge spinta a terra se non scatta il lancio. Il lancio prevale; spinta nativa conservata.","Zusaetzlicher Bodenstoss ohne Wurf. Wurf hat Vorrang; Originalimpuls bleibt.","Empuje extra a ras del suelo sin lanzamiento. Lanzamiento tiene prioridad; impulso nativo intacto.","Poussee au sol en plus, sans projection. La projection prime ; impulsion native conservee.","吹き飛ばしがない時に地上の押しを追加。吹き飛ばし優先。元の反動は維持。","날리기 없는 타격에 지상 밀침 추가. 날리기 우선, 원래 충격 유지.","未觸發拋飛時追加地面擊退。拋飛優先，保留原生衝力。"}
        ,{"Extra push 1-2x, shared by Gentle/Launch. Native impulse retained; damage separate.","Spinta extra 1-2x per Gentle e Launch. Impulso originale conservato; danno separato.","Zusatzstoss 1-2x fuer Gentle/Launch. Originalimpuls bleibt; Schaden separat.","Empuje extra 1-2x para Gentle/Launch. Impulso nativo intacto; dano separado.","Poussee ajoutee 1-2x pour Gentle/Launch. Impulsion native conservee ; degats separes.","GentleとLaunch共通の追加強度1～2倍。元の反動を維持。ダメージは別。","Gentle/Launch 공통 추가 강도 1~2배. 원래 충격 유지, 피해는 별도.","Gentle 與 Launch 共用追加強度 1–2 倍。保留原生衝力，傷害另計。"}
        ,{"Separate overshield choices. Add effects, use strongest values; loss restores base.","Scelte dedicate al sovrascudo: aggiunge effetti e usa i valori piu forti; poi torna alla base.","Eigene Overshield-Werte. Effekte addieren, staerkster Wert gilt; danach Basis.","Opciones propias del sobreescudo. Suma efectos y usa el valor mayor; luego vuelve a base.","Reglages du surbouclier : effets ajoutes, valeur la plus forte ; retour a la base ensuite.","オーバーシールド専用設定。効果追加・強い値を優先。終了時は基本値に復帰。","오버실드 전용 설정. 효과 추가 및 강한 값 우선. 종료 시 기본값 복원.","超級護盾專用設定：增加效果、採用較強數值，結束後還原基礎。"}
        ,{"Launch only on a lethal melee. Combine with Gentle for a light push on other hits.","Lancio al melee letale. Combina con Gentle per spingere piano sui colpi non letali.","Wurf beim toedlichen Nahkampftreffer. Gentle ergaenzt leichte Stoesse sonst.","Lanza al matar con melee. Combina Gentle para empuje leve en los demas golpes.","Projette au coup de melee fatal. Avec Gentle : poussee legere sur les autres coups.","近接で倒した時に吹き飛ばします。Gentle併用で通常命中時は軽く押します。","근접 처치 시 날립니다. Gentle과 조합하면 일반 타격은 약하게 밀칩니다.","近戰致命時拋飛；搭配 Gentle 可在非致命命中時輕推。"}
        ,{"Launch each melee hit, even nonlethal. Takes priority over gentle/kill launch; never doubles.","Lancia a ogni melee, anche non letale. Ha priorita sulle altre spinte; nessun doppio lancio.","Wurf bei jedem Nahkampftreffer, auch nichttoedlich. Vorrang, keine doppelten Impulse.","Lanza con cada melee, incluso no letal. Tiene prioridad; nunca duplica el impulso.","Projette a chaque melee, meme non fatale. Prioritaire ; jamais de double impulsion.","非致命の近接命中でも毎回吹き飛ばします。最優先で二重加算なし。","비치명타도 매번 날립니다. 다른 밀침보다 우선하며 중복되지 않습니다.","每次近戰命中皆拋飛，非致命亦然。優先套用，不重複疊加。"}
        ,{"Lethal player melee damage. Guns/allies unchanged; native immunities remain. Launch is separate.","Melee letale del giocatore. Armi/alleati invariati, immunita native rispettate. Lancio separato.","Toedlicher Spieler-Nahkampf. Waffen/Verbuendete unveraendert, Immunitaet bleibt. Wurf separat.","Melee letal del jugador. Armas/aliados intactos; respeta inmunidades. Lanzamiento separado.","Melee letale du joueur. Armes/allies inchanges ; immunites conservees. Projection separee.","プレイヤーの近接を致命威力に。銃・味方は不変、元の耐性を維持。吹き飛ばしは別。","플레이어 근접만 치명적 피해. 총기/아군 불변, 기본 면역 유지. 날리기는 별도.","僅玩家近戰致命化。槍械與友軍不變，保留原生免疫。拋飛另選。"}
        ,{"Checked: use this boost with overshield. Unchecked: inherit base. Strongest wins, never multiply.","Spunta: usa questo bonus col sovrascudo. Senza spunta eredita la base; mai moltiplicare due volte.","Markiert: Overshield-Bonus. Sonst Basis. Staerkster Wert gilt, keine Multiplikation.","Marcado: bonus con sobreescudo. Sin marcar: base. El mas fuerte gana, sin multiplicar.","Coche : bonus de surbouclier. Sinon : base. Le plus fort gagne, sans multiplication.","チェック時のみ追加強化。未選択は基本値を維持。強い値を優先し乗算しません。","체크 시 오버실드 강화, 미체크 시 기본값. 강한 값 우선, 곱하지 않음.","勾選時使用護盾加成，未勾選沿用基礎；較強者優先，不相乘。"}
        ,{"Player melee damages Covenant ground shields using the current melee multiplier. Campaign only; doors and AI unchanged.","I pugni danneggiano gli scudi Covenant a terra con il danno melee attuale. Solo campagna; porte e IA invariate.","Spieler-Nahkampf beschaedigt Covenant-Bodenschilde mit dem aktuellen Faktor. Nur Kampagne; Tueren und KI unveraendert.","Los golpes danan los escudos Covenant del suelo con el multiplicador actual. Solo campana; puertas e IA sin cambios.","Les coups endommagent les boucliers Covenant au sol avec le multiplicateur actuel. Campagne seulement ; portes et IA inchangees.","地上のコヴナントシールドに現在の近接倍率でダメージ。キャンペーン限定。扉とAIは変更しません。","현재 근접 배율로 코버넌트 지상 방어막에 피해를 줍니다. 캠페인 전용. 문과 AI는 유지됩니다.","以目前近戰倍率傷害星盟地面護盾。僅限戰役；不改變門與 AI。"}
    };
    return text[key][col];
}
}
