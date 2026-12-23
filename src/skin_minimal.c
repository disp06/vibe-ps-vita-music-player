#include "es.h"
/* Optional style: clean minimal player. Flat, quiet, big artwork, one accent. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "i18n.h"
#include "sys.h"
#include "ui.h"

static const uint32_t k_acc[6] = {0x8BC34A, 0xE91E63, 0x29B6F6, 0xFF9800, 0x5C6BC0, 0xF44336};
static float g_alpha = 1, g_oy;
static float g_tab_x, g_tab_w;

static uint32_t A(uint32_t c) { return col_alpha(c, g_alpha); }
static uint32_t BG(void) { if(cfg.skin>=4&&!cfg.tape)return es_color(0); if (cfg.tape) return col_hex(0x102c51); if (cfg.skin == SKIN_XENO) return col_hex(0x050b18); return cfg.dark ? RGB(0, 0, 0) : col_hex(0xF5F5F3); }
static uint32_t FG(void) { if(cfg.skin>=4&&!cfg.tape)return es_color(1); if (cfg.tape) return col_hex(0xf1f3ea); if (cfg.skin == SKIN_XENO) return col_hex(0xdcfff8); return cfg.dark ? col_hex(0xF2F2F2) : col_hex(0x161616); }
static uint32_t SUB(void) { if(cfg.skin>=4&&!cfg.tape)return es_color(2); if (cfg.tape) return col_hex(0xb4cbe0); if (cfg.skin == SKIN_XENO) return col_hex(0x99baba); return cfg.dark ? col_hex(0x8A8A8A) : col_hex(0x7A7A7A); }
static uint32_t LINE(void) { if(cfg.skin>=4&&!cfg.tape)return es_color(3); if (cfg.tape) return col_hex(0x52759a); if (cfg.skin == SKIN_XENO) return col_hex(0x234249); return cfg.dark ? col_hex(0x262626) : col_hex(0xDDDDDA); }
static uint32_t ACC(void) { if(cfg.skin>=4&&!cfg.tape)return es_color(4); if (cfg.tape) return col_hex(0xff6724); if (cfg.skin == SKIN_XENO) return col_hex(0x18b895); return col_hex(k_acc[cfg.accent % 6]); }

static void pill(float x, float y, float w, float h, uint32_t c) {
    float r = h / 2;
    gfx_rect(x + r, y, w - 2 * r, h, c);
    gfx_circle(x + r, y + r, r, c);
    gfx_circle(x + w - r, y + r, r, c);
}

static uint32_t ink(unsigned c) { return A(col_hex(c)); }

static void cassette(float x, float y, float s) {
    float u = s / 330;
    uint32_t steel = ink(0xdce1df), black = ink(0x101921), orange = ink(0xff6724);
    gfx_rect_grad_v(x,y,s,s,steel,ink(0x798993));
    gfx_rect_grad_v(x+4*u,y+4*u,296*u,322*u,ink(0x2566af),ink(0x093375));
    gfx_rect(x+15*u,y+16*u,271*u,43*u,steel);
    font_draw(FONT_REGULAR,22*u,x+24*u,y+22*u,black,"WALKMAN");
    font_draw(FONT_MONO,15*u,x+199*u,y+29*u,black,"TPS-L2");
    gfx_rect(x+15*u,y+74*u,271*u,165*u,black);
    gfx_rect(x+21*u,y+80*u,259*u,153*u,ink(0x454947));
    gfx_rect(x+21*u,y+80*u,259*u,19*u,ink(0xe4d8bc));
    gfx_rect(x+21*u,y+215*u,259*u,6*u,orange);
    float p = ui_progress();
    for (int j=0;j<2;j++) {
        float cx=x+(91+119*j)*u, cy=y+157*u;
        float r=sqrtf(24*24+2250*(j?p:1-p));
        /* Integrate inverse spool radius over elapsed track time. */
        float angle = -110*ui_pos()/(r+(j?24:sqrtf(2826)));
        gfx_circle(cx,cy,r*u,ink(0x251d1a));
        gfx_circle(cx,cy,23*u,steel);
        gfx_circle(cx,cy,16*u,black);
        for (int k=0;k<6;k++) {
            float a=angle+k*1.047198f;
            gfx_circle(cx+15*u*cosf(a),cy+15*u*sinf(a),3.7f*u,steel);
        }
        gfx_line(cx,cy+23*u,x+(28+j*245)*u,y+209*u,1,black);
    }
    for (int i=0;i<16;i++)
        gfx_rect(x+(17+6*i)*u,y+265*u,3*u,39*u,black);
    font_draw(FONT_MONO,14*u,x+133*u,y+278*u,steel,"STEREO  /  1979");
    for (int i=0;i<5;i++) {
        float by=y+(18+i*61)*u;
        gfx_rect(x+302*u,by,26*u,52*u,black);
        gfx_rect(x+304*u,by+2*u,22*u,46*u,i==0?orange:steel);
    }
}

