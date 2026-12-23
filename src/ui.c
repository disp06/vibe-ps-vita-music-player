#include "es.h"
/* Shared UI helpers: hit regions, formatting, settings rows and vector icons */
#include "ui.h"
#include "saver.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "i18n.h"
#include "playlists.h"
#include "stats.h"

UI ui;

void ui_hit(float x, float y, float w, float h, int act, int param) {
    if (!ui.hits_on || ui.nhits >= (int)(sizeof ui.hits / sizeof *ui.hits)) return;
    ui.hits[ui.nhits++] = (Hit){x, y, w, h, act, param};
}

void ui_list_area(float x, float y, float w, float h, float row_h) {
    if (!ui.hits_on) return;
    ui.list_x = x; ui.list_y = y; ui.list_w = w; ui.list_h = h; ui.row_h = row_h;
    ui_hit(x, y, w, h, ACT_LIST, 0);
}

void ui_seek_area(float x, float y, float w, float h) {
    if (!ui.hits_on) return;
    ui.seek_x = x; ui.seek_w = w; ui.seek_y = y;
    ui_hit(x - 16, y - 18, w + 32, h + 36, ACT_SEEKBAR, 0);
}

void fmt_time(double s, char *buf) {
    if (s < 0) s = 0;
    int t = (int)s;
    if (t >= 3600) sprintf(buf, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else sprintf(buf, "%d:%02d", t / 60, t % 60);
}

float ui_ease(float t) { t = ui_clamp(t, 0, 1); t = 1 - t; return 1 - t * t * t; }
float ui_clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

double ui_pos(void) {
    if (ui.seeking) return ui.seek_frac * ui.ps.dur;
    return ui.pos_smooth;
}

float ui_progress(void) {
    if (ui.seeking) return ui.seek_frac;
    return ui.ps.dur > 0 ? ui_clamp((float)(ui.pos_smooth / ui.ps.dur), 0, 1) : 0;
}

const char *ui_title(void) { return ui.ps.title[0] ? ui.ps.title : (ui.ps.qcount ? "" : tr(S_NOTHING_PLAYING)); }
const char *ui_artist(void) { return ui.ps.artist[0] ? ui.ps.artist : (ui.ps.qcount ? tr(S_UNKNOWN_ARTIST) : tr(S_PICK_TRACK)); }
int ui_playing(void) { return ui.ps.status == PS_PLAYING; }

int ui_page_visible(int p) { return 1; }

int ui_next_page(int p) {
    for (int k = 1; k <= PAGE_COUNT; k++) {
        int q = (p + k) % PAGE_COUNT;
        if (ui_page_visible(q)) return q;
    }
    return p;
}

int ui_prev_page(int p) {
    for (int k = 1; k <= PAGE_COUNT; k++) {
        int q = (p - k + PAGE_COUNT * 2) % PAGE_COUNT;
        if (ui_page_visible(q)) return q;
    }
    return p;
}

/* ---------------- settings rows ---------------- */

static const int k_skin[SKIN_COUNT] = {S_SKIN_METRO, S_SKIN_RETRO, S_SKIN_MINIMAL};
static const int k_orient[3] = {S_ORIENT_LAND, S_ORIENT_PORT, S_ORIENT_FLIP};
static const int k_accent[6] = {S_ACC0, S_ACC1, S_ACC2, S_ACC3, S_ACC4, S_ACC5};
static const int k_main[NSET_MAIN] = {S_L_SCREEN, S_L_SOUND, S_L_CONTROLS, S_L_POWER, S_L_STATS, [8]=S_L_ABOUT};
static const int k_screen[9] = {S_L_STYLE, S_L_THEME, S_L_ACCENT, S_L_ORIENT, S_L_SCREEN_OFF,
                                S_L_ALWAYS_ON, S_L_PIXEL, S_L_FPS, S_L_LANGUAGE};
static const int k_sound[3] = {S_L_EQ, S_L_ENH, S_L_GAPLESS};
static const int k_ctrl[2] = {S_L_REMAP, S_L_SOFF};
static const int k_soff[4] = {S_L_SOFF, S_ACT_NEXT, S_ACT_PREV, S_DOUBLE};
static const int k_ra[RA_COUNT] = {S_ACT_NEXT, S_ACT_PREV, S_ACT_PLAYPAUSE, S_ACT_STOP,
                                   S_ACT_SEEK_B, S_ACT_SEEK_F, S_ACT_REPEAT, S_ACT_SHUFFLE,
                                   S_ACT_SCREEN, S_ACT_SETTINGS, S_ACT_PAGE, S_ACT_ALWON};
static const int k_enh[5] = {S_L_ENH, S_ENH_BASS, S_ENH_WIDTH, S_ENH_CLARITY, S_ENH_GAIN};
static const int k_preset[13] = {S_EQ_FLAT, S_EQ_POP, S_EQ_ROCK, S_EQ_JAZZ, S_EQ_CLASSICAL, S_EQ_DANCE,
                                 S_EQ_HIPHOP, S_EQ_ACOUSTIC, S_EQ_BASS, S_EQ_VOCAL, S_EQ_USER1, S_EQ_USER2, S_EQ_CUSTOM};
static const char *const k_hz[10] = {"31 Hz", "62 Hz", "125 Hz", "250 Hz", "500 Hz", "1 kHz", "2 kHz", "4 kHz", "8 kHz", "16 kHz"};
#define EQ_ROWS 14
#define ENH_ROWS 5

static const char *preset_name(int p) { return tr(k_preset[p >= 0 && p <= 12 ? p : 12]); }

/* rows of each settings sub list */
int set_mode_rows(int mode) {
    if(mode>=SET_ES)return es_rows(mode);
    switch (mode) {
    case SET_SLEEP: return 12;
    case SET_SAVER: return 4;
    case SET_DURATION: case SET_CLOCK: return 3;
    case SET_SCREEN: return 9;
    case SET_SOUND: return 4;
    case SET_DSP: return 2;
    case SET_CONTROLS: return 2;
    case SET_REMAP: return RA_COUNT + 1;   /* actions + reset */
    case SET_SOFF: return 4;
    case SET_EQ: return EQ_ROWS;
    case SET_ENH: return ENH_ROWS;
    default: return NSET_MAIN;
    }
}

int set_count(int page) {
    if (page == PAGE_PLAYLISTS) return pl_row_count();
    return set_mode_rows(ui.set_mode);
}

const char *set_label(int page, int i) {
    if (page == PAGE_PLAYLISTS) return pl_row_text(i);
    if(ui.set_mode>=SET_ES)return es_label(i);
    if(ui.set_mode==SET_MAIN&&i==7)return "Extensions Store";
    if (ui.set_mode == SET_MAIN && (i==5 || i==6)) return i==5 ? "Sleep timer" : "Screensaver";
    if (ui.set_mode == SET_SLEEP) {
        static const char *names[] = {"Off","Time of day","Custom duration","15 min","30 min","45 min","60 min","90 min","120 min","End of current folder","Sleep test (15 sec)","Last sleep check"};
        return names[i];
    }
    if (ui.set_mode == SET_SAVER) {
        static const char *names[] = {"Start now","Visualization","Auto start","Double press"};
        return names[i];
    }
    if (ui.set_mode == SET_CLOCK || ui.set_mode == SET_DURATION)
        return i==0?"Hours":i==1?"Minutes":ui.set_mode==SET_CLOCK?"Stop at":"Stop after";
    if (ui.set_mode == SET_EQ) {
        if (i == 0) return tr(S_L_EQ);
        if (i == 1) return tr(S_EQ_PRESET);
        if (i >= 2 && i < 12) return k_hz[i - 2];
        if (i == 12) return tr(S_SAVE_U1);
        return tr(S_SAVE_U2);
    }
    if (ui.set_mode == SET_ENH) return i >= 0 && i < ENH_ROWS ? tr(k_enh[i]) : "";
    if (ui.set_mode == SET_SCREEN) return i >= 0 && i < 9 ? tr(k_screen[i]) : "";
    if (ui.set_mode == SET_DSP) return i ? "TPS-L2 tape hiss" : "Headphone crossfeed";
    if (ui.set_mode == SET_SOUND && i == 3) return "DSP";
    if (ui.set_mode == SET_SOUND) return i >= 0 && i < 3 ? tr(k_sound[i]) : "";
    if (ui.set_mode == SET_CONTROLS) return i >= 0 && i < 2 ? tr(k_ctrl[i]) : "";
    if (ui.set_mode == SET_REMAP) return i >= 0 && i < RA_COUNT ? tr(k_ra[i]) : tr(S_RESET_KEYS);
    if (ui.set_mode == SET_SOFF) return i >= 0 && i < 4 ? tr(k_soff[i]) : "";
    return i >= 0 && i < NSET_MAIN ? tr(k_main[i]) : "";
}

int set_is_toggle(int page, int i) {
    if (page == PAGE_PLAYLISTS) return 0;
    switch (ui.set_mode) {
    case SET_EQ: return i == 0;
    case SET_ENH: return i == 0;
    case SET_SCREEN: return i == 5 || i == 6;
    case SET_SOUND: return i == 2;
    case SET_DSP: return 1;
    case SET_SOFF: return i == 0 || i == 3;
    case SET_MAIN: return i == 3;
    default: return 0;
    }
}

int set_toggle_on(int page, int i) {
    if (page == PAGE_PLAYLISTS) return 0;
    switch (ui.set_mode) {
    case SET_EQ: return cfg.eq_on;
    case SET_ENH: return cfg.enh_on;
    case SET_SCREEN: return i == 5 ? cfg.always_on : cfg.pixel_shift;
    case SET_SOUND: return cfg.gapless;
    case SET_DSP: return i ? cfg.hiss : cfg.crossfeed;
    case SET_SOFF: return i == 0 ? cfg.soff_on : cfg.soff_double;
    case SET_MAIN: return cfg.power_save;
    default: return 0;
    }
}

/* short name of a bound button, for the key map rows */
const char *ui_button_name(unsigned b) {
    if (!b) return "-";
    if (b & B_OK) return tr(S_BTN_OK);
    if (b & B_BACK) return tr(S_BTN_BACK);
    if (b & B_SQUARE) return tr(S_BTN_SQUARE);
    if (b & B_TRIANGLE) return tr(S_BTN_TRIANGLE);
    if (b & B_UP) return tr(S_BTN_UP);
    if (b & B_DOWN) return tr(S_BTN_DOWN);
    if (b & B_LEFT) return tr(S_BTN_LEFT);
    if (b & B_RIGHT) return tr(S_BTN_RIGHT);
    if (b & B_L) return "L";
    if (b & B_R) return "R";
    if (b & B_START) return "Start";
    if (b & B_SELECT) return "Select";
    return "-";
}

void set_value(int page, int i, char *b, int m) {
    if(page==PAGE_SETTINGS&&ui.set_mode>=SET_ES){es_value(i,b,m);return;}
    if(page==PAGE_SETTINGS&&ui.set_mode==SET_MAIN&&i==7){snprintf(b,m,">");return;}
    if (page==PAGE_SETTINGS && timer_value(i,b,m)) return;
    if (page == PAGE_PLAYLISTS) {
        pl_row_value(i, b, m);
        return;
    }
    if (ui.set_mode == SET_EQ) {
        if (i == 0) snprintf(b, m, "%s", tr(cfg.eq_on ? S_ON : S_OFF));
        else if (i == 1) snprintf(b, m, "%s", preset_name(cfg.eq_preset));
        else if (i >= 2 && i < 12) snprintf(b, m, "%+d dB", cfg.eq_band[i - 2]);
        else b[0] = 0;
        return;
    }
    if (ui.set_mode == SET_ENH) {
        switch (i) {
        case 0: snprintf(b, m, "%s", tr(cfg.enh_on ? S_ON : S_OFF)); break;
        case 1: snprintf(b, m, "%d / 10", cfg.enh_bass); break;
        case 2: snprintf(b, m, "%d %%", cfg.enh_width); break;
        case 3: snprintf(b, m, "%d / 10", cfg.enh_clarity); break;
        default: snprintf(b, m, "%+d dB", cfg.enh_gain); break;
        }
        return;
    }
    if (ui.set_mode == SET_SCREEN) {
        switch (i) {
        case 0: snprintf(b, m, "%s", cfg.tape ? "TPS-L2" : cfg.skin == SKIN_XENO ? "Xeno" : cfg.skin>=4?es_name(cfg.skin-4):tr(k_skin[cfg.skin])); break;
        case 1: snprintf(b, m, "%s", tr(cfg.dark ? S_DARK : S_LIGHT)); break;
        case 2: snprintf(b, m, "%s", tr(k_accent[cfg.accent % 6])); break;
        case 3: snprintf(b, m, "%s", tr(k_orient[cfg.orient])); break;
        case 4: if (cfg.screen_off) snprintf(b, m, tr(S_AFTER_SEC), cfg.screen_off); else snprintf(b, m, "%s", tr(S_NEVER)); break;
        case 5: snprintf(b, m, "%s", tr(cfg.always_on ? S_ALWAYS_ON_VAL : S_OFF)); break;
        case 6: snprintf(b, m, "%s", tr(cfg.pixel_shift ? S_ON : S_OFF)); break;
        case 7: snprintf(b, m, "%s", tr(cfg.fps60 ? S_FPS60 : S_FPS30)); break;
        default: snprintf(b, m, "%s", lang_name(cfg.lang)); break;
        }
        return;
    }
    if (ui.set_mode == SET_DSP) { snprintf(b,m,"%s",tr(set_toggle_on(page,i) ? S_ON : S_OFF)); return; }
    if (ui.set_mode == SET_SOUND && i == 3) { snprintf(b,m,">"); return; }
    if (ui.set_mode == SET_SOUND) {
        if (i == 0) snprintf(b, m, "%s", preset_name(cfg.eq_preset));
        else if (i == 1) snprintf(b, m, "%s", tr(cfg.enh_on ? S_ON : S_OFF));
        else snprintf(b, m, "%s", tr(cfg.gapless ? S_ON : S_OFF));
        return;
    }
    if (ui.set_mode == SET_CONTROLS) {
        snprintf(b, m, "%s", ">");
        return;
    }
    if (ui.set_mode == SET_REMAP) {
        if (i < RA_COUNT) {
            if (ui.capture == 100 + i && ui.t - ui.capture_t < 30) snprintf(b, m, "%s", tr(S_PRESS_BTN));
            else snprintf(b, m, "%s", ui_button_name(cfg.keymap[i]));
        } else b[0] = 0;
        return;
    }
    if (ui.set_mode == SET_SOFF) {
        switch (i) {
        case 0: snprintf(b, m, "%s", tr(cfg.soff_on ? S_ON : S_OFF)); break;
        case 1:
            if (ui.capture == 1 && ui.t - ui.capture_t < 30) snprintf(b, m, "%s", tr(S_PRESS_BTN));
            else snprintf(b, m, "%s", ui_button_name(cfg.soff_next));
            break;
        case 2:
            if (ui.capture == 2 && ui.t - ui.capture_t < 30) snprintf(b, m, "%s", tr(S_PRESS_BTN));
            else snprintf(b, m, "%s", ui_button_name(cfg.soff_prev));
            break;
        default: snprintf(b, m, "%s", tr(cfg.soff_double ? S_ON : S_OFF)); break;
        }
        return;
    }
    switch (i) {
    case 0: snprintf(b, m, "%s", ">"); break;
    case 1: snprintf(b, m, "%s", ">"); break;
    case 2: snprintf(b, m, "%s", ">"); break;
    case 3: snprintf(b, m, "%s", tr(cfg.power_save ? S_ON : S_OFF)); break;
    case 4: {
        int plays = 0;
        double secs = 0;
        stats_totals(&plays, &secs);
        int t = (int)secs;
        snprintf(b, m, tr(S_STATS_FMT), plays, t / 3600, t / 60 % 60);
        break;
    }
    default: snprintf(b, m, "%s", "Vibe 01.57"); break;
    }
}

/* ---------------- icons ---------------- */

void icon_play(float cx, float cy, float s, uint32_t c) {
    gfx_tri(cx - s * 0.55f, cy - s * 0.75f, cx - s * 0.55f, cy + s * 0.75f, cx + s * 0.8f, cy, c);
}

void icon_pause(float cx, float cy, float s, uint32_t c) {
    gfx_rect(cx - s * 0.6f, cy - s * 0.7f, s * 0.4f, s * 1.4f, c);
    gfx_rect(cx + s * 0.2f, cy - s * 0.7f, s * 0.4f, s * 1.4f, c);
}

void icon_stop(float cx, float cy, float s, uint32_t c) { gfx_rect(cx - s * 0.6f, cy - s * 0.6f, s * 1.2f, s * 1.2f, c); }

void icon_next(float cx, float cy, float s, uint32_t c) {
    gfx_tri(cx - s * 0.8f, cy - s * 0.6f, cx - s * 0.8f, cy + s * 0.6f, cx, cy, c);
    gfx_tri(cx - s * 0.1f, cy - s * 0.6f, cx - s * 0.1f, cy + s * 0.6f, cx + s * 0.7f, cy, c);
    gfx_rect(cx + s * 0.62f, cy - s * 0.6f, s * 0.2f, s * 1.2f, c);
}

void icon_prev(float cx, float cy, float s, uint32_t c) {
    gfx_tri(cx + s * 0.8f, cy - s * 0.6f, cx + s * 0.8f, cy + s * 0.6f, cx, cy, c);
    gfx_tri(cx + s * 0.1f, cy - s * 0.6f, cx + s * 0.1f, cy + s * 0.6f, cx - s * 0.7f, cy, c);
    gfx_rect(cx - s * 0.82f, cy - s * 0.6f, s * 0.2f, s * 1.2f, c);
}

static void arrow_head(float x, float y, float dx, float dy, float s, uint32_t c) {
    float l = sqrtf(dx * dx + dy * dy);
    dx /= l; dy /= l;
    gfx_tri(x + dx * s, y + dy * s, x - dy * s * 0.7f, y + dx * s * 0.7f, x + dy * s * 0.7f, y - dx * s * 0.7f, c);
}

void icon_shuffle(float cx, float cy, float s, float th, uint32_t c) {
    float x0 = cx - s, x1 = cx + s * 0.7f, y0 = cy - s * 0.55f, y1 = cy + s * 0.55f;
    gfx_line(x0, y1, cx - s * 0.3f, y1, th, c);
    gfx_line(cx - s * 0.3f, y1, cx + s * 0.3f, y0, th, c);
    gfx_line(cx + s * 0.3f, y0, x1, y0, th, c);
    gfx_line(x0, y0, cx - s * 0.3f, y0, th, c);
    gfx_line(cx - s * 0.3f, y0, cx + s * 0.3f, y1, th, c);
    gfx_line(cx + s * 0.3f, y1, x1, y1, th, c);
    arrow_head(x1, y0, 1, 0, s * 0.35f, c);
    arrow_head(x1, y1, 1, 0, s * 0.35f, c);
}

void icon_repeat(float cx, float cy, float s, float th, int one, uint32_t c) {
    gfx_arc(cx, cy, s * 0.75f, th, 0.5f, 6.0f, c);
    float a = 6.0f;
    float ex = cx + cosf(a) * s * 0.75f, ey = cy + sinf(a) * s * 0.75f;
    arrow_head(ex, ey, -sinf(a), cosf(a), s * 0.38f, c);
    if (one) font_draw_center(FONT_REGULAR, s * 0.9f, cx, cy - s * 0.62f, c, "1");
}

void icon_bulb(float cx, float cy, float s, float th, int on, uint32_t c) {
    gfx_arc(cx, cy - s * 0.2f, s * 0.5f, th, 2.5f, 6.92f, c);
    gfx_line(cx - s * 0.32f, cy + s * 0.18f, cx - s * 0.22f, cy + s * 0.5f, th, c);
    gfx_line(cx + s * 0.32f, cy + s * 0.18f, cx + s * 0.22f, cy + s * 0.5f, th, c);
    gfx_line(cx - s * 0.24f, cy + s * 0.62f, cx + s * 0.24f, cy + s * 0.62f, th, c);
    gfx_line(cx - s * 0.16f, cy + s * 0.8f, cx + s * 0.16f, cy + s * 0.8f, th, c);
    if (on) {
        gfx_circle(cx, cy - s * 0.2f, s * 0.3f, c);
        for (int i = 0; i < 5; i++) {
            float a = 3.1416f + i * 0.785f;
            gfx_line(cx + cosf(a) * s * 0.78f, cy - s * 0.2f + sinf(a) * s * 0.78f,
                     cx + cosf(a) * s * 0.98f, cy - s * 0.2f + sinf(a) * s * 0.98f, th, c);
        }
    }
}

void icon_moon(float cx, float cy, float s, uint32_t c, uint32_t bg) {
    gfx_circle(cx, cy, s * 0.6f, c);
    gfx_circle(cx + s * 0.3f, cy - s * 0.25f, s * 0.5f, bg);
}

void icon_rotate(float cx, float cy, float s, float th, uint32_t c) {
    gfx_frame(cx - s * 0.35f, cy - s * 0.6f, s * 0.7f, s * 1.2f, th, c);
    gfx_arc(cx, cy, s * 0.95f, th, -2.6f, -0.9f, c);
    arrow_head(cx + cosf(-0.9f) * s * 0.95f, cy + sinf(-0.9f) * s * 0.95f, 0.78f, 0.62f, s * 0.3f, c);
}

void icon_folder(float cx, float cy, float s, uint32_t c) {
    gfx_rect(cx - s, cy - s * 0.55f, s * 0.8f, s * 0.3f, c);
    gfx_rect(cx - s, cy - s * 0.35f, s * 2, s * 1.1f, c);
}

void icon_note(float cx, float cy, float s, uint32_t c) {
    gfx_circle(cx - s * 0.35f, cy + s * 0.55f, s * 0.32f, c);
    gfx_rect(cx - s * 0.08f, cy - s * 0.8f, s * 0.14f, s * 1.38f, c);
    GVert v[6] = {{cx - s * 0.08f, cy - s * 0.8f, c}, {cx + s * 0.6f, cy - s * 0.45f, c}, {cx - s * 0.08f, cy - s * 0.5f, c},
                  {cx + s * 0.6f, cy - s * 0.45f, c}, {cx + s * 0.6f, cy - s * 0.2f, c}, {cx - s * 0.08f, cy - s * 0.5f, c}};
    gfx_tris(v, 6);
}

void icon_dots(float cx, float cy, float s, uint32_t c) {
    for (int i = -1; i <= 1; i++) gfx_circle(cx + i * s, cy, s * 0.22f, c);
}

void icon_gear(float cx, float cy, float s, float th, uint32_t c, uint32_t bg) {
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f;
        gfx_line(cx + cosf(a) * s * 0.5f, cy + sinf(a) * s * 0.5f, cx + cosf(a) * s * 0.95f, cy + sinf(a) * s * 0.95f, s * 0.28f, c);
    }
    gfx_circle(cx, cy, s * 0.68f, c);
    gfx_circle(cx, cy, s * 0.3f, bg);
}

void icon_battery(float x, float y, float w, float h, int pct, uint32_t c) {
    gfx_frame(x, y, w, h, 1.5f, c);
    gfx_rect(x + w, y + h * 0.3f, 2.5f, h * 0.4f, c);
    gfx_rect(x + 3, y + 3, (w - 6) * ui_clamp(pct / 100.0f, 0, 1), h - 6, c);
}
