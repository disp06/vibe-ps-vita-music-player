/* Playlists: user-made track lists stored as "P name" / "F path" lines.
 * Entries are file paths; cue tracks are "album.cue#3". The page shows either
 * the list of playlists or the tracks of one of them, plus a context menu. */
#include "playlists.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "i18n.h"

typedef struct {
    char name[PL_NAME_MAX];
    char **e;
    int n, cap;
} Playlist;

static Playlist g_pl[PL_MAX];
static int g_n;
static char g_path[512];
static int g_cur = -1;          /* playlist open on the page, -1 = the list */
static PlRow g_rows[PL_MAX + 1024];
static int g_nrows;
static int g_dirty = 1;
static int g_menu, g_menu_kind, g_menu_idx, g_menu_pl, g_confirm;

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

void pl_load(const char *path) {
    snprintf(g_path, sizeof g_path, "%s", path);
    g_n = 0;
    g_cur = -1;
    g_dirty = 1;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[600];
    Playlist *cur = NULL;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == 'P' && line[1] == ' ' && g_n < PL_MAX) {
            cur = &g_pl[g_n++];
            memset(cur, 0, sizeof *cur);
            clean(cur->name, line + 2, sizeof cur->name);
        } else if (line[0] == 'F' && line[1] == ' ' && cur) {
            char p[512];
            clean(p, line + 2, sizeof p);
            if (!p[0]) continue;
            if (cur->n == cur->cap) {
                cur->cap = cur->cap ? cur->cap * 2 : 16;
                cur->e = realloc(cur->e, sizeof(char *) * cur->cap);
                if (!cur->e) { cur->n = cur->cap = 0; continue; }
            }
            cur->e[cur->n++] = strdup(p);
        }
    }
    fclose(f);
}

void pl_save(void) {
    if (!g_path[0]) return;
    FILE *f = fopen(g_path, "wb");
    if (!f) return;
    for (int i = 0; i < g_n; i++) {
        fprintf(f, "P %s\n", g_pl[i].name);
        for (int k = 0; k < g_pl[i].n; k++) fprintf(f, "F %s\n", g_pl[i].e[k]);
    }
    fclose(f);
}

int pl_count(void) { return g_n; }

const char *pl_name(int i) { return i >= 0 && i < g_n ? g_pl[i].name : ""; }

int pl_track_count(int i) { return i >= 0 && i < g_n ? g_pl[i].n : 0; }

const char *pl_track(int pi, int ti) {
    return pi >= 0 && pi < g_n && ti >= 0 && ti < g_pl[pi].n ? g_pl[pi].e[ti] : "";
}

int pl_find(const char *name) {
    for (int i = 0; i < g_n; i++)
        if (!strcmp(g_pl[i].name, name)) return i;
    return -1;
}

int pl_create(const char *name) {
    char nm[PL_NAME_MAX];
    clean(nm, name, sizeof nm);
    if (!nm[0] || g_n >= PL_MAX || pl_find(nm) >= 0) return -1;
    Playlist *p = &g_pl[g_n++];
    memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", nm);
    pl_save();
    g_dirty = 1;
    return g_n - 1;
}

int pl_rename(int i, const char *name) {
    char nm[PL_NAME_MAX];
    clean(nm, name, sizeof nm);
    if (!nm[0] || i < 0 || i >= g_n) return -1;
    int dup = pl_find(nm);
    if (dup >= 0 && dup != i) return -1;
    snprintf(g_pl[i].name, sizeof g_pl[i].name, "%s", nm);
    pl_save();
    g_dirty = 1;
    return 0;
}

void pl_delete(int i) {
    if (i < 0 || i >= g_n) return;
    for (int k = 0; k < g_pl[i].n; k++) free(g_pl[i].e[k]);
    free(g_pl[i].e);
    memmove(&g_pl[i], &g_pl[i + 1], sizeof(Playlist) * (g_n - i - 1));
    g_n--;
    if (g_cur == i) g_cur = -1;
    else if (g_cur > i) g_cur--;
    pl_save();
    g_dirty = 1;
}

void pl_add(int pi, const char *path) {
    if (pi < 0 || pi >= g_n) return;
    Playlist *p = &g_pl[pi];
    if (p->n == p->cap) {
        p->cap = p->cap ? p->cap * 2 : 16;
        p->e = realloc(p->e, sizeof(char *) * p->cap);
        if (!p->e) { p->n = p->cap = 0; return; }
    }
    char c[512];
    clean(c, path, sizeof c);
    p->e[p->n++] = strdup(c);
    pl_save();
    g_dirty = 1;
}

int pl_add_many(int pi, char **paths, int n) {
    if (pi < 0 || pi >= g_n) return 0;
    for (int i = 0; i < n; i++) pl_add(pi, paths[i]);
    return n;
}

void pl_remove(int pi, int ti) {
    if (pi < 0 || pi >= g_n || ti < 0 || ti >= g_pl[pi].n) return;
    free(g_pl[pi].e[ti]);
    memmove(&g_pl[pi].e[ti], &g_pl[pi].e[ti + 1], sizeof(char *) * (g_pl[pi].n - ti - 1));
    g_pl[pi].n--;
    pl_save();
    g_dirty = 1;
}

void pl_move(int pi, int ti, int dir) {
    if (pi < 0 || pi >= g_n) return;
    int tj = ti + dir;
    if (ti < 0 || ti >= g_pl[pi].n || tj < 0 || tj >= g_pl[pi].n) return;
    char *t = g_pl[pi].e[ti];
    g_pl[pi].e[ti] = g_pl[pi].e[tj];
    g_pl[pi].e[tj] = t;
    pl_save();
    g_dirty = 1;
}

