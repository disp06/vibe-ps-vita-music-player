#include "es.h"
/* Platform-independent application logic: pages, input, settings, playlists, visualiser */
#include "app.h"
#include "panel.h"
#include "saver.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cue.h"
#include "dsp.h"
#include "i18n.h"
#include "kbd.h"
#include "playlists.h"
#include "stats.h"
#include "sys.h"
#include "ui.h"

/* a skipped track's cover is decoded only once the skipping has settled */
#define COVER_SETTLE 0.4

#define DEFAULT_MUSIC "ux0:music"

static const Skin *g_skins[SKIN_COUNT] = {&skin_metro, &skin_retro, &skin_minimal, &skin_xeno};
static const Skin *g_skin;
static char g_cfg_path[512];

/* touch tracking */
static int t_active, t_moved, t_scrolling, t_hit;
static float t_x0, t_y0, t_x, t_y, t_scroll0, t_lasty;
static double t_time0;
/* d-pad auto repeat */
static double rep_next;
static unsigned rep_btn;
/* "add tracks" mode: the library browser feeds a playlist */
static int pl_picking, pl_pick_pl;
/* listening statistics: last save time */
static double stat_save_t;

static const Skin *skin(void) { return cfg.tape ? &skin_tape : cfg.skin>=4?&skin_minimal:g_skins[cfg.skin]; }

static int is_setlist(int p) { return p == PAGE_SETTINGS || p == PAGE_PLAYLISTS; }

void app_toast(const char *msg) {
    snprintf(ui.toast, sizeof ui.toast, "%s", msg);
    ui.toast_t = ui.t;
}

static void apply_skin(void) {
    g_skin = skin();
    if (g_skin->init) g_skin->init(&ui);
}

void app_set_orientation(int o) {
    cfg.orient = o;
    gfx_set_orientation(o);
    ui.W = gfx_w();
    ui.H = gfx_h();
    ui.land = ui.W > ui.H;
    if (g_skin && g_skin->reset) g_skin->reset(&ui);
}

void app_screen_off(void) { sys_screen(0); }

void app_screen_wake(void) {
    ui.locked = cfg.soff_on;
    sys_screen(1);
}

static void apply_dsp(void) {
    DspParams p;
    memset(&p, 0, sizeof p);
    p.warmth = cfg.warmth;
    p.crossfeed = cfg.crossfeed;
    p.tape = cfg.tape;
    p.hiss = cfg.hiss;
    p.eq_on = cfg.eq_on;
    memcpy(p.eq_db, cfg.eq_band, sizeof p.eq_db);
    p.enh_on = cfg.enh_on;
    p.bass = cfg.enh_bass;
    p.width = cfg.enh_width;
    p.clarity = cfg.enh_clarity;
    p.gain = cfg.enh_gain;
    player_set_dsp(&p);
}

void app_init(const char *data_dir) {
    snprintf(g_cfg_path, sizeof g_cfg_path, "%s/config.txt", data_dir);
    config_load(g_cfg_path);
    es_init();
    char rp[600];
    snprintf(rp, sizeof rp, "%s/playlists.txt", data_dir);
    pl_load(rp);
    snprintf(rp, sizeof rp, "%s/stats.txt", data_dir);
    stats_load(rp);
    memset(&ui, 0, sizeof ui);
    ui.page = ui.prev_page = PAGE_LIBRARY;
    ui.page_t = 1;
    ui.cover_id = -1;
    ui.track_seen = -1;
    ui.capture = -1;
    app_set_orientation(cfg.orient);
    apply_skin();
    player_set_shuffle(cfg.shuffle);
    player_set_repeat(cfg.repeat);
    player_set_gapless(cfg.gapless);
    apply_dsp();
    if (!cfg.last_dir[0] || browser_open(&ui.br, cfg.last_dir) != 0) {
        if (browser_open(&ui.br, DEFAULT_MUSIC) != 0) browser_open(&ui.br, "");
    }
    ui.list_t = 0;
}

void app_shutdown(void) {
    es_close();
    snprintf(cfg.last_dir, sizeof cfg.last_dir, "%s", ui.br.path);
    config_save(g_cfg_path);
    pl_save();
    stats_save();
}

static void save(void) { config_save(g_cfg_path); }

static void goto_page(int p) {
    p = (p + PAGE_COUNT) % PAGE_COUNT;
    if (p == ui.page) return;
    int d = p - ui.page;
    if (d > PAGE_COUNT / 2) d -= PAGE_COUNT;
    if (d < -PAGE_COUNT / 2) d += PAGE_COUNT;
    ui.page_dir = d > 0 ? 1 : -1;
    if (ui.page == PAGE_SETTINGS) ui.set_mode = 0;
    if (p == PAGE_PLAYLISTS) {
        ui.set_sel = 0;
        ui.set_scroll = 0;
        ui.list_t = ui.t;
    }
    ui.prev_page = ui.page;
    ui.page = p;
    ui.page_t = 0;
    if (p == PAGE_LIBRARY) ui.list_t = ui.t;
}

static void ensure_visible(void) {
    if (ui.row_h <= 0) return;
    float *sc = is_setlist(ui.page) ? &ui.set_scroll : &ui.scroll;
    int sel = is_setlist(ui.page) ? ui.set_sel : ui.sel;
    float top = sel * ui.row_h, bot = top + ui.row_h;
    if (top < *sc) *sc = top;
    if (bot > *sc + ui.list_h) *sc = bot - ui.list_h;
}

/* ---------------- queue building: cue sheets and local .m3u ---------------- */

typedef struct { char **p; int n, cap; } PathList;

static void plist_add(PathList *l, const char *path) {
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 16;
        l->p = realloc(l->p, sizeof(char *) * l->cap);
        if (!l->p) { l->n = l->cap = 0; return; }
    }
    l->p[l->n++] = strdup(path);
}

/* every track of a cue sheet, as "album.cue#n" queue entries */
static void plist_add_cue(PathList *l, const char *cue_path) {
    Cue c;
    if (cue_open(cue_path, &c) != 0) return;
    for (int k = 0; k < c.n; k++) {
        char e[600];
        snprintf(e, sizeof e, "%s#%d", cue_path, k + 1);
        plist_add(l, e);
    }
    cue_free(&c);
}

/* one browser/filesystem entry: cue sheets expand, everything else passes as is */
static void plist_add_entry(PathList *l, const char *path) {
    if (is_cue_path(path) && !strchr(path, '#')) {
        char base[512];
        snprintf(base, sizeof base, "%s", path);
        char *h = strrchr(base, '#');
        if (h) *h = 0;
        plist_add_cue(l, base);
        return;
    }
    plist_add(l, path);
}

