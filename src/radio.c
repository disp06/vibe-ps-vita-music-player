/* Internet radio: station list stored as tab-separated lines (folder, name, url),
 * folders are the distinct folder names, and .m3u playlists become folders. */
#include "radio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "i18n.h"

static Station g_st[RADIO_MAX];
static int g_n;
static char g_path[512];
static char g_cwd[96];
static RRow g_rows[RADIO_MAX + 16];
static int g_nrows;
static int g_dirty = 1;
static int g_menu, g_menu_kind, g_menu_idx, g_confirm;
static char g_menu_group[96];

int is_http_url(const char *s) { return !strncmp(s, "http://", 7) || !strncmp(s, "https://", 8); }

/* trims spaces and drops characters that would break the file format */
static void clean(char *dst, const char *src, int max) {
    int o = 0;
    while (*src == ' ') src++;
    for (; *src && o < max - 1; src++) {
        if (*src == '\t' || *src == '\r' || *src == '\n') continue;
        dst[o++] = *src;
    }
    while (o > 0 && dst[o - 1] == ' ') o--;
    dst[o] = 0;
}

void radio_load(const char *path) {
    snprintf(g_path, sizeof g_path, "%s", path);
    g_n = 0;
    g_dirty = 1;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[1024];
    while (g_n < RADIO_MAX && fgets(line, sizeof line, f)) {
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        char *t2 = strchr(t1 + 1, '\t');
        if (!t2) continue;
        *t1 = 0;
        *t2 = 0;
        char *url = t2 + 1;
        url[strcspn(url, "\r\n")] = 0;
        Station *s = &g_st[g_n];
        clean(s->group, line, sizeof s->group);
        clean(s->name, t1 + 1, sizeof s->name);
        clean(s->url, url, sizeof s->url);
        if (s->url[0]) g_n++;
    }
    fclose(f);
}

void radio_save(void) {
    if (!g_path[0]) return;
    FILE *f = fopen(g_path, "wb");
    if (!f) return;
    for (int i = 0; i < g_n; i++) fprintf(f, "%s\t%s\t%s\n", g_st[i].group, g_st[i].name, g_st[i].url);
    fclose(f);
}

int radio_count(void) { return g_n; }

Station *radio_at(int i) { return i >= 0 && i < g_n ? &g_st[i] : NULL; }

int radio_add(const char *group, const char *name, const char *url) {
    if (g_n >= RADIO_MAX) return -1;
    Station *s = &g_st[g_n];
    clean(s->group, group ? group : "", sizeof s->group);
    clean(s->name, name ? name : "", sizeof s->name);
    clean(s->url, url ? url : "", sizeof s->url);
    g_dirty = 1;
    return g_n++;
}

void radio_set_name(int i, const char *name) {
    if (i < 0 || i >= g_n) return;
    clean(g_st[i].name, name, sizeof g_st[i].name);
    g_dirty = 1;
}

void radio_set_url(int i, const char *url) {
    if (i < 0 || i >= g_n) return;
    clean(g_st[i].url, url, sizeof g_st[i].url);
    g_dirty = 1;
}

void radio_remove(int i) {
    if (i < 0 || i >= g_n) return;
    memmove(&g_st[i], &g_st[i + 1], sizeof(Station) * (g_n - i - 1));
    g_n--;
    g_dirty = 1;
}

int radio_has_group(const char *group) {
    for (int i = 0; i < g_n; i++)
        if (!strcmp(g_st[i].group, group)) return 1;
    return 0;
}

void radio_rename_group(const char *from, const char *to) {
    for (int i = 0; i < g_n; i++)
        if (!strcmp(g_st[i].group, from)) clean(g_st[i].group, to, sizeof g_st[i].group);
    g_dirty = 1;
}

void radio_remove_group(const char *group) {
    int k = 0;
    for (int i = 0; i < g_n; i++)
        if (strcmp(g_st[i].group, group)) g_st[k++] = g_st[i];
    g_n = k;
    g_dirty = 1;
}

void radio_unique_group(const char *base, char *out, int max) {
    char b[96];
    clean(b, base[0] ? base : "playlist", sizeof b);
    snprintf(out, max, "%s", b);
    for (int n = 2; n < 100 && radio_has_group(out); n++) snprintf(out, max, "%s %d", b, n);
}

/* host part of the URL, used as the name of a station added without one */
void radio_host_name(const char *url, char *out, int max) {
    const char *h = strstr(url, "://");
    h = h ? h + 3 : url;
    int n = 0;
    while (h[n] && h[n] != '/' && h[n] != '?' && h[n] != ':' && n < max - 1) {
        out[n] = h[n];
        n++;
    }
    out[n] = 0;
}

