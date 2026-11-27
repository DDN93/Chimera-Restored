NATIVE UI BITMAP LETTERING — OFFLINE REGENERATION AND COLD-PATH TESTS

The pure-title table embeds424 images of OUR new vector lettering and
evidenced dark underlays; a separate mixed-plate table stores only own title
overlays. See compiled_data.json for exact compressed sizes and hashes.
It does not embed the original Halo bitmap glyph pixels. The native reference
fingerprint is a compatibility hash, not a map CRC or multiplayer bypass.
Unknown or edited native artwork remains native.

Why pre-rendering is required
----------------------------
The former first-selection path measured fonts, drew a large GDI mask, fitted
it, computed a distance-field blue glow, and uploaded a texture. The CPU part
alone could cost 15–37 ms. That entire drawing operation now runs at build
time. At runtime a known reference is checked, our own RGBA image is decoded
with the existing statically linked Zstandard, and the texture is uploaded.
No GDI renderer or font measurement runs on first hover.
The native dark underlay is a separate style from the bright letter body.
For264 evidenced pure-header frames, build-time restore_navy_halo.py creates
that underlay from OUR glyph masks, with measured scalar colour/opacity/extent,
own spread/Gaussian blur and explicit peak normalization. Bright body fitting
never includes the shadow. All96 main-menu images and the other64 campaign
action states remain unchanged. Existing selected-state glow stays intact.

Reviewed scope
--------------
42 pure bitmap tags /53 frames per language in8 languages: the existing six
main-menu entries, four campaign actions and32 menu-header tags. Native bitmap
paths and visible captions are catalogued in tools/native_titles_catalog.json.
IDs0..5 and all96 previously approved main-menu images remain byte-identical.
The frame1 of header_enlisted_players is a different BLUE caption, not a
selected white state. This distinction is explicit in the scalar catalog.
The33 Taiwanese menu-heading frames use Noto Sans Mono CJK TC Regular rather
than inheriting the much heavier Source Han Sans TC Bold main-menu font.
The approved Taiwanese main six and four campaign actions stay unchanged.
This balances native stroke weight while retaining Traditional Chinese glyphs;
the long game-type heading is intentionally a little lighter than the native.
The font already belongs to the existing release font set: no font install or
new runtime dependency is needed. The other391 pure-title images are identical.

The keyboard and postgame plates use IDs42/43 in mixed.cpp: their original
backgrounds are read from the player's validated runtime texture, while only
our newly rendered title strips are embedded. Ordinary font tags, manual
Chimera INI calibrations, UI instances and clickable geometry are unchanged.
IDs44..46 restore the nine warning phrases and20 controller words, using
Arimo regular/bold at2x native geometry. The48 validated atlas frames contain
296 own word-line overlays. Native triangles, dots, weapons and controller
art come from the runtime original. Each word has1 source pixel of erase
padding for the bilinear background filter. The original warning wording is
retained: Japanese/Korean/Taiwanese originals use the English warning atlas.

ID47 restores the two sniper caption lines with an independently authored
chamfered digital-segment alphabet, preserving the italic style, wording and
per-line positions. This is a new geometric interpretation of the segmented
letterforms, not a proprietary font extraction or a claim of exact glyph
identity. English/Japanese/Korean/Taiwanese originals share English captions.
IDs48..59 restore the12 legacy map-name placeholder pictures; these English
labels remain English exactly as in the original pictures. Their gameplay
reachability is distinct from verifying the underlying bitmap images.

The reviewed catalog has60 paths /74 renderable frames per language. Logos,
numeric/button atlases, the tiny confirmation-picture text and complex loading
artwork remain native. No ordinary font-category settings are altered.

New pure header references reject high-alpha navy glow when measuring letter
bodies. Main-six reference logic and all96 approved outputs remain unchanged.

