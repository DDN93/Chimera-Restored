# Build Chimera Restored on Windows x86

Use MSYS2 MINGW32 with `i686-w64-mingw32` GCC/G++, CMake 3.22 or later, Ninja,
Python 3 and Git. The original build used GCC 16.2.0, CMake 4.4.5, Ninja 1.13.2
and Python 3.14.10. The compiler's static bzip2 and liblzma libraries and
headers are needed. Four pinned dependency source archives are included in
`third_party/`. CMake verifies their hashes before using them.

## Standalone checks

With `C:\msys64\mingw32\bin` first on `PATH`, run the self-contained suites
for map discovery and load validation, custom font policy and cache identity.
These suites work from this public tree and use synthetic fixtures.

```powershell
gcc -dumpmachine
powershell -NoProfile -File scripts/test-handoff-core.ps1
```

## Exact local inputs for the monolithic DLL

The reference DLL includes runtime resource tables, game shader blobs and
locally supplied slow-motion audio clips. The public source tree names those
inputs and pins their SHA-256 hashes in `local-build-inputs.json`.
Use the matching full local source snapshot that the project maintainer
already holds. A Halo installation alone cannot supply all the exact build
inputs, including the locally supplied cues and resource build files.

```powershell
python scripts/restore-local-build-inputs.py 'C:\path\to\local\Chimera-Restored'
powershell -NoProfile -File scripts/build-custom-content-windows.ps1
```

The restore script verifies the local files and uses exclusive creation for
missing paths. Use `--check-only` to validate the input set in place. The
input paths are ignored by Git. The original build guard checks all files
under `source/chimera/` against `source-current-manifest.json` after the restore.
The build produces `build/custom-content-x86/strings.dll`, a PE32 i386 client
DLL. The reference hash identifies the candidate built with the recorded
environment. Compare your binary's SHA-256 to establish byte identity.

The tested source was built with `CHIMERA_FOCUS_AUDIO_DIR` pointing to
`build-assets/focus`. When building intentionally different variants with the
game resource inputs in place, the default empty CMake cache setting selects
the synthesized cues. That variant produces a different DLL and needs its own
verification. See [distribution notes](docs/DISTRIBUTION.md) before publishing
any binary.

The G5 PDF build has separate [Python and font prerequisites](docs/g5/README.txt).
