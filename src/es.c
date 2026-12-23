#include <sys/stat.h>
#include "ui.h"
#include "app.h"
#include "es.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef ES_TEST
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#define ROOT "ux0:data/Vibe/extensions"
#else
#include <sys/stat.h>
#define ROOT "testdata"
#endif
#define MAX 24
#define CAP 8192
#define VIS 6
typedef struct {int version;char sha[65],name[32];} StoreEntry;
typedef struct {char op;unsigned color;int x,y,w,h;} Mark;
typedef struct {int version,n; unsigned palette[5]; Mark marks[160];} Pack;
static StoreEntry catalog[MAX];
static Pack packs[MAX];
static char bytes[CAP+1];
static int job=-2,selected,online;
static size_t used;
static const char *status="Update repo";
static int parse_catalog(char *s,StoreEntry *out){
    int n=0,id;
    for(char *p=strtok(s,"\n");p;p=strtok(NULL,"\n")){
        StoreEntry e={0}; int end=0;
        if(sscanf(p,"%2d %6d %64[0-9a-f] %31[a-zA-Z0-9 _-]%n",&id,&e.version,e.sha,e.name,&end)!=4 ||
           p[end] || id<0 || id>=MAX || out[id].version || e.version<=0 || strlen(e.sha)!=64)return 0;
        if(e.name[0]>='a'&&e.name[0]<='z')e.name[0]-='a'-'A';
        out[id]=e;n++;
    }
    return n>0;
}
static int parse_pack(char *s,int id,Pack *out){
    int key;unsigned *c=out->palette;
    char *p=strtok(s,"\n");
    if(!p||sscanf(p,"V1 %2d %6d %6x %6x %6x %6x %6x",&key,&out->version,c,c+1,c+2,c+3,c+4)!=7||
       key!=id||out->version<=0)return 0;
    while((p=strtok(NULL,"\n"))){
        if(out->n>=160)return 0;
        Mark *a=&out->marks[out->n++];
        if(id==VIS){
            if(sscanf(p,"G %3d %3d %3d %3d",&a->x,&a->y,&a->w,&a->h)!=4||
              a->x<1||a->x>10||a->y<1||a->y>12||a->w<1||a->w>32||a->h<1||a->h>60)return 0;
        }else if(sscanf(p,"%c %6x %4d %4d %4d %4d",&a->op,&a->color,&a->x,&a->y,&a->w,&a->h)!=6||
                 !strchr("RDLT",a->op)||a->x<0||a->y<0||a->w<0||a->h<0||
                 a->x>320||a->y>320||a->w>320||a->h>320)return 0;
    }
    return out->n>0;
}
static void path(int i,char *p){
    if(i<0)strcpy(p,ROOT "/catalog.txt");
    else sprintf(p,ROOT "/%d.vbe",i);
}
static int load(int id,int save){
    char file[128],bak[144],tmp[144];
    path(id,file);sprintf(bak,"%s.bak",file);sprintf(tmp,"%s.tmp",file);
    if(!save){
        FILE *f=fopen(file,"rb");
        if(!f){rename(bak,file);f=fopen(file,"rb");}
        if(!f)return 0;
        used=fread(bytes,1,CAP+1,f);fclose(f);
    }
    if(!used||used>CAP||memchr(bytes,0,used))return 0;
    bytes[used]=0;
    static char copy[CAP+1];static StoreEntry list[MAX];static Pack pack;
    memcpy(copy,bytes,used+1);
    if(id<0){
        memset(list,0,sizeof list);
        if(!parse_catalog(copy,list))return 0;
    }else{
        memset(&pack,0,sizeof pack);
        if(!parse_pack(copy,id,&pack)||(save&&pack.version!=catalog[id].version))return 0;
    }
    if(save){
        FILE *f=fopen(tmp,"wb");if(!f)return 0;
        int ok=fwrite(bytes,1,used,f)==used;
        if(fclose(f)||!ok){remove(tmp);return 0;}
        remove(bak);rename(file,bak);
        if(rename(tmp,file)){rename(bak,file);return 0;}
        remove(bak);
    }
    if(id<0)memcpy(catalog,list,sizeof list);
    else packs[id]=pack;
    return 1;
}
#ifndef ES_TEST
static int thread=-1;
static size_t receive(char *ptr,size_t a,size_t b,void *ctx){
    if(!a||b>(CAP-used)/a)return 0;
    memcpy(bytes+used,ptr,a*b);used+=a*b;return a*b;
}
static int net_ready,ctl_ready;
static void *pool;
static int connected(void){
    if(!net_ready){
        sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
        if(!pool)pool=malloc(256*1024);
        SceNetInitParam param={pool,256*1024,0};
        if(!pool||sceNetInit(&param)<0)return 0;
        net_ready=1;
    }
    if(!ctl_ready)ctl_ready=sceNetCtlInit()>=0;
    int state=0;
    return ctl_ready&&sceNetCtlInetGetState(&state)>=0&&state==SCE_NETCTL_STATE_CONNECTED;
}
static int worker(SceSize size,void *arg){
    char url[180],file[128];path(job,file);
    sprintf(url,"https://raw.githubusercontent.com/disp06/vibe_extensions/main/%s",strrchr(file,'/')+1);
    if(curl_global_init(CURL_GLOBAL_DEFAULT))return -1;
    CURL *c=curl_easy_init();int result=-1;
    if(c){
        curl_easy_setopt(c,CURLOPT_URL,url);
        curl_easy_setopt(c,CURLOPT_CAINFO,"app0:assets/roots.pem");
        curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,8L);
        curl_easy_setopt(c,CURLOPT_TIMEOUT,18L);
        curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
        curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
        curl_easy_setopt(c,CURLOPT_FAILONERROR,1L);
        CURLcode code=curl_easy_perform(c);
        long http=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&http);
        if(code==CURLE_OK&&http==200)result=1;
        else if(code==CURLE_COULDNT_RESOLVE_HOST||code==CURLE_COULDNT_CONNECT||code==CURLE_OPERATION_TIMEDOUT)result=-2;
        curl_easy_cleanup(c);
    }
    curl_global_cleanup();
    if(result==1&&job>=0){
        unsigned char hash[32];char hex[65];
        if(mbedtls_sha256((unsigned char*)bytes,used,hash,0))return -3;
        for(int i=0;i<32;i++)sprintf(hex+i*2,"%02x",hash[i]);
        if(strcmp(hex,catalog[job].sha))return -3;
    }
    return result;
}
static void start(int id){
    if(job!=-2)return;
    online=connected();
    if(!online){status="We have no internet connection";app_toast("We have no internet connection");return;}
    job=id;used=0;
    thread=sceKernelCreateThread("VibeStore",worker,0x10000100,256*1024,0,0,NULL);
    if(thread<0||sceKernelStartThread(thread,0,NULL)<0){
        if(thread>=0)sceKernelDeleteThread(thread);
        job=-2;app_toast("Cannot start download");return;
    }
    status="Downloading...";
}
int es_poll(int wait){
    int result=0;SceUInt timeout=0;
    if(job==-2||sceKernelWaitThreadEnd(thread,&result,wait?NULL:&timeout)<0)return 0;
    sceKernelDeleteThread(thread);
    int id=job;job=-2;
    online=result!=-2&&connected();
    status=!online?"We have no internet connection":result==-3?"Checksum failed":result!=1?"Download failed":
        !load(id,1)?"Invalid data or write error":id<0?"Catalog updated":"Installed";
    app_toast(status);return 1;
}
void es_close(void){
    es_poll(1);
    if(ctl_ready)sceNetCtlTerm();
    if(net_ready)sceNetTerm();
    free(pool);
}
#else
int es_poll(int wait){return 0;}
void es_close(void){}
static int connected(void){return 0;}
static void start(int id){}
#endif
void es_init(void){
    mkdir(ROOT,0777);
    load(-1,0);
    for(int i=0;i<MAX;i++)load(i,0);
    cfg.skin=es_skin(cfg.skin,0);
    if(cfg.scene>=es_scenes())cfg.scene=0;
}
int es_skin(int current,int d){
    for(int j=0;j<MAX+4;j++){
        current=(current+d+MAX+4)%(MAX+4);
        if(current<4||(current-4!=VIS&&packs[current-4].version))return current;
        if(!d)return 0;
    }
    return 0;
}
int es_scenes(void){return 6+!!packs[VIS].version;}
const char *es_name(int id){return *catalog[id].name?catalog[id].name:"Local extension";}
static int item(int mode,int row){
    for(int i=0;i<MAX;i++)if((i==VIS)==(mode==SET_VIZ)&&(catalog[i].version||packs[i].version)&&row--==0)return i;
    return -1;
}
int es_rows(int mode){
    if(mode==SET_ES)return 3;
    if(mode==SET_CATS)return 2;
    if(mode==SET_ITEM)return packs[selected].version&&catalog[selected].version>packs[selected].version?2:1;
    int n=0;while(item(mode,n)>=0)n++;
    return n?n:1;
}
const char *es_label(int i){
    switch(ui.set_mode){
    case SET_ES:return i==0?"Update repo":i==1?"Add/Del extensions":online?status:"We have no internet connection";
    case SET_CATS:return i?"Visualizations":"Skins";
    case SET_ITEM:return i?"Uninstall":!packs[selected].version?"Install":catalog[selected].version>packs[selected].version?"Update":"Uninstall";
    default:{int id=item(ui.set_mode,i);return id<0?"Update repo first":es_name(id);}
    }
}
void es_value(int i,char *b,int m){
    int mode=ui.set_mode;
    if(mode==SET_ES||mode==SET_CATS){snprintf(b,m,"%s",i==2?"":!i&&mode==SET_ES&&job!=-2?"Busy":">");return;}
    int id=mode==SET_ITEM?selected:item(mode,i);*b=0;if(id<0)return;
    int local=packs[id].version,v=catalog[id].version;
    if(mode==SET_ITEM)snprintf(b,m,"%s",job!=-2?"Downloading...":es_name(id));
    else if(local&&v>local)snprintf(b,m,"v%d.%02d > v%d.%02d",local/100,local%100,v/100,v%100);
    else{if(local)v=local;snprintf(b,m,"%s v%d.%02d",local?"Installed":"Not installed",v/100,v%100);}
}
int es_action(int i){
    if(ui.set_mode==SET_MAIN){
        online=connected();if(!online)app_toast("We have no internet connection");
        else if(!catalog[0].version)start(-1);
        return SET_ES;
    }
    if(ui.set_mode==SET_ES){if(!i)start(-1);return i==1?SET_CATS:0;}
    if(ui.set_mode==SET_CATS)return i?SET_VIZ:SET_SKINS;
    if(job!=-2)return 0;
    if(ui.set_mode!=SET_ITEM){
        int id=item(ui.set_mode,i);if(id<0){start(-1);return 0;}
        selected=id;return SET_ITEM;
    }
    int id=selected;
    if(!i&&catalog[id].version>packs[id].version){start(id);return 0;}
    if(!packs[id].version)return 0;
    char file[128];path(id,file);
    if(remove(file)){app_toast("Uninstall failed");return 0;}
    packs[id].version=0;
    if(cfg.skin==4+id)cfg.skin=0;
    if(id==VIS&&cfg.scene==6)cfg.scene=0;
    app_toast("Uninstalled");return -1;
}
int es_parent(void){return selected==VIS?SET_VIZ:SET_SKINS;}
uint32_t es_color(int k){return col_hex(packs[cfg.skin-4].palette[k]);}
int es_param(int k){
    Mark *a=packs[VIS].marks;return k==0?a->x:k==1?a->y:k==2?a->w:a->h;
}
uint32_t es_tint(int k){return col_hex(packs[VIS].palette[k]);}
void es_art(float x,float y,float s,float alpha){
    Pack *p=&packs[cfg.skin-4];float u=s/320;
    for(int j=0;j<p->n;j++){
        Mark a=p->marks[j];float X=x+a.x*u,Y=y+a.y*u;
        uint32_t c=col_alpha(col_hex(a.color),alpha);
        switch(a.op){
        case 'R':gfx_rect(X,Y,a.w*u,a.h*u,c);break;
        case 'D':gfx_circle(X,Y,a.w*u,c);break;
        case 'L':gfx_line(X,Y,x+a.w*u,y+a.h*u,4*u,c);break;
        case 'T':{int v=(int)ui_pos();char b[24];snprintf(b,sizeof b,"%02d:%02d",v/60,v%60);
            if(s>=100)font_draw_center(FONT_MONO,a.w*u,X,Y,c,b);
            break;}
        }
    }
}
