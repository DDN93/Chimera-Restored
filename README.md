# Chimera Restored for Halo Custom Edition

**Chimera Restored is a community fork of SnowyMouse's original Chimera for Halo Custom Edition 1.0.10 on Windows (x86).** It runs as a client mod in an existing Halo CE installation. The fork starts from [Chimera r1326](https://github.com/SnowyMouse/chimera/tree/f8859e01e6f4608a5138b20299dea064038a7473) and adds an in-game control panel, support for finding and managing custom maps, and optional campaign tools.

## What you can do in game

Open **Ctrl+F10** to use the **Fonts**, **Visual**, **Maps**, and **Cheats** tabs. The panel is resizable, and long lists support the mouse wheel, a scrollbar, and Page Up/Page Down.

- **Make menus and HUD text easier to read.** Switch between the game's original text and replacement fonts to compare them in the same scene. Match the original font family on supported content, apply a language preset, or adjust size, width, weight, position, and shadows live. On recognized original UI, Restored also redraws selected titles and menu labels with their glow while preserving the original clickable areas. F1/F2 headings follow the client language, and F2 fits long labels into their columns. Unknown custom UI keeps its own fonts by default.
- **Set up the view while playing.** Adjust HUD margins with Restored, Xbox, PC, or manual layouts. Change widescreen layout and camera FOV, lock weapon FOV, and manage the FPS counter and cap. The Fonts and Visual tabs let you save changes, reload from the INI, or undo the current edit.
- **Find, download, and launch custom content.** Search for individual maps or open an ordered campaign, Firefight, or multiplayer collection. See which versions are already installed, queue the missing maps, and verify your installed library in the background. Launch installed campaigns and Firefight maps from the panel. Automatic progression between missions depends on the map author's scripts.
- **Download missing multiplayer maps when joining a server.** Restored can try alternate download sources and use BitTorrent for maps in the signed index. You can manage the download queue, choose which eligible maps to share, and set separate upload limits for menus and campaign versus multiplayer. The signed collections catalog refreshes over HTTPS and keeps the last verified list for offline browsing. [Collections catalog](https://github.com/DDN93/chimera-map-collections)
- **Experiment in campaign or a private LAN match you host alone.** Use classic cheats, spawn vehicles, weapons, or power-ups available on the current map, and explore with free camera and wireframe. Spartan profiles let you tune movement, jump, and melee, including an option to damage ground energy shields. Slow motion has a bindable key and a rechargeable meter, and slows the entire simulation, including the player. The panel disables these gameplay options when the session is no longer eligible. Teleport to camera and the `map_name` tool are campaign-only.

## Guides and source

The panel's help and language presets cover eight editions. Open the G5 guide in your language for controls, settings, and compatibility details.

[English](docs/g5/sources/G5_Halo_EN.md) · [Italiano](docs/g5/sources/G5_Halo_IT.md) · [Deutsch](docs/g5/sources/G5_Halo_DE.md) · [Español](docs/g5/sources/G5_Halo_ES.md) · [Français](docs/g5/sources/G5_Halo_FR.md) · [日本語](docs/g5/sources/G5_Halo_JA.md) · [한국어](docs/g5/sources/G5_Halo_KO.md) · [繁體中文](docs/g5/sources/G5_Halo_ZH-TW.md)

This repository contains source code, tests, documentation, and pinned open-source dependencies. You provide the game installation. Reproducing the exact reference DLL requires the additional build inputs documented in the build guide.

[Build guide](BUILD.md) · [Build and test provenance](docs/development/PROVENANCE.md) · [Distribution and licenses](docs/DISTRIBUTION.md) · [Source snapshot v2026.11.27](https://github.com/DDN93/Chimera-Restored/tree/v2026.11.27)

Halo, Halo Custom Edition, and their trademarks belong to their respective owners.
