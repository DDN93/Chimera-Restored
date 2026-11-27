# Release snapshot — 25 November 2026

The Reload HUD update subtly emboldens the existing reloading warning
in all eight languages. See [Reload release notes](docs/development/RELOAD_HUD.md).

The original final documentation/fallback packaging preserved its production DLL.
It includes the accumulated downloader, performance, font calibration, F2,
input/pointer, Visual, campaign cheat/Spartan, checkpoint, spawn and slow-motion
fixes. The final code change adds the local Maps browser, source identity checks
and conservative native-font protection for unknown custom maps/UI.

The final release documentation includes the official Chimera fallback and the
English-only two-file optional Universal UI addon in English Individual. Eight
localized Shared editions retain original maps and user settings. Sword and Fuel
Rod pickup/tag changes are deferred; no campaign map recompilation is included.

See the existing feature-specific reports and patches for historical detail.
No historical patch should be reapplied to this already integrated source tree.