/* local .m3u: relative paths resolve against the list's folder */
static void read_m3u(const char *m3u_path, PathList *l) {
    FILE *f = fopen(m3u_path, "rb");
    if (!f) return;
    char dir[512];
    snprintf(dir, sizeof dir, "%s", m3u_path);
    char *s = strrchr(dir, '/');
    if (s) *s = 0; else dir[0] = 0;
    char line[600];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *t = line;
        while (*t == ' ' || *t == '\t') t++;
        if (!t[0] || t[0] == '#') continue;
        char p[620];
        if (strchr(t, ':') || t[0] == '/') snprintf(p, sizeof p, "%s", t);
        else if (!dir[0]) snprintf(p, sizeof p, "%s", t);
        else snprintf(p, sizeof p, "%s/%s", dir, t);
        plist_add_entry(l, p);
    }
    fclose(f);
}

static void plist_free(PathList *l) {
    if (l->p) {
        for (int i = 0; i < l->n && i < l->cap; i++) free(l->p[i]);
        free(l->p);
    }
    l->p = NULL;
    l->n = l->cap = 0;
}

/* ---------------- library ---------------- */

static void open_row(int i) {
    if (i < 0 || i >= ui.br.n) return;
    /* picking tracks for a playlist: directories are browsed, files are added */
    if (pl_picking) {
        if (ui.br.e[i].is_dir) {
            if (browser_enter(&ui.br, i) != 0) {
                char m[96];
                snprintf(m, sizeof m, tr(S_CANT_OPEN), (unsigned)browser_last_error);
                app_toast(m);
                ui.sel = i;
                return;
            }
            ui.sel = 0;
            ui.scroll = 0;
            ui.list_t = ui.t;
            return;
        }
        int added = 0;
        char full[1024];
        browser_entry_path(&ui.br, i, full, sizeof full);
        if (is_m3u_path(ui.br.e[i].name) && !strchr(full, '#')) {
            PathList l = {0};
            read_m3u(full, &l);
            for (int k = 0; k < l.n; k++) pl_add(pl_pick_pl, l.p[k]);
            added = l.n;
            plist_free(&l);
        } else {
            pl_add(pl_pick_pl, full);
            added = 1;
        }
        char m[96];
        snprintf(m, sizeof m, tr(S_PL_ADDED_FMT), added);
        app_toast(m);
        return;
    }
    if (ui.br.e[i].is_dir) {
        if (browser_enter(&ui.br, i) != 0) {
            char m[96];
            snprintf(m, sizeof m, tr(S_CANT_OPEN), (unsigned)browser_last_error);
            app_toast(m);
            ui.sel = i;
            return;
        }
        ui.sel = 0;
        ui.scroll = 0;
        ui.list_t = ui.t;
        snprintf(cfg.last_dir, sizeof cfg.last_dir, "%s", ui.br.path);
        save();
        return;
    }
    /* a tapped .m3u file plays its own contents */
    if (is_m3u_path(ui.br.e[i].name)) {
        char full[1024];
        browser_entry_path(&ui.br, i, full, sizeof full);
        PathList l = {0};
        read_m3u(full, &l);
        int n = l.n;
        if (n > 0) {
            player_play_list(l.p, NULL, n, 0);
            goto_page(PAGE_PLAYING);
        } else app_toast(tr(S_PL_M3U_NONE));
        plist_free(&l);
        return;
    }
    /* the whole folder becomes the queue; the tapped entry starts it */
    PathList l = {0};
    int start = 0;
    for (int j = 0; j < ui.br.n; j++) {
        if (ui.br.e[j].is_dir) continue;
        int at = l.n;
        char p[1024];
        browser_entry_path(&ui.br, j, p, sizeof p);
        if (is_m3u_path(ui.br.e[j].name)) read_m3u(p, &l);
        else plist_add_entry(&l, p);
        if (j == i) start = at < l.n ? at : 0;
    }
    if (l.n > 0) {
        player_play_list(l.p, NULL, l.n, start);
        goto_page(PAGE_PLAYING);
    }
    plist_free(&l);
}

static void go_up(void) {
    int i = browser_up(&ui.br);
    ui.sel = i;
    ui.scroll = 0;
    ui.list_t = ui.t;
    ensure_visible();
}

/* ---------------- settings ---------------- */

static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static void enter_sub(int mode) {
    ui.set_return = ui.set_sel;
    ui.set_mode = mode;
    ui.set_sel = 0;
    ui.set_scroll = 0;
}

/* back (O) climbs the sub list chain: equalizer/enhancer belong to "sound",
 * remap and screen-off keys belong to "controls", the rest go to the main list */
static void leave_sub(void) {
    static const int parent[SET_CLOCK+1] = {[SET_DURATION]=SET_SLEEP, [SET_CLOCK]=SET_SLEEP, [SET_DSP] = SET_SOUND, [SET_MAIN] = SET_MAIN, [SET_EQ] = SET_SOUND, [SET_ENH] = SET_SOUND,
                                  [SET_SCREEN] = SET_MAIN, [SET_SOUND] = SET_MAIN, [SET_CONTROLS] = SET_MAIN,
                                  [SET_REMAP] = SET_CONTROLS, [SET_SOFF] = SET_CONTROLS};
    int child=ui.set_mode;
    if(child>=SET_ES){
        ui.set_mode=child==SET_ES?SET_MAIN:child==SET_CATS?SET_ES:child==SET_ITEM?es_parent():SET_CATS;
        ui.set_sel=child==SET_ES?7:child==SET_ITEM?ui.set_return:child==SET_SKINS?0:1;
        ui.set_scroll=0;ensure_visible();return;
    }
    ui.set_mode = parent[child];
    ui.set_sel = child==SET_CLOCK?1:child==SET_DURATION?2:child==SET_SLEEP?5:child==SET_SAVER?6:
                 child==SET_SCREEN?0:child==SET_SOUND?1:child==SET_CONTROLS?2:ui.set_return;
    ui.set_scroll=0;
    ui.capture = -1;
    ensure_visible();
}

static void load_preset(int p) {
    if (p < EQ_PRESETS) dsp_preset_gains(p, cfg.eq_band);
    else memcpy(cfg.eq_band, cfg.eq_user[p - EQ_PRESETS], sizeof cfg.eq_band);
    cfg.eq_preset = p;
}

