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
for the x86 candidate with SHA-256
`88328ad30a311675e5bc7ac5efa1994129caa0ba30a06e34422febdc19ae059f`.
The [local input manifest](../../local-build-inputs.json) identifies the files
needed from the matching local build snapshot. See [BUILD.md](../../BUILD.md).

Native compilation, import verification, layout and configuration checks,
GDI font measurements, and the installed map verification worker tests passed.
The preceding F10 candidate was tested with Halo's main menu, Fonts, Visual,
and the real signed collections feed. The fixed row count observed by the
tester led to the current adaptive lists. Final gameplay checks of the new
layout and Verify all are pending. SAPP and FractumSeraph transport tests
refer to earlier builds and their own test conditions. See the build guide
for standalone checks that can be run with this snapshot.

The restoration overlays under `main_menu_labels` contain project-created
vector-derived lettering and scalar compatibility references. The
[artwork manifest](../../native-ui-artwork-manifest.json) and module tools
describe the recipe. Runtime game artwork comes from the user's installation.