static void alien_scope(float cx, float cy, float s, uint32_t mint, uint32_t violet) {
    const char *names[] = {"IRIS","PULSE","FOLD","QUASAR","TUNNEL","LATTICE"};
    float t = fmod(ui.t, 300.0), bass = (ui.bands[1]+ui.bands[2])*.5f;
    float r = s*.405f;
    uint32_t colors[] = {mint,violet,ink(0xe4ffe9)};
    switch (cfg.visual) {
    case 1: /* mirrored spectral needles, peak markers */
        for (int i=0;i<NBANDS;i++) {
            float x=cx-r+(i+.5f)*2*r/NBANDS, w=1.36f*r/NBANDS;
            float a=3+ui.bands[i]*r*.82f, b=6+ui.peaks[i]*r*.82f;
            gfx_rect_grad_v(x-w/2,cy-a,w,a,mint,ink(0x196779));
            gfx_rect_grad_v(x-w/2,cy,w,a,ink(0x332466),violet);
            gfx_rect(x-w/2,cy-b,w,2,colors[2]);
            gfx_rect(x-w/2,cy+b,w,2,colors[2]);
        }
        break;
    case 2: /* folded oscilloscope */
        for(int layer=0;layer<5;layer++) {
            float px=0,py=0;
            for(int i=0;i<=80;i++) {
                float u=i/80.f, x=cx+(2*u-1)*r;
                float sample=ui.wave[(i*3+layer*4)%NWAVE];
                float y=cy+r*((layer-2)*.215f + .38f*sample +
                     .11f*sinf(u*12+t*2+layer*.63f)*sinf(u*3.14159f));
                if(i) gfx_line(px,py,x,y,layer==2?3:1.6f,colors[layer%3]);
                px=x; py=y;
            }
        }
        break;
    case 3: /* braided polar traces */
        for(int j=0;j<3;j++) {
            float px=0,py=0;
            for(int i=0;i<=120;i++) {
                float a=i*6.2831853f/120, b=a+t*.32f+j*2.0944f;
                float d=r*(.53f+.19f*cosf(5*a+j*2.0944f+t)+.22f*ui.bands[(i/5)%NBANDS]);
                float x=cx+d*cosf(b), y=cy+d*sinf(b);
                if(i) gfx_line(px,py,x,y,2,colors[j]);
                px=x; py=y;
            }
        }
        gfx_circle(cx,cy,5+14*bass,mint);
        break;
    case 4: /* rotating hexagonal vanishing point */
        for(int j=0;j<16;j++) {
            float z=fmodf(j/16.f+t*.21f,1);
            float d=r*(.04f+.88f*z*z+.07f*ui.bands[j]);
            float x=cx+(1-z)*r*.23f*cosf(t), y=cy+(1-z)*r*.18f*sinf(1.7f*t);
            for(int i=0;i<6;i++) {
                float a=i*1.04719755f+z*2+t*.35f, b=a+1.04719755f;
                gfx_line(x+d*cosf(a),y+d*sinf(a),x+d*cosf(b),y+d*sinf(b),
                         1+2*z,A(col_alpha(j%3?violet:mint,.25f+.75f*z)));
            }
        }
        break;
    case 5: /* perspective frequency mesh */
        for(int j=0;j<12;j++) {
            float px=0,py=0;
            for(int i=0;i<NBANDS;i++) {
                float x=cx+(2.f*i/(NBANDS-1)-1)*r*(.55f+j*.04f);
                float y=cy+r*(j*.108f-.32f-ui.bands[i]*.57f+.06f*sinf(t*3+i*.6f-j*.55f));
                if(i) gfx_line(px,py,x,y,1.5f,A(col_mix(col_hex(0x9e62fa),col_hex(0x59ffcd),j/11.f)));
                if(!(i%4)) gfx_rect(x-1,y-1,3,3,colors[2]);
                px=x; py=y;
            }
        }
        break;
    }
    font_draw_center(FONT_MONO,15,cx,cy+r+1,mint,names[cfg.visual]);
}

