#include "stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATS_MAX 512

typedef struct {
    int plays;
    double secs;
    char path[400];
} Entry;

static Entry g_e[STATS_MAX];
static int g_n, g_cur = -1, g_dirty;
static char g_file[512];

void stats_load(const char *path) {
    snprintf(g_file, sizeof g_file, "%s", path);
    g_n = 0;
    g_cur = -1;
    g_dirty = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[600];
    while (g_n < STATS_MAX && fgets(line, sizeof line, f)) {
        /* plays <TAB> seconds <TAB> path */
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        char *t2 = strchr(t1 + 1, '\t');
        if (!t2) continue;
        *t1 = 0;
        *t2 = 0;
        char *path_s = t2 + 1;
        path_s[strcspn(path_s, "\r\n")] = 0;
        if (!path_s[0]) continue;
        Entry *e = &g_e[g_n++];
        e->plays = atoi(line);
        e->secs = atof(t1 + 1);
        snprintf(e->path, sizeof e->path, "%s", path_s);
    }
    fclose(f);
}

void stats_save(void) {
    if (!g_dirty || !g_file[0]) return;
    FILE *f = fopen(g_file, "wb");
    if (!f) return;
    for (int i = 0; i < g_n; i++) fprintf(f, "%d\t%.1f\t%s\n", g_e[i].plays, g_e[i].secs, g_e[i].path);
    fclose(f);
    g_dirty = 0;
}

void stats_play(const char *track) {
    g_cur = -1;
    if (!track) return; /* a stream or nothing: no local track to count */
    for (int i = 0; i < g_n; i++)
        if (!strcmp(g_e[i].path, track)) {
            g_cur = i;
            break;
        }
    if (g_cur < 0 && g_n < STATS_MAX) {
        g_cur = g_n++;
        g_e[g_cur].plays = 0;
        g_e[g_cur].secs = 0;
        snprintf(g_e[g_cur].path, sizeof g_e[g_cur].path, "%s", track);
    }
    if (g_cur >= 0) g_e[g_cur].plays++;
    g_dirty = 1;
}

void stats_tick(double seconds) {
    if (g_cur < 0 || seconds <= 0) return;
    g_e[g_cur].secs += seconds;
    g_dirty = 1;
}

void stats_totals(int *plays, double *seconds) {
    int p = 0;
    double s = 0;
    for (int i = 0; i < g_n; i++) {
        p += g_e[i].plays;
        s += g_e[i].secs;
    }
    *plays = p;
    *seconds = s;
}
