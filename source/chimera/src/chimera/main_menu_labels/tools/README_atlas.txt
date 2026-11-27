HUD warning/controller bitmap word restoration

Scope: nine warning phrases (17 lines) and 20 LEFT/RIGHT/START/BACK word
instances in native HUD/controller atlases. The existing triangles, dots,
weapons, controller drawings and A/B/X/Y/R/L button artwork remain original.
Native text/captions, source sprite UVs and scalar compatibility hashes are
recorded in atlas_catalog.json. No original Halo pixels are included here.
The original warning wording is preserved even where its translation is odd.
EN/JP/KR/TW share the original English warning artwork. Controller words are
English in every original locale.

Generated assets: atlas_data.inc/.json, 48 word-bearing native frames across
eight locales, 296 independent word-line overlays. Only OUR Arimo regular/bold
vector rasterizations are compressed in the source include. Antialias pixels
use numeric ARGB(a,a,a,a), matching the original A8Y8 stored-channel convention.
Arimo fonts retain their separate licence and provenance in the distribution.

The compositor verifies the whole decoded native atlas fingerprint, resamples
the original atlas with 2x texel-center bilinear filtering, then replaces only
the padded word rectangles. Native-only big message atlas frames 0 and 4 are deliberately not
restored; compiled_atlas_frame_has_words() exposes that choice to registration.
No original map, texture metadata, sprite bounds or clickable area is modified.
Unknown/custom atlases remain native; the optional restorer cannot bypass CRC.

Standalone test build from this directory in MSYS2 MINGW32 (replace <zstd>
with the already configured static zstd dependency directory):

  g++ -std=c++20 -O2 -Wall -Wextra -static -I <zstd>/include atlas_assets_test.cpp ../atlas.cpp ../compiled.cpp ../mixed.cpp <zstd>/lib/libzstd.a -o atlas_assets_test.exe
  ./atlas_assets_test.exe

Expected default result: 12 default checks passed. No game files/fonts needed.

For complete local tests supply a TSV manifest with each row:
  language label frame native_width native_height absolute_argb_file
where the local file is exact little-endian numeric A8R8G8B8 original pixels.
  ./atlas_assets_test.exe /local/fixtures.tsv
Expected original-set result: 1277 checks passed over 48 frames; 45,648,292
output pixels outside text rectangles match an independent floating-point
bilinear reference. One native pixel of padding around words removes the old
glyph's filtering footprint. All rectangles are cleared first, then own vector
words use premultiplied source-over to preserve adjacent line antialiasing.
Unknown reference, target dimensions and frames must preserve caller output.
The native fixtures are proprietary QA inputs and are not distributed.

Optional allocation/fingerprint/composition benchmark:
  ./atlas_assets_test.exe /local/fixtures.tsv --benchmark
It excludes native D3D decode/upload and does not establish in-game frame time.

Status of this source module: standalone output/identity/negative tests passed.
Runtime catalog integration, HUD pipeline reachability, actual antialias/blend
appearance and gameplay performance require separate real Halo observations.