static void xeno(float x,float y,float s) {
    float cx=x+s/2, cy=y+s/2;
    uint32_t mint=ink(0x59ffcd), violet=ink(0xb792ff);
    for (int j=0;j<4;j++) {
        float dx=j&1?1:-1, dy=j&2?1:-1;
        float a=cx+dx*s*.47f,b=cy+dy*s*.47f;
        gfx_line(a,b,a-dx*25,b,2,mint);
        gfx_line(a,b,a,b-dy*25,2,mint);
        for (int i=0;i<5;i++) gfx_line(a-dx*(10+i*6),b-dy*13,a-dx*(14+i*6),b-dy*19,2,violet);
    }
    ui_hit(x,y,s,s,ACT_VISUAL,0);
    if (cfg.visual) { alien_scope(cx,cy,s,mint,violet); return; }
    for (int i=0;i<96;i++) {
        float a=i*.06544985f, dx=cosf(a),dy=sinf(a);
        float r=s*(.356f+.088f*ui.bands[i*NBANDS/96]);
        gfx_line(cx+dx*s*.334f,cy+dy*s*.334f,cx+dx*r,cy+dy*r,2,i%8?mint:violet);
    }
    for (int j=0;j<3;j++) {
        float phase=ui.t*.25f+j*2.0944f;
        for (int k=0;k<24;k++) {
            float a=phase+k*.079f,b=a+.079f;
            float r=s*(.24f+.05f*cosf(k*.2618f));
            float q=s*(.24f+.05f*cosf((k+1)*.2618f));
            gfx_line(cx+r*cosf(a),cy+r*sinf(a),cx+q*cosf(b),cy+q*sinf(b),3,violet);
        }
        gfx_circle(cx+s*.29f*cosf(phase),cy+s*.29f*sinf(phase),5,mint);
    }
    for (int i=15;i>0;i--)
        gfx_circle(cx,cy,s*.011f*i,A(col_mix(col_hex(0xd3fff6),col_hex(0x094940),i/15.f)));
    gfx_tri(cx,cy-s*.135f,cx-12,cy,cx+12,cy,ink(0x030916));
    gfx_tri(cx,cy+s*.135f,cx-12,cy,cx+12,cy,ink(0x030916));
}

static void art(float x, float y, float s) {
    if(cfg.skin>=4&&!cfg.tape){es_art(x,y,s,g_alpha);return;}
    if (cfg.tape) { cassette(x,y,s); return; }
    if (cfg.skin == SKIN_XENO) { xeno(x,y,s); return; }
    if (ui.cover) gfx_tex_draw(ui.cover, 0, 0, gfx_tex_w(ui.cover), gfx_tex_h(ui.cover), x, y, s, s, A(RGB(255, 255, 255)));
    else {
        gfx_rect_grad_v(x, y, s, s, A(col_mix(ACC(), BG(), 0.35f)), A(col_mix(ACC(), BG(), 0.8f)));
        icon_note(x + s / 2, y + s / 2, s * 0.18f, A(col_alpha(RGB(255, 255, 255), 0.8f)));
    }
}

static void progress(float x, float y, float w) {
    float p = ui_progress();
    pill(x, y, w, 4, A(LINE()));
    if (p > 0.005f) pill(x, y, fmaxf(w * p, 4), 4, A(ACC()));
    gfx_circle(x + w * p, y + 2, ui.seeking ? 9 : 6, A(FG()));
    ui_seek_area(x, y, w, 4);
    char a[16], b[16];
    fmt_time(ui_pos(), a);
    fmt_time(ui.ps.dur, b);
    font_draw(FONT_REGULAR, 15, x, y + 12, A(SUB()), a);
    font_draw_right(FONT_REGULAR, 15, x + w, y + 12, A(SUB()), b);
}

