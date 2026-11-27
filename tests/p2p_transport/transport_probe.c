/* Native transport-only loopback harness. Synthetic input only, never Halo. */
#include "platform.h"
#include "torrent.h"
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv) {
    struct torrent_settings settings={0};char error[256]={0},marker[1200];
    unsigned long started,complete_at=0;int handle,seed,announced=0;
    if(argc!=8){fprintf(stderr,"mode path name size infohash peer_port max_ms\n");return 2;}
    seed=!strcmp(argv[1],"seed");settings.allow_upload=seed||!strcmp(argv[1],"get_global_upload");
    settings.loopback_only=1;settings.maximum_peers=8;settings.dns_timeout_ms=100;
    if(!torrent_start(&settings,error,sizeof(error))){fprintf(stderr,"start %s\n",error);return 3;}
    printf("PORT %d\n",torrent_port());fflush(stdout);
    handle=torrent_add(argv[5],argv[3],strtoull(argv[4],NULL,10),262144,argv[2],seed,error,sizeof(error));
    if(handle<0){fprintf(stderr,"add %s\n",error);torrent_stop();return 4;}
    if(!seed&&atoi(argv[6])>0)torrent_add_peer(handle,htonl(INADDR_LOOPBACK),htons((unsigned short)atoi(argv[6])));
    snprintf(marker,sizeof(marker),"%s.stop",argv[2]);started=GetTickCount();
    while(GetTickCount()-started<(unsigned long)strtoul(argv[7],NULL,10)) {
        struct torrent_status status;FILE *stop;
        if(!torrent_status_get(handle,&status)){torrent_stop();return 5;}
        if(status.state==_torrent_state_failed){fprintf(stderr,"failed %s\n",status.detail);torrent_stop();return 6;}
        if(status.state==_torrent_state_seeding&&!announced){printf("%s uploaded=%llu bytes=%llu\n",seed?"READY":"COMPLETE",status.uploaded_bytes,status.have_bytes);fflush(stdout);announced=1;complete_at=GetTickCount();}
        if(!seed&&status.uploaded_bytes){fprintf(stderr,"POLICY VIOLATION uploaded=%llu\n",status.uploaded_bytes);torrent_stop();return 7;}
        stop=fopen(marker,"rb");if(stop){fclose(stop);break;}
        if(!seed&&complete_at&&GetTickCount()-complete_at>15000)break;
        Sleep(20);
    }
    {unsigned long before=GetTickCount();torrent_stop();printf("STOP_MS %lu\n",GetTickCount()-before);fflush(stdout);}
    return announced?0:8;
}
