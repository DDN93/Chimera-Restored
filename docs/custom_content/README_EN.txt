CHIMERA RESTORED — CUSTOM CONTENT BROWSER

Open Ctrl+F10 and select the Maps side tab. It is separate from Cheats.
Campaigns and Firefight show catalog groups, then their ordered missions.
Other levels shows discovered single-player maps without a known group.
Refresh reads the two configured map directories and the optional local
custom_content.json beside chimera.ini. No catalog file is required.
Choose a mission, then press Load selected and Confirm load. Loading is
blocked while connected to multiplayer. No cheat is enabled by this action;
the established Focus/Spartan/exploration cleanup is retained.

Map Manager installs verified single-player downloads (including Firefight)
in the primary maps directory used by Halo's map_name command. Multiplayer
downloads still use the download directory. If an earlier single-player
download appears in the browser but fails to start, close Halo and move it
from the download directory into the game's maps directory. If a file with
that name is already present, resolve the version conflict before moving it.

Map discovery reads headers only on Refresh or when entering this tab.
It accepts .map case-insensitively, including supported Chimera-compressed
CE/retail caches. The internal map name must match the filename. Names are
limited to31 ASCII letters, digits, underscore or hyphen. UI/resource and
multiplayer files do not appear. A changed/missing selected file is checked
again before dispatch. A primary file shadows the same download-folder name
even if the primary is not a playable single-player map. The browser refuses
to load a selection if the engine would resolve a different source. Changed
cached source identity requires restarting Halo; active caches are not
forcibly unloaded. This is not a full map validity or compatibility
test; native loader/CRC protections remain unchanged.

Known r220 original campaign headers are identified by scalar references
from the eight Shared languages and English Individual. An unrelated file
named a10 is not automatically classified as the original campaign.
The catalog can describe a custom replacement campaign, but cannot relabel
a positively identified original campaign. Missing catalog missions remain
visible and disabled. The catalog's explicit order is preserved.

Halo CE has no universal Firefight header type. Unknown single-player files
remain under Other levels; the browser never guesses Firefight from a name.
The optional catalog describes presentation and mission order only. It
cannot execute arbitrary commands, contain paths or patch the maps.

MISSION TRANSITIONS
The mod's existing scripts and transitions continue to control progression.
The browser loads the mission you select. A catalog does not add an ending
detector or automatically force the next mission. Prev page/Next page are
list navigation, not gameplay progression. No timer or kill-count heuristic
is used to decide whether a custom mission is finished.

OPTIONAL CATALOG
The adjacent example is documentation only. Do not rename/copy it as an
active catalog until its fictional filenames have been replaced with a real
mod's verified filenames and intended order.
Schema1: {"schema_version":1,"groups":[{"id":"example","title":"Title",
"kind":"campaign","missions":[{"code":"actual_map_name","title":"Mission"}]}]}
kind is campaign or firefight. id/code use safe map-name characters. code
has no .map suffix. Titles may be UTF-8. Group IDs and mission codes must be
unique; halo-original is reserved. Limits:1MiB,128groups,512catalog missions,
JSON depth12 and16384parser events. Invalid catalog data is rejected as one
transaction; valid discovered files remain available under Other levels.
No sample or fake mod is installed or classified automatically.

FONT PROTECTION
Unknown custom map/UI contexts retain native fonts by default. The Maps tab
shows Custom fonts: Protected. Override ON is an explicit current-map opt-in
and resets on a map change. It does not rewrite your INI or stock presets.
The Fonts tab also displays the protection state. A verified original
context keeps its established font behavior. Bitmap title restoration still
requires its separate exact reference checks; a new UI's artwork is not
blindly replaced. See the font-policy report for the precise trust rules.
Opting in uses existing manual INI values rather than applying a stock
language preset to the custom map. Match ON still requires a recognized
native font signature. For an unknown font, choose Match OFF and select
Family manually. Your saved stock calibrations are not changed by opting in.

LUMORIA HUD
Chimera retains the legacy widescreen geometry for the recognized Lumoria
map versions. With widescreen enabled, the Visual HUD margins move
peripheral HUD quads using the legacy position classification. Central
widgets keep their original positioning.

RESTORED RESOURCE COMPATIBILITY
The browser does not make old content compatible with Full Shared resource
maps and does not add OpenSauce. Use the appropriate compatible release and
follow each mod's requirements. Do not replace a Shared release's resource
maps to accommodate another mod. No gameplay content is bundled here.