Runtime code
------------
compiled.cpp/.hpp and compiled_data.inc contain the compressed decoder and
generated own artwork at4x the original title dimensions. Titles can have
256x64,512x64 or1024x64 native dimensions. compiled_data.json records own
RGBA/compressed SHA-256,
native compatibility fingerprints, scalar geometry/colour and provenance.
compiled_references.tsv is enough to regenerate the artwork with the licensed
fonts. Its19 columns contain language/ID/frame, a compatibility hash, peak
alpha, blue RGB, core/full rectangles, native/output dimensions and selected
state. It contains only scalar metadata,
not the original bitmap letters or any original pixel dump.

The production GDI renderer remains in vector.cpp as the single definition
of the lettering and as a reproducible offline generator. Its runtime attempt
counter must remain zero while the compiled renderer is active. The original
texture cache lifecycle, original SetTexture, UV/quad and hitboxes are retained.

Rebuild the assets without Halo game data
---------------------------------------
Use the native i686 MSYS2 g++ compiler. No packages or fonts are installed.
Commands below assume the current directory is the Chimera CMake source root,
and that the standard build already has ext/zstd/include and ext/zstd/lib.
Replace BUILD with that build directory. Optional artwork regeneration uses
Pillow and NumPy, already available in the development authoring environment.
A normal CMake DLL build uses the committed generated arrays and does not
require Python, Pillow or NumPy. The four font files required in the
current directory's fonts folder are ChupathingyTitles-Regular.ttf,
SourceHanSansK-Bold.otf, SourceHanSansTC-Bold.otf and
NotoSansMonoCJKtc-Regular.otf, as included in the release.

MODULE=src/chimera/main_menu_labels
python "$MODULE/tools/generate_title_catalog.py" --catalog "$MODULE/tools/native_titles_catalog.json" --output "$MODULE/catalog.inc"
g++ -m32 -std=c++23 -O2 -static -I "$MODULE" "$MODULE/tools/vector_asset_tool.cpp" "$MODULE/image.cpp" -lgdi32 -o vector_asset_tool.exe
./vector_asset_tool.exe --regenerate "$MODULE/compiled_references.tsv" regenerated-vector

g++ -m32 -std=c++23 -O3 -static -I BUILD/ext/zstd/include "$MODULE/tools/compress_benchmark.cpp" BUILD/ext/zstd/lib/libzstd.a -o compress_vector.exe
python "$MODULE/tools/restore_navy_halo.py" --catalog "$MODULE/tools/native_titles_catalog.json" --styles "$MODULE/tools/native_halo_styles.json" --input regenerated-vector --output regenerated-vector-halo
./compress_vector.exe regenerated-vector-halo compressed-vector > vector-decompression.csv
python "$MODULE/tools/generate_compiled_assets.py" --metadata "$MODULE/compiled_references.tsv" --rgba regenerated-vector-halo --compressed compressed-vector --output "$MODULE/compiled_data.inc"

GDI rasterisation is deterministic for the tested font files and Windows
rasteriser. Review a changed generated SHA against compiled_data.json before
replacing a checked-in artifact on another Windows version.

Optional local reference export
-------------------------------
./vector_asset_tool.exe --export LOCAL_FIXTURE_MANIFEST.tsv reference-export
The legacy96-frame --export mode requires the operator's own local original DXT files.
Each manifest line is: 256 64 1024 "original-name.dxt3" "ignored-output-base".
Native file names start de/en/es/fr/it/jp/kr/tw, contain a known menu asset name
and end in -0.dxt3 or -1.dxt3. It exports only scalar reference metadata and
OUR new vector RGBA outputs. It verifies byte-for-byte identity between a
render from the local original reference and one from synthetic rectangles
reconstructed from exported metadata. No original pixel data is exported.

For the complete424 pure-title set, --export-pure LOCAL_CANONICAL_MANIFEST.tsv
reference-export accepts decoded local originals from the canonical native
DXT3/DXT5 decoder. Each manifest row has whitespace-separated language, label,
frame, native width/height, native format, pitch, encoded-path, decoded-ARGB-path
and tag path. Those local paths must not contain whitespace. Mixed42/43 rows
are skipped; scalar metadata and only OUR new artwork are exported. Every
frame is rendered both from its local original reference and from synthetic
rectangles; the outputs must be byte-identical. --regenerate then reproduces
all424 frames from the exported scalar metadata without any game data.

