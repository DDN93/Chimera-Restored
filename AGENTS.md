# Working on Chimera Restored

Read README.md, BUILD.md and docs/development/HANDOFF.md first. The production
source is source/chimera; the current source manifest is source-current-manifest.json.
Historical manifests and patches are records, not patches to apply again.

Use the Windows i686 MSYS2 MINGW32 toolchain. Never deploy a built DLL automatically.
Back up and verify hashes before changing an explicitly authorized test client.
Never modify a baseline, external Halo installation, Dedicated Server, SAPP,
haloceded.exe or global networking. Keep My Games and user calibrations unchanged
unless the user explicitly asks for changes.

Do not publish Halo maps, game executables/DLLs, serials, profiles, private dumps
or installer archives to this repository. Do not bypass map CRC/multiplayer
integrity or operating-system protections. No automatic package installations.

Distinguish compilation, automatic tests and gameplay actually observed. A
successful package extraction is not a gameplay PASS. Preserve downloader,
performance and rendering fixes while working on the UI. Keep changes small,
reversible and accompanied by meaningful tests and an updated handoff.