/* rows of the "screen" sub list: everything display related */
static void screen_change(int i, int d) {
    switch (i) {
    case 0: cfg.tape = 0; cfg.xeno = 1; apply_dsp(); cfg.skin = es_skin(cfg.skin,d); apply_skin(); break;
    case 1: cfg.dark ^= 1; break;
    case 2: cfg.accent = (cfg.accent + d + 6) % 6; break;
    case 3: app_set_orientation((cfg.orient + d + 3) % 3); break;
    case 4: {
        static const int v[] = {0, 5, 10, 15};
        int k = 0;
        for (int j = 0; j < 4; j++) if (v[j] == cfg.screen_off) k = j;
        cfg.screen_off = v[(k + d + 4) % 4];
        break;
    }
    case 5: cfg.always_on ^= 1; break;
    case 6: cfg.pixel_shift ^= 1; break;
    case 7: cfg.fps60 ^= 1; break;
    case 8: cfg.lang = (cfg.lang + d + LANG_COUNT) % LANG_COUNT; break;
    default: return;
    }
    if (g_skin->reset) g_skin->reset(&ui);
    save();
}

static void sound_change(int i, int d) {
    (void)d;
    switch (i) {
    case 2:
        cfg.gapless ^= 1;
        player_set_gapless(cfg.gapless);
        app_toast(tr(cfg.gapless ? S_GAPLESS_ON : S_GAPLESS_OFF));
        break;
    default: return;
    }
    save();
}

static void soff_change(int i, int d) {
    (void)d;
    switch (i) {
    case 0:
        cfg.soff_on ^= 1;
        snprintf(ui.toast, sizeof ui.toast, "%s",
                 cfg.soff_on ? tr(S_SOFF_ON) : tr(S_SOFF_OFF));
        ui.toast_t = ui.t;
        break;
    case 3: cfg.soff_double ^= 1; break;
    default: return;
    }
    save();
}

static void main_change(int i, int d) {
    (void)d;
    if (i == 3) cfg.power_save ^= 1;
    else return;
    if (g_skin->reset) g_skin->reset(&ui);
    save();
}

/* a row that opens a sub list (screen / sound / controls and the sub lists
 * inside "sound" and "controls") */
static int is_sub_row(int i) {
    switch (ui.set_mode) {
    case SET_MAIN: return i <= 2 || i==5 || i==6;
    case SET_SOUND: return i <= 1 || i == 3;
    case SET_CONTROLS: return 1;
    default: return 0;
    }
}

static int sub_target(int i) {
    switch (ui.set_mode) {
    case SET_MAIN: return i==5?SET_SLEEP:i==6?SET_SAVER:i == 0 ? SET_SCREEN : i == 1 ? SET_SOUND : SET_CONTROLS;
    case SET_SOUND: return i == 3 ? SET_DSP : i == 0 ? SET_EQ : SET_ENH;
    case SET_CONTROLS: return i == 0 ? SET_REMAP : SET_SOFF;
    default: return SET_MAIN;
    }
}

/* a key row: activating it waits for a button press and binds it */
static int is_key_row(int i) {
    if (ui.set_mode == SET_REMAP) return i >= 0 && i < RA_COUNT;
    if (ui.set_mode == SET_SOFF) return i == 1 || i == 2;
    return 0;
}

static void start_capture(int i) {
    ui.capture = ui.set_mode == SET_REMAP ? 100 + i : i;   /* 1/2 = soff next/prev */
    ui.capture_t = ui.t;
}

static void settings_change(int i, int d);

static void sleep_select(int i) {
    static const int mins[]={0,0,0,15,30,45,60,90,120};
    int seconds=0;
    if (ui.set_mode==SET_SLEEP) {
        if (i==1 || i==2) {
            if (i==1) {
                int target=(sys_local_seconds()/60+30)%1440;
                ui.hours=target/60; ui.minutes=target%60;
            } else { ui.hours=0; ui.minutes=20; }
            enter_sub(i==1?SET_CLOCK:SET_DURATION);
            return;
        }
        if (i==9) {
            if (!player_folder_sleep(1)) { app_toast("Play a folder first"); return; }
            sys_cancel_sleep();
            ui.sleep_until=0;
            app_toast("Sleep at folder end");
            return;
        }
        if (i==11) { app_toast(sys_sleep_result()); return; }
        seconds=i==10?15:mins[i]*60;
    } else {
        seconds=ui.hours*3600+ui.minutes*60;
        if (ui.set_mode==SET_CLOCK) {
            seconds-=sys_local_seconds();
            if (seconds<=0) seconds+=86400;
        } else if (!seconds) { app_toast("Choose at least one minute"); return; }
        leave_sub();
    }
    sys_cancel_sleep();
    player_folder_sleep(0);
    ui.sleep_until=seconds?ui.t+seconds:0;
    app_toast(seconds?"Sleep timer started":"Sleep timer off");
}

static void settings_activate(int i) {
    if(ui.set_mode>=SET_ES||(ui.set_mode==SET_MAIN&&i==7)){
        int next=es_action(i);
        if(next>0)enter_sub(next);
        if(next<0){leave_sub();apply_skin();save();}
        return;
    }
    if (ui.set_mode==SET_SLEEP || ((ui.set_mode==SET_DURATION || ui.set_mode==SET_CLOCK) && i==2)) {
        sleep_select(i);
        return;
    }
    if (ui.set_mode==SET_SAVER && !i) { saver_start(); return; }
    static int taps;
    static double tapped;
    if (ui.set_mode == SET_MAIN && i == 8) {
        if (ui.t-tapped > 2) taps = 0;
        tapped = ui.t;
        if (++taps == 10) {
            taps = 0;
            ui.engineering = 1;
            ui.scroll_v = 0;
        }
        return;
    }
    taps = 0;
    if (is_sub_row(i)) {
        enter_sub(sub_target(i));
        return;
    }
    if (ui.set_mode == SET_EQ && (i == 12 || i == 13)) {
        int u = i - 12;
        memcpy(cfg.eq_user[u], cfg.eq_band, sizeof cfg.eq_band);
        cfg.eq_preset = EQ_PRESETS + u;
        char m[96], name[64];
        snprintf(name, sizeof name, "%s", tr(u ? S_EQ_USER2 : S_EQ_USER1));
        snprintf(m, sizeof m, tr(S_SAVED_TO), name);
        app_toast(m);
        save();
        return;
    }
    if (ui.set_mode == SET_REMAP) {
        if (i >= 0 && i < RA_COUNT) { start_capture(i); return; }
        /* the last row resets every binding */
        for (int k = 0; k < RA_COUNT; k++) cfg.keymap[k] = keymap_default(k);
        cfg.soff_next = B_R;
        cfg.soff_prev = B_L;
        app_toast(tr(S_KEYS_RESET));
        save();
        return;
    }
    if (is_key_row(i)) { start_capture(i); return; }
    settings_change(i, 1);
}

