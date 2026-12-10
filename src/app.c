/* Platform-independent application logic: pages, input, settings, radio, visualiser */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp.h"
#include "i18n.h"
#include "kbd.h"
#include "net.h"
#include "radio.h"
#include "stats.h"
#include "sys.h"
#include "ui.h"

/* a skipped track's cover is decoded only once the skipping has settled */
#define COVER_SETTLE 0.4
/* a playlist is read this long after its URL was entered, so a toast can show first */
#define JOB_DELAY 0.15
#define M3U_MAX (128 * 1024)

#define DEFAULT_MUSIC "ux0:music"

static const Skin *g_skins[SKIN_COUNT] = {&skin_metro, &skin_retro, &skin_minimal, &skin_winamp};
static const Skin *g_skin;
static char g_cfg_path[512];

/* touch tracking */
static int t_active, t_moved, t_scrolling, t_hit;
static float t_x0, t_y0, t_x, t_y, t_scroll0, t_lasty;
static double t_time0;
/* d-pad auto repeat */
static double rep_next;
static unsigned rep_btn;
/* background job: playlist download */
enum { JOB_NONE, JOB_M3U };
static int job;
static double job_t;
static char job_url[400];
/* name typed for a station being added */
static char pend_name[128];
/* listening statistics: last save time */
static double stat_save_t;

static const Skin *skin(void) { return g_skins[cfg.skin]; }

static int is_setlist(int p) { return p == PAGE_SETTINGS || p == PAGE_RADIO; }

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

static void apply_dsp(void) {
    DspParams p;
    memset(&p, 0, sizeof p);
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
    char rp[600];
    snprintf(rp, sizeof rp, "%s/radio.txt", data_dir);
    radio_load(rp);
    snprintf(rp, sizeof rp, "%s/stats.txt", data_dir);
    stats_load(rp);
    memset(&ui, 0, sizeof ui);
    ui.page = ui.prev_page = PAGE_LIBRARY;
    ui.page_t = 1;
    ui.cover_id = -1;
    ui.track_seen = -1;
    app_set_orientation(cfg.orient);
    apply_skin();
    player_set_shuffle(cfg.shuffle);
    player_set_repeat(cfg.repeat);
    apply_dsp();
    if (!cfg.last_dir[0] || browser_open(&ui.br, cfg.last_dir) != 0) {
        if (browser_open(&ui.br, DEFAULT_MUSIC) != 0) browser_open(&ui.br, "");
    }
    ui.list_t = 0;
}

void app_shutdown(void) {
    snprintf(cfg.last_dir, sizeof cfg.last_dir, "%s", ui.br.path);
    config_save(g_cfg_path);
    stats_save();
}

static void save(void) { config_save(g_cfg_path); }

