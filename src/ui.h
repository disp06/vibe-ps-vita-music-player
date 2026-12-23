#ifndef VIBE_UI_H
#define VIBE_UI_H
#include "browser.h"
#include "config.h"
#include "font.h"
#include "gfx.h"
#include "player.h"

enum { PAGE_PLAYING = 0, PAGE_LIBRARY = 1, PAGE_PLAYLISTS = 2, PAGE_SETTINGS = 3, PAGE_COUNT };

int ui_page_visible(int p);
int ui_next_page(int p);
int ui_prev_page(int p);

enum {
    ACT_NONE, ACT_PLAYPAUSE, ACT_NEXT, ACT_PREV, ACT_STOP, ACT_SHUFFLE, ACT_REPEAT,
    ACT_ALWAYSON, ACT_SCREENOFF, ACT_ROTATE, ACT_THEME, ACT_PAGE, ACT_ROW, ACT_SETTING,
    ACT_UP, ACT_SEEKBAR, ACT_LIST, ACT_MORE, ACT_KEY, ACT_EQ_ON, ACT_EQ_UP, ACT_EQ_DOWN, ACT_VISUAL
};

typedef struct { float x, y, w, h; int act, param; } Hit;

#define NBANDS 24
#define NWAVE 256
#define NSET_MAIN 9
#define HITS_MAX 160

/* settings sub lists (ui.set_mode) */
enum { SET_MAIN = 0, SET_EQ = 1, SET_ENH = 2, SET_SCREEN = 3, SET_SOUND = 4,
       SET_CONTROLS = 5, SET_REMAP = 6, SET_SOFF = 7, SET_DSP, SET_SLEEP, SET_SAVER, SET_DURATION, SET_CLOCK, SET_ES, SET_CATS, SET_SKINS, SET_VIZ, SET_ITEM };

typedef struct UI {
    int W, H, land;
    double t;
    float dt;
    int page, prev_page;
    int engineering, locked, saver;
    int hours, minutes;
    double sleep_until, scene_start;
    float spectrum[64], caps[64];
    float page_t;      /* 0..1 transition progress */
    int page_dir;      /* +1 moved right, -1 left */
    PlayerState ps;
    float pos_smooth;
    int track_seen;
    double track_t;    /* time the current track appeared */
    Browser br;
    int sel;
    float scroll, scroll_v;
    float list_x, list_y, list_w, list_h, row_h;
    double list_t;     /* time the folder was opened (entry animation) */
    int set_sel;
    float set_scroll;
    int set_mode;      /* settings list: SET_* */
    int set_return;    /* row to return to when leaving a sub list */
    int capture;       /* waiting for a button press: capture code, -1 = none.
                        * 1/2 = screen-off next/prev, 100+RA_* = key map row */
    double capture_t;  /* when the capture started (ignore the opening press) */
    float bands[NBANDS], peaks[NBANDS], wave[NWAVE], lvl_l, lvl_r;
    GTex *cover;
    int cover_id;
    Hit hits[HITS_MAX];
    int nhits, hits_on;
    int seeking;
    float seek_frac;
    float seek_x, seek_w, seek_y;
    char toast[96];
    double toast_t;
    int skin_state[8];
    double last_input;
} UI;

typedef struct {
    const char *name;
    void (*init)(UI *ui);
    void (*draw)(UI *ui);
    void (*reset)(UI *ui); /* theme / orientation changed */
} Skin;

extern const Skin skin_metro, skin_retro, skin_minimal, skin_xeno, skin_tape;
extern UI ui;

/* helpers shared by skins */
void ui_hit(float x, float y, float w, float h, int act, int param);
void ui_list_area(float x, float y, float w, float h, float row_h);
void ui_seek_area(float x, float y, float w, float h);
void fmt_time(double s, char *buf);
float ui_ease(float t);      /* ease-out cubic */
float ui_clamp(float v, float a, float b);
float ui_progress(void);     /* playing position 0..1 (respects seek drag) */
double ui_pos(void);
const char *ui_title(void);
const char *ui_artist(void);
int ui_playing(void);

/* rows of the settings and playlists lists (page = PAGE_SETTINGS or PAGE_PLAYLISTS) */
int set_count(int page);
const char *set_label(int page, int i);
void set_value(int page, int i, char *buf, int max);
int set_is_toggle(int page, int i);
int set_toggle_on(int page, int i);
/* short name of a button binding ("R", "cross", "-" when unbound) */
const char *ui_button_name(unsigned b);

/* simple vector icons, (cx,cy) centre, s = half size */
void icon_play(float cx, float cy, float s, uint32_t c);
void icon_pause(float cx, float cy, float s, uint32_t c);
void icon_prev(float cx, float cy, float s, uint32_t c);
void icon_next(float cx, float cy, float s, uint32_t c);
void icon_stop(float cx, float cy, float s, uint32_t c);
void icon_shuffle(float cx, float cy, float s, float th, uint32_t c);
void icon_repeat(float cx, float cy, float s, float th, int one, uint32_t c);
void icon_bulb(float cx, float cy, float s, float th, int on, uint32_t c);
void icon_moon(float cx, float cy, float s, uint32_t c, uint32_t bg);
void icon_rotate(float cx, float cy, float s, float th, uint32_t c);
void icon_folder(float cx, float cy, float s, uint32_t c);
void icon_note(float cx, float cy, float s, uint32_t c);
void icon_dots(float cx, float cy, float s, uint32_t c);
void icon_gear(float cx, float cy, float s, float th, uint32_t c, uint32_t bg);
void icon_battery(float x, float y, float w, float h, int pct, uint32_t c);

#endif