static void settings_right(int i) {
    if(ui.set_mode>=SET_ES||(ui.set_mode==SET_MAIN&&i==7)){settings_activate(i);return;}
    if (is_sub_row(i)) settings_activate(i);
    else settings_change(i, 1);
}

static void eq_change(int i, int d) {
    if (i == 0) cfg.eq_on ^= 1;
    else if (i == 1) {
        int p = cfg.eq_preset == 12 ? 0 : cfg.eq_preset;
        load_preset((p + d + 12) % 12);
    } else if (i >= 2 && i < 12) {
        int b = i - 2;
        cfg.eq_band[b] = clampi(cfg.eq_band[b] + d, -12, 12);
        cfg.eq_preset = 12;
    } else return;
    apply_dsp();
    save();
}

static void enh_change(int i, int d) {
    switch (i) {
    case 0: cfg.enh_on ^= 1; break;
    case 1: cfg.enh_bass = clampi(cfg.enh_bass + d, 0, 10); break;
    case 2: cfg.enh_width = clampi(cfg.enh_width + 10 * d, 0, 200); break;
    case 3: cfg.enh_clarity = clampi(cfg.enh_clarity + d, 0, 10); break;
    case 4: cfg.enh_gain = clampi(cfg.enh_gain + d, -12, 6); break;
    default: return;
    }
    apply_dsp();
    save();
}

static void settings_change(int i, int d) {
    if(ui.set_mode>=SET_ES)return;
    switch (ui.set_mode) {
    case SET_DURATION: case SET_CLOCK:
        if (!i) ui.hours=(ui.hours+d+24)%24;
        if (i==1) ui.minutes=(ui.minutes+d+60)%60;
        break;
    case SET_SLEEP: break;
    case SET_SAVER:
        if(i==1) cfg.scene=(cfg.scene+d+es_scenes())%es_scenes();
        if(i==2) cfg.saver_delay=(cfg.saver_delay+d+9)%9;
        if(i==3) cfg.saver_key=(cfg.saver_key+d+8)%8;
        save();
        break;
    case SET_EQ: eq_change(i, d); break;
    case SET_ENH: enh_change(i, d); break;
    case SET_SCREEN: screen_change(i, d); break;
    case SET_DSP:
        if (i) cfg.hiss ^= 1;
        else cfg.crossfeed ^= 1;
        apply_dsp();
        save();
        break;
    case SET_SOUND: sound_change(i, d); break;
    case SET_SOFF: soff_change(i, d); break;
    default: main_change(i, d); break;
    }
}

/* ---------------- playlists ---------------- */

static void pl_play(int pi, int from) {
    int n = pl_track_count(pi);
    if (!n) return;
    if (from >= n) from = 0;
    char **paths = malloc(sizeof(char *) * n);
    if (!paths) return;
    for (int i = 0; i < n; i++) paths[i] = strdup(pl_track(pi, i));
    player_play_list(paths, NULL, n, from);
    for (int i = 0; i < n; i++) free(paths[i]);
    free(paths);
    goto_page(PAGE_PLAYING);
}

static void pl_menu_action(int a) {
    int pi = pl_menu_playlist();
    int tp = pl_menu_track_pl(), ti = pl_menu_track();
    if (a != PMA_DELETE) pl_set_confirm(0);
    switch (a) {
    case PMA_PLAY:
        pl_menu_close();
        if (tp >= 0) pl_play(tp, ti);
        else if (pi >= 0) pl_play(pi, 0);
        break;
    case PMA_RENAME:
        if (pi >= 0) kb_open(KB_PL_RENAME, tr(S_KB_PLNAME), pl_name(pi), PL_NAME_MAX);
        break;
    case PMA_DELETE:
        if (!pl_confirm()) {
            pl_set_confirm(1);
            break;
        }
        if (pi >= 0) {
            pl_delete(pi);
            app_toast(tr(S_PL_DELETED));
        }
        pl_menu_close();
        ui.set_sel = 0;
        break;
    case PMA_UP:
        if (tp >= 0) {
            pl_move(tp, ti, -1);
            pl_menu_close();
            ui.set_sel = ti - 1;
            if (ui.set_sel < 0) ui.set_sel = 0;
            ensure_visible();
        }
        break;
    case PMA_DOWN:
        if (tp >= 0) {
            pl_move(tp, ti, 1);
            pl_menu_close();
            ui.set_sel = ti + 1;
            if (ui.set_sel >= pl_row_count()) ui.set_sel = pl_row_count() - 1;
            ensure_visible();
        }
        break;
    case PMA_REMOVE:
        if (tp >= 0) {
            pl_remove(tp, ti);
            pl_menu_close();
            ui.set_sel = ti;
            if (ui.set_sel >= pl_row_count()) ui.set_sel = pl_row_count() - 1;
            if (ui.set_sel < 0) ui.set_sel = 0;
            ensure_visible();
        }
        break;
    case PMA_BACK:
        pl_menu_close();
        break;
    }
}

static void playlists_activate(int i) {
    const PlRow *r = pl_row(i);
    if (!r) return;
    switch (r->kind) {
    case PLR_UP:
        pl_set_current(-1);
        ui.set_sel = 0;
        ui.set_scroll = 0;
        ui.list_t = ui.t;
        break;
    case PLR_NEW:
        kb_open(KB_PL_NEW, tr(S_KB_PLNAME), "", PL_NAME_MAX);
        break;
    case PLR_EMPTY:
    case PLR_HINT:
        break;
    case PLR_PLAYLIST:
        pl_set_current(r->idx);
        ui.set_sel = 0;
        ui.set_scroll = 0;
        ui.list_t = ui.t;
        break;
    case PLR_ADD:
        pl_pick_pl = pl_current();
        pl_picking = 1;
        app_toast(tr(S_PL_PICKING));
        goto_page(PAGE_LIBRARY);
        break;
    case PLR_TRACK:
        pl_menu_close();
        pl_play(pl_current(), r->idx);
        break;
    case PLR_MENU:
        pl_menu_action(r->idx);
        break;
    }
}

static void kb_finished(int purpose, const char *text) {
    char t[512];
    snprintf(t, sizeof t, "%s", text);
    switch (purpose) {
    case KB_PL_NEW: {
        if (!t[0]) break;
        if (pl_create(t) < 0) app_toast(tr(S_PL_EXISTS));
        else app_toast(tr(S_PL_CREATED));
        break;
    }
    case KB_PL_RENAME: {
        int pi = pl_menu_playlist();
        pl_menu_close();
        if (pi < 0 || !t[0]) break;
        if (pl_rename(pi, t) == 0) app_toast(tr(S_PL_RENAMED));
        else app_toast(tr(S_PL_EXISTS));
        break;
    }
    }
}

