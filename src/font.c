/* Indexed by face and Unicode codepoint. Metrics are in 1/1024 em. */
#include "font.h"
#include "shape.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MAXTEXT 512
typedef struct {uint32_t key,offset;uint16_t count,advance;} Glyph;
typedef struct {int16_t x,y;} Point;
#include "font_mesh.h"
static Point *scripts;
static GVert batch[768];
static int used;
static unsigned vertices,letters,frames;
static void flush(void){
    if(used)gfx_tris(batch,used);
    vertices+=used;
    used=0;
}
int font_init(const char *dir){
    char path[256];
    snprintf(path,sizeof path,"%s/scripts.bin",dir);
    FILE *file=fopen(path,"rb");
    if(file){
        scripts=malloc(EXTRA_COUNT*sizeof(Point));
        if(scripts && fread(scripts,sizeof(Point),EXTRA_COUNT,file)!=EXTRA_COUNT){
            free(scripts);scripts=NULL;
        }
        fclose(file);
    }
    return 0;
}
void font_frame_begin(void){
#ifdef __vita__
    if(++frames==30){
        FILE *log=fopen("ux0:data/Vibe/font-status.txt","w");
        if(log){
            fprintf(log,"01.57 vector scripts=%d previous frame glyphs=%u vertices=%u\n",scripts!=NULL,letters,vertices);
            fclose(log);
        }
    }
#endif
    letters=vertices=0;
}
void font_fini(void){free(scripts);scripts=NULL;}
static const Glyph *find(int face,unsigned cp){
    if(face>=FONT_CJK&&!scripts)return NULL;
    unsigned key=face*0x110000u+cp;
    int a=0,b=sizeof glyphs/sizeof glyphs[0];
    while(a<b){
        int m=(a+b)/2;
        if(glyphs[m].key==key)return glyphs+m;
        if(glyphs[m].key<key)a=m+1;else b=m;
    }
    return NULL;
}
static const Glyph *lookup(int f,unsigned cp){
    const Glyph *g=find(f,cp);
    if(!g&&f!=FONT_REGULAR)g=find(FONT_REGULAR,cp);
    if(!g&&cp>=128){
        int script=(cp>=0x900&&cp<0x980)||cp==0x200c||cp==0x200d?FONT_DEVA:
            (cp>=0x600&&cp<0x800)||(cp>=0xfb50&&cp<0xff00)?FONT_ARAB:FONT_CJK;
        g=find(script,cp);
    }
    if(!g && (cp==0x200c||cp==0x200d))return NULL;
    return g?g:find(FONT_REGULAR,'?');
}
float font_ascent(int f,float px){return ascents[f]*px/1024.f;}
static int gradient;
static float gx,gw;
static uint32_t colors[3];
static float run_cp(int f,float px,float x,float y,uint32_t c,const uint32_t *cps,int n,float tr,int draw){
    float scale=px/1024.f,base=roundf(y+font_ascent(f,px)),pen=x;
    for(int i=0;i<n;i++){
        const Glyph *g=lookup(f,cps[i]);
        if(!g)continue;
        if(draw && (c>>24) && g->count && pen+2*px>=0 && pen<gfx_w()+px && base+px>=0 && base-2*px<gfx_h()){
            const Point *v=(g->key>=FONT_CJK*0x110000u?scripts:latin)+g->offset;
            letters++;
            for(int j=0;j<g->count;j++){
                if(used==768)flush();
                float X=pen+v[j].x*scale,Y=base+v[j].y*scale;
                if(gradient){
                    float t=fmaxf(0,fminf(1,(X-gx)/gw));
                    c=t<.5f?col_mix(colors[0],colors[1],t*2):col_mix(colors[1],colors[2],t*2-1);
                }
                batch[used++]=(GVert){X,Y,c};
            }
        }
        pen+=g->advance*scale+tr;
    }
    if(draw)flush();
    return pen-x;
}
void font_gradient(int f,float px,float x,float y,const char *s,uint32_t a,uint32_t b,uint32_t c){
    gradient=1;gx=x;gw=fmaxf(1,font_width(f,px,s));colors[0]=a;colors[1]=b;colors[2]=c;
    font_draw(f,px,x,y,a,s);gradient=0;
}
int utf8_next(const char **ps) {
    const unsigned char *s = (const unsigned char *)*ps;
    int c = *s;
    if (!c) return 0;
    int n = 1;
    if (c >= 0xF0 && s[1] && s[2] && s[3]) { c = ((c & 7) << 18) | ((s[1] & 63) << 12) | ((s[2] & 63) << 6) | (s[3] & 63); n = 4; }
    else if (c >= 0xE0 && s[1] && s[2]) { c = ((c & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63); n = 3; }
    else if (c >= 0xC0 && s[1]) { c = ((c & 31) << 6) | (s[1] & 63); n = 2; }
    else if (c >= 0x80) c = '?';
    *ps += n;
    return c;
}

float font_draw_ex(int f, float px, float x, float y, uint32_t c, const char *s, float tr) {
    uint32_t cps[MAXTEXT];
    int n = shape_text(s, cps, MAXTEXT);
    return run_cp(f, px, x, y, c, cps, n, tr, 1);
}
float font_draw(int f, float px, float x, float y, uint32_t c, const char *s) { return font_draw_ex(f, px, x, y, c, s, 0); }

float font_width_ex(int f, float px, const char *s, float tr) {
    uint32_t cps[MAXTEXT];
    int n = shape_text(s, cps, MAXTEXT);
    return run_cp(f, px, 0, 0, 0, cps, n, tr, 0);
}
float font_width(int f, float px, const char *s) { return font_width_ex(f, px, s, 0); }

float font_draw_right(int f, float px, float xr, float y, uint32_t c, const char *s) { float w = font_width(f, px, s); font_draw(f, px, xr - w, y, c, s); return w; }
float font_draw_center(int f, float px, float xc, float y, uint32_t c, const char *s) { float w = font_width(f, px, s); font_draw(f, px, xc - w / 2, y, c, s); return w; }

float font_draw_fit_ex(int f, float px, float x, float y, float maxw, uint32_t c, const char *s, float tr) {
    uint32_t cps[MAXTEXT];
    int n = shape_text(s, cps, MAXTEXT);
    if (run_cp(f, px, 0, 0, 0, cps, n, tr, 0) <= maxw) return run_cp(f, px, x, y, c, cps, n, tr, 1);
    uint32_t ell[3] = {'.', '.', '.'};
    float ew = run_cp(f, px, 0, 0, 0, ell, 3, tr, 0);

    float pen = 0;
    int keep = 0;
    for (int i = 0; i < n; i++) {
        const Glyph *g=lookup(f,cps[i]);
        float adv = g ? g->advance * (px/1024.f) + tr : 0;
        if (pen + adv + ew > maxw) break;
        pen += adv;
        keep = i + 1;
    }
    while (keep > 0 && cps[keep - 1] == ' ') keep--;
    uint32_t out[MAXTEXT+3];
    memcpy(out, cps, (size_t)keep * sizeof *out);
    memcpy(out + keep, ell, sizeof ell);
    return run_cp(f, px, x, y, c, out, keep + 3, tr, 1);
}
float font_draw_fit(int f, float px, float x, float y, float maxw, uint32_t c, const char *s) { return font_draw_fit_ex(f, px, x, y, maxw, c, s, 0); }

