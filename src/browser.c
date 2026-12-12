#include "browser.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "decoder.h"
#include "cue.h"
#include "i18n.h"
#ifdef __vita__
#include <psp2/io/stat.h>
#endif

static const char *g_roots[] = {"ux0:", "uma0:", "imc0:", "xmc0:", "ur0:"};

const char *browser_device_label(const char *name) {
    if (!strcmp(name, "ux0:")) return tr(S_DEV_UX0);
    if (!strcmp(name, "uma0:")) return tr(S_DEV_UMA0);
    if (!strcmp(name, "imc0:")) return tr(S_DEV_IMC0);
    if (!strcmp(name, "xmc0:")) return tr(S_DEV_XMC0);
    if (!strcmp(name, "ur0:")) return tr(S_DEV_UR0);
    return "";
}

static void push(Browser *b, const char *name, int dir, int cue_id, int cue_track) {
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 64;
        b->e = realloc(b->e, sizeof(Entry) * b->cap);
    }
    snprintf(b->e[b->n].name, sizeof b->e[b->n].name, "%s", name);
    b->e[b->n].is_dir = dir;
    b->e[b->n].cue_id = cue_id;
    b->e[b->n].cue_track = cue_track;
    b->n++;
}

static int cmp(const void *pa, const void *pb) {
    const Entry *a = pa, *b = pb;
    if (a->is_dir != b->is_dir) return b->is_dir - a->is_dir;
    const char *x = a->name, *y = b->name;
    for (; *x && *y; x++, y++) {
        /* natural order for track numbers: compare digit runs by value */
        if (isdigit((unsigned char)*x) && isdigit((unsigned char)*y)) {
            long vx = strtol(x, (char **)&x, 10), vy = strtol(y, (char **)&y, 10);
            if (vx != vy) return vx < vy ? -1 : 1;
            x--; y--;
            continue;
        }
        int cx = tolower((unsigned char)*x), cy = tolower((unsigned char)*y);
        if (cx != cy) return cx - cy;
    }
    return (unsigned char)*x - (unsigned char)*y;
}

#ifdef __vita__
#include <psp2/io/dirent.h>
static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}
/* Talk to sceIo directly: newlib's opendir() resolves the path and stats it first,
 * which fails on some SD2Vita / exFAT folders that sceIoDopen opens fine. */
static int dopen_any(const char *path) {
    int fd = sceIoDopen(path);
    if (fd >= 0) return fd;
    int first = fd;
    const char *c = strchr(path, ':');
    if (!c || !c[1]) return first;
    /* spellings of a device child: "ux0:music", "ux0:/music", a trailing slash, Music vs music */
    int dev = (int)(c - path) + 1;
    const char *rest = c[1] == '/' ? c + 2 : c + 1;
    if (!*rest) return first;
    static const char *forms[] = {"%.*s%s", "%.*s/%s", "%.*s%s/", "%.*s/%s/"};
    for (int cap = 0; cap < 2; cap++) {
        char name[256];
        snprintf(name, sizeof name, "%s", rest);
        if (cap && name[0] >= 'a' && name[0] <= 'z') name[0] -= 32;
        for (unsigned f = 0; f < sizeof forms / sizeof *forms; f++) {
            char alt[600];
            snprintf(alt, sizeof alt, forms[f], dev, path, name);
            fd = sceIoDopen(alt);
            if (fd >= 0) return fd;
        }
    }
    /* last resort: take the exact on-disk spelling from the device root listing */
    if (strchr(rest, '/')) return first;
    char root[16];
    snprintf(root, sizeof root, "%.*s/", dev, path);
    int pd = sceIoDopen(root);
    if (pd < 0) return first;
    SceIoDirent de;
    fd = first;
    for (;;) {
        memset(&de, 0, sizeof de);
        if (sceIoDread(pd, &de) <= 0) break;
        if (ieq(de.d_name, rest)) {
            char exact[600];
            snprintf(exact, sizeof exact, "%s%s", root, de.d_name);
            fd = sceIoDopen(exact);
            break;
        }
    }
    sceIoDclose(pd);
    return fd >= 0 ? fd : first;
}
static int dir_exists(const char *p) {
    int fd = dopen_any(p);
    if (fd < 0) return 0;
    sceIoDclose(fd);
    return 1;
}
#else
static int dir_exists(const char *p) {
    DIR *d = opendir(p);
    if (!d) return 0;
    closedir(d);
    return 1;
}
#endif

int browser_last_error;

int browser_open(Browser *b, const char *path) {
    b->n = 0;
    b->ncue = 0;
    memset(b->cue_src, 0, sizeof b->cue_src);
    snprintf(b->path, sizeof b->path, "%s", path ? path : "");
    if (!b->path[0]) {
        for (unsigned i = 0; i < sizeof g_roots / sizeof *g_roots; i++) {
            char p[16];
            snprintf(p, sizeof p, "%s/", g_roots[i]);
            if (dir_exists(p)) push(b, g_roots[i], 1, 0, 0);
        }
        return 0;
    }
    char p[520];
    snprintf(p, sizeof p, "%s%s", b->path, b->path[strlen(b->path) - 1] == ':' ? "/" : "");
#ifdef __vita__
    int fd = dopen_any(p);
    if (fd < 0) { browser_last_error = fd; return -1; }
    SceIoDirent de;
    for (;;) {
        memset(&de, 0, sizeof de);
        if (sceIoDread(fd, &de) <= 0) break;
        if (de.d_name[0] == '.') continue;
        int isdir = SCE_S_ISDIR(de.d_stat.st_mode);
        if (isdir || decoder_supported(de.d_name)) push(b, de.d_name, isdir, 0, 0);
    }
    sceIoDclose(fd);
#else
    DIR *d = opendir(p);
    if (!d) { browser_last_error = -1; return -1; }
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char full[1024];
        struct stat st;
        browser_full(b, -1, full, sizeof full);
        strncat(full, de->d_name, sizeof full - strlen(full) - 1);
        int isdir = stat(full, &st) == 0 && S_ISDIR(st.st_mode);
        if (isdir || decoder_supported(de->d_name)) push(b, de->d_name, isdir, 0, 0);
    }
    closedir(d);
