Native bitmap decoder tests (synthetic, no game data required)

Run from MSYS2 MINGW32, with the working directory at main_menu_labels/tools:

  g++ -std=c++20 -O2 -Wall -Wextra -static image_decode_test.cpp ../image.cpp -o image_decode_test.exe
  ./image_decode_test.exe

Expected result: 180 checks passed.

The test covers DXT5 interpolation (both alpha palettes), the DXT4 storage alias,
partial blocks, padded compressed rows, source truncation, invalid dimensions,
pixel-count bounds, unknown formats, null input and overflow-safe row strides.
It also verifies legacy DXT3 four-colour behaviour and DXT2 alias, DXT1 alpha,
ARGB/XRGB strided pixels, RGB565, ARGB1555, ARGB4444, A8, L8 and A8L8.
Rejection must preserve the caller's existing Image. The bounded 2x bilinear
resampler is also compared with an independent floating-point texel-center
reference, including channel rounding, edge clamps and source/output aliasing.

Additional local QA compared the runtime decoder's numeric ARGB output with
the independent Pillow DDS/native-format decoder for all 424 pure UI label
frames and 16 mixed keyboard/postgame frames across eight original locales:
440/440 images matched exactly, including DXT5. Those original game fixtures
are intentionally excluded from this source package. Local audit tools and
benchmarks are in outputs/main_menu_final_20261124/cold-optimization and results
in outputs/main_menu_final_20261124/expanded-fixtures on the author's machine.

This test does not claim D3D9 texture-upload or actual in-game performance.