/* ---------------- input ---------------- */

/* screen-off track switching: single press, or double press to survive
 * pocket bumps. returns 1 when the press belongs to a bound key, so the
 * caller must not wake the screen for it. */
int app_screen_off_keys(unsigned down, double now) {
    static unsigned pend_btn;
    static double pend_t;
    static int pend_valid;
    if (!cfg.soff_on || !down) { pend_valid = 0; return 0; }
    unsigned k = 0;
    int dir = 0;
    if (down & cfg.soff_next) { k = cfg.soff_next; dir = 1; }
    else if (down & cfg.soff_prev) { k = cfg.soff_prev; dir = -1; }
    if (!k) return 0;
    if (!cfg.soff_double) {
        pend_valid = 0;
        if (dir > 0) player_next(); else player_prev_track();
        return 1;
    }
    if (pend_valid && pend_btn == k && now - pend_t <= 0.45) {
        pend_valid = 0;
        if (dir > 0) player_next(); else player_prev_track();
        return 1;
    }
    /* first press: armed, waits for the second one, wakes nothing */
    pend_valid = 1;
    pend_btn = k;
    pend_t = now;
    return 1;
}

unsigned app_pocket_input(unsigned down, int enabled, double now) {
    if (!enabled || !cfg.soff_on) {
        if (!ui.locked) app_screen_off_keys(0, now);
        return down;
    }
    unsigned mask = cfg.soff_next | cfg.soff_prev;
    if (down & mask) app_screen_off_keys(down & mask, now);
    return down & ~mask;
}

static void do_action(int act, int param) {
    char msg[96];
    switch (act) {
    case ACT_PLAYPAUSE:
        if (ui.ps.qcount == 0) {
            /* nothing queued yet: play the folder from the selected file (or the first one) */
            int i = ui.sel;
            if (i >= ui.br.n || ui.br.e[i].is_dir)
                for (i = 0; i < ui.br.n && ui.br.e[i].is_dir; i++) {}
            if (i < ui.br.n) open_row(i);
            else goto_page(PAGE_LIBRARY);
        } else player_toggle();
        break;
    case ACT_VISUAL:
        cfg.visual = (cfg.visual+1)%6;
        save();
        break;
    case ACT_NEXT: player_next(); break;
    case ACT_PREV: player_prev(); break;
    case ACT_STOP: player_stop(); break;
    case ACT_SHUFFLE:
        cfg.shuffle ^= 1;
        player_set_shuffle(cfg.shuffle);
        app_toast(tr(cfg.shuffle ? S_SHUFFLE_ON : S_SHUFFLE_OFF));
        save();
        break;
    case ACT_REPEAT:
        cfg.repeat = (cfg.repeat + 1) % 3;
        player_set_repeat(cfg.repeat);
        app_toast(tr(cfg.repeat == REPEAT_OFF ? S_REPEAT_OFF : cfg.repeat == REPEAT_ONE ? S_REPEAT_ONE : S_REPEAT_ALL));
        save();
        break;
    case ACT_ALWAYSON:
        cfg.always_on ^= 1;
        snprintf(msg, sizeof msg, tr(S_ALWAYS_FMT), tr(cfg.always_on ? S_ON : S_OFF));
        app_toast(msg);
        save();
        break;
    case ACT_SCREENOFF: app_screen_off(); break;
    case ACT_ROTATE: main_change(3, 1); break;
    case ACT_THEME: main_change(1, 1); break;
    case ACT_PAGE: goto_page(param); break;
    case ACT_MORE: goto_page(PAGE_SETTINGS); break;
    case ACT_ROW: ui.sel = param; open_row(param); break;
    case ACT_SETTING:
        ui.set_sel = param;
        settings_activate(param);
        break;
    case ACT_UP: go_up(); break;
    case ACT_EQ_ON:
        cfg.eq_on ^= 1;
        apply_dsp();
        save();
        break;
    case ACT_EQ_UP: eq_change(param + 2, 1); break;
    case ACT_EQ_DOWN: eq_change(param + 2, -1); break;
    }
}

static void list_activate(int i) {
    if (ui.page == PAGE_PLAYLISTS) playlists_activate(i);
    else settings_activate(i);
}

static Hit *hit_at(float x, float y) {
    for (int i = ui.nhits - 1; i >= 0; i--) {
        Hit *h = &ui.hits[i];
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return h;
    }
    return NULL;
}

static void touch(const Input *in) {
    if (in->touch && !t_active) {
        t_active = 1;
        t_moved = t_scrolling = 0;
        t_x0 = t_x = in->tx;
        t_y0 = t_y = t_lasty = in->ty;
        t_time0 = ui.t;
        Hit *h = hit_at(in->tx, in->ty);
        t_hit = h ? (int)(h - ui.hits) : -1;
        t_scroll0 = is_setlist(ui.page) ? ui.set_scroll : ui.scroll;
        ui.scroll_v = 0;
        if (h && h->act == ACT_SEEKBAR && ui.ps.dur > 0) {
            ui.seeking = 1;
            ui.seek_frac = ui_clamp((in->tx - ui.seek_x) / ui.seek_w, 0, 1);
        }
        return;
    }
    if (in->touch && t_active) {
        t_x = in->tx;
        t_y = in->ty;
        float dx = t_x - t_x0, dy = t_y - t_y0;
        if (fabsf(dx) > 12 || fabsf(dy) > 12) t_moved = 1;
        if (ui.seeking) {
            ui.seek_frac = ui_clamp((t_x - ui.seek_x) / ui.seek_w, 0, 1);
        } else if (t_hit >= 0 && ui.hits[t_hit].act == ACT_LIST && fabsf(dy) > 10 && fabsf(dy) > fabsf(dx)) {
            t_scrolling = 1;
            if (is_setlist(ui.page)) ui.set_scroll = t_scroll0 - dy;
            else ui.scroll = t_scroll0 - dy;
            ui.scroll_v = (t_lasty - t_y) / (ui.dt > 0 ? ui.dt : 0.016f);
        }
        t_lasty = t_y;
        return;
    }
    if (!in->touch && t_active) {
        t_active = 0;
        float dx = t_x - t_x0, dy = t_y - t_y0;
        if (ui.seeking) {
            ui.seeking = 0;
            double target = ui.seek_frac * ui.ps.dur;
            player_seek(target);
            ui.pos_smooth = target;
            return;
        }
        if (t_scrolling) return; /* momentum continues in update */
        if (fabsf(dx) > 70 && fabsf(dx) > 2 * fabsf(dy) && ui.t - t_time0 < 0.8) {
            goto_page(ui.page + (dx < 0 ? 1 : -1));
            return;
        }
        if (t_moved || t_hit < 0) return;
        Hit *h = &ui.hits[t_hit];
        if (h->act == ACT_LIST) {
            if (is_setlist(ui.page)) {
                int i = (int)((t_y0 - ui.list_y + ui.set_scroll) / ui.row_h);
                if (i >= 0 && i < set_count(ui.page)) {
                    ui.set_sel = i;
                    list_activate(i);
                }
            } else {
                int i = (int)((t_y0 - ui.list_y + ui.scroll) / ui.row_h);
                if (i >= 0 && i < ui.br.n) do_action(ACT_ROW, i);
            }
        } else do_action(h->act, h->param);
    }
}

