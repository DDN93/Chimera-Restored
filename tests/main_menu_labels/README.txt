NATIVE UI RESTORATION — REPEATABLE TESTS

The complete asset-independent tests and generation sources are under
source/chimera/src/chimera/main_menu_labels/tools. Read README.txt and
README_decoder.txt there for the current commands, synthetic decoder tests,
compiled-image tests, mixed-plate/atlas tests and scalar-only regeneration.
Optional compatibility tests use the operator's own local Halo assets; those
fixtures and local path lists are intentionally not redistributed.

French pale-accent regression, synthetic input and GDI only:
g++ -m32 -std=c++23 -O2 -static -I source/chimera/src/chimera/main_menu_labels tests/main_menu_labels/french_accent_tests.cpp source/chimera/src/chimera/main_menu_labels/vector.cpp source/chimera/src/chimera/main_menu_labels/image.cpp -lgdi32 -o french_accent_tests.exe
./french_accent_tests.exe
Twelve checks cover cap-body height, baseline/width preservation, unaffected
language/category, real generation attempts and GDI object release.

The runtime must use compiled artwork without any GDI generation attempt.
Actual first-selection/Direct3D upload measurements and visibility are stated
only in the current report. Successful compilation and synthetic tests alone
do not establish a visual in-game PASS.
