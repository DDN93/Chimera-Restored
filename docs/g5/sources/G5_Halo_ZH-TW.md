# G5 — Chimera Restored 遊戲內指南

Halo Custom Edition Restored · r220 免安裝版 · 2026 年 11 月 27 日版本

透過遊戲內面板調整字型、畫面和 HUD，並使用戰役工具。Chimera 的通用說明請見 G1，主控台與 DevMode 的詳細用法請見 G2。

## 01 · 開啟面板並確認版本

### 開啟遊戲內面板

**開始之前**

- 選取玩家設定檔，進入想查看變更的畫面。
- 關閉主控台。

1. 在 Halo 視窗按下 **Ctrl+F10**。
2. 選取 **Fonts**、**Visual**、**Cheats** 或 **Maps**。
3. 將滑鼠指標停在控制項上，查看操作說明。
4. 按下 **Esc** 或 **Ctrl+F10** 關閉面板。

> **結果：** 面板關閉後，即可繼續操作遊戲。

**還原：** Fonts 或 Visual 的變更可在儲存前取消。Spartan 的 Custom 設定會自動儲存。

### 確認使用中的 DLL

如果 `[halo]` 區段已設為 `console=1`，請開啟主控台並輸入以下指令。

```text
chimera
```

Chimera 會顯示版本識別碼。多個組建可能使用相同的識別碼。若要確認確切的檔案，請比對 `strings.dll` 的 SHA-256 和 Chimera 套件提供的校驗值。

**Compact -** 與 **Expand +** 都會顯示七個滑桿。點一下數值可直接輸入。拖曳右下角可調整面板大小。

## 02 · 字型與語言預設

如果 INI 尚未初始化，Chimera 會在首次使用支援的語言與畫面比例啟動時套用對應預設，並儲存為手動調整的初始值。之後啟動時會保留已儲存的調整。

自動初始化僅適用於已確認的原版地圖與 UI。遇到未知的自訂地圖或 UI 時，會保護原生字型，不會自動初始化 INI。啟用替換前請先閱讀第 09 章。

### 調整單一字型類別

1. 開啟 **Ctrl+F10 → Fonts**，使用 **<** 或 **>** 選擇類別。
2. 選取 **Manual** 可編輯目前的預覽。若要從已儲存的數值開始，請選擇 **Reload fonts from INI**。
3. 開啟 **Highlight**，凸顯目前畫面中屬於該類別的文字。
4. 每次調整一個數值。**Loaded** 會顯示實際載入的字型。
5. 預覽符合需求後，選擇底部的 **Save all fonts**。同一列也有 **Reload fonts from INI** 和 **Undo & close**。

| 控制項 | 功能 |
| --- | --- |
| **All text preview** | 讓所有文字在遊戲原有字型與替換字型之間切換，並保留各類別的設定。 |
| **Replace this category** | 只切換所選的類別。 |
| **Font family / Auto-match font family** | 搜尋並預覽字型，或由 Chimera 選擇與原有字型相近的替換字型。 |
| **Size, Character width, Font weight** | 調整替換字型的大小、寬度及粗細。**Character width 0** 表示自動寬度。 |
| **Horizontal/Vertical offset, Shadow horizontal/vertical** | 分別調整文字與陰影的位置。 |
| **Reload this category** | 將所選類別還原成已儲存的數值。 |
| **Apply & save preset** | 對六個類別套用目前語言的預設值，並寫入 INI。 |

> **結果：** 預覽會立即更新。儲存後，設定會寫入 `chimera.ini`。

**還原：** 儲存前可用 **Undo & close** 取消變更。**Reload fonts from INI** 會在手動模式重新讀取檔案中的數值。**Apply & save preset** 會覆寫六個類別，請先備份 INI。

## 03 · 視野角度、FPS 與 HUD

### 調整畫面