int pl_current(void) { return g_cur; }

void pl_set_current(int i) {
    g_cur = i >= -1 && i < g_n ? i : -1;
    g_dirty = 1;
}

static void add_row(int kind, int idx, const char *text) {
    if (g_nrows >= (int)(sizeof g_rows / sizeof *g_rows)) return;
    PlRow *r = &g_rows[g_nrows++];
    r->kind = kind;
    r->idx = idx;
    snprintf(r->text, sizeof r->text, "%s", text ? text : "");
}

void pl_rows_build(void) {
    if (!g_dirty) return;
    g_dirty = 0;
    g_nrows = 0;
    if (g_menu && g_menu_kind == PLR_TRACK && (g_menu_pl < 0 || g_menu_pl >= g_n ||
        g_menu_idx < 0 || g_menu_idx >= g_pl[g_menu_pl].n)) g_menu = 0;
    if (g_menu && g_menu_kind == PLR_PLAYLIST && (g_menu_idx < 0 || g_menu_idx >= g_n)) g_menu = 0;
    if (g_menu) {
        if (g_menu_kind == PLR_TRACK) {
            add_row(PLR_MENU, PMA_PLAY, tr(S_PL_PLAY));
            if (g_menu_idx > 0) add_row(PLR_MENU, PMA_UP, tr(S_PL_MOVE_UP));
            if (g_menu_idx < g_pl[g_menu_pl].n - 1) add_row(PLR_MENU, PMA_DOWN, tr(S_PL_MOVE_DOWN));
            add_row(PLR_MENU, PMA_REMOVE, tr(S_PL_REMOVE));
        } else {
            add_row(PLR_MENU, PMA_PLAY, tr(S_PL_PLAY));
            add_row(PLR_MENU, PMA_RENAME, tr(S_PL_RENAME));
        }
        add_row(PLR_MENU, PMA_DELETE, tr(g_confirm ? S_PL_SURE : S_PL_DELETE));
        add_row(PLR_MENU, PMA_BACK, tr(S_PL_BACK));
        return;
    }
    if (g_cur >= 0) {
        add_row(PLR_UP, 0, tr(S_UP));
        add_row(PLR_ADD, 0, tr(S_PL_ADD));
        for (int k = 0; k < g_pl[g_cur].n; k++)
            add_row(PLR_TRACK, k, g_pl[g_cur].e[k]);
        if (!g_pl[g_cur].n) add_row(PLR_HINT, 0, tr(S_PL_EMPTY_TRACKS));
    } else {
        add_row(PLR_NEW, 0, tr(S_PL_NEW));
        for (int i = 0; i < g_n; i++) add_row(PLR_PLAYLIST, i, g_pl[i].name);
        if (!g_n) add_row(PLR_EMPTY, 0, tr(S_PL_EMPTY));
    }
}

int pl_row_count(void) { return g_nrows; }

const PlRow *pl_row(int i) { return i >= 0 && i < g_nrows ? &g_rows[i] : NULL; }

const char *pl_row_text(int i) { return i >= 0 && i < g_nrows ? g_rows[i].text : ""; }

void pl_row_value(int i, char *buf, int max) {
    buf[0] = 0;
    if (i < 0 || i >= g_nrows) return;
    const PlRow *r = &g_rows[i];
    if (r->kind == PLR_PLAYLIST) snprintf(buf, max, tr(S_PL_TRACKS_FMT), g_pl[r->idx].n);
    else if (r->kind == PLR_TRACK) snprintf(buf, max, "%d/%d", r->idx + 1, g_pl[g_cur].n);
}

int pl_menu_open(int row) {
    const PlRow *r = pl_row(row);
    if (!r) return 0;
    if (r->kind == PLR_PLAYLIST) {
        g_menu = 1;
        g_menu_kind = PLR_PLAYLIST;
        g_menu_idx = r->idx;
        g_menu_pl = r->idx;
    } else if (r->kind == PLR_TRACK) {
        g_menu = 1;
        g_menu_kind = PLR_TRACK;
        g_menu_idx = r->idx;
        g_menu_pl = g_cur;
    } else if (r->kind == PLR_UP || r->kind == PLR_ADD) {
        if (g_cur < 0) return 0;
        g_menu = 1;
        g_menu_kind = PLR_PLAYLIST;
        g_menu_idx = g_menu_pl = g_cur;
    } else return 0;
    g_confirm = 0;
    g_dirty = 1;
    return 1;
}

int pl_in_menu(void) { return g_menu; }

void pl_menu_close(void) {
    g_menu = 0;
    g_confirm = 0;
    g_dirty = 1;
}

/* target of the open menu: playlist index, or -1 */
int pl_menu_playlist(void) { return g_menu && g_menu_kind == PLR_PLAYLIST ? g_menu_idx : -1; }

/* target of the open track menu: playlist + track, or -1 */
int pl_menu_track_pl(void) { return g_menu && g_menu_kind == PLR_TRACK ? g_menu_pl : -1; }
int pl_menu_track(void) { return g_menu && g_menu_kind == PLR_TRACK ? g_menu_idx : -1; }

void pl_set_confirm(int on) { g_confirm = on; g_dirty = 1; }
int pl_confirm(void) { return g_confirm; }
