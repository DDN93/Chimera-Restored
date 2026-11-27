# Development handoff

## Current candidate — cheats in solo hosted LAN

PE32 i386 DLL `598c8bccf2f079bc6d9cdb78262694b5b525048cd87f7b45dff16004508845b6`.
General, Spartan, bounded native spawns, camera, wireframe, manual simulation
speed and Slow motion are available in campaign or in a private LAN match
hosted by the sole local player. The LAN check requires agreement between
the two player counts and the private listen-host flags. Teleport and
`map_name` remain campaign-only. Spawns and ground shields depend on the
loaded map's available tags.

When a second player joins or the session ends, the runtime cancels pending
actions and restores reversible values it owns. Native actions already
performed, such as spawning an object, remain part of the map state.

MINGW32 compilation, the 931-file source guard, PE32 and the 13 imports
passed. The automatic tests cover session eligibility, restoration, spawn,
Spartan, ground shields, Slow motion, settings and the localized panel. See
`outputs/Closure-20261127/solo-lan/` for the patch, evidence and test plan.

The assisted English Individual test confirmed cheats in a solo hosted LAN
match. The log recorded Deathless and Super jump activation. The rollback
matched all 240 file hashes and 84 directories. Revocation when a second
player enters was exercised by the automated fixtures. The assisted result
is in `game-qa/RESULT_IT.md` under the same evidence directory.

The 27 November package INIs set the Restored HUD layout with 32 × 24
margins and enable P2P and sharing for eligible maps. Upload is capped at
2 MiB/s outside multiplayer and 1 MiB/s during multiplayer. These are distribution settings. The source manifest records
the build inputs and DLL that the package uses.

## Native wheel and shared footer checkpoint

PE32 i386 DLL `7755b69e06ba649aae1de22c8eabde7b6477c3e5caf704a789cf67526a3ec965`.
The assisted test of `1e7482b2` found that wheel scrolling failed in Halo.
The new candidate reads the relative Z field from the signature-guarded
Halo CE DirectInput mouse report. The panel consumes the wheel while open
and applies it to the painted list under the panel cursor. Overflowing
lists use a draggable scrollbar. Maps also supports Page Up and Page Down.
Save, Reload and Undo share the bottom row in Fonts and both Visual pages.

The build, synthetic x86 trampoline and UI tests passed. The assisted
English Individual test confirmed physical wheel scrolling, scrollbar drag
and the controls in the bottom row. After the test, all 240 file hashes
and 84 directories in the test client matched the starting inventory. See
`outputs/Closure-20261127/scroll-footer/` for the patch, audits, logs and
the assisted result in `game-qa/RESULT_IT.md`.

## Resizable map lists and Verify all checkpoint

The checkpoint identifies PE32 i386 DLL
`88328ad30a311675e5bc7ac5efa1994129caa0ba30a06e34422febdc19ae059f`.
Map list capacity, hitboxes and page navigation now use the visible panel
height. Installed maps has Verify all and Stop verification. The worker
checks both roots in the background with the existing validation rules. It
reports skipped records separately from verification failures, including
signed catalog mismatches. The G5 sources describe these options in all
eight languages.

The preceding F10 candidate was tested in Halo with a physical Ctrl+F10.
Fonts Compact/Expand, the picker, an INI save and reload, Visual, and the
signed collections catalog were observed. The user found that resized Maps
lists still used a fixed row count. The test was rolled back and all 240 file
hashes matched. The replacement candidate passed the geometry, GDI, live
worker fixture and downloader regression suites. The assisted Verify all run
reported 33 entries, zero problems and four skipped resources.

## Earlier F10 layout checkpoint — 27 November 2026

The approved Fonts / Cheats / Maps layout was built as PE32 i386 with SHA-256
`7599d8cc0f6b44930e13f0610268f0a2b28bfe68db94e70f13be00b1a23e4c01`.
This is a development candidate, not an update to the released SFX below.
The checkpoint was the signed-collections DLL
`1e655dbcc41f42cbf3cef8de6e93661e7cbd26a477ece80c121e4210732d8a68`.

Fonts exposes all seven sliders in Compact and Expand. Maps has Play maps,
Download maps (Single maps / Collections), Installed maps, Download queue and
P2P sharing with a stable minimum height. Cheats preserves General, Spartan,
Camera and Slow motion. Main command names remain English; new explanations
and contextual text cover English, Italian, German, Spanish, French, Japanese,
Korean and Traditional Chinese. Existing font calibrations and gameplay,
rendering and download backend sources were preserved.

Build, source guard, PE/import checks, model/INI regression tests and actual
GDI text metrics passed. The assisted test described above observed this
candidate and identified the fixed row count before release integration.

