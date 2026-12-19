#include "config.h"
#include <stdio.h>
#include "i18n.h"
#include <stdlib.h>
#include <string.h>

Config cfg;

void config_defaults(void) {
    memset(&cfg, 0, sizeof cfg);
    cfg.skin = SKIN_METRO;
    cfg.hiss = 1;
    cfg.dark = 1;
    cfg.accent = 0;
    cfg.screen_off = 10;
    cfg.pixel_shift = 1;
    cfg.repeat = 2;
    cfg.lang = LANG_EN;
    cfg.enh_bass = 3;
    cfg.enh_width = 100;
    cfg.enh_clarity = 2;
    cfg.gapless = 1;
    cfg.soff_on = 1;
    cfg.soff_next = B_R;
    cfg.soff_prev = B_L;
    cfg.soff_double = 0;   /* one press switches; double press is opt-in */
    for (int i = 0; i < RA_COUNT; i++) cfg.keymap[i] = keymap_default(i);
}

/* the factory binding of every remappable action */
unsigned keymap_default(int action) {
    switch (action) {
    case RA_NEXT: return B_R;
    case RA_PREV: return B_L;
    case RA_PLAYPAUSE: return B_OK;
    case RA_STOP: return 0;            /* stop has no button by default */
    case RA_SEEK_BACK: return B_LEFT;
    case RA_SEEK_FWD: return B_RIGHT;
    case RA_REPEAT: return B_UP;
    case RA_SHUFFLE: return B_DOWN;
    case RA_SCREEN_OFF: return B_SELECT;
    case RA_SETTINGS: return B_START;
    case RA_PAGE: return B_TRIANGLE;
    case RA_ALWAYS_ON: return B_SQUARE;
    default: return 0;
    }
}

#define INT_KEYS(X) X(saver_delay) X(saver_key) X(scene) X(warmth) X(visual) X(crossfeed) X(hiss) X(tape) X(xeno) X(skin) X(dark) X(accent) X(orient) X(screen_off) X(always_on) \
    X(pixel_shift) X(fps60) X(shuffle) X(repeat) X(gapless) X(lang) \
    X(eq_on) X(eq_preset) X(enh_on) X(enh_bass) X(enh_width) X(enh_clarity) X(enh_gain) X(power_save) \
    X(soff_on) X(soff_next) X(soff_prev)

/* every button bit the game reads; anything else in keymap= is a stale value */
#define ALL_BUTTONS (B_UP | B_DOWN | B_LEFT | B_RIGHT | B_OK | B_BACK | B_SQUARE | \
                     B_TRIANGLE | B_L | B_R | B_START | B_SELECT)

static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

void config_load(const char *path) {
    config_defaults();
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[600];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
#define RD(k) if (!strcmp(line, #k)) cfg.k = atoi(v);
        INT_KEYS(RD)
        if (!strcmp(line, "last_dir")) snprintf(cfg.last_dir, sizeof cfg.last_dir, "%s", v);
        /* soff_dp replaces the old soff_double: builds before 01.41 saved
         * soff_double=1 (double press), which read as "L/R dead" on a single
         * press. The old key is ignored, the new default (single press) applies. */
        else if (!strcmp(line, "soff_dp")) cfg.soff_double = atoi(v);
        int idx = -1, u = 0;
        if (sscanf(line, "eq_b%d", &idx) == 1 && idx >= 0 && idx < 10) cfg.eq_band[idx] = atoi(v);
        else if (sscanf(line, "eq_u%d_%d", &u, &idx) == 2 && u >= 1 && u <= 2 && idx >= 0 && idx < 10)
            cfg.eq_user[u - 1][idx] = atoi(v);
        else if (sscanf(line, "key%d", &idx) == 1 && idx >= 0 && idx < RA_COUNT)
            cfg.keymap[idx] = (unsigned)strtoul(v, NULL, 10) & ALL_BUTTONS;
    }
    fclose(f);
    if (cfg.skin == 3 && !cfg.xeno) cfg.skin = SKIN_RETRO; /* the removed WinAmp skin */
    if (cfg.skin < 0 || cfg.skin >= SKIN_COUNT) cfg.skin = 0;
    if (cfg.orient < 0 || cfg.orient > 2) cfg.orient = 0;
    if (cfg.screen_off != 0 && cfg.screen_off != 5 && cfg.screen_off != 10 && cfg.screen_off != 15) cfg.screen_off = 10;
    if (cfg.lang < 0 || cfg.lang >= LANG_COUNT) cfg.lang = LANG_EN;
    cfg.eq_on = clampi(cfg.eq_on, 0, 1);
    cfg.eq_preset = clampi(cfg.eq_preset, 0, 12);
    cfg.enh_on = clampi(cfg.enh_on, 0, 1);
    cfg.enh_bass = clampi(cfg.enh_bass, 0, 10);
    cfg.enh_width = clampi(cfg.enh_width, 0, 200);
    cfg.enh_clarity = clampi(cfg.enh_clarity, 0, 10);
    cfg.enh_gain = clampi(cfg.enh_gain, -12, 6);
    cfg.xeno = 1;
    cfg.saver_delay = clampi(cfg.saver_delay,0,8);
    cfg.saver_key = clampi(cfg.saver_key,0,7);
    cfg.scene = clampi(cfg.scene,0,5);
    cfg.visual = clampi(cfg.visual, 0, 5);
    cfg.warmth = !!cfg.warmth;
    cfg.gapless = clampi(cfg.gapless, 0, 1);
    cfg.soff_on = clampi(cfg.soff_on, 0, 1);
    cfg.soff_double = clampi(cfg.soff_double, 0, 1);
    cfg.soff_next &= ALL_BUTTONS;
    cfg.soff_prev &= ALL_BUTTONS;
    if (!cfg.soff_next) cfg.soff_next = B_R;
    if (!cfg.soff_prev || cfg.soff_prev == cfg.soff_next)
        cfg.soff_prev = cfg.soff_next == B_L ? B_R : B_L;
    for (int i = 0; i < RA_COUNT; i++) cfg.keymap[i] &= ALL_BUTTONS;
    for (int i = 0; i < 10; i++) {
        cfg.eq_band[i] = clampi(cfg.eq_band[i], -12, 12);
        cfg.eq_user[0][i] = clampi(cfg.eq_user[0][i], -12, 12);
        cfg.eq_user[1][i] = clampi(cfg.eq_user[1][i], -12, 12);
    }
}

void config_save(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return;
#define WR(k) fprintf(f, #k "=%d\n", cfg.k);
    INT_KEYS(WR)
    for (int i = 0; i < RA_COUNT; i++) fprintf(f, "key%d=%u\n", i, cfg.keymap[i]);
    fprintf(f, "soff_dp=%d\n", cfg.soff_double);
    for (int i = 0; i < 10; i++) fprintf(f, "eq_b%d=%d\n", i, cfg.eq_band[i]);
    for (int u = 0; u < 2; u++)
        for (int i = 0; i < 10; i++) fprintf(f, "eq_u%d_%d=%d\n", u + 1, i, cfg.eq_user[u][i]);
    fprintf(f, "last_dir=%s\n", cfg.last_dir);
    fclose(f);
}
