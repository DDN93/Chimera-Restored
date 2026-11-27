# G5 — Chimera Restored: panels and commands

Halo Custom Edition Restored · r220 portable edition · 27 November 2026 build

Open the in-game panel, adjust fonts and visuals, use the campaign tools and find where Chimera saves its settings. G1 is the general Chimera reference and G2 covers the console and DevMode in more depth.

## 01 · Open the panel and verify the build

### Open the in-game controls

**Before you start**

- Select a player profile and load the scene where you want to check the changes.
- Close the console before opening the panel.

1. Press **Ctrl+F10** in the Halo window.
2. Select **Fonts**, **Visual**, **Cheats** or **Maps**.
3. Hover over a control to read its help.
4. Press **Esc** or **Ctrl+F10** to close the panel.

> **Result:** Player controls resume when you close the panel.

**Restore:** Use the undo button in the Fonts or Visual tab before saving if you want to discard a change. Spartan Custom values are saved automatically.

### Check which DLL you are using

With `console=1` under `[halo]`, use your keyboard's console key and enter this command.

```text
chimera
```

The command shows the version recognized by Chimera. Different builds may share that version number. To identify the exact `strings.dll` file, compare its SHA-256 with the checksum in the Chimera package.

All seven sliders remain visible in both **Compact -** and **Expand +**. Click a value to enter it. Drag the lower-right corner to resize the panel.

## 02 · Fonts and language presets

If the INI has not yet been initialized, Chimera applies the matching preset at the first launch with a supported language and aspect ratio and saves it as the manual baseline. Later launches keep your saved adjustments.

Automatic initialization applies only to verified original maps and UI. With an unknown custom map or UI, native fonts stay protected and the INI is not initialized automatically. See chapter 09 before enabling an override.

### Adjust one category

1. Open **Ctrl+F10 → Fonts** and choose a category with **<** or **>**.
2. Choose **Manual** to edit the current preview. Use **Reload fonts from INI** to begin with saved values.
3. Enable **Highlight** to highlight visible text in the selected category.
4. Change one value at a time. Check **Loaded** to see the font actually in use.
5. In the bottom row, select **Save all fonts** when you are happy with the preview. **Reload fonts from INI** and **Undo & close** are alongside it.

| Control | Effect |
| --- | --- |
| **All text preview** | Switches all text between native and replacement fonts while retaining category values. |
| **Replace this category** | Switches native or replacement text for the selected category. |
| **Font family / Auto-match font family** | Search and preview a font, or let Chimera match a replacement family to the native font. |
| **Size, Character width, Font weight** | Adjust replacement size, width and weight. **Character width 0** uses automatic width for replacement fonts. |
| **Horizontal/Vertical offset, Shadow horizontal/vertical** | Move the text and shadow respectively. |
| **Reload this category** | Restores the selected category to its saved values. |
| **Apply & save preset** | Applies the preset for the loaded language to all six categories and saves it to the INI. |

> **Result:** The preview updates immediately. Saving keeps the values in `chimera.ini`.

**Restore:** Use **Undo & close** before saving. **Reload fonts from INI** rereads the file values in manual mode. **Apply & save preset** replaces all six categories, so keep a copy of the INI first.

## 03 · Field of view, FPS and HUD

### Adjust the view

1. Open **Ctrl+F10 → Visual → HUD**.
2. Choose **FOV Auto** to adapt to the aspect ratio, **Game FOV** to let Halo control it, or set a manual value between **30 and 150 degrees**.
3. Choose a widescreen HUD layout. **Off** is unavailable when the HUD font system is active. **Lock weapon FOV** keeps the weapon model's field of view stable when the camera FOV changes.
4. Open **Frame rate (FPS)** for **Show FPS** and an optional **FPS limit** between **30 and 1000**. Driver limits and VSync may still apply.
5. Select **Save to INI** in the bottom row of either Visual page.

### Position the HUD

Open **Visual → HUD**. **Restored** uses horizontal and vertical margins of **32/24**, **OG Xbox** uses **48/36**, and **PC** uses **8/8**. Use **Manual** to adjust the margins in HUD units. Margin guides and HUD visibility apply to the session. A fresh package starts in **Restored**.

> **Result:** Chimera loads the saved `[visual]` and `[hud_layout]` sections on the next launch. Resolution and refresh rate remain under `[video_mode]`.