1. 開啟 **Ctrl+F10 → 顯示 → HUD**。
2. 將視野角度設為自動、遊戲原始值，或手動選擇 **30 至 150 度**。
3. 選擇寬螢幕 HUD 配置。HUD 字型系統啟用時，無法關閉寬螢幕修正。**鎖定武器 FOV** 可在鏡頭視角改變時維持武器模型的視角。
4. 在 **影格率（FPS）** 開啟 FPS 計數器並設定 **30 至 1000 FPS** 的上限。顯示卡驅動程式與垂直同步也可能限制影格率。
5. 在任一顯示頁面底部選擇 **儲存至 INI**。

### 調整 HUD 位置

開啟 **顯示 → HUD**。水平和垂直邊距為 **Restored 32/24**、**OG Xbox 48/36**、**PC 8/8**。在 **手動** 中可用 HUD 單位調整邊距。參考線及 HUD 是否顯示的設定只套用於目前的遊戲階段。 新解壓縮的套件會以 **Restored** 啟動。

> **結果：** 下次啟動時，Chimera 會載入已儲存的 `[visual]` 和 `[hud_layout]`。解析度與更新頻率可在 `[video_mode]` 設定。

**還原：** **復原變更** 會回到上次儲存或載入的數值。**重新載入 INI** 會捨棄預覽並重新讀取檔案。兩個按鈕都在各顯示頁面底部。

## 04 · 戰役、Spartan 與能量護盾

### 選擇 Spartan 效果

1. 遊戲進行時，開啟 **Ctrl+F10 → Cheats → Spartan**。
2. 選擇 **Original**、**Books preset** 或 **Custom**。Books 會套用預設數值。調整任何一項數值後，即會切換到 Custom。
3. 分別調整近戰傷害和推力。**Overshield boosts >** 可設定超級護盾生效期間的暫時效果。
4. 關閉面板即可繼續操作。

| 控制項 | 功能 |
| --- | --- |
| **Gentle push** | 讓近戰攻擊附帶輕微推力。 |
| **Launch on kill / Launch every hit** | 分別在致命一擊或每次命中時將目標擊飛。 |
| **Melee instant kill** | 大幅提高對適用目標的近戰傷害。遊戲原有規則與免疫仍然有效。 |
| **Melee energy shields** | 讓步行的玩家以近戰攻擊暫時關閉設於地面的星盟能量屏障。 |

### 關閉設置於地面的能量屏障

**Books preset** 會啟用這項功能。在 **Custom** 中可單獨切換。命中相容的屏障時，先取目前武器近戰傷害的 **70%**，再套用 Spartan 倍率。在 `b30` 中，裝備電漿步槍並攻擊充滿能量的屏障，實測結果為 **1× 需 3 下**、**Books 需 2 下**、**3× 需 1 下**。屏障會重新充能。武器和測試條件會影響命中次數。

> **結果：** General 和 Spartan 可在戰役中使用，也可在由你主持且只有你一人的非公開 LAN 對戰中使用。Custom 的數值儲存在 `[spartan_custom]`。遊戲以 **Original** 開始。

**還原：** 選擇 **Original** 可恢復原本的 Spartan 效果。**General → Disable cheats** 會清除作弊選項的勾選。攝影機、線框顯示和遊戲速度可用各自的控制項還原。已產生的物件會留在地圖上。

### 探索地圖

**Maps → Play maps** 可載入已安裝的戰役地圖。請先選取玩家設定檔並儲存進度。**Cheats → Camera** 提供自由攝影機和線框顯示，兩者也可在自己主持且只有一名玩家的本機對戰使用。傳送到攝影機位置的功能適用於戰役。

**Cheats → General → Game speed** 會調整整個遊戲的速度，包括玩家角色。按一下中間的數值可回到 **1×**。

## 05 · 慢動作

慢動作會暫時放慢整個遊戲，包括玩家的動作。這項功能可在戰役中使用，也可在由你主持且只有你一人的非公開 LAN 對戰中使用。

若有其他玩家加入或 LAN 對戰改為公開，Chimera 會取消排程中尚未生成的物件，並解除它套用的暫時效果。已生成的物件及已造成的傷害會保留到地圖重設為止。

### 開啟慢動作並設定按鍵

