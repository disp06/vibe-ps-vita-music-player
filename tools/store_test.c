#define ES_TEST
#include "../src/es.c"
#include <assert.h>
UI ui;
Config cfg;
void app_toast(const char *msg){puts(msg);}
static void download(int id){
    char p[64]="catalog.txt";if(id>=0)sprintf(p,"%d.vbe",id);
    FILE *f=fopen(p,"rb");assert(f);used=fread(bytes,1,CAP,f);fclose(f);
    assert(load(id,1));
}
int main(void){
    es_init();download(-1);
    assert(es_rows(SET_SKINS)==6&&es_rows(SET_VIZ)==1);
    for(int i=0;i<7;i++){printf("Installing %s\n",es_name(i));download(i);}
    assert(es_scenes()==7&&es_skin(3,1)==4&&es_skin(9,1)==0);
    memset(packs,0,sizeof packs);memset(catalog,0,sizeof catalog);es_init();
    for(int i=0;i<7;i++)assert(packs[i].version==catalog[i].version);
    ui.set_mode=SET_SKINS;assert(es_action(0)==SET_ITEM);ui.set_mode=SET_ITEM;
    packs[0].version=99;assert(es_rows(SET_ITEM)==2);download(0);
    assert(es_rows(SET_ITEM)==1);
    bytes[0]='Z';assert(!load(0,1)&&packs[0].version==100);
    cfg.skin=4;assert(es_action(0)==-1&&cfg.skin==0&&es_skin(3,1)==5);
    ui.set_mode=SET_VIZ;assert(es_action(0)==SET_ITEM);ui.set_mode=SET_ITEM;
    cfg.scene=6;assert(es_action(0)==-1&&cfg.scene==0&&es_scenes()==6);
    es_init();assert(!packs[0].version&&!packs[6].version);
    puts("Store test passed");
}
