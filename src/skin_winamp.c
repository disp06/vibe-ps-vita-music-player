/* Optional style: classic WinAmp layout. Bevelled grey windows with a dark LCD
 * for time and title, green spectrum bars, an equalizer window with the ten bands
 * from the settings, and a playlist window in green on black. Drawn with our own
 * fonts and vector icons, so it is close to the look, not a pixel copy. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "i18n.h"
#include "sys.h"
#include "ui.h"

#define TOP 26     /* below the page strip */
#define TITLE_H 15 /* window title bar */

static const uint32_t C_PANEL = RGB(62, 70, 88);
static const uint32_t C_LIGHT = RGB(132, 142, 162);
static const uint32_t C_DARK = RGB(18, 20, 28);
static const uint32_t C_TITLE = RGB(28, 34, 48);
static const uint32_t C_TITLE_TXT = RGB(196, 206, 222);
static const uint32_t C_LCD = RGB(6, 10, 8);
static const uint32_t C_GREEN = RGB(40, 230, 70);
static const uint32_t C_YELLOW = RGB(230, 200, 40);
static const uint32_t C_RED = RGB(230, 70, 40);
static const uint32_t C_TXT = RGB(200, 210, 225);
static const uint32_t C_SEL = RGB(36, 64, 150);
static const uint32_t C_BTN = RGB(78, 88, 108);
static const uint32_t C_BTN_ON = RGB(60, 130, 80);
static const uint32_t C_TRACK = RGB(20, 22, 26);

static void bevel(float x, float y, float w, float h, uint32_t hi, uint32_t lo) {
    gfx_rect(x, y, w, 1, hi);
    gfx_rect(x, y, 1, h, hi);
    gfx_rect(x, y + h - 1, w, 1, lo);
    gfx_rect(x + w - 1, y, 1, h, lo);
}

/* a window: bevelled panel with a title bar */
static float window(float x, float y, float w, float h, const char *title) {
    gfx_rect(x, y, w, h, C_PANEL);
    gfx_rect(x + 3, y + 3, w - 6, TITLE_H, C_TITLE);
    font_draw_center(FONT_MONO, 11, x + w / 2, y + 4, C_TITLE_TXT, title);
    bevel(x, y, w, h, C_LIGHT, C_DARK);
    return y + TITLE_H + 8;
}

static void lcd(float x, float y, float w, float h) {
    gfx_rect(x, y, w, h, C_LCD);
    bevel(x, y, w, h, C_DARK, C_LIGHT);
}

/* button with a label; on = lit (shuffle, repeat, EQ) */
static void button(float x, float y, float w, float h, const char *label, int act, int param, int on) {
    gfx_rect(x, y, w, h, on ? C_BTN_ON : C_BTN);
    bevel(x, y, w, h, C_LIGHT, C_DARK);
    font_draw_center(FONT_MONO, 11, x + w / 2, y + h / 2 - 6, on ? RGB(230, 255, 230) : C_TXT, label);
    ui_hit(x, y, w, h, act, param);
}

/* transport button with a vector icon: 0 prev, 1 play/pause, 2 stop, 3 next, 4 eject */
static void transport(float x, float y, float w, float h, int kind, int act, int param) {
    gfx_rect(x, y, w, h, C_BTN);
    bevel(x, y, w, h, C_LIGHT, C_DARK);
    float cx = x + w / 2, cy = y + h / 2, s = fminf(w, h) * 0.22f;
    uint32_t c = C_TXT;
    switch (kind) {
    case 0: icon_prev(cx, cy, s, c); break;
    case 1: if (ui_playing()) icon_pause(cx, cy, s, c); else icon_play(cx + 1, cy, s, c); break;
    case 2: icon_stop(cx, cy, s, c); break;
    case 3: icon_next(cx, cy, s, c); break;
    default:
        gfx_tri(cx - s, cy + 1, cx + s, cy + 1, cx, cy - s * 0.9f, c);
        gfx_rect(cx - s, cy + s * 0.7f, s * 2, 2, c);
        break;
    }
    ui_hit(x, y, w, h, act, param);
}

/* scrolls text that does not fit the box */
static void ticker(float x, float y, float w, float px, uint32_t c, const char *s) {
    float tw = font_width(FONT_REGULAR, px, s);
    if (tw <= w) {
        font_draw(FONT_REGULAR, px, x, y, c, s);
        return;
    }
    float period = tw + 48, off = fmodf((float)ui.t * 40.0f, period);
    gfx_clip(x, y - 2, w, px + 6);
    font_draw(FONT_REGULAR, px, x - off, y, c, s);
    font_draw(FONT_REGULAR, px, x - off + period, y, c, s);
    gfx_noclip();
}