1. 開啟 **Ctrl+F10 → Cheats → Slow motion**，點選 **慢動作：關** 即可開啟。
2. 點選 **設定按鍵**，按下一個未使用的鍵。若要指定 **Ctrl** 或 **Shift**，請單獨按下該鍵再放開。**Esc** 可取消設定。**清除按鍵** 會移除目前的按鍵設定。
3. 使用 **−** 和 **+** 調整數值。變更會立即儲存在 `chimera.ini` 的 `[focus]` 區段。

| 控制項 | 範圍與預設值 |
| --- | --- |
| **持續時間** | 充滿時可使用現實時間 **2.5 至 10 秒**。每次調整 **0.5 秒**，預設 **2.5 秒**。 |
| **遊戲速度** | **0.10× 至 0.95×**。每次調整 **0.05×**，預設 **0.75×**。 |

倍率套用到目前的整體遊戲速度。原本是 **1×** 時，選擇 **0.50×** 會讓速度減半。套用後的速度下限是 **0.10×**。目前速度須高於這個值才能啟動慢動作。

### 啟動、停止與重新充能

關閉面板，在遊戲中按下指定鍵。HUD 可見時，原版任務的藍色時鐘和能量條會出現在護盾指示下方；其他 HUD 則顯示於畫面底部中央。再次按下同一鍵即可停止並保留剩餘能量。停止慢動作、能量用完、打開面板或暫停時，遊戲會回到先前的速度。慢動作未啟動時，空量條會在 **20 秒**的實際遊玩時間內充滿。調整持續時間會保留原本的能量百分比。

設為 **提示音：開** 時，遊戲中啟動與結束慢動作都會播放提示音。

**還原：** 點選 **慢動作：開** 即可停用，並保留按鍵和數值設定。

**提示音** 控制慢動作音效。**藍色邊緣** 在畫面邊緣顯示藍色效果。**環境聲：較輕** 是實驗設定，可在慢動作時降低部分遊戲音效。

## 06 · 主控台與地圖下載

### 確認 DevMode

關閉 DevMode 時仍可使用 Fonts 和 Visual。請在變更之前確認目前狀態。免安裝套件已提供初始的 DevMode 設定。

```text
chimera_devmode
chimera_devmode 0
```

> **結果：** 第一行會顯示狀態，第二行會關閉 DevMode。設定會儲存在 `preferences.txt`。

**還原：** 若再度需要開發者指令，可輸入 `chimera_devmode 1`。

### 下載缺少的地圖

照常加入伺服器。Chimera 會在遊戲內顯示下載進度。如果無法從一般來源取得地圖，Chimera 會嘗試備用來源，並在安裝前檢查檔案。找不到可用的檔案時，遊戲會顯示錯誤。

免安裝套件的地圖預設位置是 `My Games\Halo CE\chimera\maps`。可用 `[halo]` 下的 `download_map_path` 改變位置。`map_fallback.log` 位於 Chimera 資料資料夾。若要關閉備用來源，請先結束 Halo，然後在記錄檔旁的選用設定檔 `map_fallback.ini` 中設為 `enabled=0`。

備援下載預設與 HaloNet 地圖索引已內建於 DLL。外部設定與索引檔只是選用的覆寫，並非安裝必備。MAP、ZIP、RAR/RAR5 與 7z 會在安裝前驗證；缺少或無效的地圖會被拒絕。

若地圖列在已簽署的索引中，加入伺服器時 Chimera 可透過 BitTorrent 下載正確版本。手動下載與 P2P 設定請參閱第 11 及 12 章。

## 07 · 設定檔、更新與復原

| 檔案或資料夾 | 內容 |
| --- | --- |
| 與 `haloce.exe` 同位置的 `strings.dll` | 用戶端的 Chimera 組建。 |
| `chimera.ini` | 字型、畫面及 Spartan Custom 設定。 |
| `fonts` | 免安裝套件使用的字型。 |
| `My Games\Halo CE` | 玩家設定檔與遊戲存檔的預設位置。 |
| `My Games\Halo CE\chimera\preferences.txt` | 用戶端指令的偏好設定。 |

### 更新或還原至先前版本

