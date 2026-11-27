# Chimera Restored

Chimera Restored is a Windows x86 client extension for an existing Halo Custom
Edition 1.0.10 installation. It builds on [Chimera r1326](https://github.com/SnowyMouse/chimera/tree/f8859e01e6f4608a5138b20299dea064038a7473)
and adds localized controls, campaign options and a map manager.

- **Fonts** offers seven live adjustments, language presets, font matching
  and a comparison with the game's typefaces. Help and context use the
  language of the game in all eight supported editions.
- **Visual** groups margins, widescreen and FOV under HUD, and frame rate
  controls under Frame rate. Fonts and Visual use a common Save, Reload and
  Undo row at the bottom of the panel.
- **Cheats** organizes General, Spartan profiles, camera controls and
  remappable slow motion into separate pages. They are available in campaign
  and in a private LAN match with you as the only player on your own host.
  Teleport and `map_name` are reserved for campaign.
- **Maps** groups map playback, downloads, installed files, the queue and P2P
  sharing. Lists fit the current panel height and respond to the mouse wheel,
  a draggable scrollbar and Page Up/Page Down. Verify all checks maps in both
  local map folders in the background. Collections provide ordered campaign
  and Firefight lists and check the exact version of each map before download.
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
