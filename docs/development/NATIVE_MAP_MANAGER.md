# Native map downloads and Map Manager

## Baseline and integration

Development starts from `89860bc44b818016329e7c517b47a119540e7cfc`, recorded
as `checkpoint-release-2026.11.25` in the separate development checkout.
The existing HTTP providers, archive validator, and multiplayer reconnect
remain production entry points. The Map Manager shares `MapDownloader` with
the automatic missing-map flow. Transfer and catalog work belongs on workers.
Halo's map list must be refreshed on its own thread after an atomic install.

FractumSeraph main `294f0b7e965e8f5a8b89f6a182e4f014626bc8cb` contains a
native C BitTorrent v1 client. The distribution uses a single raw file per
torrent, a canonical info dictionary, piece hashes and an Ed25519-signed
tab-separated catalog. OpenCE's in-game map sharing is a different protocol.
The client uses the fork's BitTorrent identity without changing Halo CE's
game protocol. In particular, a legacy server's advertised map name or a CE
CRC is not interchangeable with an OpenCE content hash. A name with multiple
catalog variants requires an explicit variant selection or a trusted version.

The transport and catalog ingestion are developed separately. The existing
GPLv3-only Chimera code keeps its license. An AGPL transport is a combined
work under both licenses' section 13. Include its corresponding source and
notices with any distribution and resolve the AGPL source offer for remote
interaction before public release. The licenses do not cover the game data,
and the map catalog signature establishes identity rather than ownership or
safety. Test transfers use synthetic files and loopback.

## Sharing defaults

The current development candidate enables BitTorrent and automatic sharing
on first use. An explicit saved OFF remains effective. Ctrl+F10 > Maps >
Settings controls sharing and the two independent aggregate upload limits.
Menus and campaign default to 2048 KiB/s, multiplayer to 1024 KiB/s.
The catalog authenticates individual files. Ordered campaigns and Firefight
collections use separate manifests.

## Boundaries

- Require a verified catalog before making BitTorrent requests. Never accept a
  publisher key from the catalog itself.
- Keep shape validation, non-overwriting publication and the stock game's
  multiplayer checks. A successful piece hash does not validate CE map data.
- Honor the saved P2P and sharing settings. Participating peers can see the
  client's network address. Leave Windows firewall and router settings alone.
- Avoid sharing personal data, resource caches or stock game maps. Do not
  retain or seed transformed bytes as if they were the signed raw file.
- Treat tests with local synthetic peers, public archive interoperability,
  game observation and SFX verification as four separate kinds of evidence.

## Historical candidate 01 on Windows x86

Open Ctrl+F10, then **Maps**. **Local levels** preserves the previous campaign
and Firefight browser. **Catalog** retrieves and verifies the Fractum index on
Refresh. Use Search, sort by name or size and select up to sixteen records at
once. Downloads run in the background through the same downloader used when
Halo joins a game. **Downloads** shows the queue with cancellation and retries.
**Settings** saves the BitTorrent opt-in to `[map_p2p]` in `chimera.ini`.

The legacy join still accepts multiplayer maps only. A manually selected
signed catalog entry can contain a CE multiplayer or single-player map.
Both BitTorrent pieces and the complete catalog BLAKE2b-256 digest are checked.
When a selected signed version falls back to HTTP, each obtained candidate
must match the same digest. The final install is atomic and refuses an
existing file. The stock game retains its own multiplayer integrity checks.

The signed index exposed 5,834 records at serial `1793481173`. The list shown
on the test PC had 5,798 rows after CE filename, size and family filtering.
That count refers to eligible catalog entries, not maps tested in game. The
index lacks gameplay categories, descriptions, thumbnails and live peer
counts. The Installed filter reflects file presence under a catalog name.

The INI defaults keep BitTorrent off. Opening or refreshing the catalog only
fetches public metadata over HTTPS. Opting into BitTorrent downloads makes
the peer connection visible to other peers, while map-payload upload is
blocked in this candidate. Interrupted BitTorrent requests retain pieces in
the bounded `.chimera-p2p` cache next to the download directory and recheck
them before reuse. Partial files are never registered with Halo as maps.

## Status and pending work

Candidate 01 demonstrates catalog verification, a bounded manual queue,
serial transfer and exact-version safeguards, plus the optional join-path
provider with HTTP fallback. The provider test uses synthetic CE data over
loopback. A native test runner also obtained the same signed community map
via HaloNet and the fork's public torrent. Direct testing with the
FractumSeraph game client, automatic server join and the multiplayer/SAPP
regression matrix require runtime proof.

Integrated opt-in seeding and local map verification/deletion, complete
installed inventory, parallel transfer scheduling, pause and priority,
full settings and diagnostics, collection or category metadata, final
performance/clean-install testing and release localization are pending.
Do not rebuild the public SFX or label this development candidate as a final
release on the basis of the local tests. See [the test report](../../reports/NATIVE_MAP_MANAGER_20261126.md).
