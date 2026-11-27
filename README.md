# Chimera Restored

Chimera Restored is a Windows x86 client extension for an existing Halo Custom
Edition 1.0.10 installation. It builds on [Chimera r1326](https://github.com/SnowyMouse/chimera/tree/f8859e01e6f4608a5138b20299dea064038a7473)
and adds localized controls, campaign options and a map manager.

- **Fonts** offers seven live adjustments, language presets, font matching
  and a comparison with the game's typefaces. Help and context use the
  language of the game in all eight supported editions.
- **Visual** exposes FOV, widescreen, safe zones and frame rate controls.
- **Cheats** organizes the general campaign options, Spartan profiles, camera
  controls and remappable slow motion into separate pages.
- **Maps** groups map playback, downloads, installed files, the queue and P2P
  sharing. Lists fit the current panel height. Collections provide ordered
  campaign and Firefight map lists and check the exact version before download.
  Verify all checks the installed gameplay maps in both folders in the background.
- The [signed collections catalog](https://github.com/DDN93/chimera-map-collections)
  refreshes over HTTPS and retains a verified copy for offline use. The map
  author supplies the scripts that govern campaign progression.

See [BUILD.md](BUILD.md) for the i686 build and local input requirements. The
[provenance](docs/development/PROVENANCE.md) identifies the local source and test
candidate, and [distribution notes](docs/DISTRIBUTION.md) document component
licences and the corresponding-source requirements for binary releases.
The editable [G5 manuals](docs/g5/sources) cover the eight supported languages.

The public tree contains the project's source code, tests, documentation and
pinned open source dependencies. Exact DLL reconstruction uses additional
locally held build inputs. Users supply their own game installation. Halo,
Halo Custom Edition and their trademarks belong to their respective owners.
