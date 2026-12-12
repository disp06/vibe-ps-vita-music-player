/* Minimal CUE sheet parser: FILE/TRACK/INDEX/TITLE/PERFORMER, enough for
 * FLAC+cue album rips. Only AUDIO tracks are kept. */
#include "cue.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

int is_cue_path(const char *name) {
    const char *e = strrchr(name, '.');
    return e && ieq(e, ".cue");
}

int is_m3u_path(const char *name) {
    const char *e = strrchr(name, '.');
    return e && (ieq(e, ".m3u") || ieq(e, ".m3u8"));
}

/* "  TITLE "Some Name"  " -> Some Name */
static void quoted(const char *s, char *out, int max) {
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '"') s++;
    int n = 0;
    while (*s && *s != '"' && *s != '\r' && *s != '\n' && n < max - 1) out[n++] = *s++;
    out[n] = 0;
}

static double index_sec(const char *s) {
    int mm = 0, ss = 0, ff = 0;
    if (sscanf(s, "%d:%d:%d", &mm, &ss, &ff) != 3) return -1;
    return mm * 60 + ss + ff / 75.0;
}

/* find field "word" in a line, returning the text right after it */
static const char *field(const char *line, const char *word) {
    int n = (int)strlen(word);
    if (strncmp(line, word, n)) return NULL;
    const char *p = line + n;
    if (*p && *p != ' ' && *p != '\t') return NULL;
    return p;
}

static void resolve_audio(const char *cue_path, const char *raw, char *out, int max) {
    raw += strspn(raw, " \t\"");
    int n = 0;
    char name[512];
    while (raw[n] && raw[n] != '"' && raw[n] != '\r' && raw[n] != '\n' && n < 500) { name[n] = raw[n]; n++; }
    name[n] = 0;
    /* trailing WAVE/FLAC/APE after the quoted name */
    char *sp = strchr(name, '"');
    if (sp) *sp = 0;
    if (!name[0]) { out[0] = 0; return; }
    if (name[0] == '/' || strchr(name, ':') || strchr(name, '\\')) {
        snprintf(out, max, "%s", name);
        return;
    }
    char dir[512];
    snprintf(dir, sizeof dir, "%s", cue_path);
    char *s = strrchr(dir, '/');
    if (s) *s = 0; else dir[0] = 0;
    if (!dir[0]) snprintf(out, max, "%s", name);
    else snprintf(out, max, "%s/%s", dir, name);
}

int cue_open(const char *cue_path, Cue *c) {
    memset(c, 0, sizeof *c);
    c->audio[0] = 0;
    FILE *f = fopen(cue_path, "r");
    if (!f) return -1;
    char line[600];
    int in_track = 0;
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        const char *p;
        if ((p = field(s, "FILE"))) {
            resolve_audio(cue_path, p, c->audio, sizeof c->audio);
            in_track = 0;
        } else if ((p = field(s, "TRACK"))) {
            int num = 0;
            char type[32] = "";
            if (sscanf(p, "%d %31s", &num, type) == 2 && num > 0 &&
                (ieq(type, "AUDIO") || type[0] == 0)) {
                in_track = 1;
                if (c->n == cap) {
                    cap = cap ? cap * 2 : 16;
                    c->t = realloc(c->t, sizeof(CueTrack) * cap);
                    if (!c->t) { fclose(f); return -1; }
                }
                memset(&c->t[c->n], 0, sizeof c->t[c->n]);
                c->t[c->n].num = num;
                c->t[c->n].end = -1;
                c->n++;
            }
        } else if ((p = field(s, "INDEX"))) {
            int num = 0;
            char ts[32] = "";
            if (in_track && c->n > 0 && sscanf(p, "%d %31s", &num, ts) == 2) {
                double v = index_sec(ts);
                if (num == 1 && v >= 0 && c->t[c->n - 1].start == 0) c->t[c->n - 1].start = v;
            }
        } else if ((p = field(s, "TITLE"))) {
            char buf[256];
            quoted(p, buf, sizeof buf);
            if (in_track && c->n > 0 && !c->t[c->n - 1].title[0]) snprintf(c->t[c->n - 1].title, sizeof c->t[c->n - 1].title, "%s", buf);
        } else if ((p = field(s, "PERFORMER"))) {
            char buf[256];
            quoted(p, buf, sizeof buf);
            if (in_track && c->n > 0 && !c->t[c->n - 1].performer[0]) snprintf(c->t[c->n - 1].performer, sizeof c->t[c->n - 1].performer, "%s", buf);
        }
    }
    fclose(f);
    if (c->n <= 0 || !c->audio[0]) { cue_free(c); return -1; }
    /* close track ranges: each track ends where the next one starts, the last
     * one keeps end = -1 (= until the audio file ends) */
    for (int i = 0; i < c->n; i++) {
        if (i > 0 && c->t[i].start <= 0) c->t[i].start = c->t[i - 1].end > 0 ? c->t[i - 1].end : 0;
        if (i < c->n - 1) {
            c->t[i].end = c->t[i + 1].start > c->t[i].start ? c->t[i + 1].start : c->t[i].start;
        }
    }
    return 0;
}

void cue_free(Cue *c) {
    free(c->t);
    c->t = NULL;
    c->n = 0;
}

int cue_split(const char *entry, char *audio, int amax, double *start, double *end,
              char *title, int tmax, char *performer, int pmax) {
    const char *h = strrchr(entry, '#');
    if (!h) return 0;
    int ti = atoi(h + 1);
    if (ti < 1) return 0;
    char cue_path[512];
    int n = (int)(h - entry);
    if (n >= (int)sizeof cue_path) n = sizeof cue_path - 1;
    memcpy(cue_path, entry, n);
    cue_path[n] = 0;
    if (!is_cue_path(cue_path)) return 0;
    Cue c;
    if (cue_open(cue_path, &c) != 0) return 0;
    if (ti > c.n) ti = c.n;
    CueTrack *t = &c.t[ti - 1];
    snprintf(audio, amax, "%s", c.audio);
    *start = t->start;
    *end = t->end;
    snprintf(title, tmax, "%s", t->title);
    snprintf(performer, pmax, "%s", t->performer);
    cue_free(&c);
    return 1;
}