int radio_import_m3u(const char *group, const char *text) {
    int added = 0;
    char pend[128] = "";
    const char *p = text;
    while (*p) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        char line[512];
        int n = (int)(e - p);
        if (n > (int)sizeof line - 1) n = sizeof line - 1;
        memcpy(line, p, n);
        line[n] = 0;
        p = *e ? e + 1 : e;

        char s[512];
        clean(s, line, sizeof s);
        if (!s[0]) continue;
        if (s[0] == '#') {
            /* #EXTINF:123,Station name */
            char *c = strchr(s, ',');
            if (!strncmp(s, "#EXTINF", 7) && c) clean(pend, c + 1, sizeof pend);
            continue;
        }
        if (!is_http_url(s)) {
            pend[0] = 0;
            continue;
        }
        char name[128];
        if (pend[0]) snprintf(name, sizeof name, "%s", pend);
        else radio_host_name(s, name, sizeof name);
        if (radio_add(group, name, s) < 0) break;
        added++;
        pend[0] = 0;
    }
    if (added) radio_save();
    g_dirty = 1;
    return added;
}

const char *radio_cwd(void) { return g_cwd; }

void radio_enter(const char *group) {
    snprintf(g_cwd, sizeof g_cwd, "%s", group);
    g_dirty = 1;
}

void radio_up(void) {
    g_cwd[0] = 0;
    g_dirty = 1;
}

static void add_row(int kind, int idx, const char *text) {
    if (g_nrows >= (int)(sizeof g_rows / sizeof *g_rows)) return;
    RRow *r = &g_rows[g_nrows++];
    r->kind = kind;
    r->idx = idx;
    snprintf(r->text, sizeof r->text, "%s", text ? text : "");
}

void radio_rows_build(void) {
    if (!g_dirty) return;
    g_dirty = 0;
    g_nrows = 0;
    if (g_menu && g_menu_kind == RR_STATION && (g_menu_idx < 0 || g_menu_idx >= g_n)) g_menu = 0;
    if (g_menu) {
        if (g_menu_kind == RR_STATION) {
            add_row(RR_MENU, MA_PLAY, tr(S_RADIO_PLAY));
            add_row(RR_MENU, MA_RENAME, tr(S_RADIO_RENAME));
            add_row(RR_MENU, MA_URL, tr(S_RADIO_URL));
        } else {
            add_row(RR_MENU, MA_OPEN, tr(S_RADIO_OPEN));
            add_row(RR_MENU, MA_RENAME, tr(S_RADIO_RENAME));
        }
        int del = g_menu_kind == RR_STATION ? S_RADIO_DELETE : S_RADIO_DELETE_FOLDER;
        add_row(RR_MENU, MA_DELETE, tr(g_confirm ? S_RADIO_SURE : del));
        add_row(RR_MENU, MA_BACK, tr(S_RADIO_BACK));
        return;
    }
    if (g_cwd[0]) add_row(RR_UP, 0, tr(S_UP));
    add_row(RR_ADD, 0, tr(S_RADIO_ADD));
    add_row(RR_ADD_M3U, 0, tr(S_RADIO_ADD_M3U));
    if (!g_cwd[0]) {
        for (int i = 0; i < g_n; i++) {
            if (!g_st[i].group[0]) continue;
            int first = 1;
            for (int k = 0; k < i && first; k++)
                if (!strcmp(g_st[k].group, g_st[i].group)) first = 0;
            if (!first) continue;
            int cnt = 0;
            for (int k = i; k < g_n; k++)
                if (!strcmp(g_st[k].group, g_st[i].group)) cnt++;
            add_row(RR_FOLDER, cnt, g_st[i].group);
        }
    }
    for (int i = 0; i < g_n; i++) {
        if (strcmp(g_st[i].group, g_cwd)) continue;
        add_row(RR_STATION, i, g_st[i].name[0] ? g_st[i].name : g_st[i].url);
    }
    if (!g_n) add_row(RR_HINT, 0, tr(S_RADIO_EMPTY));
}

int radio_row_count(void) { return g_nrows; }

const RRow *radio_row(int i) { return i >= 0 && i < g_nrows ? &g_rows[i] : NULL; }

const char *radio_row_text(int i) { return i >= 0 && i < g_nrows ? g_rows[i].text : ""; }

void radio_row_value(int i, char *buf, int max) {
    buf[0] = 0;
    if (i < 0 || i >= g_nrows) return;
    const RRow *r = &g_rows[i];
    if (r->kind == RR_FOLDER) snprintf(buf, max, tr(S_RADIO_N), r->idx);
    else if (r->kind == RR_STATION) snprintf(buf, max, "%s", g_st[r->idx].url);
}

int radio_menu_open(int row) {
    const RRow *r = radio_row(row);
    if (!r || (r->kind != RR_STATION && r->kind != RR_FOLDER)) return 0;
    g_menu = 1;
    g_menu_kind = r->kind;
    g_menu_idx = r->kind == RR_STATION ? r->idx : -1;
    snprintf(g_menu_group, sizeof g_menu_group, "%s", r->kind == RR_FOLDER ? r->text : "");
    g_confirm = 0;
    g_dirty = 1;
    return 1;
}

int radio_in_menu(void) { return g_menu; }

void radio_menu_close(void) {
    g_menu = 0;
    g_confirm = 0;
    g_dirty = 1;
}

int radio_menu_station(void) { return g_menu && g_menu_kind == RR_STATION ? g_menu_idx : -1; }

const char *radio_menu_folder(void) { return g_menu && g_menu_kind == RR_FOLDER ? g_menu_group : ""; }

void radio_set_confirm(int on) {
    g_confirm = on;
    g_dirty = 1;
}

int radio_confirm(void) { return g_confirm; }
