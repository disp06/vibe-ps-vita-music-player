#include "config.h"
#include <stdio.h>
#include "i18n.h"
#include <stdlib.h>
#include <string.h>

Config cfg;

void config_defaults(void) {
    memset(&cfg, 0, sizeof cfg);
    cfg.skin = SKIN_METRO;
    cfg.dark = 1;
    cfg.accent = 0;
    cfg.screen_off = 10;
    cfg.pixel_shift = 1;
    cfg.repeat = 2;
    cfg.lang = LANG_EN;
    cfg.enh_bass = 3;
    cfg.enh_width = 100;
    cfg.enh_clarity = 2;
}

#define INT_KEYS(X) X(skin) X(dark) X(accent) X(orient) X(screen_off) X(always_on) \
    X(pixel_shift) X(fps60) X(shuffle) X(repeat) X(lang) \
    X(eq_on) X(eq_preset) X(enh_on) X(enh_bass) X(enh_width) X(enh_clarity) X(enh_gain) X(power_save)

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
        int idx = -1, u = 0;
        if (sscanf(line, "eq_b%d", &idx) == 1 && idx >= 0 && idx < 10) cfg.eq_band[idx] = atoi(v);
        else if (sscanf(line, "eq_u%d_%d", &u, &idx) == 2 && u >= 1 && u <= 2 && idx >= 0 && idx < 10)
            cfg.eq_user[u - 1][idx] = atoi(v);
    }
    fclose(f);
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
    for (int i = 0; i < 10; i++) fprintf(f, "eq_b%d=%d\n", i, cfg.eq_band[i]);
    for (int u = 0; u < 2; u++)
        for (int i = 0; i < 10; i++) fprintf(f, "eq_u%d_%d=%d\n", u + 1, i, cfg.eq_user[u][i]);
    fprintf(f, "last_dir=%s\n", cfg.last_dir);
    fclose(f);
}