/* classic spectrum analyser, Spectralissime style: LED columns, yellow over the
 * -60 dB floor, green below it, falling peak caps, dB grid and a log frequency
 * axis. The bars come straight from the live FFT (ui.bands), so they follow the
 * track in real time. */
static void classic_vis(float x, float y, float w, float h) {
    const uint32_t k_bg = RGB(8, 12, 30);
    const uint32_t k_grid = RGB(28, 36, 72);
    const uint32_t k_lab = RGB(130, 142, 170);
    gfx_rect(x, y, w, h, k_bg);
    bevel(x, y, w, h, C_DARK, C_LIGHT);

    float left = x + 26, right = x + w - 30;
    float top = y + 6, bot = y + h - 16;
    if (right - left < 60 || bot - top < 48) return;
    float ih = bot - top;

    /* dB scale: -10 at the top ... -100 at the bottom (v = 1 is -10 dB) */
    for (int db = -10; db >= -100; db -= 10) {
        float fy = top + (float)(-db - 10) / 90.0f * ih;
        int major = db == -10 || db == -60 || db == -100;
        gfx_rect(left, fy, right - left, 1, major ? k_grid : RGB(18, 24, 50));
        if (db % 20 == 0 || major) {
            char lab[8];
            snprintf(lab, sizeof lab, "%d", db);
            font_draw_right(FONT_MONO, 9, x + 24, fy - 4, k_lab, lab);
            font_draw(FONT_MONO, 9, right + 4, fy - 4, k_lab, lab);
        }
    }

    /* the -60 dB floor line, where green turns yellow */
    float floor_y = top + 50.0f / 90.0f * ih;
    for (int fx = 0; fx < (int)(right - left); fx += 6) gfx_rect(left + fx, floor_y, 3, 1, RGB(120, 130, 150));

    /* bars: LED segments, log frequency labels underneath */
    static const float k_f[10] = {31, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    static const char *k_fl[10] = {"31", "63", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"};
    float rate = ui.ps.rate > 0 ? (float)ui.ps.rate : 44100.0f;
    float fmin = 1.5f * rate / 512.0f, fmax = 255.0f * rate / 512.0f;
    float lspan = logf(fmax / fmin);
    int seg_h = 4, pitch = seg_h + 1;
    float bw = (right - left) / NBANDS;
    float clip = bot - 8; /* keep the bars above the frequency axis */
    for (int b = 0; b < NBANDS; b++) {
        float bx = left + b * bw + 1, bwi = bw - 2;
        float lit = ui.bands[b] * (clip - top);
        int segs = (int)(lit / pitch);
        for (int sg = 0; sg < segs; sg++) {
            float sy = clip - (sg + 1) * pitch + 1;
            float sv = (clip - sy) / (clip - top);              /* 0..1 level of this segment */
            uint32_t c = sv > 0.5556f ? C_YELLOW : RGB(0, 170, 60);
            gfx_rect(bx, sy, bwi, seg_h, c);
        }
        /* falling peak cap */
        float pv = ui.peaks[b] * (clip - top);
        int pseg = (int)(pv / pitch);
        if (pseg > 0) {
            float py = clip - pseg * pitch;
            gfx_rect(bx, py, bwi, 2, ui.peaks[b] > 0.9f ? C_RED : C_YELLOW);
        }
        /* tick under every other bar */
        if (b % 2 == 0) gfx_rect(bx + bwi / 2, bot, 1, 2, k_grid);
    }

    /* frequency labels at their log positions (bands are log-spaced too) */
    for (int i = 0; i < 10; i++) {
        float f = k_f[i];
        if (f < fmin || f > fmax) continue;
        float fx = left + logf(f / fmin) / lspan * (right - left);
        gfx_rect(fx, bot, 1, 4, k_lab);
        font_draw_center(FONT_MONO, 9, fx, bot + 4, k_lab, k_fl[i]);
    }
}

static void main_window(float x, float y, float w) {
    float h = 236;
    float cy = window(x, y, w, h, "WINAMP");
    float ix = x + 8, iw = w - 16;

    /* time: big green digits in the LCD */
    char tm[24];
    fmt_time(ui_pos(), tm);
    lcd(ix, cy, 104, 40);
    font_draw_center(FONT_MONO, 30, ix + 52, cy + 4, C_GREEN, tm);

    /* title line: "artist - title" */
    char line[320];
    if (ui.ps.artist[0]) snprintf(line, sizeof line, "%s - %s", ui.ps.artist, ui_title());
    else snprintf(line, sizeof line, "%s", ui_title());
    lcd(ix + 110, cy, iw - 110, 40);
    ticker(ix + 116, cy + 12, iw - 122, 16, C_YELLOW, line);

    /* bitrate, sample rate, channels */
    char num[24];
    float ry = cy + 46;
    snprintf(num, sizeof num, "%d kbps", ui.ps.bitrate);
    lcd(ix + 110, ry, 84, 16);
    font_draw_center(FONT_MONO, 11, ix + 152, ry + 2, C_GREEN, num);
    snprintf(num, sizeof num, "%d kHz", ui.ps.rate / 1000);
    lcd(ix + 200, ry, 66, 16);
    font_draw_center(FONT_MONO, 11, ix + 233, ry + 2, C_GREEN, num);
    font_draw_right(FONT_MONO, 11, ix + iw, ry + 2, ui.ps.channels == 1 ? C_TXT : C_GREEN,
                    ui.ps.channels == 1 ? "mono" : "stereo");

    /* spectrum bars */
    lcd(ix, cy + 46, 104, 40);
    float bw = 100.0f / NBANDS;
    for (int i = 0; i < NBANDS; i++) {
        float v = ui.bands[i];
        float bh = fmaxf(1, v * 36);
        uint32_t c = v > 0.8f ? C_RED : v > 0.55f ? C_YELLOW : C_GREEN;
        gfx_rect(ix + 2 + i * bw, cy + 48 + 36 - bh, bw - 1, bh, c);
    }

    /* seek bar */
    float sy = cy + 96;
    lcd(ix, sy, iw, 12);
    float p = ui_progress();
    gfx_rect(ix + 4, sy + 5, (iw - 8) * p, 2, C_GREEN);
    gfx_rect(ix + 4 + (iw - 8) * p - 3, sy + 2, 6, 8, C_YELLOW);
    ui_seek_area(ix + 4, sy + 5, iw - 8, 2);

    /* transport row and toggles */
    float by = cy + 118, bh = 32, bwid = (iw - 6 * 4) / 6.0f;
    transport(ix, by, bwid, bh, 0, ACT_PREV, 0);
    transport(ix + (bwid + 4), by, bwid, bh, 1, ACT_PLAYPAUSE, 0);
    transport(ix + 2 * (bwid + 4), by, bwid, bh, 2, ACT_STOP, 0);
    transport(ix + 3 * (bwid + 4), by, bwid, bh, 3, ACT_NEXT, 0);
    transport(ix + 4 * (bwid + 4), by, bwid, bh, 4, ACT_PAGE, PAGE_LIBRARY);
    button(ix + 5 * (bwid + 4), by, bwid, bh, "EQ", ACT_PAGE, PAGE_SETTINGS, 0);

    float ty = by + bh + 8;
    button(ix, ty, iw / 2 - 2, 20, "SHUFFLE", ACT_SHUFFLE, 0, ui.ps.shuffle);
    button(ix + iw / 2 + 2, ty, iw / 2 - 2, 20, ui.ps.repeat == REPEAT_ONE ? "REPEAT 1" : "REPEAT", ACT_REPEAT, 0,
           ui.ps.repeat != REPEAT_OFF);
}

/* the ten bands from the settings, and the on/auto toggles */
static void eq_window(float x, float y, float w, float h) {
    float cy = window(x, y, w, h, "WINAMP EQUALIZER");
    button(x + 8, cy, 44, 18, "ON", ACT_EQ_ON, 0, cfg.eq_on);
    button(x + 56, cy, 52, 18, "AUTO", ACT_NONE, 0, 0);
    button(x + w - 98, cy, 90, 18, "PRESETS", ACT_MORE, 0, 0);

    static const char *k_lab[10] = {"31", "62", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"};
    float track_top = cy + 34, track_bot = y + h - 36, mid = (track_top + track_bot) / 2;
    float col = (w - 60) / 10.0f;
    font_draw_right(FONT_MONO, 9, x + 46, track_top - 6, C_TXT, "+12");
    font_draw_right(FONT_MONO, 9, x + 46, mid - 4, C_TXT, "0");
    font_draw_right(FONT_MONO, 9, x + 46, track_bot - 6, C_TXT, "-12");
    for (int b = 0; b < 10; b++) {
        float cx = x + 60 + col * b + col / 2;
        int v = cfg.eq_band[b];
        float ty = mid - (v / 12.0f) * ((track_bot - track_top) / 2);
        gfx_rect(cx - 1, track_top, 2, track_bot - track_top, C_TRACK);
        uint32_t c = v >= 0 ? C_YELLOW : C_GREEN;
        gfx_rect(cx - 1, fminf(ty, mid), 2, fabsf(mid - ty), c);
        gfx_rect(cx - 6, ty - 4, 12, 8, C_LIGHT);
        bevel(cx - 6, ty - 4, 12, 8, C_LIGHT, C_DARK);
        /* upper half of a column raises the band, lower half lowers it */
        ui_hit(cx - col / 2, track_top, col, (track_bot - track_top) / 2, ACT_EQ_UP, b);
        ui_hit(cx - col / 2, mid, col, (track_bot - track_top) / 2, ACT_EQ_DOWN, b);
        font_draw_center(FONT_MONO, 9, cx, track_bot + 8, C_TXT, k_lab[b]);
    }
}

/* a list window; rows come from the library or from the settings/radio lists */
static void list_window(float x, float y, float w, float h, const char *title) {
    float cy = window(x, y, w, h, title);
    float bottom = 26, ly = cy, lh = h - (cy - y) - bottom - 4, rh = 18;
    gfx_rect(x + 6, ly - 2, w - 12, lh + 4, C_LCD);
    ui_list_area(x + 6, ly, w - 12, lh, rh);
    gfx_clip(x + 6, ly, w - 12, lh);
    int page = ui.page;
    if (page == PAGE_LIBRARY) {
        int first = (int)(ui.scroll / rh);
        if (first < 0) first = 0;
        for (int i = first; i < ui.br.n; i++) {
            float ry = ly + i * rh - ui.scroll;
            if (ry > ly + lh) break;
            int sel = i == ui.sel;
            if (sel) gfx_rect(x + 6, ry, w - 12, rh, C_SEL);
            char nm[300];
            snprintf(nm, sizeof nm, "%d. %s", i + 1, ui.br.e[i].name);
            font_draw_fit(FONT_MONO, 12, x + 12, ry + 3, w - 40, sel ? RGB(255, 255, 255) : C_GREEN, nm);
        }
        if (!ui.br.n) font_draw(FONT_MONO, 12, x + 12, ly + 4, C_GREEN, "no music here");
    } else {
        int sel_idx = ui.set_sel;
        float *sc = &ui.set_scroll;
        int n = set_count(page);
        int first = (int)(*sc / rh);
        if (first < 0) first = 0;
        for (int i = first; i < n; i++) {
            float ry = ly + i * rh - *sc;
            if (ry > ly + lh) break;
            int sel = i == sel_idx;
            if (sel) gfx_rect(x + 6, ry, w - 12, rh, C_SEL);
            char v[96];
            set_value(page, i, v, sizeof v);
            font_draw_fit(FONT_MONO, 12, x + 12, ry + 3, (w - 24) * 0.6f, sel ? RGB(255, 255, 255) : C_GREEN,
                          set_label(page, i));
            font_draw_fit(FONT_MONO, 12, x + w * 0.55f, ry + 3, w * 0.4f - 16, sel ? RGB(255, 255, 255) : C_YELLOW, v);
        }
    }
    gfx_noclip();

    /* bottom bar: the playlist buttons, mapped to what the app does */
    float by = y + h - bottom - 2, bw = (w - 24) / 6.0f;
    button(x + 6, by, bw - 2, 20, "ADD", ACT_NONE, 0, 0);
    button(x + 6 + bw, by, bw - 2, 20, "REM", ACT_NONE, 0, 0);
    button(x + 6 + 2 * bw, by, bw - 2, 20, "SEL", ACT_SHUFFLE, 0, ui.ps.shuffle);
    button(x + 6 + 3 * bw, by, bw - 2, 20, "MISC", ACT_MORE, 0, 0);
    button(x + 6 + 4 * bw, by, bw - 2, 20, "OPTS", ACT_REPEAT, 0, ui.ps.repeat != REPEAT_OFF);
    char t[40];
    fmt_time(ui_pos(), t);
    lcd(x + 6 + 5 * bw, by, bw - 2, 20);
    font_draw_center(FONT_MONO, 9, x + 6 + 5 * bw + (bw - 2) / 2, by + 5, C_GREEN, t);
}

static void page_playing(void) {
    float W = ui.W, H = ui.H;
    if (ui.land) {
        float w = W * 0.52f;
        main_window(6, TOP, w);
        eq_window(6, TOP + 244, w, H - TOP - 250);
        float cx = 6 + w + 10, cw = W - cx - 6;
        float cy = window(cx, TOP, cw, H - TOP - 6, "WINAMP SPECTRUM");
        float vh = H - cy - 6;
        float ah = vh * 0.62f;
        classic_vis(cx, cy, cw, ah);
        float side = fminf(cw - 16, vh - ah - 16);
        if (side > 60) {
            if (ui.cover) gfx_tex_draw(ui.cover, 0, 0, gfx_tex_w(ui.cover), gfx_tex_h(ui.cover), cx + (cw - side) / 2, cy + ah + 8, side, side, RGB(255, 255, 255));
            else gfx_rect(cx + (cw - side) / 2, cy + ah + 8, side, side, C_TRACK);
        }
    } else {
        main_window(6, TOP, W - 12);
        eq_window(6, TOP + 244, W - 12, 200);
        float cy0 = TOP + 452;
        float cw = W - 12, ch = H - cy0 - 6;
        float cy = window(6, cy0, cw, ch, "WINAMP SPECTRUM");
        float ah = (ch - (cy - cy0)) * 0.55f;
        classic_vis(6, cy, cw, ah);
        float side = fminf(cw - 16, ch - (cy - cy0) - ah - 16);
        if (side > 60) {
            if (ui.cover) gfx_tex_draw(ui.cover, 0, 0, gfx_tex_w(ui.cover), gfx_tex_h(ui.cover), (W - side) / 2, cy + ah + 6, side, side, RGB(255, 255, 255));
            else gfx_rect((W - side) / 2, cy + ah + 6, side, side, C_TRACK);
        }
    }
}

static void page_list(void) {
    float W = ui.W, H = ui.H;
    const char *title = ui.page == PAGE_LIBRARY ? "WINAMP PLAYLIST"
                       : ui.page == PAGE_RADIO  ? "WINAMP PLAYLIST - RADIO"
                                                : "WINAMP PREFERENCES";
    list_window(6, TOP, W - 12, H - TOP - 6, title);
}

/* the strip of page buttons along the top */
static void strip(void) {
    static const char *k_names[PAGE_COUNT] = {"PLAY", "LIB", "RADIO", "PREF"};
    float W = ui.W, x = 6;
    int shown = 0;
    for (int i = 0; i < PAGE_COUNT; i++) shown += ui_page_visible(i);
    float bw = (W - 12) / shown;
    int slot = 0;
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (!ui_page_visible(i)) continue;
        int on = ui.page == i;
        float bx = x + slot++ * bw;
        gfx_rect(bx, 4, bw - 3, 18, on ? C_SEL : C_BTN);
        bevel(bx, 4, bw - 3, 18, C_LIGHT, C_DARK);
        font_draw_center(FONT_MONO, 11, bx + (bw - 3) / 2, 8, on ? RGB(255, 255, 255) : C_TXT, k_names[i]);
        ui_hit(bx, 4, bw - 3, 18, ACT_PAGE, i);
    }
}

static void w_draw(UI *u) {
    gfx_rect(0, 0, ui.W, ui.H, RGB(34, 38, 50));
    strip();
    if (ui.page == PAGE_PLAYING) page_playing();
    else if (ui.page == PAGE_LIBRARY) page_list();
    else page_list();
    float tt = (float)(ui.t - ui.toast_t);
    if (ui.toast[0] && tt < 2.0f) {
        float w = font_width(FONT_MONO, 12, ui.toast) + 24;
        gfx_rect((ui.W - w) / 2, ui.H - 26, w, 20, C_TITLE);
        font_draw_center(FONT_MONO, 12, ui.W / 2, ui.H - 22, C_GREEN, ui.toast);
    }
}

static void w_init(UI *u) {}
static void w_reset(UI *u) {}

const Skin skin_winamp = {"winamp", w_init, w_draw, w_reset};
