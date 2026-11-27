# Reload HUD update

The Windows x86 build SHA-256 is `321adfa0f0cb824c266d5edd2f9f687189ad2115c3b5a74b8726bea6fec7d861`. The HUD reloading warning in each
language uses the same face and placement. A small build-time expansion of
the existing glyph edges restores some of the weight of the original. The
embedded art has twice the source raster resolution. At typical HUD sizes,
the visual difference is small. No additional sharpening filter is used.

Eight of 296 overlays changed. The other 288 and all 48 frame metadata records
match the previous release. The bound dimensions and layout stayed the same.
[Measured texture opacity and bounds](reload-hud-metrics.json)

## Verification

- The eight language variants were observed in a live Halo Custom Edition b30
  session in the local test client. At 1280 × 720, a full English comparison
  used the same view and weapon. The resolution increases the detail available
  to the renderer. The warning still occupies about 60 × 16 screen pixels.
- The asset fixture suite passed 1,277 checks on the 48 atlas frames. All 296
  rendered and compressed masks were regenerated and verified. The 13 imported
  libraries in the native Windows PE32 i386 DLL match the previous release.
- The clean build from this current repository was compared byte for byte with
  the isolated DLL used in live tests.

## Rebuild or review

Follow the root BUILD.md with this snapshot. Source-current-manifest.json pins
the complete 880-file compiler source. The generated include ships as source.
The root reload-hud.patch documents changes already integrated in this snapshot.
Prior stage manifests and documentation remain historical records. The eight
runtime INIs and portable My Games files retain their packaged configuration.