**Restore:** **Undo changes** restores the latest saved or loaded settings. **Reload INI** discards the preview and reads the file again. Both controls are in the bottom row of each Visual page.

## 04 · Campaign, Spartan and shields

### Choose Spartan effects

1. While playing, open **Ctrl+F10 → Cheats → Spartan**.
2. Choose **Original**, **Books preset** or **Custom**. Books applies preset values. Changing one of them switches to Custom.
3. Adjust melee damage and push separately. Open **Overshield boosts >** to configure temporary effects while overshield is active.
4. Close the panel to resume control.

| Control | Effect |
| --- | --- |
| **Gentle push** | Adds a small push on melee hits. |
| **Launch on kill / Launch every hit** | Launches targets on a lethal hit or on nonlethal hits as well, respectively. |
| **Melee instant kill** | Greatly raises melee damage on eligible targets. Engine rules and immunities still apply. |
| **Melee energy shields** | Lets a player on foot use melee to bring down ground-based Covenant energy barriers. |

### Use Melee energy shields

**Books preset** enables the option. In **Custom**, turn it on or off directly. A hit on a compatible barrier applies **70%** of the weapon's melee damage, followed by the Spartan multiplier. In the `b30` trial with a plasma rifle equipped and a fully charged shield, it took **3 hits at 1×**, **2 in Books**, and **1 at 3×**. The shield recharges. The weapon and conditions affect the number of hits.

> **Result:** General and Spartan are available in campaign and in a nonpublic LAN match you host as the sole player. Custom retains its values in `[spartan_custom]`. The game starts in **Original**.

**Restore:** Select **Original** for normal Spartan effects. **General → Disable cheats** clears the cheat toggles. Reset camera, wireframe and game speed using their own controls. Objects already spawned remain.

### Explore a map

Use **Maps → Play maps** to select and load an installed campaign map. Select a profile and save your progress first. **Cheats → Camera** opens free-camera and wireframe controls. Camera and wireframe also work in solo local-host sessions. Teleporting to the camera is a campaign feature.

**Cheats → General → Game speed** changes global simulation speed, including the player. Click the center value to return to **1×**.

## 05 · Slow motion

Slow motion temporarily slows down the whole game, including the player. It is available in campaign and in a nonpublic LAN match you host as the sole player.

If another player joins or the LAN match becomes public, Chimera cancels queued spawns and undoes the temporary effects it applied. Spawned objects and damage remain until the map resets.

### Enable slow motion and bind a key

1. Open **Ctrl+F10 → Cheats → Slow motion**. Click **Slow motion: OFF** to enable it.
2. Click **Assign key**, then press a free key. To bind **Ctrl** or **Shift**, press and release it by itself. **Esc** cancels assignment. **Clear key** removes the current binding.
3. Set the values with **−** and **+**. Changes are saved immediately in the `[focus]` section of `chimera.ini`.

| Control | Range and default |
| --- | --- |
| **Duration** | **2.5 to 10 s** of real time at full charge, in steps of **0.5 s**. Default **2.5 s**. |
| **Speed** | **0.10× to 0.95×**, in steps of **0.05×**. Default **0.75×**. |

The factor applies to the current global speed. At **1×**, choosing **0.50×** halves the speed. The effective floor is **0.10×**, and the starting speed must be above it for slow motion to activate.

### Start, stop and recharge

Close the panel and press your assigned key during play. When the HUD is visible, look for the blue clock and charge bar below the shield meter in stock missions. With other HUDs it appears at the bottom center. Press the same key to stop and keep the unused charge. The previous speed returns when you stop, run out of charge, open the panel or pause. With slow motion off, an empty bar refills in **20 s** of active play. Changing the duration preserves the charge percentage.

With **Cues: ON**, you hear a sound when slow motion starts and when it ends in play.

**Restore:** Click **Slow motion: ON** to turn it off while keeping your key and settings.

**Cues** controls the sound of slow motion. **Vignette** adds a blue edge to the screen. **World FX: Soft** is an experimental setting that lowers selected game sounds while slow motion is active.

## 06 · Console and map downloads

### Check DevMode

The Fonts and Visual panels work with DevMode off. Check the console state before changing it. The portable package ships with an initial DevMode preference.