static void controls(float cx, float cy, float gap) {
    uint32_t fg = A(FG());
    if (cfg.tape) {
        gfx_rect(cx-36,cy-30,72,64,A(LINE()));
        gfx_rect(cx-36,cy-32,72,60,A(ACC()));
        gfx_rect(cx-12,cy+47,24,18,A(FG()));
        ui_hit(cx-32,cy+41,64,36,ACT_STOP,0);
    } else gfx_circle(cx, cy, 34, A(ACC()));
    if (ui_playing()) icon_pause(cx, cy, 13, A(RGB(255, 255, 255)));
    else icon_play(cx + 2, cy, 15, A(RGB(255, 255, 255)));
    ui_hit(cx - 40, cy - 40, 80, 80, ACT_PLAYPAUSE, 0);
    icon_prev(cx - gap, cy, 14, fg);
    ui_hit(cx - gap - 34, cy - 34, 68, 68, ACT_PREV, 0);
    icon_next(cx + gap, cy, 14, fg);
    ui_hit(cx + gap - 34, cy - 34, 68, 68, ACT_NEXT, 0);
    float g2 = gap * 2;
    icon_shuffle(cx - g2, cy, 13, 2.2f, ui.ps.shuffle ? A(ACC()) : A(SUB()));
    ui_hit(cx - g2 - 30, cy - 30, 60, 60, ACT_SHUFFLE, 0);
    icon_repeat(cx + g2, cy, 13, 2.2f, ui.ps.repeat == REPEAT_ONE, ui.ps.repeat ? A(ACC()) : A(SUB()));
    ui_hit(cx + g2 - 30, cy - 30, 60, 60, ACT_REPEAT, 0);
}

static void spectrum_line(float x, float y, float w, float h) {
    int n = NBANDS;
    float bw = w / n;
    for (int i = 0; i < n; i++) {
        float v = ui.bands[i];
        float bh = fmaxf(2, v * h);
        gfx_rect(x + i * bw + bw * 0.3f, y + h - bh, bw * 0.4f, bh, A(col_alpha(ACC(), 0.25f + v * 0.6f)));
    }
}

static void page_playing(void) {
    float W = ui.W, oy = g_oy;
    if (ui.land) {
        float s = 330, x = 48, y = 92 + oy;
        art(x, y, s);
        float tx = x + s + 44, tw = W - tx - 48;
        font_draw_fit(FONT_REGULAR, 34, tx, y + 10, tw, A(FG()), ui_title());
        font_draw_fit(FONT_REGULAR, 21, tx, y + 62, tw, A(SUB()), ui_artist());
        font_draw_fit(FONT_LIGHT, 18, tx, y + 92, tw, A(SUB()), ui.ps.album);
        spectrum_line(tx, y + 128, tw, 46);
        progress(tx, y + 196, tw);
        controls(tx + tw / 2, y + 290, 82);
    } else {
        float s = W - 96, x = 48, y = 96 + oy;
        art(x, y, s);
        float ty = y + s + 34, tw = W - 96;
        font_draw_fit(FONT_REGULAR, 30, x, ty, tw, A(FG()), ui_title());
        font_draw_fit(FONT_REGULAR, 20, x, ty + 46, tw, A(SUB()), ui_artist());
        spectrum_line(x, ty + 86, tw, 40);
        progress(x, ty + 148, tw);
        controls(W / 2, ty + 240, 86);
    }
}

