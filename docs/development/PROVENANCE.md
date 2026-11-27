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
`7599d8cc0f6b44930e13f0610268f0a2b28bfe68db94e70f13be00b1a23e4c01`.
The [local input manifest](../../local-build-inputs.json) identifies the files
needed from the matching local build snapshot. See [BUILD.md](../../BUILD.md).

Native compilation, import verification, synthetic layout and configuration
suites, and GDI font measurements passed for the final F10 build. The prior
signed collections candidate fetched and verified serial 1 in the real Halo
process. SAPP and FractumSeraph transport tests recorded earlier builds and
their own test conditions. Verification of one build or transport mode applies
to that artifact and configuration. This snapshot records the code used for
the final candidate and is suitable for the standalone checks documented in
the build guide.

The restoration overlays under `main_menu_labels` contain project-created
vector-derived lettering and scalar compatibility references. The
[artwork manifest](../../native-ui-artwork-manifest.json) and module tools
describe the recipe. Runtime game artwork comes from the user's installation.
