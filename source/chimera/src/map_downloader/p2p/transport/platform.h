/* Windows i686 adapter for the pinned FractumSeraph torrent engine.
 * Local adaptation 2026-11-26. See NOTICE.md and UPSTREAM_LICENSE.txt. */
#ifndef CHIMERA_P2P_TRANSPORT_PLATFORM_H
#define CHIMERA_P2P_TRANSPORT_PLATFORM_H
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef FD_SETSIZE
#define FD_SETSIZE 1024
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
void platform_log(const char *format, ...);
int torrent_native_start(unsigned dns_timeout_ms);
void torrent_native_cancel_dns(void);
void torrent_native_stop(void);
int torrent_native_open(const char *path, int flags, int mode);
int torrent_native_rename(const char *from, const char *to);
#endif
