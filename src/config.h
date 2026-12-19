#ifndef VIBE_CONFIG_H
#define VIBE_CONFIG_H

#include "app.h"   /* B_* button bits, used by the key map */

enum { SKIN_METRO = 0, SKIN_RETRO = 1, SKIN_MINIMAL = 2, SKIN_XENO, SKIN_COUNT };

/* remappable player actions (settings - controls - button mapping) */
enum {
    RA_NEXT, RA_PREV, RA_PLAYPAUSE, RA_STOP, RA_SEEK_BACK, RA_SEEK_FWD,
    RA_REPEAT, RA_SHUFFLE, RA_SCREEN_OFF, RA_SETTINGS, RA_PAGE, RA_ALWAYS_ON,
    RA_COUNT
};

typedef struct {
    int skin;
    int warmth, visual;
    int saver_delay, saver_key, scene;
    int crossfeed, hiss, tape, xeno;
    int dark;          /* 1 = dark (true black), 0 = light */
    int accent;        /* index into the skin's accent table */
    int orient;        /* ORIENT_* */
    int screen_off;    /* seconds of inactivity before the display turns off, 0 = never */
    int always_on;
    int pixel_shift;   /* OLED burn-in protection while always-on */
    int fps60;
    int shuffle, repeat;
    int gapless;       /* join tracks without a pause */
    int lang;          /* LANG_* from i18n.h, default English */
    int power_save;    /* opt-in: 222 MHz CPU while playing with the screen off */
    int eq_on;
    int eq_preset;     /* 0-9 built-in, 10-11 user slots, 12 = custom (bands edited) */
    int eq_band[10];   /* dB, -12..12 */
    int eq_user[2][10];
    int enh_on;
    int enh_bass;      /* 0..10 */
    int enh_width;     /* percent, 100 = unchanged */
    int enh_clarity;   /* 0..10 */
    int enh_gain;      /* dB, -12..6 */
    unsigned keymap[RA_COUNT];   /* action -> B_* bits, 0 = unbound */
    int soff_on;       /* track switching with the screen off */
    unsigned soff_next, soff_prev;  /* B_* bits, active only with the screen off */
    int soff_double;   /* require a double press, safe in a pocket */
    char last_dir[512];
} Config;

extern Config cfg;
void config_defaults(void);
void config_load(const char *path);
void config_save(const char *path);
/* the default binding of a remappable action */
unsigned keymap_default(int action);

#endif
