/* On-screen keyboard for station names and URLs. Drawn over any page; d-pad,
 * the face buttons or touch. Used instead of the system IME, which needs
 * render-target plumbing that a vita2d app does not otherwise have. */
#include "kbd.h"
#include <stdio.h>
#include <string.h>
#include "i18n.h"
#include "ui.h"

enum { K_SHIFT = 1, K_LAYER, K_SPACE, K_BACK, K_OK };

#define KB_H 330
#define KG 6
#define KEY_H 40
#define KEY_PITCH 46

static int g_on, g_purpose, g_max, g_shift, g_layer, g_r, g_c, g_prev_touch;
static char g_title[64], g_text[512];

static const char *k_abc[4] = {"1234567890", "qwertyuiop", "asdfghjkl:", "zxcvbnm/.-"};
static const char *k_sym[4] = {"?=&%+~_#@$", "!()[]{}<>\"", "'^|\\`*;,.-", "/:.-_~&;'\""};

/* row 4 is the bottom row: keys and their widths in units */
static int row_keys(int r, int *codes, int *spans) {
    if (r == 4) {
        static const int c4[5] = {K_SHIFT, K_LAYER, K_SPACE, K_BACK, K_OK};
        static const int s4[5] = {1, 2, 4, 1, 2};
        memcpy(codes, c4, sizeof c4);
        memcpy(spans, s4, sizeof s4);
        return 5;
    }
    const char *s = g_layer ? k_sym[r] : k_abc[r];
    for (int i = 0; i < 10; i++) {
        codes[i] = (unsigned char)s[i];
        spans[i] = 1;
    }
    return 10;
}

static void clamp_c(void) {
    int codes[10], spans[10];
    int n = row_keys(g_r, codes, spans);
    if (g_c >= n) g_c = n - 1;
}

void kb_open(int purpose, const char *title, const char *initial, int maxlen) {
    g_on = 1;
    g_purpose = purpose;
    snprintf(g_title, sizeof g_title, "%s", title ? title : "");
    snprintf(g_text, sizeof g_text, "%s", initial ? initial : "");
    g_max = maxlen > 0 && maxlen < 500 ? maxlen : 120;
    g_shift = g_layer = 0;
    g_r = g_c = 0;
    g_prev_touch = 1; /* a finger already on the screen must not type */
}

void kb_close(void) { g_on = 0; }

int kb_active(void) { return g_on; }

int kb_purpose(void) { return g_purpose; }

const char *kb_text(void) { return g_text; }

static void append(char ch) {
    int n = (int)strlen(g_text);
    if (n >= g_max) return;
    g_text[n] = ch;
    g_text[n + 1] = 0;
}

static int press(int code) {
    if (code >= 32) {
        char ch = (char)code;
        if (g_shift && ch >= 'a' && ch <= 'z') {
            ch -= 32;
            g_shift = 0;
        }
        append(ch);
        return KB_RES_NONE;
    }
    switch (code) {
    case K_SHIFT: g_shift = !g_shift; break;
    case K_LAYER: g_layer = !g_layer; clamp_c(); break;
    case K_SPACE: append(' '); break;
    case K_BACK: {
        int n = (int)strlen(g_text);
        if (n) g_text[n - 1] = 0;
        break;
    }
    case K_OK: return KB_RES_DONE;
    }
    return KB_RES_NONE;
}

int kb_input(const Input *in) {
    if (!g_on) return KB_RES_NONE;
    int res = KB_RES_NONE;
    int codes[10], spans[10];
    if (in->touch && !g_prev_touch) {
        for (int i = ui.nhits - 1; i >= 0; i--) {
            Hit *h = &ui.hits[i];
            if (in->tx < h->x || in->tx >= h->x + h->w || in->ty < h->y || in->ty >= h->y + h->h) continue;
            if (h->act == ACT_KEY) res = press(h->param);
            break;
        }
    }
    g_prev_touch = in->touch;
    if (in->down & B_UP) { g_r = (g_r + 4) % 5; clamp_c(); }
    if (in->down & B_DOWN) { g_r = (g_r + 1) % 5; clamp_c(); }
    if (in->down & B_LEFT) {
        int n = row_keys(g_r, codes, spans);
        g_c = (g_c + n - 1) % n;
    }
    if (in->down & B_RIGHT) {
        int n = row_keys(g_r, codes, spans);
        g_c = (g_c + 1) % n;
    }
    if (in->down & B_OK) {
        row_keys(g_r, codes, spans);
        res = press(codes[g_c]);
    }
    if (in->down & B_BACK) res = KB_RES_CANCEL;
    return res;
}

static const char *key_label(int code, char *buf) {
    switch (code) {
    case K_SHIFT: return tr(S_KB_SHIFT);
    case K_LAYER: return g_layer ? "abc" : "123";
    case K_SPACE: return tr(S_KB_SPACE);
    case K_BACK: return tr(S_KB_DEL);
    case K_OK: return tr(S_KB_OK);
    }
    buf[0] = (char)(g_shift && code >= 'a' && code <= 'z' ? code - 32 : code);
    buf[1] = 0;
    return buf;
}

void kb_draw(void) {
    if (!g_on) return;
    int W = ui.W, H = ui.H, dark = cfg.dark;
    float py = H - KB_H;
    uint32_t panel = dark ? RGB(14, 14, 14) : RGB(232, 232, 232);
    uint32_t key = dark ? RGB(44, 44, 44) : RGB(255, 255, 255);
    uint32_t keyon = RGB(40, 150, 255);
    uint32_t fg = dark ? RGB(240, 240, 240) : RGB(20, 20, 20);
    uint32_t sub = dark ? RGB(150, 150, 150) : RGB(100, 100, 100);

    gfx_rect(0, 0, W, H, RGBA(0, 0, 0, 150));
    ui_hit(0, 0, W, H, ACT_NONE, 0);
    gfx_rect(0, py, W, KB_H, panel);
    font_draw(FONT_REGULAR, 16, 12, py + 12, sub, g_title);

    gfx_rect(8, py + 40, W - 16, KEY_H, key);
    char shown[560];
    snprintf(shown, sizeof shown, "%s%s", g_text, ((int)(ui.t * 2) & 1) ? "|" : " ");
    const char *t = shown;
    while (*t && font_width(FONT_REGULAR, 22, t) > W - 40) t++;
    font_draw(FONT_REGULAR, 22, 16, py + 48, fg, t);

    float unit = (W - 16 - 9 * KG) / 10.0f;
    for (int r = 0; r < 5; r++) {
        int codes[10], spans[10];
        int n = row_keys(r, codes, spans);
        float y = py + 94 + r * KEY_PITCH, x = 8;
        for (int i = 0; i < n; i++) {
            float w = spans[i] * unit + (spans[i] - 1) * KG;
            int sel = r == g_r && i == g_c;
            int lit = sel || (codes[i] == K_SHIFT && g_shift);
            gfx_rect(x, y, w, KEY_H, lit ? keyon : key);
            char lab[4];
            font_draw_center(FONT_REGULAR, 20, x + w / 2, y + 9, lit ? RGB(255, 255, 255) : fg, key_label(codes[i], lab));
            ui_hit(x, y, w, KEY_H, ACT_KEY, codes[i]);
            x += w + KG;
        }
    }
}
