/* Local Win32/i686 adaptation, 2026-11-26. No global network configuration,
 * router mapping, background process or helper DLL. See NOTICE.md. */
#include "platform.h"
#include "posix.h"
#include <bcrypt.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

_Static_assert(sizeof(void*)==4 && sizeof(SOCKET)==4,"native Windows i686 required");
static __thread int socket_error;
static LONG winsock_started, dns_canceled;
static unsigned dns_budget=1000;
static int checked(int value) { socket_error=value==SOCKET_ERROR?WSAGetLastError():0;return value; }
void platform_log(const char *format,...) {
    char line[1024];va_list args;va_start(args,format);
    vsnprintf(line,sizeof(line),format,args);va_end(args);OutputDebugStringA(line);OutputDebugStringA("\n");
}
static wchar_t *wide_path(const char *text) {
    int size;wchar_t *out;
    if(!text || !(size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0)))return NULL;
    out=malloc((size_t)size*sizeof(*out));if(!out)return NULL;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,out,size)){free(out);return NULL;}
    return out;
}
int torrent_native_open(const char *path,int flags,int mode) {
    wchar_t *wide=wide_path(path);int result;if(!wide){errno=EINVAL;return -1;}
    result=_wopen(wide,flags|_O_BINARY|_O_NOINHERIT,mode);free(wide);return result;
}
int torrent_native_rename(const char *from,const char *to) {
    wchar_t *a=wide_path(from),*b=wide_path(to);int result=-1;
    if(a&&b)result=_wrename(a,b);else errno=EINVAL;free(a);free(b);return result;
}
int posix_stat(const char *path,struct posix_file_information *out) {
    struct _stati64 info;wchar_t *wide=wide_path(path);int result;
    if(!wide){errno=EINVAL;return -1;}result=_wstati64(wide,&info);free(wide);if(result)return result;
    memset(out,0,sizeof(*out));out->flags=(info.st_mode&_S_IFDIR)?_posix_file_is_directory:0;
    out->size_low=(unsigned long)info.st_size;out->size_high=(unsigned long)((uint64_t)info.st_size>>32);return 0;
}
int posix_seek(int fd,posix_long low,posix_long high,int whence,posix_ulong *out_low,posix_ulong *out_high) {
    int64_t at=(int64_t)(((uint64_t)(uint32_t)high<<32)|(uint32_t)low);int64_t got=_lseeki64(fd,at,whence);
    if(got<0)return -1;
    *out_low=(uint32_t)got;*out_high=(uint32_t)((uint64_t)got>>32);return 0;
}
int posix_truncate(int fd,posix_ulong low,posix_ulong high) {
    return _chsize_s(fd,((uint64_t)high<<32)|low)==0?0:-1;
}
int torrent_native_start(unsigned timeout) {
    WSADATA data;
    if(!winsock_started){if(WSAStartup(MAKEWORD(2,2),&data))return 0;winsock_started=1;}
    InterlockedExchange(&dns_canceled,0);dns_budget=timeout?timeout:1000;
    if(dns_budget<100)dns_budget=100;
    if(dns_budget>3000)dns_budget=3000;
    return 1;
}
void torrent_native_cancel_dns(void){InterlockedExchange(&dns_canceled,1);}
int posix_socket_last_error(void){return socket_error;}
int posix_socket(int family,int type,int protocol) {
    SOCKET value=WSASocketW(family,type,protocol,NULL,0,WSA_FLAG_NO_HANDLE_INHERIT);
    if(value==INVALID_SOCKET){socket_error=WSAGetLastError();return -1;}socket_error=0;return (int)value;
}
int posix_socket_close(int fd){return checked(closesocket((SOCKET)fd));}
int posix_socket_bind(int fd,const void *a,int n){return checked(bind((SOCKET)fd,a,n));}
int posix_socket_connect(int fd,const void *a,int n){return checked(connect((SOCKET)fd,a,n));}
int posix_socket_listen(int fd,int n){return checked(listen((SOCKET)fd,n));}
int posix_socket_accept(int fd,void *a,int *n){SOCKET v=accept((SOCKET)fd,a,n);if(v==INVALID_SOCKET){socket_error=WSAGetLastError();return -1;}socket_error=0;return (int)v;}
int posix_socket_send(int fd,const void *b,int n,int f){return checked(send((SOCKET)fd,b,n,f));}
int posix_socket_sendto(int fd,const void *b,int n,int f,const void *a,int an){return checked(sendto((SOCKET)fd,b,n,f,a,an));}
int posix_socket_recv(int fd,void *b,int n,int f){return checked(recv((SOCKET)fd,b,n,f));}
int posix_socket_recvfrom(int fd,void *b,int n,int f,void *a,int *an){return checked(recvfrom((SOCKET)fd,b,n,f,a,an));}
int posix_socket_set_nonblocking(int fd,int enabled){u_long v=enabled!=0;return checked(ioctlsocket((SOCKET)fd,FIONBIO,&v));}
int posix_socket_set_nodelay(int fd){BOOL yes=TRUE;return checked(setsockopt((SOCKET)fd,IPPROTO_TCP,TCP_NODELAY,(const char*)&yes,sizeof(yes)));}
int posix_socket_getsockopt(int fd,int level,int name,void *v,int *n){return checked(getsockopt((SOCKET)fd,level,name,v,n));}
int posix_socket_getsockname(int fd,void *a,int *n){return checked(getsockname((SOCKET)fd,a,n));}
static void fill(fd_set *set,const int *fds,int count) {
    int i;FD_ZERO(set);for(i=0;i<count;i++)if(fds[i]>=0 && set->fd_count<FD_SETSIZE)FD_SET((SOCKET)fds[i],set);
}
static void keep(fd_set *set,int *fds,int *count) {
    int i,out=0;for(i=0;i<*count;i++)if(fds[i]>=0&&FD_ISSET((SOCKET)fds[i],set))fds[out++]=fds[i];*count=out;
}
int posix_socket_select(int *r,int *rn,int *w,int *wn,int *e,int *en,posix_long seconds,posix_long micros,int infinite) {
    fd_set rs,ws,es;struct timeval timeout={seconds,micros};int result;
    fill(&rs,r,r?*rn:0);fill(&ws,w,w?*wn:0);fill(&es,e,e?*en:0);
    if(!rs.fd_count&&!ws.fd_count&&!es.fd_count){Sleep((DWORD)(seconds*1000+micros/1000));if(r)*rn=0;if(w)*wn=0;if(e)*en=0;return 0;}
    result=checked(select(0,r?&rs:NULL,w?&ws:NULL,e?&es:NULL,infinite?NULL:&timeout));
    if(result>=0){if(r)keep(&rs,r,rn);if(w)keep(&ws,w,wn);if(e)keep(&es,e,en);}return result;
}
void posix_random_bytes(void *buffer,posix_ulong size) {
    if(BCryptGenRandom(NULL,buffer,size,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)abort();
}

/* DNS uses the OS asynchronous resolver without a callback into this DLL.
 * Cancellation is signaled before torrent_stop takes the engine mutex. A rare
 * provider that does not finish cancellation retains its heap-owned request,
 * event, name and result pointer until completion; no stack/DLL pointer is used
 * by the OS. At most eight pending requests are allowed, no unbounded wait. */
typedef INT (WSAAPI *cancel_fn)(LPHANDLE);
typedef INT (WSAAPI *result_fn)(LPOVERLAPPED);
typedef void (WSAAPI *free_fn)(PADDRINFOEXW);
/* MinGW hides LPFN_GETADDRINFOEXW behind the Windows8 target guard. Resolve
 * dynamically so the existing Windows7 minimum target/import set is retained. */
typedef INT (WSAAPI *resolve_fn)(PCWSTR,PCWSTR,DWORD,LPGUID,
    const ADDRINFOEXW *,PADDRINFOEXW *,struct timeval *,LPOVERLAPPED,
    void (CALLBACK *)(DWORD,DWORD,LPOVERLAPPED),LPHANDLE);
struct dns_request { OVERLAPPED overlapped;HANDLE cancel;ADDRINFOEXW hints;
    PADDRINFOEXW result;wchar_t name[256];struct dns_request *next; };
static struct dns_request *pending_dns;
static resolve_fn resolve_ex;
static cancel_fn cancel_ex;static result_fn result_ex;static free_fn free_ex;
static void dns_release(struct dns_request *q) {
    if(q->result)free_ex(q->result);
    CloseHandle(q->overlapped.hEvent);free(q);
}
static int dns_reap(void) {
    struct dns_request **link=&pending_dns;int count=0;
    while(*link){struct dns_request *q=*link;if(WaitForSingleObject(q->overlapped.hEvent,0)==WAIT_OBJECT_0){*link=q->next;dns_release(q);}else{count++;link=&q->next;}}
    return count;
}
posix_ulong posix_resolve_ipv4(const char *host) {
    IN_ADDR numeric;struct dns_request *q;DWORD start;int status;unsigned long address=0;PADDRINFOEXW item;size_t len;
    if(InterlockedCompareExchange(&dns_canceled,0,0)||!host)return 0;
    if(InetPtonA(AF_INET,host,&numeric)==1)return numeric.s_addr;
    if(!strcmp(host,"localhost"))return htonl(INADDR_LOOPBACK);
    len=strlen(host);if(!len||len>253)return 0;
    if(!resolve_ex){HMODULE module=GetModuleHandleW(L"ws2_32.dll");
        resolve_ex=(resolve_fn)(void*)GetProcAddress(module,"GetAddrInfoExW");
        cancel_ex=(cancel_fn)(void*)GetProcAddress(module,"GetAddrInfoExCancel");
        result_ex=(result_fn)(void*)GetProcAddress(module,"GetAddrInfoExOverlappedResult");
        free_ex=(free_fn)(void*)GetProcAddress(module,"FreeAddrInfoExW");}
    if(!resolve_ex||!cancel_ex||!result_ex||!free_ex||dns_reap()>=8)return 0;
    q=calloc(1,sizeof(*q));if(!q)return 0;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,host,-1,q->name,256)){free(q);return 0;}
    q->hints.ai_family=AF_INET;q->hints.ai_socktype=SOCK_STREAM;
    q->overlapped.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);if(!q->overlapped.hEvent){free(q);return 0;}
    status=resolve_ex(q->name,NULL,NS_DNS,NULL,&q->hints,&q->result,NULL,&q->overlapped,NULL,&q->cancel);
    if(status==WSA_IO_PENDING){start=GetTickCount();
        do {if(WaitForSingleObject(q->overlapped.hEvent,20)==WAIT_OBJECT_0){status=result_ex(&q->overlapped);break;}}
        while(!InterlockedCompareExchange(&dns_canceled,0,0)&&GetTickCount()-start<dns_budget);
        if(status==WSA_IO_PENDING){cancel_ex(&q->cancel);if(WaitForSingleObject(q->overlapped.hEvent,100)!=WAIT_OBJECT_0){q->next=pending_dns;pending_dns=q;return 0;}status=result_ex(&q->overlapped);}
    }
    if(!status)for(item=q->result;item;item=item->ai_next)if(item->ai_family==AF_INET&&item->ai_addrlen>=sizeof(struct sockaddr_in)){address=((struct sockaddr_in*)item->ai_addr)->sin_addr.s_addr;break;}
    dns_release(q);return address;
}
void torrent_native_stop(void) {
    torrent_native_cancel_dns();if(free_ex)dns_reap();
    if(winsock_started){WSACleanup();winsock_started=0;}
}
