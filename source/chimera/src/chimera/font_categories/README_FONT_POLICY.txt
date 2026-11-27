Custom-map font safety — 25 November 2026

Unknown UI/campaign/multiplayer maps preserve their original native fonts by
default. Existing automatic r220 presets are applied only to reviewed r220
map contexts, and only for an independently recognized native-font signature.

Context recognition uses two SHA-256 identities: the normalized original
2048-byte cache header and its original tag-data region. A copied map name or
CRC alone is insufficient. The tag-region digest also rejects in-place edits
to widget geometry which leave the original header intact. The original cache
is read from Chimera's immutable maps-in-RAM buffer or decompressed temporary
file; relocated or modified engine tag memory is deliberately not hashed.

The references cover 240 full-shared r220 maps in eight locales and 30 English
full-individual r220 maps. Compressed CE headers normalize engine0x861a0261
to0x261 and clear file_size, matching Chimera's own decompression. The original
CRC and cache layout are never rewritten. The reference JSON contains only
scalar identities and region metadata; no original tags, pixels or map data.
generate_font_policy_references.py regenerates the include from that JSON.

The bounded check runs once in preframe after the completed-tick barrier.
No filesystem/hash/VirtualQuery work is added to a font draw or first hover.
Unknown headers do not require reading a tag region. The largest reviewed
tag region is below14MiB; the defensive limit is64MiB. Check timing is logged
as FONT_POLICY ... tag_bytes=... check_us=... in font_categories.log.

The Maps panel can explicitly enable manual font overrides for the current
custom map. This consent is session-only and resets on every map load. It
does not alter the eight user INIs, their calibrations or the preset tables.
On an unknown context, automatic preset materialization/first-run INI writes
and automatic font-driven widescreen changes remain disabled. Manual saving
in the font editor is still an explicit user action.

The panel uses its own font resources. The opened console remains usable.
Custom fonts deliberately registered by a map's Lua script are not replaced
by the user's global category presets through this policy. Unknown engine
fonts retain native layout/measurements; a protected menu uses the original
tag even if the legacy dispatcher supplied a generic font category.

Native bitmap restoration is also context-gated; its existing exact per-image
fingerprint checks remain in place. No compiled artwork or user preset values
were changed for this feature. The old per-widget calibration path and Asian
F2 font substitution also respect the safety gate.

Limitations: this identifies the reviewed source caches, not arbitrary mods
or post-load Lua mutations. The independent per-font matcher validates the
existing r220 font metadata and pixel digest; it is not a security boundary
against a malicious mod. Explicit custom opt-in can require manual adjustment.
The map itself must still be compatible with its resource maps and engine.