#endif
    /* expand cue sheets into virtual tracks (up to 4 sheets per folder);
     * the .cue entry itself is replaced by its tracks */
    for (int i = 0; i < b->n;) {
        if (b->e[i].is_dir || !is_cue_path(b->e[i].name) || b->ncue >= 4) { i++; continue; }
        char cp[1024];
        browser_full(b, i, cp, sizeof cp);
        Cue c;
        if (cue_open(cp, &c) != 0) { i++; continue; }
        int id = ++b->ncue;
        snprintf(b->cue_src[id - 1], sizeof b->cue_src[id - 1], "%s", cp);
        Entry slot = b->e[i];
        slot.cue_id = id;
        slot.cue_track = 0;
        int tn = c.n;
        /* remove the cue entry, put its tracks in its place */
        for (int k = 0; k < tn; k++) {
            char nm[300];
            if (c.t[k].title[0]) snprintf(nm, sizeof nm, "%02d. %s", c.t[k].num, c.t[k].title);
            else snprintf(nm, sizeof nm, "%02d.", c.t[k].num);
            Entry ce = slot;
            snprintf(ce.name, sizeof ce.name, "%s", nm);
            ce.cue_track = k + 1;
            if (b->n == b->cap) {
                b->cap = b->cap ? b->cap * 2 : 64;
                b->e = realloc(b->e, sizeof(Entry) * b->cap);
            }
            b->n++;
            for (int m = b->n - 1; m > i + k; m--) b->e[m] = b->e[m - 1];
            b->e[i + k] = ce;
        }
        cue_free(&c);
        i += tn;
    }
    qsort(b->e, b->n, sizeof(Entry), cmp);
    return 0;
}

/* full path of entry i; cue track entries get the raw sheet path (no #n) */
void browser_full(Browser *b, int i, char *out, int max) {
    const char *p = b->path;
    size_t n = strlen(p);
    const char *sep = (n && p[n - 1] == ':') ? "/" : (n && p[n - 1] == '/') ? "" : "/";
    if (i < 0) snprintf(out, max, "%s%s", p, sep);
    else snprintf(out, max, "%s%s%s", p, sep, b->e[i].name);
}

/* queue entry for entry i: cue tracks become "album.cue#n" */
void browser_entry_path(Browser *b, int i, char *out, int max) {
    browser_full(b, i, out, max);
    if (i >= 0 && i < b->n && b->e[i].cue_track > 0) {
        char t[32];
        snprintf(t, sizeof t, "#%d", b->e[i].cue_track);
        size_t l = strlen(out);
        snprintf(out + (l > (size_t)max - 40 ? (size_t)max - 40 : l), max - (l > (size_t)max - 40 ? (size_t)max - 40 : l), "%s", t);
    }
}

int browser_enter(Browser *b, int i) {
    char p[512], old[512];
    if (!b->path[0]) snprintf(p, sizeof p, "%s", b->e[i].name);
    else browser_full(b, i, p, sizeof p);
    snprintf(old, sizeof old, "%s", b->path);
    if (browser_open(b, p) == 0) return 0;
    int err = browser_last_error;
    browser_open(b, old); /* stay in the current folder */
    browser_last_error = err;
    return -1;
}

int browser_up(Browser *b) {
    if (!b->path[0]) return 0;
    char old[512], name[256];
    snprintf(old, sizeof old, "%s", b->path);
    char *s = strrchr(old, '/');
    if (s && s[1] == 0) { *s = 0; s = strrchr(old, '/'); }
    if (!s) { /* "ux0:" -> device list */
        snprintf(name, sizeof name, "%s", old);
        browser_open(b, "");
    } else {
        snprintf(name, sizeof name, "%s", s + 1);
        *s = 0;
        if (old[strlen(old) - 1] == ':') { /* parent is the device root */ }
        browser_open(b, old);
    }
    for (int i = 0; i < b->n; i++) if (!strcmp(b->e[i].name, name)) return i;
    return 0;
}

int browser_playlist(Browser *b, int sel, char ***paths, int *start) {
    int n = 0;
    *paths = malloc(sizeof(char *) * (b->n ? b->n : 1));
    *start = 0;
    for (int i = 0; i < b->n; i++) {
        if (b->e[i].is_dir) continue;
        if (i == sel) *start = n;
        char p[1024];
        browser_entry_path(b, i, p, sizeof p);
        (*paths)[n++] = strdup(p);
    }
    return n;
}

void browser_free_list(char **paths, int n) {
    for (int i = 0; i < n; i++) free(paths[i]);
    free(paths);
}

void browser_fake(Browser *b, const char *path, const char **names, int n) {
    b->n = 0;
    b->ncue = 0;
    snprintf(b->path, sizeof b->path, "%s", path);
    for (int i = 0; i < n; i++) {
        int dir = names[i][strlen(names[i]) - 1] == '/';
        char nm[256];
        snprintf(nm, sizeof nm, "%s", names[i]);
        if (dir) nm[strlen(nm) - 1] = 0;
        push(b, nm, dir, 0, 0);
    }
}
