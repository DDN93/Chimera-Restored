# Source provenance and verification

This snapshot is based on official Chimera r1326 at
`f8859e01e6f4608a5138b20299dea064038a7473`. The project release of 25 November
2026 recorded local commit `89860bc44b818016329e7c517b47a119540e7cfc`.
The next local development checkpoint was
`f3cf1e9caf512b88bd325c278cbf62d01e141f3d`, with changes for the signed catalog,
map manager, custom maps and fonts, and Ctrl+F10 integrated in the working tree.
This public snapshot captures that integrated working tree with its original
production source bytes. The local archive retains the earlier commit history.

The [source manifest](../../source-current-manifest.json) records the inputs
for the 27 November 2026 PE32 i386 build with SHA-256
`598c8bccf2f079bc6d9cdb78262694b5b525048cd87f7b45dff16004508845b6`.
The [local input manifest](../../local-build-inputs.json) identifies the files
needed from the matching local build snapshot. See [BUILD.md](../../BUILD.md).

- **Compilation** succeeded with MSYS2 MINGW32. The complete compiler manifest
  covers 931 files. The PE format and the 13 imports were verified.
- **Automatic checks** passed for cheat eligibility and restoration, spawn,
  Spartan profiles and shields, Slow motion, settings, and localized panel
  layout and GDI text metrics. The preceding revision's automatic checks
  covered the x86 wheel trampoline, the installed map verification worker,
  the signed catalog and payload validation.
- **Assisted gameplay** in English Individual confirmed cheats in a solo
  hosted LAN match. The log recorded Deathless and Super jump activation.
  The rollback matched all 240 file hashes and the 84-directory inventory.
  The second-player transition was exercised in the automatic fixtures.
- **Earlier gameplay** on build `7755b69e` confirmed physical wheel scrolling,
  dragging the scrollbar and using the controls in the bottom row. The live
  signed feed and selected P2P and SAPP tests also used earlier binaries.

The restoration overlays under `main_menu_labels` contain project-created
vector-derived lettering and scalar compatibility references. The
[artwork manifest](../../native-ui-artwork-manifest.json) and module tools
describe the recipe. Runtime game artwork comes from the user's installation.