static void page_library(void) {
    float W = ui.W, H = ui.H, oy = g_oy;
    float x = 32, top = 84 + oy;
    char path[540];
    snprintf(path, sizeof path, "%s", ui.br.path[0] ? ui.br.path : tr(S_DEVICES));
    if (ui.br.path[0]) {
        icon_prev(x + 6, top + 12, 7, A(ACC()));
        ui_hit(0, top - 6, W, 40, ACT_UP, 0);
    }
    font_draw_fit(FONT_REGULAR, 17, x + (ui.br.path[0] ? 22 : 0), top, W - 2 * x - 22, A(SUB()), path);
    float mini = 72;
    float ly = top + 38, lh = H - mini - ly - 4, rh = ui.land ? 52 : 60;
    ui_list_area(0, ly, W, lh, rh);
    gfx_clip(0, ly, W, lh);
    int first = (int)(ui.scroll / rh);
    if (first < 0) first = 0;
    for (int i = first; i < ui.br.n; i++) {
        float y = ly + i * rh - ui.scroll;
        if (y > ly + lh) break;
        float e = ui_ease((float)(ui.t - ui.list_t) * 4 - (i - first) * 0.08f);
        float sa = g_alpha;
        g_alpha *= e;
        Entry *en = &ui.br.e[i];
        int sel = i == ui.sel;
        if (sel) { gfx_rect(0, y, W, rh, A(cfg.skin>=4&&!cfg.tape?col_mix(BG(),FG(),.13f):(cfg.dark || cfg.tape || cfg.skin == SKIN_XENO) ? col_hex(0x141414) : col_hex(0xE8E8E5))); gfx_rect(0, y, 4, rh, A(ACC())); }
        float cy = y + rh / 2;
        if (en->is_dir) icon_folder(x + 14, cy, 12, A(sel ? ACC() : SUB()));
        else icon_note(x + 14, cy, 13, A(sel ? ACC() : SUB()));
        char nm[256];
        snprintf(nm, sizeof nm, "%s", en->name);
        char *dot = en->is_dir ? NULL : strrchr(nm, '.');
        char ext[8] = "";
        if (dot) { snprintf(ext, sizeof ext, "%s", dot + 1); *dot = 0; }
        float ew = ext[0] ? font_width(FONT_REGULAR, 13, ext) + 16 : 0;
        font_draw_fit(FONT_REGULAR, 20, x + 44, cy - 14, W - x - 64 - ew - 44, A(FG()), nm);
        if (!ui.br.path[0]) font_draw_right(FONT_REGULAR, 14, W - x, cy - 9, A(SUB()), browser_device_label(en->name));
        if (ext[0]) {
            for (char *p = ext; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
            pill(W - x - ew, cy - 11, ew, 22, A(LINE()));
            font_draw_center(FONT_REGULAR, 13, W - x - ew / 2, cy - 9, A(SUB()), ext);
        }
        gfx_rect(x + 44, y + rh - 1, W - x - 44 - x, 1, A(LINE()));
        g_alpha = sa;
    }
    gfx_noclip();
    if (!ui.br.n) font_draw(FONT_REGULAR, 18, x, ly + 12, A(SUB()), tr(S_NO_FILES));
    /* mini player */
    float my = H - mini;
    gfx_rect(0, my, W, mini, A(cfg.skin>=4&&!cfg.tape?col_mix(BG(),FG(),.13f):(cfg.dark || cfg.tape || cfg.skin == SKIN_XENO) ? col_hex(0x0E0E0E) : col_hex(0xEBEBE8)));
    gfx_rect(0, my, W * ui_progress(), 2, A(ACC()));
    ui_seek_area(0, my, W, 2);
    art(16, my + 12, mini - 24);
    font_draw_fit(FONT_REGULAR, 18, 16 + mini, my + 13, W - mini - 160, A(FG()), ui_title());
    font_draw_fit(FONT_REGULAR, 14, 16 + mini, my + 39, W - mini - 160, A(SUB()), ui_artist());
    ui_hit(0, my + 6, W - 140, mini - 6, ACT_PAGE, PAGE_PLAYING);
    float cx = W - 76, cy = my + mini / 2;
    gfx_circle(cx, cy, 22, A(ACC()));
    if (ui_playing()) icon_pause(cx, cy, 9, A(RGB(255, 255, 255)));
    else icon_play(cx + 1, cy, 10, A(RGB(255, 255, 255)));
    ui_hit(cx - 28, my, 56, mini, ACT_PLAYPAUSE, 0);
    icon_next(W - 28, cy, 9, A(FG()));
    ui_hit(W - 50, my, 50, mini, ACT_NEXT, 0);
}

static void page_settings(int page) {
    float W = ui.W, H = ui.H, oy = g_oy;
    float x = 32, ly = 84 + oy, lh = H - ly - 8, rh = ui.land ? 50 : 72;
    int n = set_count(page);
    ui_list_area(0, ly, W, lh, rh);
    gfx_clip(0, ly, W, lh);
    for (int i = 0; i < n; i++) {
        float y = ly + i * rh - ui.set_scroll;
        if (y + rh < ly || y > ly + lh) continue;
        int sel = i == ui.set_sel;
        if (sel) { gfx_rect(0, y, W, rh, A(cfg.skin>=4&&!cfg.tape?col_mix(BG(),FG(),.13f):(cfg.dark || cfg.tape || cfg.skin == SKIN_XENO) ? col_hex(0x141414) : col_hex(0xE8E8E5))); gfx_rect(0, y, 4, rh, A(ACC())); }
        char v[96];
        set_value(page, i, v, sizeof v);
        float ty = ui.land ? y + (rh - 22) / 2 : y + 12;
        font_draw_fit(FONT_REGULAR, 19, x, ty, W - 2 * x - 60, A(FG()), set_label(page, i));
        if (set_is_toggle(page, i)) {
            int on = set_toggle_on(page, i);
            float sx = W - x - 52, sy = y + rh / 2 - 14;
            pill(sx, sy, 52, 28, A(on ? ACC() : LINE()));
            gfx_circle(on ? sx + 38 : sx + 14, sy + 14, 11, A(RGB(255, 255, 255)));
        } else if (ui.land) font_draw_right(FONT_REGULAR, 17, W - x, ty + 1, A(SUB()), v);
        else font_draw_fit(FONT_REGULAR, 15, x, ty + 30, W - 2 * x, A(SUB()), v);
        gfx_rect(x, y + rh - 1, W - 2 * x, 1, A(LINE()));
    }
    gfx_noclip();
    float total = n * rh;
    if (total > lh) {
        float th = lh * lh / total, tp = ly + (lh - th) * ui_clamp(ui.set_scroll / (total - lh), 0, 1);
        gfx_rect(W - 6, tp, 3, th, A(SUB()));
    }
}

static void draw_page(int p) {
    if (p == PAGE_PLAYING) page_playing();
    else if (p == PAGE_LIBRARY) page_library();
    else page_settings(p);
}

static void header(void) {
    const char *t[4] = {tr(S_NOW_PLAYING), tr(S_LIBRARY), tr(S_PLAYLISTS), tr(S_SETTINGS_CAP)};
    float x = ui.land ? 32 : 12, y = 26;
    int size = ui.land ? 18 : 15;
    float slot = (ui.W - 152) / 4;
    float tx[4], tw[4];
    for (int i = 0; i < 4; i++) {
        if (!ui_page_visible(i)) continue;
        tw[i] = fminf(slot - 10, font_width(FONT_REGULAR, size, t[i]));
        tx[i] = x;
        font_draw_fit(FONT_REGULAR, size, x, y, tw[i]+1, ui.page == i ? FG() : SUB(), t[i]);
        ui_hit(x - 5, 0, tw[i] + 10, 64, ACT_PAGE, i);
        x += tw[i] + (ui.land ? 28 : 10);
    }
    /* sliding underline */
    float k = 1 - expf(-ui.dt * 14);
    if (g_tab_w == 0 || ui.page_t >= 1) { g_tab_x = tx[ui.page]; g_tab_w = tw[ui.page]; }
    g_tab_x += (tx[ui.page] - g_tab_x) * k;
    g_tab_w += (tw[ui.page] - g_tab_w) * k;
    pill(g_tab_x, y + 30, g_tab_w, 3, ACC());
    /* quick toggles */
    float rx = ui.W - 34, cy = y + 12;
    icon_rotate(rx, cy, 11, 2, SUB());
    ui_hit(rx - 22, 0, 44, 64, ACT_ROTATE, 0);
    icon_moon(rx - 46, cy, 15, SUB(), BG());
    ui_hit(rx - 68, 0, 44, 64, ACT_SCREENOFF, 0);
    icon_bulb(rx - 92, cy, 11, 2, cfg.always_on, cfg.always_on ? ACC() : SUB());
    ui_hit(rx - 114, 0, 44, 64, ACT_ALWAYSON, 0);
}

static void n_draw(UI *u) {
    gfx_rect(0, 0, ui.W, ui.H, BG());
    float e = ui_ease(ui.page_t);
    if (ui.page_t < 1) {
        ui.hits_on = 0;
        g_alpha = 1 - e;
        g_oy = -12 * e;
        draw_page(ui.prev_page);
        ui.hits_on = 1;
    }
    g_alpha = e;
    g_oy = 16 * (1 - e);
    draw_page(ui.page);
    g_alpha = 1;
    g_oy = 0;
    header();
    float tt = (float)(ui.t - ui.toast_t);
    if (ui.toast[0] && tt < 2.0f) {
        float k = tt < 0.15f ? tt / 0.15f : tt > 1.7f ? (2 - tt) / 0.3f : 1;
        float w = font_width(FONT_REGULAR, 16, ui.toast) + 40, x = (ui.W - w) / 2, y = ui.H - 120;
        pill(x, y, w, 38, col_alpha(cfg.dark ? col_hex(0x2A2A2A) : col_hex(0x222222), k));
        font_draw(FONT_REGULAR, 16, x + 20, y + 8, col_alpha(RGB(255, 255, 255), k), ui.toast);
    }
}

const Skin skin_minimal = {"minimal", NULL, n_draw, NULL};

const Skin skin_tape = {"TPS-L2", NULL, n_draw, NULL};
const Skin skin_xeno = {"Xeno", NULL, n_draw, NULL};
