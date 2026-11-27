# Distribution and source availability

Chimera Restored is derived from Chimera r1326. Keep the [GPL version 3
license](../LICENSE), original copyright notices and [component notices](../licenses)
with any corresponding source. The imported FractumSeraph/OpenCE torrent
transport retains its [AGPL version 3 license](../source/chimera/src/map_downloader/p2p/transport/UPSTREAM_LICENSE.txt).
Its [provenance and modification notice](../source/chimera/src/map_downloader/p2p/transport/NOTICE.md)
records the source revision and adapter changes. The AGPL/GPL combination uses
section 13 of the respective licenses. The dependency sources and retained
notices travel with this source snapshot.

This edition of the repository distributes source code. For a binary release,
identify the exact source revision and make the corresponding source of that
binary available with build scripts and required source materials. Review the
AGPL section 13 offer for users interacting with the modified transport over
the network. A URL in this document alone is insufficient to demonstrate that
the running program offers source to those users.

The build can use separate audio inputs and game resources. The
[local build input manifest](../local-build-inputs.json) identifies the inputs
omitted here. Their existing terms govern any use or redistribution. The
recorded DLL incorporates those inputs. Treat the reference hash as provenance
for a locally built artifact pending a distribution review of the embedded
resources and the source offer.

The live collections feed and its public verification key are distribution
inputs. Its private signing key, game installs, personal profiles and private
test captures belong in separate local backup storage.