```text
chimera_devmode
chimera_devmode 0
```

> **Result:** The first line reads the current state and the second disables it. The command saves the state in `preferences.txt`.

**Restore:** If you need developer commands again, use `chimera_devmode 1`.

### Download a missing map

Join the server as usual. Chimera displays in-game progress for a missing map. If the standard source cannot provide the file, Chimera tries the configured fallback sources and validates the file before installing it. A failure is reported when no usable copy is available.

In the standard portable configuration, maps go in `My Games\Halo CE\chimera\maps`. The `[halo] download_map_path` key can change that destination. The `map_fallback.log` file is in the Chimera data directory. To turn off only the alternative sources, close Halo and set `enabled=0` in the optional `map_fallback.ini` file beside the log.

Fallback defaults and the HaloNet map index are embedded in the DLL. External configuration and index files are optional overrides, not installation requirements. Raw MAP, ZIP, RAR/RAR5 and 7z payloads are checked before installation; an unavailable or invalid map is rejected.

For a map listed in the signed index, Chimera can use BitTorrent to download the exact version at join. See chapters 11 and 12 for manual downloads and P2P settings.

## 07 · Saved settings, updates and rollback

| File or folder | Contents |
| --- | --- |
| `strings.dll` beside `haloce.exe` | Client Chimera build. |
| `chimera.ini` | Configuration, fonts, visuals and Spartan Custom values. |
| `fonts` | Fonts used by the portable build. |
| `My Games\Halo CE` | Profiles and saved games in this package's standard location. |
| `My Games\Halo CE\chimera\preferences.txt` | Client command preferences. |

### Update or return to an earlier build

1. Close Halo. Back up the DLL, INI, fonts and profiles before changing files.
2. Compare the new DLL against the checksum in the Chimera package.
3. Copy the DLL beside your edition's client executable and keep your custom INI and profile folder.
4. Start the game, open the panel and try one change first.

**Restore:** Close the game and restore the corresponding files from your backup, including the INI or fonts if changed. Keep Dedicated Server files separate.

## 08 · Technical notes

This guide covers the 27 November 2026 Chimera Restored build for the r220 portable edition. English button names help identify controls when the panel shows them in English. See the edition README and the DLL documentation for build and verification details. Refer to G1–G4 for general Chimera commands, the native console and dedicated server administration.

Verified original menu and title artwork is restored at runtime, including its glow, without changing maps or clickable areas. This is separate from your Fonts adjustments. Custom UI artwork is not replaced blindly. F1/F2 client headings follow the loaded language and F2 uses fitted columns; server-supplied message text is not translated.

## 09 · Custom maps, UI and font protection

### Find and load installed single-player content

Open **Ctrl+F10 → Maps → Play maps**. Select **Campaigns**, **Firefight** or **Other levels**, use **Refresh**, select a group and mission, then press **Load selected** and confirm. Select a player profile first; loading can discard unsaved progress. This action does not enable cheats.

The browser scans the main and configured download folders for valid single-player maps. Multiplayer, UI and resource maps are excluded. Unclassified single-player maps appear under **Other levels**. An optional local `custom_content.json` beside `chimera.ini` can define campaign or Firefight groups and an explicit mission order. Missing missions cannot be loaded. Names alone do not identify Firefight, and this browser does not download campaigns.

Mission transitions remain the mod author's scripts. There is no universal automatic ending or guessed next mission. Use the mission selector when the mod requires manual loading. Use resource files compatible with your Shared or English Individual edition; OpenSauce/YELO and SPV3 requirements are not removed by Chimera.

### Custom fonts and optional Universal UI

Unknown content keeps native fonts. To opt in for this map only, use **Maps → Play maps → Custom fonts: Protected**. It uses manual INI values; changing maps resets permission. **Auto-match font family** still needs a recognized font. For an unknown font, turn Match off and choose Family manually. Your saved presets are retained.

Only the English Individual package includes inactive **Universal UI 1.1** under `Optional Add-ons`. Its English PDF explains backup and manual installation of `maps/ui.map`. Original UI remains active by default. The add-on's buttons and “Coming Soon” labels remain those of 2014; current links do not rewrite them. Use **Maps → Play maps** for later compatible maps. No custom missions are included with the add-on.

## 10 · Optional official Chimera backup

