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
{"Camera and geometry: campaign or a solo locally hosted game.","Telecamera e geometria: campagna o partita ospitata da te, da solo.","Kamera und Geometrie: Kampagne oder allein im selbst gehosteten Spiel.","Camara y geometria: campana o partida propia sin otros jugadores.","Camera et geometrie : campagne ou partie locale seul.","カメラと地形：キャンペーンまたは自分だけのローカル対戦。","카메라와 지형: 캠페인 또는 혼자 호스팅하는 로컬 게임.","攝影機與幾何：戰役或僅有自己的本機對戰。"},
{"WASD moves, Q/E down/up, mouse looks; Esc returns to player.","WASD muove, Q/E scende/sale, mouse ruota; Esc torna al giocatore.","WASD bewegt, Q/E ab/auf, Maus dreht; Esc zum Spieler.","WASD mueve, Q/E baja/sube, raton gira; Esc vuelve al jugador.","WASD deplace, Q/E descend/monte, souris oriente ; Echap revient.","WASDで移動、Q/Eで下降/上昇、マウスで視点、Escで戻る。","WASD 이동, Q/E 하강/상승, 마우스 회전, Esc 복귀.","WASD 移動，Q/E 下降/上升，滑鼠轉向，Esc 返回。"},
{"Return to player view without moving the player.","Torna alla visuale del giocatore senza spostarlo.","Zur Spielersicht zurueck, ohne den Spieler zu versetzen.","Vuelve a la vista del jugador sin cambiar su posicion.","Revient au joueur sans changer sa position.","プレイヤーの位置を変えずに視点を戻します。","플레이어 위치를 바꾸지 않고 시점으로 돌아갑니다.","不移動玩家，只返回玩家視角。"},
{"Campaign only: move player to camera and resume control.","Solo campagna: porta il giocatore alla camera e riprendi il controllo.","Nur Kampagne: Spieler zur Kamera versetzen und steuern.","Solo campana: lleva al jugador a la camara y devuelve el control.","Campagne : teleporte le joueur vers la camera et rend le controle.","キャンペーン専用：カメラ位置へ移動して操作に戻ります。","캠페인 전용: 카메라 위치로 이동하고 조작을 재개합니다.","僅限戰役：將玩家傳送到攝影機並恢復操作。"},
{"Camera movement speed only; simulation speed is unchanged.","Velocita della sola telecamera; non cambia la velocita del gioco.","Nur Kamerageschwindigkeit; Spieltempo bleibt gleich.","Solo velocidad de camara; no cambia la del juego.","Vitesse de la camera uniquement ; ne change pas le jeu.","カメラの移動速度のみ。ゲーム速度は変わりません。","카메라 이동 속도만 변경하며 게임 속도는 유지합니다.","僅調整攝影機速度，不改變遊戲速度。"},
{"Wireframe geometry; disabled when another player joins.","Geometria a reticolo; disattivata se entra un altro giocatore.","Drahtgitter; wird bei Beitritt weiterer Spieler deaktiviert.","Geometria de alambre; se desactiva si entra otro jugador.","Geometrie filaire ; desactivee si un autre joueur rejoint.","ワイヤーフレーム表示。他のプレイヤー参加時に解除。","와이어프레임 표시. 다른 플레이어가 참가하면 해제됩니다.","線框幾何；其他玩家加入時停用。"},
{"Game speed 0.25x to 2x; center resets 1x. Campaign only.","Velocita gioco 0.25x-2x; il valore centrale ripristina 1x. Solo campagna.","Spieltempo 0.25x bis 2x; Mitte setzt 1x. Nur Kampagne.","Velocidad 0.25x-2x; centro restablece 1x. Solo campana.","Vitesse 0.25x-2x ; centre retablit 1x. Campagne uniquement.","ゲーム速度0.25～2倍。中央で1倍に戻す。キャンペーン専用。","게임 속도 0.25~2배. 가운데를 누르면 1배. 캠페인 전용.","遊戲速度 0.25～2 倍；中央恢復 1 倍。僅限戰役。"},
{"Show/hide your HUD this session, including multiplayer.","Mostra o nasconde il tuo HUD in questa sessione, anche in multiplayer.","Eigenes HUD fuer diese Sitzung ein/aus, auch im Mehrspieler.","Muestra u oculta tu HUD esta sesion, tambien en multijugador.","Affiche ou masque votre HUD pour la session, meme en multijoueur.","このセッションのHUDを表示/非表示。対戦でも使用可能。","현재 세션의 HUD 표시/숨김. 멀티플레이에서도 사용 가능합니다.","本次遊戲顯示/隱藏 HUD，對戰亦可使用。"},
{"Spawn one Warthog in campaign; depends on map content.","Genera un Warthog in campagna; dipende dai contenuti della mappa.","Warthog in der Kampagne erzeugen; abhaengig vom Karteninhalt.","Genera un Warthog en campana; depende del contenido del mapa.","Genere un Warthog en campagne, selon le contenu de la carte.","キャンペーンでWarthogを生成。マップの内容に依存します。","캠페인에서 워트호그 생성. 맵 콘텐츠에 따라 달라집니다.","戰役中生成疣豬號；取決於地圖內容。"}
};return key>=0 && key<Count?text[key][col]:"";
}}
