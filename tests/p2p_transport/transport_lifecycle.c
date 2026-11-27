/* Real Win32 transport lifecycle/ownership checks, loopback only. */
#include "platform.h"
#include "torrent.h"
#include <string.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL line%d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void) {
    WSADATA external;DWORD handles_before,handles_after,max_stop=0;int index;
    struct torrent_settings settings={0};char error[128];
    settings.loopback_only=1;settings.trackers="";settings.web_seeds="";
    CHECK(WSAStartup(MAKEWORD(2,2),&external)==0);
    CHECK(torrent_start(&settings,error,sizeof(error)));torrent_stop();
    CHECK(GetProcessHandleCount(GetCurrentProcess(),&handles_before));
    for(index=0;index<10;index++) {
        SOCKET peer,after;struct sockaddr_in address={0};int timeout=300,received;char byte;
        DWORD before,elapsed;
        CHECK(torrent_start(&settings,error,sizeof(error)));
        CHECK(torrent_add("0000000000000000000000000000000000000000","synthetic.bin",1,262144,
            "consent-denied-never-created.bin",1,error,sizeof(error))<0);
        CHECK(strstr(error,"opt-in")!=NULL);
        peer=socket(AF_INET,SOCK_STREAM,0);CHECK(peer!=INVALID_SOCKET);
        address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons((unsigned short)torrent_port());
        CHECK(connect(peer,(struct sockaddr*)&address,sizeof(address))==0);
        /* Leave the incoming handshake incomplete: Stop must close this
           session-owned socket too, despite no torrent owning it yet. */
        Sleep(25);before=GetTickCount();torrent_stop();elapsed=GetTickCount()-before;
        if(elapsed>max_stop)max_stop=elapsed;
        CHECK(elapsed<1000);
        CHECK(setsockopt(peer,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout))==0);
        received=recv(peer,&byte,1,0);CHECK(received==0 || (received==SOCKET_ERROR&&WSAGetLastError()==WSAECONNRESET));
        closesocket(peer);
        /* The client's pre-existing WSA reference must survive engine Stop. */
        after=socket(AF_INET,SOCK_DGRAM,0);CHECK(after!=INVALID_SOCKET);closesocket(after);
    }
    CHECK(GetProcessHandleCount(GetCurrentProcess(),&handles_after));
    CHECK(handles_after<=handles_before+2);
    CHECK(WSACleanup()==0);
    {SOCKET uninitialized=socket(AF_INET,SOCK_STREAM,0);CHECK(uninitialized==INVALID_SOCKET&&WSAGetLastError()==WSANOTINITIALISED);}
    printf("PASS10start/stop; seed opt-in denied; pending inbound closed; external WSA preserved; max_stop_ms=%lu; handles_delta=%ld\n",max_stop,(long)handles_after-(long)handles_before);
    return 0;
}