static int pressed(const Input *in, unsigned b) {
    if (in->down & b) {
        rep_btn = b;
        rep_next = ui.t + 0.35;
        return 1;
    }
    if ((in->held & b) && rep_btn == b && ui.t >= rep_next) {
        rep_next = ui.t + 0.07;
        return 1;
    }
    return 0;
}

static unsigned pending;
static double pressed_at;
static int pending_page;
static int saver_held;

void app_input(const Input *in) {
    if (ui.saver || saver_held) {
        pending=0;
        ui.last_input=ui.t;
        if (!in->held && !in->touch && !in->down) saver_held=0;
        if (saver_held || !ui.saver) return;
        if (in->down || in->touch) {
            int dir=(in->down&B_LEFT)?-1:(in->down&B_RIGHT)?1:0;
            if (in->touch && in->tx<ui.W*.24f) dir=-1;
            if (in->touch && in->tx>ui.W*.76f) dir=1;
            if (dir) {
                cfg.scene=(cfg.scene+dir+es_scenes())%es_scenes();
                ui.scene_start=ui.t;
                save();
            } else ui.saver=0;
            saver_held=1;
        }
        return;
    }
    if (ui.locked || ui.engineering || kb_active() || ui.capture>=0) pending=0;
    if (in->down || in->touch) ui.last_input = ui.t;
    static int panel_touch;
    if (ui.locked || ui.engineering || panel_touch) {
        int tap = in->touch && !panel_touch;
        panel_touch = in->touch;
        t_active = t_scrolling = ui.seeking = 0;
        if (ui.locked) {
            if ((in->down & B_START) || (tap && in->ty >= ui.H-115)) ui.locked = 0;
            else if (in->down & B_SELECT) app_screen_off();
            else if (cfg.soff_on && (in->down & (cfg.soff_next | cfg.soff_prev)))
                app_screen_off_keys(in->down,ui.t);
        } else if (ui.engineering) {
            if ((in->down & B_BACK) || (tap && in->ty<76 && in->tx>ui.W-128))
                ui.engineering = 0;
            else if ((in->down & B_OK) || (tap && in->ty>=ui.H-111 && in->ty<ui.H-34 &&
                     in->tx>=36 && in->tx<=ui.W-36)) {
                cfg.warmth ^= 1;
                apply_dsp();
                save();
            }
        }
        return;
    }
    if (kb_active()) {
        t_active = t_scrolling = 0;
        ui.seeking = 0;
        int r = kb_input(in);
        if (r != KB_RES_NONE) {
            char t[512];
            snprintf(t, sizeof t, "%s", kb_text());
            int purpose = kb_purpose();
            kb_close();
            if (r == KB_RES_DONE) kb_finished(purpose, t);
        }
        return;
    }
    /* waiting for a button to bind: the next press assigns it, O cancels */
    if (ui.capture >= 0) {
        t_active = t_scrolling = 0;
        ui.seeking = 0;
        if (in->down && ui.t - ui.capture_t > 0.30) {
            if (in->down & B_BACK) {
                ui.capture = -1;
                return;
            }
            unsigned bind = in->down & (B_UP | B_DOWN | B_LEFT | B_RIGHT | B_OK | B_BACK |
                                        B_SQUARE | B_TRIANGLE | B_L | B_R | B_START | B_SELECT);
            if (bind) {
                if (ui.capture >= 100) cfg.keymap[ui.capture - 100] = bind;
                else if (ui.capture == 1) {
                    if (cfg.soff_prev == bind) cfg.soff_prev = cfg.soff_next;
                    cfg.soff_next = bind;
                } else if (ui.capture == 2) {
                    if (cfg.soff_next == bind) cfg.soff_next = cfg.soff_prev;
                    cfg.soff_prev = bind;
                }
                save();
            }
            ui.capture = -1;
        }
        return;
    }
    /* Hold single presses until the second-tap window closes. */
    Input filtered=*in;
    unsigned special=B_TRIANGLE | saver_key();
    unsigned hit=filtered.down & special;
    if (pending && (pending_page!=ui.page || in->touch)) pending=0;
    if (pending && hit==pending && ui.t-pressed_at<=.400001) {
        pending=0;
        if (hit==B_TRIANGLE) {
            pl_picking=0;
            pl_menu_close();
            pl_set_current(-1);
            ui.set_sel=0; ui.set_scroll=0;
            goto_page(PAGE_PLAYLISTS);
        } else {
            saver_start();
            saver_held=1;
        }
        return;
    }
    unsigned expired=0;
    if (pending && (ui.t-pressed_at>.400001 || in->down)) {
        expired=pending;
        filtered.down |= pending;
        pending=0;
    }
    if (hit && !(hit & (hit-1))) {
        pending=hit; pending_page=ui.page; pressed_at=ui.t;
        filtered.down &= ~hit;
    }
    filtered.down |= expired;
    in=&filtered;
    touch(in);
    unsigned d = in->down;
    /* Defer individual shortcut keys until release to allow a staggered chord. */
    static double chord_start = -1;
    static unsigned deferred;
    static int latched;
    const unsigned chord = B_L | B_R | B_SELECT;
    if (latched) {
        if (!(in->held & chord)) latched = 0;
        return;
    }
    if (ui.page == PAGE_SETTINGS) {
        deferred |= d & chord;
        d &= ~chord;
        if ((in->held & chord) == chord) {
            deferred = 0;
            if (chord_start < 0) chord_start = ui.t;
            if (ui.t - chord_start >= 3.0) {
                cfg.tape ^= 1;
                apply_skin();
                apply_dsp();
                save();
                goto_page(PAGE_PLAYING);
                ui.page_t = 1;
                latched = 1;
                chord_start = -1;
            }
            return;
        }
        d |= deferred & ~in->held;
        deferred &= in->held;
    } else deferred = 0;
    chord_start = -1;
    if (d & cfg.keymap[RA_PREV]) do_action(ACT_PREV, 0);
    if (d & cfg.keymap[RA_NEXT]) do_action(ACT_NEXT, 0);
    if (d & cfg.keymap[RA_SCREEN_OFF]) do_action(ACT_SCREENOFF, 0);
    if ((d & cfg.keymap[RA_ALWAYS_ON]) && ui.page != PAGE_PLAYLISTS) do_action(ACT_ALWAYSON, 0);
    if (d & cfg.keymap[RA_SETTINGS]) goto_page(ui.page == PAGE_SETTINGS ? PAGE_PLAYING : PAGE_SETTINGS);
    if (d & cfg.keymap[RA_PAGE]) goto_page(ui.page == PAGE_PLAYING ? PAGE_LIBRARY : PAGE_PLAYING);

    switch (ui.page) {
    case PAGE_PLAYING:
        if (d & cfg.keymap[RA_PLAYPAUSE]) do_action(ACT_PLAYPAUSE, 0);
        if (d & cfg.keymap[RA_STOP]) do_action(ACT_STOP, 0);
        if (d & cfg.keymap[RA_REPEAT]) do_action(ACT_REPEAT, 0);
        if (d & cfg.keymap[RA_SHUFFLE]) do_action(ACT_SHUFFLE, 0);
        if (d & B_BACK) goto_page(PAGE_LIBRARY);
        if (pressed(in, cfg.keymap[RA_SEEK_BACK])) player_seek(ui.ps.pos - 10), ui.pos_smooth = ui.ps.pos - 10;
        if (pressed(in, cfg.keymap[RA_SEEK_FWD])) player_seek(ui.ps.pos + 10), ui.pos_smooth = ui.ps.pos + 10;
        break;
    case PAGE_LIBRARY:
        if (pl_picking && (d & B_BACK)) {
            if (!ui.br.path[0]) { /* back at the device list: picking is done */
                pl_picking = 0;
                goto_page(PAGE_PLAYLISTS);
            } else go_up();
            break;
        }
        if (pressed(in, B_UP) && ui.sel > 0) ui.sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.sel < ui.br.n - 1) ui.sel++, ensure_visible();
        if (pressed(in, B_LEFT)) { ui.sel -= 6; if (ui.sel < 0) ui.sel = 0; ensure_visible(); }
        if (pressed(in, B_RIGHT)) { ui.sel += 6; if (ui.sel >= ui.br.n) ui.sel = ui.br.n - 1; if (ui.sel < 0) ui.sel = 0; ensure_visible(); }
        if (d & B_OK) open_row(ui.sel);
        if (d & B_BACK) go_up();
        break;
    case PAGE_PLAYLISTS: {
        int n = set_count(PAGE_PLAYLISTS);
        if (pressed(in, B_UP) && ui.set_sel > 0) ui.set_sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.set_sel < n - 1) ui.set_sel++, ensure_visible();
        if (d & B_OK) playlists_activate(ui.set_sel);
        if ((d & B_SQUARE) && pl_menu_open(ui.set_sel)) {
            ui.set_sel = 0;
            ui.set_scroll = 0;
        }
        if (d & B_BACK) {
            if (pl_in_menu()) {
                pl_menu_close();
                ui.set_sel = 0;
                ui.set_scroll = 0;
            } else if (pl_current() >= 0) {
                pl_set_current(-1);
                ui.set_sel = 0;
                ui.set_scroll = 0;
            } else goto_page(ui.prev_page == PAGE_PLAYLISTS ? PAGE_PLAYING : ui.prev_page);
        }
        break;
    }
    case PAGE_SETTINGS:
        if (pressed(in, B_UP) && ui.set_sel > 0) ui.set_sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.set_sel < set_count(PAGE_SETTINGS) - 1) ui.set_sel++, ensure_visible();
        if (d & B_OK) settings_activate(ui.set_sel);
        int editing=ui.set_mode==SET_CLOCK || ui.set_mode==SET_DURATION;
        if (editing ? pressed(in,B_RIGHT) : (d & B_RIGHT)) settings_right(ui.set_sel);
        if (editing ? pressed(in,B_LEFT) : (d & B_LEFT)) settings_change(ui.set_sel,-1);
        if (d & B_BACK) {
            if (ui.set_mode) leave_sub();
            else goto_page(ui.prev_page == PAGE_SETTINGS ? PAGE_PLAYING : ui.prev_page);
        }
        break;
    }
}

