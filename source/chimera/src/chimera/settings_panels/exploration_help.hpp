// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <string_view>
namespace Chimera::SettingsPanels::ExploreHelp {
enum Key {Explore,Fly,Return,Teleport,CameraSpeed,Wire,GameSpeed,Visibility,Warthog,Count};
inline const char *get(Key key,std::string_view language) noexcept {
constexpr std::array<std::string_view,8> codes{"en","it","de","es","fr","ja","ko","zh"};
if(language=="jp")language="ja";
if(language=="kr")language="ko";
if(language=="tw")language="zh";
unsigned col=0;for(unsigned i=0;i<codes.size();++i)if(codes[i]==language)col=i;
static constexpr const char *text[Count][8]={
{"Camera and geometry in campaign or solo private LAN.","Telecamera e geometria in campagna o LAN privata da solo.","Kamera und Geometrie in Kampagne oder privatem LAN solo.","Cámara y geometría en campaña o LAN privada en solitario.","Caméra et géométrie en campagne ou LAN privé en solo.","戦役か単独の非公開LANのカメラと地形。","캠페인 또는 혼자 비공개 LAN의 카메라와 지형.","戰役或單人私人 LAN 的攝影機與幾何。"},
{"WASD moves, Q/E down/up, mouse looks; Esc returns to player.","WASD muove, Q/E scende/sale, mouse ruota; Esc torna al giocatore.","WASD bewegt, Q/E ab/auf, Maus dreht; Esc zum Spieler.","WASD mueve, Q/E baja/sube, raton gira; Esc vuelve al jugador.","WASD deplace, Q/E descend/monte, souris oriente ; Echap revient.","WASDで移動、Q/Eで下降/上昇、マウスで視点、Escで戻る。","WASD 이동, Q/E 하강/상승, 마우스 회전, Esc 복귀.","WASD 移動，Q/E 下降/上升，滑鼠轉向，Esc 返回。"},
{"Return to player view without moving the player.","Torna alla visuale del giocatore senza spostarlo.","Zur Spielersicht zurueck, ohne den Spieler zu versetzen.","Vuelve a la vista del jugador sin cambiar su posicion.","Revient au joueur sans changer sa position.","プレイヤーの位置を変えずに視点を戻します。","플레이어 위치를 바꾸지 않고 시점으로 돌아갑니다.","不移動玩家，只返回玩家視角。"},
{"Campaign only: move player to camera and resume control.","Solo campagna: porta il giocatore alla camera e riprendi il controllo.","Nur Kampagne: Spieler zur Kamera versetzen und steuern.","Solo campana: lleva al jugador a la camara y devuelve el control.","Campagne : teleporte le joueur vers la camera et rend le controle.","キャンペーン専用：カメラ位置へ移動して操作に戻ります。","캠페인 전용: 카메라 위치로 이동하고 조작을 재개합니다.","僅限戰役：將玩家傳送到攝影機並恢復操作。"},
{"Camera movement speed only; simulation speed is unchanged.","Velocita della sola telecamera; non cambia la velocita del gioco.","Nur Kamerageschwindigkeit; Spieltempo bleibt gleich.","Solo velocidad de camara; no cambia la del juego.","Vitesse de la camera uniquement ; ne change pas le jeu.","カメラの移動速度のみ。ゲーム速度は変わりません。","카메라 이동 속도만 변경하며 게임 속도는 유지합니다.","僅調整攝影機速度，不改變遊戲速度。"},
{"Wireframe geometry; disabled when another player joins.","Geometria a reticolo; disattivata se entra un altro giocatore.","Drahtgitter; wird bei Beitritt weiterer Spieler deaktiviert.","Geometria de alambre; se desactiva si entra otro jugador.","Geometrie filaire ; desactivee si un autre joueur rejoint.","ワイヤーフレーム表示。他のプレイヤー参加時に解除。","와이어프레임 표시. 다른 플레이어가 참가하면 해제됩니다.","線框幾何；其他玩家加入時停用。"},
{"Game speed 0.25x to 2x. The center button sets 1x.","Velocità del gioco da 0,25x a 2x. Il pulsante centrale imposta 1x.","Spieltempo 0,25x bis 2x. Die mittlere Taste stellt 1x ein.","Velocidad de juego de 0,25x a 2x. El botón central ajusta a 1x.","Vitesse du jeu de 0,25x à 2x. Le bouton central règle sur 1x.","ゲーム速度0.25～2倍。中央ボタンは1倍。","게임 속도 0.25~2배. 가운데 버튼은 1배.","遊戲速度 0.25 至 2 倍。中央按鈕設為 1 倍。"},
{"Show/hide your HUD this session, including multiplayer.","Mostra o nasconde il tuo HUD in questa sessione, anche in multiplayer.","Eigenes HUD fuer diese Sitzung ein/aus, auch im Mehrspieler.","Muestra u oculta tu HUD esta sesion, tambien en multijugador.","Affiche ou masque votre HUD pour la session, meme en multijoueur.","このセッションのHUDを表示/非表示。対戦でも使用可能。","현재 세션의 HUD 표시/숨김. 멀티플레이에서도 사용 가능합니다.","本次遊戲顯示/隱藏 HUD，對戰亦可使用。"},
{"Spawn one Warthog if the map contains it.","Genera un Warthog se la mappa lo contiene.","Erzeugt einen Warthog, falls die Karte ihn enthält.","Genera un Warthog si está en el mapa.","Génère un Warthog si la carte le contient.","マップにある場合にWarthogを1台生成。","맵에 워트호그가 있으면 한 대를 생성합니다.","地圖有疣豬號時生成一輛。"}
};return key>=0 && key<Count?text[key][col]:"";
}}
