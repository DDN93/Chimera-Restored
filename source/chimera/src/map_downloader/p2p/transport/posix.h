/* Minimal real Win32 boundary, only functions used by the torrent engine. */
#ifndef CHIMERA_P2P_TRANSPORT_POSIX_H
#define CHIMERA_P2P_TRANSPORT_POSIX_H
typedef long posix_long;
typedef unsigned long posix_ulong;
enum { _posix_file_is_directory=1, _posix_file_is_read_only=2 };
struct posix_file_information { posix_ulong flags,size_low,size_high;
    posix_ulong modification_seconds,modification_nanoseconds,access_seconds,
    access_nanoseconds,creation_seconds,creation_nanoseconds; };
int posix_stat(const char *,struct posix_file_information *);
int posix_seek(int,posix_long,posix_long,int,posix_ulong *,posix_ulong *);
int posix_truncate(int,posix_ulong,posix_ulong);
int posix_socket_last_error(void);
int posix_socket(int,int,int);
int posix_socket_close(int);
int posix_socket_bind(int,const void *,int);
int posix_socket_connect(int,const void *,int);
int posix_socket_listen(int,int);
int posix_socket_accept(int,void *,int *);
int posix_socket_send(int,const void *,int,int);
int posix_socket_sendto(int,const void *,int,int,const void *,int);
int posix_socket_recv(int,void *,int,int);
int posix_socket_recvfrom(int,void *,int,int,void *,int *);
int posix_socket_set_nonblocking(int,int);
int posix_socket_set_nodelay(int);
int posix_socket_getsockopt(int,int,int,void *,int *);
int posix_socket_getsockname(int,void *,int *);
int posix_socket_select(int *,int *,int *,int *,int *,int *,posix_long,posix_long,int);
void posix_random_bytes(void *,posix_ulong);
posix_ulong posix_resolve_ipv4(const char *);
#endif
