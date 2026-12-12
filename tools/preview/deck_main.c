/* Deck-side preview: renders the retro tape deck for side A and side B at the
 * start, middle and end of a track, so the big-reel side and the rotation can
 * be checked without a Vita. Build: see tools/preview/deck.sh */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/app.h"
#include "../../src/sys.h"
#include "../../src/ui.h"

extern const char *gfx_host_out;
void app_test_set_skin(void);

static PlayerState fake;
static double fake_t;
int player_init(void) { return 0; }
void player_shutdown(void) {}
void player_play_list(char **p, char **names, int n, int s) {}
void player_set_dsp(const DspParams *p) {}
int player_take_error(void) { return 0; }
int player_take_cover(uint8_t **d, int *n, int *id) { *d = NULL; *n = 0; *id = 0; return 0; }
void player_toggle(void) {}
void player_stop(void) {}
void player_next(void) {}
void player_prev(void) {}
void player_prev_track(void) {}
void player_seek(double s) {}
void player_set_shuffle(int on) { fake.shuffle = on; }
void player_set_repeat(int m) { fake.repeat = m; }
void player_set_gapless(int on) {}
void player_get(PlayerState *st) { *st = fake; }
void player_viz(float *out, int n, float *l, float *r) {
    for (int i = 0; i < n; i++)
        out[i] = 0.4 * sin(fake_t * 2 * M_PI * 110 + i * 0.05);
    *l = 0.7f; *r = 0.6f;
}
int sys_init(void) { return 0; }
void sys_exit(void) {}
void sys_tick(int a, int b, int c) {}
int sys_quit_requested(void) { return 0; }
int sys_visible(void) { return 1; }
int sys_foreground(void) { return 1; }
void sys_screen(int on) {}
int sys_screen_on(void) { return 1; }
void sys_perf(int l) {}
int sys_battery(void) { return 76; }
int sys_charging(void) { return 0; }
void sys_clock(int *h, int *m) { *h = 15; *m = 15; }
int sys_enter_is_cross(void) { return 1; }
double sys_time(void) { return fake_t; }

/* track 1 -> side A, track 2 -> side B */
static void scene(const char *name, int track, double pos) {
    fake.track_id = track;
    fake.status = PS_PLAYING;
    fake.pos = pos;
    fake.dur = 326.0;
    ui.pos_smooth = pos;
    fake_t = 3.0;
    ui.page = ui.prev_page = PAGE_PLAYING;
    ui.page_t = 1;
    ui.toast_t = -10;
    for (int i = 0; i < 12; i++) app_update(1 / 30.0f, fake_t - 0.4 + i / 30.0);
    char path[512];
    snprintf(path, sizeof path, "%s.png", name);
    gfx_host_out = path;
    gfx_begin(0xFF000000);
    app_draw();
    gfx_end();
    printf("%s\n", path);
}

int main(int argc, char **argv) {
    const char *outdir = argc > 1 ? argv[1] : ".";
    gfx_init();
    font_init("assets/fonts");
    strcpy(fake.title, "Neon Horizon (In the Air Dub)");
    strcpy(fake.artist, "Kinetic Avenue");
    fake.codec = "MP3";
    fake.rate = 44100; fake.channels = 2; fake.bits = 16; fake.bitrate = 320;
    fake.repeat = 2; fake.qcount = 8; fake.qindex = 0;
    app_init("/tmp");
    cfg.skin = SKIN_RETRO;
    app_test_set_skin();
    app_set_orientation(0);
    cfg.dark = 1;
    char n[512];
    /* side A: big reel left -> right, clockwise */
    snprintf(n, sizeof n, "%s/deck_A_start", outdir); scene(n, 1, 2.0);
    snprintf(n, sizeof n, "%s/deck_A_mid", outdir);   scene(n, 1, 163.0);
    snprintf(n, sizeof n, "%s/deck_A_end", outdir);   scene(n, 1, 324.0);
    /* side B: big reel right -> left, counterclockwise */
    snprintf(n, sizeof n, "%s/deck_B_start", outdir); scene(n, 2, 2.0);
    snprintf(n, sizeof n, "%s/deck_B_mid", outdir);   scene(n, 2, 163.0);
    snprintf(n, sizeof n, "%s/deck_B_end", outdir);   scene(n, 2, 324.0);
    return 0;
}
