#include "es.h"
#include "ui.h"
#include "saver.h"
#include "sys.h"
#include <math.h>
#include <stdio.h>
static const char *names[]={"Classic LED","Aurora","Prism bloom","Starflight","Liquid orbit","Neon tide","Geiss"};
int saver_delay(void) {
    static const int secs[]={0,5,10,15,30,60,120,300,600};
    return secs[cfg.saver_delay];
}
unsigned saver_key(void) {
    static const unsigned keys[]={B_BACK,B_SQUARE,B_L,B_R,B_START,B_SELECT,B_OK,0};
    return keys[cfg.saver_key];
}
void saver_start(void) {
    ui.saver=1;
    ui.scene_start=ui.t;
    ui.seeking=0;
    ui.scroll_v=0;
}
int timer_value(int i,char *b,int m) {
    if ((ui.set_mode==SET_MAIN && i==5) || (ui.set_mode==SET_SLEEP && i==0)) {
        int n=(int)ceil(fmax(0,ui.sleep_until-ui.t));
        if (n) snprintf(b,m,"%02d:%02d:%02d",n/3600,n/60%60,n%60);
        else snprintf(b,m,"%s",ui.ps.folder_sleep?"Folder end":"Off");
    } else if (ui.set_mode==SET_MAIN && i==6) snprintf(b,m,"%s",names[cfg.scene]);
    else if (ui.set_mode==SET_SLEEP) snprintf(b,m,"%s",i==11?sys_sleep_result():i==0?"Cancel":i<=2?">":"Start");
    else if (ui.set_mode==SET_DURATION || ui.set_mode==SET_CLOCK) {
        if(i==2) snprintf(b,m,"%02d:%02d",ui.hours,ui.minutes);
        else snprintf(b,m,"<  %02d  >",i?ui.minutes:ui.hours);
    } else if (ui.set_mode==SET_SAVER) {
        static const char *delay[]={"Off","5 sec","10 sec","15 sec","30 sec","1 min","2 min","5 min","10 min"};
        snprintf(b,m,"%s",i==0?">":i==1?names[cfg.scene]:i==2?delay[cfg.saver_delay]:
                 saver_key()?ui_button_name(saver_key()):"Off");
    } else return 0;
    return 1;
}