Do not redistribute original DXT/ARGB/PNG files or local fixture manifests.

Tests without Halo
------------------
g++ -m32 -std=c++23 -O3 -static -I "$MODULE" -I BUILD/ext/zstd/include "$MODULE/tools/compiled_assets_test.cpp" "$MODULE/compiled.cpp" "$MODULE/mixed.cpp" "$MODULE/atlas.cpp" "$MODULE/digital.cpp" "$MODULE/placeholders.cpp" "$MODULE/image.cpp" BUILD/ext/zstd/lib/libzstd.a -o compiled_assets_test.exe
./compiled_assets_test.exe
This checks fallback/shape/language behaviour without any fonts or game.

The optional two arguments LOCAL_DXT_DIRECTORY OWN_VECTOR_RGBA_DIRECTORY add
all96 legacy compatibility/output checks. The additional form
./compiled_assets_test.exe --expanded LOCAL_CANONICAL_MANIFEST.tsv OWN_VECTOR_RGBA_DIRECTORY
checks all424 pure frames, variable dimensions, original fingerprints and
byte-exact own outputs. D3D upload timing must still be observed in the game.

The compiler commands use shell syntax for readability and can be run from
the existing MSYS2 MINGW32 shell. The generator/test sources are GPL-3.0-only,
under the same full LICENSE as the project. Font notices remain in the release.

Regenerate only our HUD word overlays
------------------------------------
Arimo-wght.ttf is already included in the release fonts; it is loaded privately
for generation and is not installed into Windows. The scalar catalog records
actual sprite words, per-line geometry, transparency and compatibility hashes.
No map or original pixel file is required by either command below.

python "$MODULE/tools/generate_atlas_assets.py" --catalog "$MODULE/tools/atlas_catalog.json" --manifest-out atlas-overlays.tsv
g++ -m32 -std=c++23 -O2 -static -I "$MODULE" -I BUILD/ext/zstd/include "$MODULE/tools/atlas_vector_tool.cpp" "$MODULE/image.cpp" BUILD/ext/zstd/lib/libzstd.a -lgdi32 -o atlas_vector_tool.exe
./atlas_vector_tool.exe atlas-overlays.tsv own-atlas-overlays fonts/Arimo-wght.ttf
python "$MODULE/tools/generate_atlas_assets.py" --catalog "$MODULE/tools/atlas_catalog.json" --rendered own-atlas-overlays --output "$MODULE/atlas_data.inc"

Own overlays preserve the original A8Y8 edge convention, ARGB(a,a,a,a). Runtime
composition clears all isolated word ROIs before drawing any overlays, so
padded Battery/Depleted line rectangles cannot erase each other's new edges.
The original icon-only big-atlas frames0/4 are intentionally left native.

Regenerate independently authored sniper lettering
------------------------------------------------
Pillow rasterizes independently defined beveled segment polygons with4x
supersampling; no original image is read. tools/digital_catalog.json contains
only native reference hashes, captions and line rectangles. The generator
uses the already available Zstandard CLI, and loads no font or game module.

python "$MODULE/tools/generate_digital_assets.py" --catalog "$MODULE/tools/digital_catalog.json" --work own-digital --zstd /mingw32/bin/zstd.exe --output "$MODULE/digital_data.inc"

The geometric templates are GPL-3.0-only project code. Generated pixels are
our authored artwork. Local original PNG/ARGB fixtures used for compatibility
tests remain outside the source and release archives.

The shadow style catalog contains only colours, opacity statistics, bounding
rectangles and derived spread/blur/offset parameters. Original dark/neutral
CJK shadows retain their original colour family. Strong opaque letter-body
pixels are copied byte-for-byte from our pre-shadow vector raster. The shadow
is clipped to its measured original extent, including asymmetric bottom
clipping. No original two-dimensional glyph/shadow mask is included.