1. 結束 Halo，備份 DLL、INI、字型和玩家設定檔。
2. 將新 DLL 的 SHA-256 與 Chimera 套件提供的校驗值比對。
3. 把 DLL 複製到用戶端執行檔所在的資料夾。保留自己的 INI 和玩家設定檔資料夾。
4. 啟動遊戲，先在面板中測試一項變更。

**還原：** 結束遊戲，再從備份還原變更過的檔案。若有更動 INI 或字型，也請一併還原。專用伺服器的檔案請分開管理。

## 08 · 技術備註

本指南說明 r220 免安裝版適用的 2026 年 11 月 27 日 Chimera Restored 版本。面板中以英文顯示的按鈕使用英文名稱，以便查找。組建與驗證資訊請見 README 和 DLL 說明。Chimera 通用指令、Halo 主控台和專用伺服器管理請參考 G1 至 G4。

已確認的原版選單與標題文字圖像會在執行時修復，保留光暈，且不修改地圖或點擊區域。此功能與你的 Fonts 調整互相獨立，不會任意替換自訂 UI 圖像。F1/F2 的用戶端標題會依載入語言顯示，F2 會配合欄寬；伺服器傳送的訊息內文不會翻譯。

## 09 · 自訂地圖、UI 與字型保護

### 載入已安裝的單人內容

開啟 **Ctrl+F10 → Maps → Play maps**。選擇 **Campaigns**、**Firefight** 或 **Other levels**，按 **Refresh**，選取群組與任務，再按 **Load selected** 並確認。請先選取玩家設定檔；載入可能捨棄尚未儲存的進度，不會自動啟用作弊。

瀏覽器會從主要地圖資料夾與設定的下載位置尋找有效的單人地圖，排除多人、UI 與資源地圖。未分類的單人地圖放在 **Other levels**。在 `chimera.ini` 旁放置選用的本機 `custom_content.json`，即可定義戰役或 Firefight 群組及明確的任務順序。缺少的任務無法載入。不會只憑名稱猜測 Firefight，也不會下載戰役。

任務銜接仍由作者的指令碼負責，不會套用通用結束判定或猜測下一關。模組要求手動載入時，請使用任務選擇器。資源必須符合 Shared 或 English Individual 版本；Chimera 不會免除 OpenSauce/YELO 或 SPV3 的需求。

### 自訂字型與選用 Universal UI

未知內容會保留原生字型。使用 **Maps → Play maps → 自訂字型：保護**，可僅對目前地圖允許套用 INI 手動值；換圖即重設許可。**Auto-match font family** 仍須辨識字型。未知字型請關閉 Match，手動選取 Family。已儲存預設會保留。

只有 English Individual 在 `Optional Add-ons` 包含未啟用的 **Universal UI 1.1**。英文 PDF 說明備份及手動安裝 `maps/ui.map`；預設仍使用原版 UI。按鈕與「Coming Soon」標示維持 2014 年原狀，更新連結不會改寫它們。較新的相容地圖請用 **Maps → Play maps** 載入。附加套件不含自訂任務。

## 10 · 選用的官方 Chimera 備份

預設仍啟用 Chimera Restored。套件提供未修改的**官方 Chimera 1.0.0r1326 DLL**（2026 年 11 月 1 日），附原始授權與 README，供比較或改用。ZIP 僅有這三個檔案，不含預設 INI 或字型，不會自動啟用。

壓縮檔位於 `Optional Add-ons\Chimera Official`：

`Chimera 1.0.0r1326 - Official Backup.zip`

1. 關閉 Halo。將目前的 Restored `strings.dll` 與自己的 `chimera.ini` 存到獨立備份資料夾。
2. 將 ZIP 解壓縮到其他位置，只把其中的 `strings.dll` 複製到用戶端 `haloce.exe` 旁，並保留現有字型。
3. 保留 INI、`fonts`、`My Games`、網路設定、DXVK 與 Dedicated Server，勿以官方預設覆寫。
4. 啟動 Halo，用主控台的 `chimera` 確認版本。此時不再提供 Restored Ctrl+F10 面板。