Workspace evidence: `outputs/F10-approved-20261127/` under the workspace root.
The delivery has the DLL, source and test patches against the checkpoint,
source manifest, binary audit and `REPORT_IT.txt`; logs retain individual tests.
The settings regression harness uses SSE2 only for its test executables to
avoid x87 excess-precision failures in legacy exact float comparisons. The
production DLL compiler flags and gameplay source were not changed for this.

## Start here

Use this source snapshot and its current manifest to continue development.
The 25 November release DLL SHA-256 is `321adfa0f0cb824c266d5edd2f9f687189ad2115c3b5a74b8726bea6fec7d861`.
Previous custom-content source digest: `a913c2d24791c2a35d8d158afa5bc1a7886c4148ff1cce84ca7f73e62c2d28f8` (934 sealed development files;
the exact compiler source subset has its own current manifest).
Upstream base: official Chimera r1326, f8859e01e6f4608a5138b20299dea064038a7473.
The original full source archive contains 1041 files and has SHA-256 `c60445d4b3442a9327bfe5f967d92bc693a92d84086f37648fc3490defccf93d`.
That prior snapshot is retained in Git history. The current snapshot is
guarded by source-current-manifest.json and includes the HUD Reload update.

The user's eight INIs are authoritative visual calibrations. Never replace them
with generic defaults during packaging. The client ZIP preserves all thirteen
runtime fonts, eight fallback INIs and the portable My Games configuration. The
game packages include their corresponding original localized maps and manuals.

## Resume safely

1. Verify the external release SHA256SUMS before deleting the old workspace.
2. Extract this repository to a new workspace and read BUILD.md.
3. Create an untouched baseline from the user's own installation or local game
   package, then a separate test client. Do not put these in Git.
4. Compile without deployment; inspect PE32/i386 and imports, run relevant tests.
5. Obtain authorization before installing a new candidate in the test client;
   save DLL/INI/resources and verify exact rollback hashes.
6. Document screenshots and logs actually collected. Physical input assistance
   may still be necessary because synthetic mouse/keyboard input can fail in Halo.

## Important implementation locations

The signed collections candidate reads a publisher-supplied HTTPS URL and
checks once at startup, every six hours after success and on Collections
refresh. An unsuccessful check schedules a retry after five minutes. Its
Ed25519 public key is independent of the map download index. The signed
envelope is cached as `map_collections.signed` in the active Chimera profile.
Both Collections and Local derive their views from the same revision. Local
catalogs edited by a player still take precedence in their respective views.
The initial feed contains 20 collections and 41 map entries. It was published
on 27 November at DDN93/chimera-map-collections and successfully fetched and
verified inside Halo with candidate 1e655dbc. The file config/collections-feed.url
contains the production HTTPS endpoint. The maintainer's private signing key
stays outside the workspace. [Publishing and key custody](COLLECTIONS_PUBLICATION_IT.md)

- The panel scrolls the overflowing list under its pointer. The view,
  scrollbar and click targets use the same first visible row and row count.
- Green buttons save, red buttons cancel or move files to recovery, blue
  buttons start operations, and amber buttons apply presets or restore values.
- Visual → HUD groups margins, widescreen layout and camera/weapon FOV.
  Visual → Frame rate contains the FPS counter and cap. Both pages use the
  same Visual and HUD save/reload operation and the original INI keys.

- `source/chimera/src/chimera/font_categories`: presets, panel, font policy.
- `source/chimera/src/chimera/text_calibration`: geometry/render caching.
- `source/chimera/src/chimera/main_menu_labels`: generated high-resolution labels.
- `source/chimera/src/chimera/settings_panels`: Visual, cheats/Spartan and Maps.
- `source/chimera/src/chimera/map_loading`: cache/source identity.
- Downloader and payload/archive tests remain under the current source/tests tree.
- `docs/custom_content`: optional catalog schema and explicit examples.
- `history` and prior root manifests describe previous releases, not current state.

## Limits and deferred work

Custom campaigns must supply valid CE maps and author scripts; optional catalogs
do not implement automatic progression. OpenSauce/SPV3 requirements are not added
by this DLL. Unknown fonts/UI retain native rendering unless the user explicitly
opts in for the current map. Third-party custom gameplay and network joins were
not exhaustively tested. Two Universal UI catalog entries lack a verified current
file. No coop, energy-sword pickup or Hunter Fuel Rod map-tag modification is
included. Do not classify these deferred items as working features.

The official-DLL fallback changes client code only. It does not restore maps,
remove a custom UI, reset user configuration or guarantee compatibility with
every mod. Back up before substituting it, close Halo, and follow the release G5.

Keep a copy of the final game SFX and this repository outside the old workspace.
This source snapshot is enough for code/build continuation, not for recreating
all proprietary game assets, the installed toolchain or every historical capture.