/* --------- visualiser: 512-point real FFT into log-spaced bands --------- */
#define FFTN 512
static void fft(float *re, float *im) {
    for (int i = 1, j = 0; i < FFTN; i++) {
        int bit = FFTN >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= FFTN; len <<= 1) {
        float a = -6.2831853f / len, wr = cosf(a), wi = sinf(a);
        for (int i = 0; i < FFTN; i += len) {
            float cr = 1, ci = 0;
            for (int k = 0; k < len / 2; k++) {
                int p = i + k, q = p + len / 2;
                float tr = re[q] * cr - im[q] * ci, ti = re[q] * ci + im[q] * cr;
                re[q] = re[p] - tr; im[q] = im[p] - ti;
                re[p] += tr; im[p] += ti;
                float nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = nr;
            }
        }
    }
}

static void update_viz(float dt) {
    static float s[FFTN], re[FFTN], im[FFTN], win[FFTN];
    static int inited;
    if (!inited) { for (int i = 0; i < FFTN; i++) win[i] = 0.5f - 0.5f * cosf(6.2831853f * i / (FFTN - 1)); inited = 1; }
    float l, r;
    player_viz(s, FFTN, &l, &r);
    int playing = ui_playing();
    float k = 1 - expf(-dt * 18);
    ui.lvl_l += ((playing ? l : 0) - ui.lvl_l) * k;
    ui.lvl_r += ((playing ? r : 0) - ui.lvl_r) * k;
    for (int i = 0; i < NWAVE; i++) {
        float v = playing ? s[FFTN - NWAVE * 2 + i * 2] : 0;
        ui.wave[i] += (v - ui.wave[i]) * 0.6f;
    }
    for (int i = 0; i < FFTN; i++) { re[i] = s[i] * win[i]; im[i] = 0; }
    if(ui.saver && cfg.scene==6){
        /* Geiss uses the waveform and a one-pole bass envelope only. */
        static float low;
        float peak=0;
        for(int i=0;i<FFTN;i++){
            low+=.022f*((playing?s[i]:0)-low);
            peak=fmaxf(peak,fabsf(low));
        }
        float v=fmaxf(ui.bands[1]-dt*1.8f,fminf(1,peak*2));
        ui.bands[1]=ui.bands[2]=ui.bands[3]=v;
        return;
    }
    fft(re, im);
    if (ui.saver) for (int i=0;i<64;i++) {
        int lo=1+i+i*i*191/4096, hi=1+i+1+(i+1)*(i+1)*191/4096;
        float power=0;
        for (int j=lo;j<hi;j++) power=fmaxf(power,re[j]*re[j]+im[j]*im[j]);
        float v=playing?ui_clamp((10*log10f(power+1e-8f)+36)/76,0,1):0;
        ui.spectrum[i]=fmaxf(v,ui.spectrum[i]-dt*1.9f);
        ui.caps[i]=fmaxf(ui.spectrum[i],ui.caps[i]-dt*.45f);
    }
    for (int b = 0; b < NBANDS; b++) {
        /* bins 1..255 spread logarithmically */
        int lo = (int)(1.5f * powf(170.0f, (float)b / NBANDS)), hi = (int)(1.5f * powf(170.0f, (float)(b + 1) / NBANDS));
        if (hi <= lo) hi = lo + 1;
        float m = 0;
        for (int i = lo; i < hi && i < FFTN / 2; i++) { float v = re[i] * re[i] + im[i] * im[i]; if (v > m) m = v; }
        float db = 10 * log10f(m + 1e-9f);
        float v = playing ? ui_clamp((db + 10) / 50.0f, 0, 1) : 0;
        if (v > ui.bands[b]) ui.bands[b] += (v - ui.bands[b]) * (1 - expf(-dt * 30));
        else ui.bands[b] -= dt * 1.6f;
        if (ui.bands[b] < 0) ui.bands[b] = 0;
        if (ui.bands[b] > ui.peaks[b]) ui.peaks[b] = ui.bands[b];
        else ui.peaks[b] -= dt * 0.5f;
        if (ui.peaks[b] < 0) ui.peaks[b] = 0;
    }
}

