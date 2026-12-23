#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "sys.h"
#include "panel.h"

#define POINTS 72
static float cpu[POINTS], heap[POINTS];
static int samples, model, revision, temp;
static double last = -10;

void panel_sample(void) {
    if (!ui.engineering || ui.locked || ui.t-last < .25) return;
    if (ui.t-last > 1) samples = 0;
    last = ui.t;
    memmove(cpu, cpu+1, sizeof cpu - sizeof *cpu);
    memmove(heap, heap+1, sizeof heap - sizeof *heap);
    sys_sample(&model,&revision,&temp,&cpu[POINTS-1],&heap[POINTS-1]);
    if (samples < POINTS) samples++;
}

static void graph(float y, const float *data, float max, unsigned color, const char *label) {
    float w = ui.W - 72, h = ui.land ? 61 : 140;
    font_draw(FONT_MONO,18,36,y,color,label);
    y += 28;
    gfx_rect(36,y,w,h,col_hex(0x10232f));
    for (int i=1;i<4;i++) gfx_rect(36,y+h*i/4,w,1,col_hex(0x203747));
    float dx = w / POINTS;
    for (int i=POINTS-samples;i<POINTS;i++) {
        if (data[i]<0) continue;
        float bar = h*ui_clamp(data[i]/max,0,1);
        gfx_rect(36+dx*i,y+h-bar,dx-1,bar,col_alpha(color,.38f));
        gfx_rect(36+dx*i,y+h-bar,dx,2,color);
    }
}

void panel_draw(void) {
    unsigned white=col_hex(0xe5f5ff), mint=col_hex(0x63ffd2), gray=col_hex(0xa6b8ce);
    float w=ui.W, h=ui.H;
    gfx_rect_grad_v(0,0,w,h,col_hex(0x0b1c2a),col_hex(0x040910));
    if (ui.locked) {
        float y=h*.5f-112;
        font_draw(FONT_MONO,18,38,y,mint,ui_playing()?"VIBE   /   PLAYING":"VIBE   /   LOCKED");
        font_draw_fit(FONT_REGULAR,34,36,y+46,w-72,white,ui_title());
        font_draw_fit(FONT_REGULAR,23,36,y+104,w-72,gray,ui_artist());
        gfx_rect(38,y+162,w-76,4,col_hex(0x203747));
        gfx_rect(38,y+162,(w-76)*ui_progress(),4,mint);
        char a[16],b[16];
        fmt_time(ui_pos(),a); fmt_time(ui.ps.dur,b);
        font_draw(FONT_MONO,17,38,y+182,gray,a);
        font_draw_right(FONT_MONO,17,w-38,y+182,gray,b);
        font_draw_center(FONT_REGULAR,18,w/2,h-76,mint,"Tap here or press START to unlock");
        return;
    }
    char text[128], rev[16]="--", battery[24]="--", bitrate[32]="--";
    font_draw(FONT_MONO,16,36,23,mint,"WOLFSON DAC   /   VIBE 01.57");
    font_draw_right(FONT_REGULAR,18,w-36,20,gray,"Back");
    font_draw(FONT_REGULAR,30,35,50,white,"Engineering Mode");
    if (revision>=0) snprintf(rev,sizeof rev,"%04X",revision);
    if (temp>=0 && temp<12000) snprintf(battery,sizeof battery,"%.2f C",temp/100.f);
    if (ui.ps.bitrate>0) snprintf(bitrate,sizeof bitrate,"%d kbps",ui.ps.bitrate);
    const char *type=model==0x10000?"PS Vita":model==0x20000?"Vita TV":"Unknown";
    snprintf(text,sizeof text,"%s   /   Revision %s",type,rev);
    font_draw(FONT_REGULAR,18,36,103,gray,text);
    snprintf(text,sizeof text,"Battery %s    /    %s %s",battery,ui.ps.codec?ui.ps.codec:"",bitrate);
    font_draw_fit(FONT_REGULAR,18,36,133,w-72,white,text);
    if (samples && cpu[POINTS-1]>=0) snprintf(text,sizeof text,"CPU    %.1f %%",100*cpu[POINTS-1]);
    else strcpy(text,"CPU    --");
    graph(ui.land?178:210,cpu,1,mint,text);
    snprintf(text,sizeof text,"RAM    %.2f / 64 MiB   (Vibe heap)",heap[POINTS-1]);
    graph(ui.land?290:438,heap,64,col_hex(0xc5acff),text);
    gfx_rect(36,h-111,w-72,77,col_hex(0x142737));
    font_draw(FONT_REGULAR,21,54,h-101,white,"Analog Warmth");
    font_draw(FONT_REGULAR,15,54,h-68,gray,"Second harmonic  /  software DSP");
    font_draw_right(FONT_MONO,22,w-60,h-87,cfg.warmth?mint:gray,cfg.warmth?"ON":"OFF");
}