/* Stream short batches into vita2d's existing transient pool. */
typedef struct {float x,y;} Point;
#define TAU 6.283185307f
static GVert batch[768];
static int count;
static float cx,cy,r,t,bass,level;
static void flush(void) {
    if(count) gfx_tris(batch,count);
    count=0;
}
static void quad(Point a,Point b,Point c,Point d,uint32_t color) {
    if(count==768) flush();
    GVert *v=batch+count;
    v[0]=(GVert){a.x,a.y,color}; v[1]=(GVert){b.x,b.y,color};
    v[2]=(GVert){c.x,c.y,color}; v[3]=v[2]; v[4]=v[1]; v[5]=(GVert){d.x,d.y,color};
    count+=6;
}
static void box(float x,float y,float w,float h,uint32_t col) {
    quad((Point){x,y},(Point){x+w,y},(Point){x,y+h},(Point){x+w,y+h},col);
}
static void line(Point a,Point b,float width,uint32_t col) {
    float x=b.y-a.y,y=a.x-b.x,k=width*.5f/sqrtf(x*x+y*y+.0001f);
    x*=k; y*=k;
    quad((Point){a.x+x,a.y+y},(Point){a.x-x,a.y-y},
         (Point){b.x+x,b.y+y},(Point){b.x-x,b.y-y},col);
}
static void glow(Point a,Point b,float w,uint32_t col) {
    line(a,b,w*7,col_alpha(col,.065f));
    line(a,b,w*3,col_alpha(col,.22f));
    line(a,b,w,col);
}
static uint32_t hue(float a) {
    return RGB((int)(143+112*cosf(a)),(int)(143+112*cosf(a-2.0944f)),(int)(143+112*cosf(a+2.0944f)));
}
static float fract(float x) {return x-floorf(x);}
static void classic(void) {
    float dx=ui.W*.94f/64, dy=ui.H*.72f/32;
    for(int i=0;i<64;i++){
        float x=ui.W*.03f+i*dx;
        for(int j=0;j<32;j++){
            uint32_t c=j<20?col_mix(col_hex(0x04c435),col_hex(0xc8ff16),j/20.f):
                col_mix(col_hex(0xffed00),col_hex(0xff2411),(j-20)/9.f);
            box(x,ui.H*.83f-(j+1)*dy,dx-1.6f,dy-2,j<ui.spectrum[i]*32?c:col_hex(0x071109));
        }
        if(ui.caps[i]>.01f) box(x,ui.H*.83f-ui.caps[i]*dy*32-4,dx-1.6f,3,RGB(242,255,195));
    }
    Point old={0};
    for(int i=0;i<NWAVE;i++){
        Point p={ui.W*(.03f+.94f*i/(NWAVE-1)),ui.H*(.912f+.075f*ui.wave[i])};
        if(i) line(old,p,1.8f,col_hex(0x66ff5d));
        old=p;
    }
}
static void aurora(void) {
    for(int k=0;k<24;k++){
        Point old={0};
        float phase=k*.132f;
        for(int i=0;i<=128;i++){
            float u=i/128.f;
            float y=.24f*sinf(t+u*6+phase)+.12f*cosf(11*u-1.4f*t+phase*1.6f)
                +(.06f+.13f*bass)*sinf(u*4-t*.6f)+.085f*ui.wave[(i*2+k)%NWAVE];
            Point p={u*ui.W,cy+y*ui.H};
            uint32_t c=hue(3.2f+phase*.87f+u*1.4f+sinf(t*.4f));
            if(i) {
                line(old,p,9,col_alpha(c,.065f));
                line(old,p,1.4f,col_alpha(c,.76f));
            }
            old=p;
        }
    }
}
static void bloom(void) {
    for(int k=0;k<10;k++){
        Point old={0};
        for(int i=0;i<=160;i++){
            float a=TAU*i/160, b=a+t*.19f+.042f*k;
            float d=r*(.43f+.021f*k+.16f*cosf(a*6+t+k*.19f)+.07f*sinf(a*12-t*2)
                       +.23f*ui.bands[(i%160)*NBANDS/160]+.07f*ui.wave[i%160]);
            Point p={cx+d*cosf(b),cy+d*sinf(b)};
            if(i) glow(old,p,1.4f,hue(a*2+k*.19f+t*.5f));
            old=p;
        }
    }
    for(int i=24;i>0;i--) {
        float d=r*(.04f+.25f*bass)*i/24;
        gfx_circle(cx,cy,d,col_mix(RGB(255,235,154),col_hex(0x100525),sqrtf(i/24.f)));
    }
}
static void stars(void) {
    for(int i=1;i<=640;i++) {
        float u=fract(i*.75487766f+t*.17f), a=i*2.399963f+t*.16f+u*1.6f;
        float z=u*u, amp=ui.bands[i%NBANDS];
        float d=r*(.055f+z*(1.9f+.4f*bass))*(.65f+.45f*fract(i*.137f));
        float dx=cosf(a),dy=sinf(a), trail=(3+z*(12+60*amp));
        Point p={cx+dx*d,cy+dy*d}, q={p.x-dx*trail,p.y-dy*trail};
        uint32_t c=col_alpha(hue(3.6f+u*1.6f+amp*1.4f+sinf(t*.3f)),(.35f+.65f*amp)*(1-u*u*u));
        glow(q,p,.7f+2.4f*z,c);
        box(p.x-1,p.y-1,2+z,2+z,col_alpha(RGB(255,255,255),amp));
    }
}
static void orbit(void) {
    /* Rotating toroidal mesh with perspective projection and depth shading. */
    Point prev[17];
    float tilt=.9f+.5f*sinf(t*.63f),ct=cosf(tilt),st=sinf(tilt);
    float spin=t*.27f,cs=cosf(spin),sn=sinf(spin);
    for(int i=0;i<=72;i++){
        float a=TAU*i/72+t*.45f, ca=cosf(a),sa=sinf(a);
        Point last={0};
        float tube=.14f+.19f*ui.bands[(i%72)/3]+.044f*cosf(5*a+2*t);
        for(int j=0;j<=16;j++){
            float b=TAU*j/16+3*a-t, radial=.61f+tube*cosf(b);
            float x=radial*ca,y=radial*sa,z=tube*sinf(b)+.19f*sinf(3*a+t)*level;
            float v=y*ct-z*st, depth=y*st+z*ct, scale=r*2.65f/(3-depth);
            Point p={cx+scale*(x*cs-v*sn),cy+scale*(x*sn+v*cs)};
            uint32_t c=col_alpha(hue(a+depth+2*t*.3f),.61f+.38f*depth);
            if(i) glow(prev[j],p,1.3f+depth*.65f,c);
            if(j) line(last,p,1.4f,c);
            last=prev[j]=p;
        }
    }
}
static float history[32][64],elapsed;
static int head;
void saver_sample(void) {
    elapsed+=ui.dt;
    if(elapsed>=.045f) {
        elapsed=fmodf(elapsed,.045f);
        head=(head+1)%32;
        for(int i=0;i<64;i++) history[head][i]=ui.spectrum[i];
    }
}
static void tide(void) {
    Point prev[64];
    for(int j=0;j<32;j++){
        float z=(j+elapsed/.045f)/32, w=ui.W*(.42f+.84f*z);
        Point last={0};
        for(int i=0;i<64;i++) {
            float u=i/63.f, h=history[(head+j+1)%32][i];
            float y=.28f+.77f*z*z-(.24f+.23f*z)*h+.06f*cosf(u*8+z*4+t);
            Point p={cx+(u-.5f)*w,ui.H*y};
            uint32_t c=col_mix(col_hex(0x9a36ff),col_hex(0x13fffe),z);
            if(j && i%2==0) line(prev[i],p,1,col_alpha(c,.28f));
            if(i) {
                line(last,p,5,col_alpha(c,.1f));
                line(last,p,1.5f,col_mix(c,RGB(255,255,255),h*h*.75f));
            }
            prev[i]=last=p;
        }
    }
}
/* Retain a short history of the scope and rotate successive traces.
 * One complex multiply advances each point on the ring. */