void app_update(float dt, double now) {
    if(es_poll(0)){if(ui.set_mode==SET_ITEM)leave_sub();apply_skin();}
    ui.dt = dt;
    ui.t = now;
    int expired=ui.sleep_until>0 && now>=ui.sleep_until;
    if (expired) {
        ui.sleep_until=0;
        player_stop();
        ui.saver=0;
        ui.last_input=now;
        if (sys_visible()) app_toast("Sleep timer finished");
    }
    if (!sys_visible()) { pending=0; ui.saver=0; ui.last_input=now; }
    if (sys_visible()) panel_sample();

    player_get(&ui.ps);
    if (ui.ps.track_id != ui.track_seen) {
        ui.track_seen = ui.ps.track_id;
        ui.track_t = ui.t;
        ui.pos_smooth = ui.ps.pos;
        stats_play(ui.ps.path[0] ? ui.ps.path : NULL);
    }
    if (expired || ui.ps.folder_finished) {
        ui.saver=0;
        ui.last_input=now;
        stats_save();
        sys_timer_sleep();
    }
    if (ui.ps.status == PS_PLAYING) stats_tick(dt);
    if (ui.t - stat_save_t > 60) {
        stats_save();
        stat_save_t = ui.t;
    }
    int err = player_take_error();
    if (err) {
        char m[120];
        snprintf(m, sizeof m, tr(S_PL_OPEN_ERR), (unsigned)err);
        app_toast(m);
    }
    /* positions arrive per audio grain: glide between them */
    if (ui_playing()) ui.pos_smooth += dt;
    if (fabs(ui.pos_smooth - ui.ps.pos) > 0.3 || !ui_playing()) ui.pos_smooth = ui.ps.pos;

    if (!sys_visible()) return; /* No FFT or texture uploads while dark. */
    uint8_t *cv;
    int cs, cid;
    if (ui.t - ui.track_t >= COVER_SETTLE && player_take_cover(&cv, &cs, &cid)) {
        if (ui.cover) gfx_tex_free(ui.cover);
        ui.cover = cv ? gfx_tex_load(cv, cs) : NULL;
        ui.cover_id = cid;
        free(cv);
    }
    if (ui.page_t < 1) ui.page_t = ui_clamp(ui.page_t + dt / 0.38f, 0, 1);
    if (ui.page == PAGE_PLAYLISTS) pl_rows_build();

    /* list momentum + clamping */
    float *sc = is_setlist(ui.page) ? &ui.set_scroll : &ui.scroll;
    int n = is_setlist(ui.page) ? set_count(ui.page) : ui.br.n;
    if (!t_active) {
        *sc += ui.scroll_v * dt;
        ui.scroll_v *= expf(-dt * 4);
        if (fabsf(ui.scroll_v) < 5) ui.scroll_v = 0;
    }
    float maxs = n * ui.row_h - ui.list_h;
    if (maxs < 0) maxs = 0;
    if (!t_active || !t_scrolling) {
        if (*sc < 0) { *sc += (0 - *sc) * ui_clamp(dt * 12, 0, 1); ui.scroll_v = 0; }
        if (*sc > maxs) { *sc += (maxs - *sc) * ui_clamp(dt * 12, 0, 1); ui.scroll_v = 0; }
    }
    if (ui.sel >= ui.br.n) ui.sel = ui.br.n ? ui.br.n - 1 : 0;
    if (is_setlist(ui.page) && ui.set_sel >= n) ui.set_sel = n ? n - 1 : 0;
    if (!ui_playing() || ui.locked || ui.engineering || kb_active() || ui.capture>=0)
        ui.last_input=now;
    if (!ui.saver && saver_delay() && now-ui.last_input>=saver_delay() && !pending && !t_active)
        saver_start();
    update_viz(dt);
    if(ui.saver && cfg.scene==5) saver_sample();
}

void app_draw(void) {
    ui.nhits = 0;
    ui.hits_on = 1;
    if (ui.saver) { saver_draw(); ui.hits_on=0; return; }
    if (ui.locked || ui.engineering) { panel_draw(); ui.hits_on=0; return; }
    g_skin->draw(&ui);
    ui.hits_on = 1;
    if (kb_active()) kb_draw();
    ui.hits_on = 0;
}

int app_busy_anim(void) {
    return ui.page_t < 1 || t_active || ui.scroll_v != 0 || ui.t - ui.list_t < 0.8 || ui.t - ui.toast_t < 2.2 ||
           ui.t - ui.track_t < 1.2 || ui.t - ui.last_input < 1.0 || kb_active();
}

void app_test_set_skin(void) { apply_skin(); }