static void goto_page(int p) {
    p = (p + PAGE_COUNT) % PAGE_COUNT;
    /* a hidden tab is skipped: going to it lands on the page beyond it */
    if (!ui_page_visible(p)) p = ui.page == PAGE_LIBRARY ? PAGE_SETTINGS : PAGE_LIBRARY;
    if (p == ui.page) return;
    int d = p - ui.page;
    if (d > PAGE_COUNT / 2) d -= PAGE_COUNT;
    if (d < -PAGE_COUNT / 2) d += PAGE_COUNT;
    ui.page_dir = d > 0 ? 1 : -1;
    if (ui.page == PAGE_SETTINGS) ui.set_mode = 0;
    if (p == PAGE_RADIO) {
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

static void open_row(int i) {
    if (i < 0 || i >= ui.br.n) return;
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
    char **paths;
    int start;
    int n = browser_playlist(&ui.br, i, &paths, &start);
    if (n > 0) {
        player_play_list(paths, NULL, n, start);
        goto_page(PAGE_PLAYING);
    }
    browser_free_list(paths, n);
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

static void leave_sub(void) {
    ui.set_mode = 0;
    ui.set_sel = ui.set_return;
    ensure_visible();
}

static void load_preset(int p) {
    if (p < EQ_PRESETS) dsp_preset_gains(p, cfg.eq_band);
    else memcpy(cfg.eq_band, cfg.eq_user[p - EQ_PRESETS], sizeof cfg.eq_band);
    cfg.eq_preset = p;
}

static void main_change(int i, int d) {
    switch (i) {
    case 0: cfg.skin = (cfg.skin + d + SKIN_COUNT) % SKIN_COUNT; apply_skin(); break;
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
    case 11: cfg.power_save ^= 1; break;
    default: return;
    }
    if (g_skin->reset) g_skin->reset(&ui);
    save();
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
    if (ui.set_mode == 1) eq_change(i, d);
    else if (ui.set_mode == 2) enh_change(i, d);
    else main_change(i, d);
}

/* a row that opens a sub list, or the save buttons of the equalizer */
static int is_sub_row(int i) { return ui.set_mode == 0 && (i == 9 || i == 10); }

static void settings_activate(int i) {
    if (is_sub_row(i)) {
        enter_sub(i == 9 ? 1 : 2);
        return;
    }
    if (ui.set_mode == 1 && (i == 12 || i == 13)) {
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
    settings_change(i, 1);
}

static void settings_right(int i) {
    if (is_sub_row(i)) settings_activate(i);
    else settings_change(i, 1);
}

/* ---------------- radio ---------------- */

static void radio_open_folder(const char *g) {
    radio_enter(g);
    ui.set_sel = 0;
    ui.set_scroll = 0;
    ui.list_t = ui.t;
}

static void radio_back(void) {
    char old[96];
    snprintf(old, sizeof old, "%s", radio_cwd());
    radio_up();
    radio_rows_build();
    ui.set_sel = 0;
    ui.set_scroll = 0;
    for (int i = 0; i < radio_row_count(); i++) {
        const RRow *r = radio_row(i);
        if (r->kind == RR_FOLDER && !strcmp(r->text, old)) {
            ui.set_sel = i;
            break;
        }
    }
    ensure_visible();
}

static void radio_play_station(int i) {
    Station *st = radio_at(i);
    if (!st) return;
    int total = radio_count();
    char **urls = malloc(sizeof(char *) * (total ? total : 1));
    char **names = malloc(sizeof(char *) * (total ? total : 1));
    int n = 0, start = 0;
    for (int k = 0; k < total; k++) {
        Station *s = radio_at(k);
        if (strcmp(s->group, st->group)) continue;
        if (k == i) start = n;
        urls[n] = s->url;
        names[n] = s->name[0] ? s->name : s->url;
        n++;
    }
    if (n) player_play_list(urls, names, n, start);
    free(urls);
    free(names);
    goto_page(PAGE_PLAYING);
}

static void menu_action(int a) {
    int si = radio_menu_station();
    char cur[96];
    snprintf(cur, sizeof cur, "%s", radio_menu_folder());
    if (a != MA_DELETE) radio_set_confirm(0);
    switch (a) {
    case MA_PLAY:
        radio_menu_close();
        radio_play_station(si);
        break;
    case MA_OPEN:
        radio_menu_close();
        radio_open_folder(cur);
        break;
    case MA_RENAME:
        if (si >= 0) kb_open(KB_EDIT_NAME, tr(S_KB_NAME), radio_at(si)->name, 128);
        else kb_open(KB_RENAME_FOLDER, tr(S_KB_FOLDER), cur, 96);
        break;
    case MA_URL:
        if (si >= 0) kb_open(KB_EDIT_URL, tr(S_KB_URL), radio_at(si)->url, 400);
        break;
    case MA_DELETE:
        if (!radio_confirm()) {
            radio_set_confirm(1);
            break;
        }
        if (si >= 0) {
            radio_remove(si);
            app_toast(tr(S_RADIO_DELETED));
        } else {
            radio_remove_group(cur);
            if (!strcmp(radio_cwd(), cur)) radio_up();
            app_toast(tr(S_RADIO_DELETED));
        }
        radio_menu_close();
        radio_save();
        ui.set_sel = 0;
        break;
    case MA_BACK:
        radio_menu_close();
        break;
    }
}

static void radio_activate(int i) {
    const RRow *r = radio_row(i);
    if (!r) return;
    switch (r->kind) {
    case RR_UP: radio_back(); break;
    case RR_ADD: kb_open(KB_ADD_NAME, tr(S_KB_NAME), "", 96); break;
    case RR_ADD_M3U: kb_open(KB_M3U_URL, tr(S_KB_M3U), "http://", 400); break;
    case RR_FOLDER: radio_open_folder(r->text); break;
    case RR_STATION: radio_play_station(r->idx); break;
    case RR_MENU: menu_action(r->idx); break;
    }
}

static void kb_finished(int purpose, const char *text) {
    int si = radio_menu_station();
    char t[512];
    snprintf(t, sizeof t, "%s", text);
    switch (purpose) {
    case KB_ADD_NAME:
        snprintf(pend_name, sizeof pend_name, "%s", t);
        kb_open(KB_ADD_URL, tr(S_KB_URL), "http://", 400);
        break;
    case KB_ADD_URL: {
        if (!is_http_url(t)) {
            app_toast(tr(S_RADIO_BAD_URL));
            kb_open(KB_ADD_URL, tr(S_KB_URL), t, 400);
            break;
        }
        char name[128];
        if (pend_name[0]) snprintf(name, sizeof name, "%s", pend_name);
        else radio_host_name(t, name, sizeof name);
        radio_add(radio_cwd(), name, t);
        radio_save();
        app_toast(tr(S_RADIO_ADDED));
        break;
    }
    case KB_EDIT_NAME:
        if (si >= 0 && t[0]) {
            radio_set_name(si, t);
            radio_save();
            app_toast(tr(S_RADIO_SAVED));
        }
        radio_menu_close();
        break;
    case KB_EDIT_URL:
        if (si < 0) break;
        if (!is_http_url(t)) {
            app_toast(tr(S_RADIO_BAD_URL));
            kb_open(KB_EDIT_URL, tr(S_KB_URL), t, 400);
            break;
        }
        radio_set_url(si, t);
        radio_save();
        app_toast(tr(S_RADIO_SAVED));
        radio_menu_close();
        break;
    case KB_M3U_URL:
        if (!is_http_url(t)) {
            app_toast(tr(S_RADIO_BAD_URL));
            kb_open(KB_M3U_URL, tr(S_KB_M3U), t, 400);
            break;
        }
        snprintf(job_url, sizeof job_url, "%s", t);
        job = JOB_M3U;
        job_t = ui.t;
        app_toast(tr(S_RADIO_LOADING));
        break;
    case KB_RENAME_FOLDER: {
        char old[96];
        snprintf(old, sizeof old, "%s", radio_menu_folder());
        radio_menu_close();
        if (!t[0] || !strcmp(t, old)) break;
        if (radio_has_group(t)) {
            app_toast(tr(S_RADIO_EXISTS));
            break;
        }
        radio_rename_group(old, t);
        if (!strcmp(radio_cwd(), old)) radio_enter(t);
        radio_save();
        app_toast(tr(S_RADIO_RENAMED));
        break;
    }
    }
}

/* last path part of a playlist URL without its extension: .../Jazz.m3u -> Jazz */
static void playlist_name(const char *url, char *out, int max) {
    char s[400];
    snprintf(s, sizeof s, "%s", url);
    char *q = strchr(s, '?');
    if (q) *q = 0;
    const char *seg = strrchr(s, '/');
    snprintf(out, max, "%s", seg ? seg + 1 : s);
    char *dot = strrchr(out, '.');
    if (dot && (!strcmp(dot, ".m3u") || !strcmp(dot, ".m3u8") || !strcmp(dot, ".M3U") || !strcmp(dot, ".pls"))) *dot = 0;
}

static void run_job(void) {
    job = JOB_NONE;
    if (!net_online()) {
        app_toast(tr(S_RADIO_NO_NET));
        return;
    }
    char *body = malloc(M3U_MAX);
    if (!body) return;
    int status = 0;
    int n = net_get(job_url, body, M3U_MAX, &status);
    if (n <= 0) {
        free(body);
        app_toast(tr(S_RADIO_NET_ERR));
        return;
    }
    char base[96], group[96], msg[96];
    playlist_name(job_url, base, sizeof base);
    radio_unique_group(base, group, sizeof group);
    int added = radio_import_m3u(group, body);
    free(body);
    if (added > 0) {
        snprintf(msg, sizeof msg, tr(S_RADIO_M3U_N), added);
        app_toast(msg);
    } else {
        app_toast(tr(S_RADIO_M3U_NONE));
    }
}

/* ---------------- input ---------------- */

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
    if (ui.page == PAGE_RADIO) radio_activate(i);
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

void app_input(const Input *in) {
    if (in->down || in->touch) ui.last_input = ui.t;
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
    touch(in);
    unsigned d = in->down;
    if (d & B_L) do_action(ACT_PREV, 0);
    if (d & B_R) do_action(ACT_NEXT, 0);
    if (d & B_SELECT) do_action(ACT_SCREENOFF, 0);
    if ((d & B_SQUARE) && ui.page != PAGE_RADIO) do_action(ACT_ALWAYSON, 0);
    if (d & B_START) goto_page(ui.page == PAGE_SETTINGS ? PAGE_PLAYING : PAGE_SETTINGS);
    if (d & B_TRIANGLE) goto_page(ui.page == PAGE_PLAYING ? PAGE_LIBRARY : PAGE_PLAYING);

    switch (ui.page) {
    case PAGE_PLAYING:
        if (d & B_OK) do_action(ACT_PLAYPAUSE, 0);
        if (d & B_BACK) goto_page(PAGE_LIBRARY);
        if (d & B_UP) do_action(ACT_REPEAT, 0);
        if (d & B_DOWN) do_action(ACT_SHUFFLE, 0);
        if (pressed(in, B_LEFT)) player_seek(ui.ps.pos - 10), ui.pos_smooth = ui.ps.pos - 10;
        if (pressed(in, B_RIGHT)) player_seek(ui.ps.pos + 10), ui.pos_smooth = ui.ps.pos + 10;
        break;
    case PAGE_LIBRARY:
        if (pressed(in, B_UP) && ui.sel > 0) ui.sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.sel < ui.br.n - 1) ui.sel++, ensure_visible();
        if (pressed(in, B_LEFT)) { ui.sel -= 6; if (ui.sel < 0) ui.sel = 0; ensure_visible(); }
        if (pressed(in, B_RIGHT)) { ui.sel += 6; if (ui.sel >= ui.br.n) ui.sel = ui.br.n - 1; if (ui.sel < 0) ui.sel = 0; ensure_visible(); }
        if (d & B_OK) open_row(ui.sel);
        if (d & B_BACK) go_up();
        break;
    case PAGE_RADIO: {
        int n = set_count(PAGE_RADIO);
        if (pressed(in, B_UP) && ui.set_sel > 0) ui.set_sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.set_sel < n - 1) ui.set_sel++, ensure_visible();
        if (d & B_OK) radio_activate(ui.set_sel);
        if ((d & B_SQUARE) && radio_menu_open(ui.set_sel)) {
            ui.set_sel = 0;
            ui.set_scroll = 0;
        }
        if (d & B_BACK) {
            if (radio_in_menu()) {
                radio_menu_close();
                ui.set_sel = 0;
                ui.set_scroll = 0;
            } else if (radio_cwd()[0]) radio_back();
            else goto_page(ui.prev_page == PAGE_RADIO ? PAGE_PLAYING : ui.prev_page);
        }
        break;
    }
    case PAGE_SETTINGS:
        if (pressed(in, B_UP) && ui.set_sel > 0) ui.set_sel--, ensure_visible();
        if (pressed(in, B_DOWN) && ui.set_sel < set_count(PAGE_SETTINGS) - 1) ui.set_sel++, ensure_visible();
        if (d & B_OK) settings_activate(ui.set_sel);
        if (d & B_RIGHT) settings_right(ui.set_sel);
        if (d & B_LEFT) settings_change(ui.set_sel, -1);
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
    fft(re, im);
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
    ui.dt = dt;
    ui.t = now;
    player_get(&ui.ps);
    if (ui.ps.track_id != ui.track_seen) {
        ui.track_seen = ui.ps.track_id;
        ui.track_t = ui.t;
        ui.pos_smooth = ui.ps.pos;
        stats_play(ui.ps.path[0] && strncmp(ui.ps.path, "http", 4) ? ui.ps.path : NULL);
    }
    if (ui.ps.status == PS_PLAYING) stats_tick(dt);
    if (ui.t - stat_save_t > 60) {
        stats_save();
        stat_save_t = ui.t;
    }
    int err = player_take_error();
    if (err) {
        char m[120];
        snprintf(m, sizeof m, tr(S_RADIO_OPEN_ERR), (unsigned)err);
        app_toast(m);
    }
    /* positions arrive per audio grain: glide between them */
    if (ui_playing()) ui.pos_smooth += dt;
    if (fabs(ui.pos_smooth - ui.ps.pos) > 0.3 || !ui_playing()) ui.pos_smooth = ui.ps.pos;

    uint8_t *cv;
    int cs, cid;
    if (ui.t - ui.track_t >= COVER_SETTLE && player_take_cover(&cv, &cs, &cid)) {
        if (ui.cover) gfx_tex_free(ui.cover);
        ui.cover = cv ? gfx_tex_load(cv, cs) : NULL;
        ui.cover_id = cid;
        free(cv);
    }
    if (ui.page_t < 1) ui.page_t = ui_clamp(ui.page_t + dt / 0.38f, 0, 1);
    if (ui.page == PAGE_RADIO) radio_rows_build();
    if (job && ui.t - job_t > JOB_DELAY) run_job();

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
    update_viz(dt);
}

void app_draw(void) {
    ui.nhits = 0;
    ui.hits_on = 1;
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
