LEGACY MAP-NAME LABELS — OWN VECTOR RESTORATION

Twelve ui/mp_map_ui black label pictures are identical in the eight local
original editions. Preserve their actual words, including Carousel, Ruined
Pain, Side Winder and Chill Out! Do not silently substitute current canonical
map names. IDs48..59 use strict decoded-original compatibility fingerprints.
Their appearance in an inventory does not prove the PC frontend uses them.

placeholders_references.json contains only spellings, line rectangles,
dimensions and fingerprints. It contains no original picture pixels.
placeholders_data.inc contains our own Arimo Bold vector lettering on a
constant black opaque background. Unknown/custom source pictures stay native.
No map file, sprite geometry or user's ordinary font settings is written.

Regenerate with the already built atlas_vector_tool from tools, the licensed
Arimo-wght.ttf from the release fonts folder, Python with Pillow, and zstd:
  python tools/generate_placeholder_assets.py --references placeholders_references.json --renderer atlas_vector_tool.exe --font fonts/Arimo-wght.ttf --work owned-placeholder-output --zstd zstd.exe --output placeholders_data.inc
This operation requires only our scalar references and the vector font.
It never reads Halo or original picture fixtures.

placeholder_assets_test.cpp links placeholders.cpp, compiled.cpp, image.cpp
and the other delegated native-UI modules with the existing static Zstandard
library. Without arguments it tests four input-validation cases and needs no
game files. Its optional local-fixture directory holds twelve canonical ARGB
and DXT1 originals exported only into the operator's local audit workspace.
That optional test checks independent decoding, all eight language aliases,
the compatibility fingerprints, unknown-source fallback, output preservation,
opaque background and visible owned lettering. Do not distribute fixtures.