官方 Chimera 保有標準功能，但不含 Restored 面板、語言預設/Match、文字圖像修復、文字幾何校正、自訂字型保護、Maps、Spartan/護盾效果、慢動作或強化多伺服器下載器。它讀取標準字型名稱、大小、粗細、位移與陰影，忽略 Restored 的 Width、Match 與面板設定。外觀可能不同，亦不保證地圖/UI 相容。

**返回 Restored：** 關閉 Halo 並還原備份的 Restored DLL。如果曾修改 INI，也還原對應的 INI。無須更換地圖或玩家設定檔。

## 11 · 尋找地圖與下載合集

向下拖曳右下角可顯示更多項目。在清單上捲動滑鼠滾輪、拖曳捲軸，或按 Page Up 和 Page Down。

### 單張地圖

1. 開啟 **Ctrl+F10 → Maps → Download maps → Single maps**。
2. 選取 **Refresh catalog** 更新索引。用 **Search** 搜尋標題或地圖名稱，選取可下載的項目後按 **Download selected**。
3. 在 **Download queue** 查看來源、進度和驗證狀態。優先順序可調整等候中的工作。選取一列後可以使用 **Pause download**、**Resume download**、**Cancel download** 或 **Retry**。P2P 會保留已驗證的區塊。HTTP 暫停後會從頭下載。

### 戰役、槍林彈雨與多人遊戲

開啟 **Download maps → Collections**，選擇 **Campaign**、**Firefight** 或 **Multiplayer**。進入合集後可依順序查看地圖，並確認是否已安裝指定版本。**Download missing maps** 會把缺少且可取得的版本加入佇列。名稱相同但版本不同的既有檔案會標為衝突並予以保留。

在 **Play maps** 啟動已安裝的任務。多人地圖請使用 Halo 的多人遊戲選單。選擇任務時可參考合集順序。能否自動進入下一關取決於地圖作者的指令碼。

### 更新合集

`haloce.exe` 旁的 `collections-feed.url` 指向專案的 HTTPS 目錄。Chimera 在啟動時或選取 **Check updates** 後驗證簽章。標準免安裝版會把最近一次有效的目錄存到 `My Games\Halo CE\chimera\map_collections.signed`，離線也能使用。此更新會刷新合集清單。地圖檔案會在你要求下載時加入佇列。

## 12 · 已安裝地圖和 P2P 分享

### 檢查地圖庫

在 **Installed maps** 選擇 **Rescan files** 可重新掃描兩個地圖資料夾。**Verify selected file** 驗證選取的檔案。確認 **Move to recovery** 後，符合條件的檔案會移到原資料夾底下的 `.chimera-map-quarantine`。如需還原，關閉 Halo，在原位置沒有同名檔案時把地圖移回去。

**Verify all** 會在背景檢查兩個資料夾中的已安裝可玩地圖，不受搜尋篩選限制。摘要顯示進度、問題與略過的檔案數。**Stop verification** 會保留已完成的結果。

標準免安裝版將多人地圖存到 `My Games\Halo CE\chimera\maps`。可在 `chimera.ini` 的 `[halo]` 用 `download_map_path` 指定其他位置。從面板下載的戰役及 Firefight 地圖會存入遊戲的 `maps` 資料夾。

### 選擇分享內容

開啟 **P2P sharing**。**P2P downloads** 控制新開始的 BitTorrent 下載。**Share maps** 控制上傳。隨附的 INI 會開啟兩者，**Share: all eligible maps** 會提供符合條件且已驗證的自訂地圖。INI 內已儲存的 OFF 設定優先。透過 P2P 與你交換資料的玩家可以看到你的 IP 位址。

如需個別選取，切換至 **Share: selected this session**，再到 **Installed maps** 為各個已驗證的檔案開啟 **Share this session**。**Upload: menus / campaign** 預設為 **2 MiB/s**，**Upload: multiplayer** 為 **1 MiB/s**。進出多人遊戲時會自動切換總上傳上限。持久設定會立即存入 `chimera.ini` 的 `[map_p2p]`。個別選取的地圖只在本次遊戲中分享。
