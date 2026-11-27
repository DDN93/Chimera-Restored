# Calibration core test scope

`../../scripts/run-text-core-tests.sh` compiles and runs the portable C++ core on
the host with AddressSanitizer and UndefinedBehaviorSanitizer. It has no graphics,
Halo process, network, or D3DX dependency. LeakSanitizer is disabled because the
managed host runs under ptrace; its initial attempt failed for that environmental
reason. No leak-test success is claimed.

The synthetic ACEPTAR/IMPOSTAZIONI/SETTINGS fixtures test mathematical placement,
baseline/ascent/descent handling and translation into 4:3, 16:9 and 21:9 virtual
coordinates. They do not establish that a real Halo button exposes those bounds,
or verify a game's visual result. Uncertain clipping rectangles, non-centered
labels, markup, accelerator strings, multiline text and invalid metrics are
excluded from automatic handling by design.

Other tests cover stable UTF-16 profile identities, an independently calculated
FNV fixture, known stock UI CRC labels and unknown custom UI, versioned bounded
INI parsing, rejection without partial mutation, copied working/saved snapshots
for Cancel, atomic replacement and failed replacement cleanup, distributed
default configuration, and 3,000 deterministic malformed-INI mutations.

The current host runner reports 1,521 assertions, of which 1,402 are successful
roundtrips of accepted mutations. The native x86 `ctc_core_tests.exe` is a separate
compiled diagnostic; compiling it does not mean it has been executed on Windows.
Pass a writable temporary test directory as its first argument and optionally
the distributed `text_calibration.ini` as the second argument.

These tests do **not** exercise Windows DLL loading, Direct3D device loss/reset,
installed font substitution, in-game key routing, original menu interception,
real button geometry, HUD isolation at runtime, or any actual Halo menu. Those
remain in the manual Windows/Halo checklist supplied with the package.
