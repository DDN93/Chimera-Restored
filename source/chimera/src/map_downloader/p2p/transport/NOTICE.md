# Native torrent transport: imported engine and local adapter

The ten `torrent*.c`/`torrent*.h` engine files are imported from
FractumSeraph/OpenCE commit `294f0b7e965e8f5a8b89f6a182e4f014626bc8cb`.
Their original hashes and paths are in `upstream-provenance.json`; existing
comments are retained. `UPSTREAM_LICENSE.txt` is the exact upstream root GNU
Affero GPL version 3 text. The inherited upstream `docs/license.md` discusses
GPL-3.0-or-later for ChupathingyCE while this fork's root LICENSE is AGPLv3;
this import does **not** purport to relicense any fork contributions as GPL.

The local candidate combines this part with GPLv3 Chimera under GPLv3 section13.
Retain both licenses and notices. Before distributing a combined candidate,
review and satisfy the AGPL section13 corresponding-source offer to users
interacting with the modified program remotely. This local development import
is not a completed redistribution compliance audit or a published release.
No Halo assets, map payload or external executables are imported here.

Local modifications, 2026-11-26:

- Minimal native Win32/i686 file/socket boundary; binary, UTF-8 path handling,
  balanced WSA startup/shutdown, system cryptographic random bytes.
- `allow_upload` defaults to false: explicit seeding is rejected and outgoing
  map-piece serving has an independent guard. Handshake, tracker, DHT and hash
  metadata control messages remain necessary for a download. No router or
  firewall changes are made.
- Optional `loopback_only` binds both sockets to127.0.0.1 for isolated tests.
- DNS uses a dynamic OS asynchronous resolver with a100..3000ms per-lookup
  deadline (default1000), cancellation, no blocking fallback and max8 pending
  canceled contexts. Unsupported OS resolver returns failure. A cancellation
  provider that remains pending retains heap-owned state until completion;
  no callback into this DLL is registered. That rare cleanup path has not been
  induced by a public-network test. Socket select polls at100ms; disk hashing
  and scheduler delay mean shutdown is not a hard real-time guarantee.

The engine still has its original limits: IPv4, single-file v1 torrents,
plain HTTP/UDP trackers and HTTP web seeds, DHT/PEX/BEP9, no uTP or HTTPS in this
transport. Keep the existing validated HTTPS downloader as a separate fallback.
Peer connection timeout is10seconds, handshake20seconds. No-peer metadata waits
do not impose a whole-download timeout: the owning worker must do that.

Compile all six engine C translation units plus `win32_transport.c` as C for
native i686, statically link winpthread, ws2_32 and bcrypt. `torrent.h` exposes
extern-C guards for the C++ owning worker. Do not perform engine API calls from
DllMain or while holding the Windows loader lock.