Chimera Restored remains active by default. The unmodified **official Chimera 1.0.0r1326 DLL** (1 November 2026) is provided for comparison or fallback, with its original license and README. The ZIP contains these three files only; it does not include a default INI or fonts. It is not enabled automatically.

Find the archive under `Optional Add-ons\Chimera Official`:

`Chimera 1.0.0r1326 - Official Backup.zip`

1. Close Halo. Save the active Restored `strings.dll` and your `chimera.ini` in a separate backup folder.
2. Extract the ZIP elsewhere. Copy only its `strings.dll` beside the client `haloce.exe`; keep your existing fonts.
3. Keep your existing INI, `fonts`, `My Games`, network settings, DXVK and Dedicated Server files. Do not overwrite them with the official defaults.
4. Start Halo and check the version with the `chimera` console command. The Restored Ctrl+F10 panel is no longer available.

Official Chimera retains its standard features, but not the Restored panels, language presets/Match, native artwork restoration, geometric text corrections, custom-font protection, Maps browser, Spartan/shield effects, slow motion or enhanced multiserver downloader. It reads standard font family, size, weight, offsets and shadows; Restored width, Match and panel settings are ignored. The appearance can differ, and map/UI compatibility is not guaranteed.

**Return to Restored:** Close Halo and restore the saved Restored DLL. Restore its matching INI too if you changed it. Your maps and profiles do not need replacement.

## 11 · Find maps and download collections

Drag the lower-right corner down to show more rows. Scroll with the wheel over the list, drag the scrollbar, or use Page Up and Page Down.

### Single maps

1. Open **Ctrl+F10 → Maps → Download maps → Single maps**.
2. Use **Refresh catalog** to update the index. Use **Search** to find a title or map name, select the available entries and choose **Download selected**.
3. Open **Download queue** to see the source, progress and verification status. Priority reorders waiting jobs. Use **Pause download**, **Resume download**, **Cancel download** or **Retry** on the selected row. P2P reuses verified pieces. HTTP starts over after a pause.

### Campaigns, Firefight and multiplayer

Open **Download maps → Collections** and choose **Campaign**, **Firefight** or **Multiplayer**. Open a collection to see its maps in order and which exact versions are installed. **Download missing maps** queues the missing versions that are available. An installed file with the same name and a different version is marked as a conflict and stays in place.

Use **Play maps** to launch an installed mission. Use Halo's multiplayer menu to play a multiplayer map. The collection order helps you choose missions. Automatic progression depends on the map author's scripts.

### Update the collections

`collections-feed.url`, beside `haloce.exe`, points to the project's HTTPS catalog. Chimera verifies the signature when it checks at startup or when you choose **Check updates**. The standard portable profile caches the last valid copy at `My Games\Halo CE\chimera\map_collections.signed`. That copy remains usable offline. Updates refresh the list of collections. The map files enter the queue when you request them.

## 12 · Installed maps and P2P sharing

### Check your library

Under **Installed maps**, **Rescan files** rereads the two map directories. **Verify selected file** checks the selected file. After confirmation, **Move to recovery** moves eligible files to the `.chimera-map-quarantine` subfolder in their original directory. To recover a file, close Halo and move it back if the name is free.

**Verify all** checks installed gameplay maps from both folders in the background, regardless of the current search. The summary shows progress, issues and skipped files. **Stop verification** keeps the results already obtained.

Multiplayer downloads go to `My Games\Halo CE\chimera\maps` in the standard portable configuration. Set another destination with `download_map_path` under `[halo]` in `chimera.ini`. Campaign and Firefight maps downloaded through the panel go directly to the game's `maps` folder.

### Choose what to share

Open **P2P sharing**. **P2P downloads** controls new BitTorrent downloads. **Share maps** controls uploads. The supplied INI enables both, and **Share: all eligible maps** offers eligible, verified custom maps. Existing OFF settings in the INI take precedence. Players who exchange data with you over P2P can see your IP address.

To pick individual files, switch to **Share: selected this session** and choose **Share this session** in **Installed maps** for each verified file. **Upload: menus / campaign** defaults to **2 MiB/s** and **Upload: multiplayer** defaults to **1 MiB/s**. These are total limits that switch automatically when you join or leave multiplayer. Persistent settings save immediately under `[map_p2p]` in `chimera.ini`. Individual choices apply to the current session.