static void geiss(void){
    static float wave[10][96];
    static int head;
    static double tick;
    int layers=es_param(0), petals=es_param(1);
    if(ui.t-tick>=.032||ui.t<tick){
        tick=ui.t;head=(head+1)%10;
        for(int i=0;i<96;i++)wave[head][i]=ui.wave[i*NWAVE/96];
    }
    float twist=.16f*sinf(t*.61f),mix=.5f+.5f*cosf(.37f*t);
    float step=TAU*petals/96,cs=cosf(step),sn=sinf(step);
    gfx_rect(0,0,ui.W,ui.H,es_tint(0));
    for(int j=layers-1;j>=0;j--){
        float a=t*.22f+j*twist,x=cosf(a),y=sinf(a);
        float b=t*1.4f-j*.25f,q=cosf(b),w=sinf(b);
        float rad=.47f+.25f*bass+j*.005f*es_param(2);
        uint32_t color=col_mix(es_tint(1+j%2),es_tint(3+j%2),mix);
        Point prev={0};
        for(int i=0;i<=96;i++){
            float z=rad+.12f*q+.01f*es_param(3)*wave[(head+10-j)%10][i%96];
            Point p={cx+x*r*z*(1+.48f*mix),cy+y*r*z};
            if(i){
                if(j)line(prev,p,2+j*.45f,col_alpha(color,.48f*(layers-j)/layers));
                else glow(prev,p,2+level*2,color);
            }
            prev=p;
            float u=x*.99785892f-y*.06540313f;
            y=y*.99785892f+x*.06540313f;x=u;
            u=q*cs-w*sn;w=w*cs+q*sn;q=u;
        }
    }
}
void saver_draw(void) {
    static float phase;
    level=(ui.lvl_l+ui.lvl_r)*.5f;
    bass=(ui.bands[1]+ui.bands[2]+ui.bands[3])/3;
    phase+=ui.dt*(.55f+level*.9f+bass*.55f);
    t=phase;
    cx=ui.W*.5f; cy=ui.H*.5f; r=fminf(cx,cy)*.97f;
    gfx_rect_grad_v(0,0,ui.W,ui.H,col_hex(0x010207),col_hex(cfg.scene?0x0d0620:0));
    static void (*const draw[])(void)={classic,aurora,bloom,stars,orbit,tide,geiss};
    draw[cfg.scene]();
    flush();
    float age=ui.t-ui.scene_start;
    if(age<2.5f) {
        float alpha=ui_clamp(2.5f-age,0,1);
        font_draw_center(FONT_MONO,18,cx,12,col_alpha(RGB(235,245,255),alpha),names[cfg.scene]);
        font_draw_center(FONT_REGULAR,15,cx,ui.H-27,col_alpha(RGB(214,221,253),alpha),"Left / Right    Change view       Back    Exit");
    }
}
