/* HLS radio (.m3u8): a live or VOD playlist of MPEG-TS segments with AAC audio.
 * A master playlist is followed to its first variant. Segments are fetched in
 * order and demuxed (ts.c); the live playlist is re-read when it runs out.
 * Encrypted (AES) playlists are not supported. */
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aac.h"
#include "decoder.h"
#include "net.h"
#include "ts.h"

#define PL_SIZE (64 * 1024)
#define SEG_SIZE (2 * 1024 * 1024)
#define MAX_SEGS 32
#define URL_MAX 400
#define LIVE_WAIT_US (2 * 1000 * 1000)

typedef struct {
    char media[URL_MAX];     /* playlist being read (the variant after a master) */
    char query[256];         /* query of the URL as entered, kept for tokenised links */
    char last[URL_MAX];      /* last segment taken */
    char segs[MAX_SEGS][URL_MAX];
    int nseg;
    int ended;
    char *pl, *seg;         /* playlist text and current segment bytes */
    int seg_len, seg_pos;
    TsState ts;
    uint8_t pend[256];       /* audio bytes from the last TS packet */
    int pend_len, pend_pos;
    AacDec aac;
} HlsState;

static void trim(char *s) {
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
}

/* absolute form of a playlist entry, relative to the playlist it came from */
static void resolve(const char *base, const char *rel, const char *query, char *out) {
    if (!strncmp(rel, "http://", 7) || !strncmp(rel, "https://", 8)) {
        snprintf(out, URL_MAX, "%s", rel);
        return;
    }
    char b[URL_MAX];
    snprintf(b, sizeof b, "%s", base);
    char *q = strchr(b, '?');
    if (q) *q = 0;
    const char *sl = strstr(b, "://");
    sl = sl ? sl + 3 : b;
    int n;
    if (rel[0] == '/') {
        const char *h = strchr(sl, '/');
        n = h ? (int)(h - b) : (int)strlen(b);
    } else {
        const char *last = strrchr(b, '/');
        n = last && last >= sl ? (int)(last - b) + 1 : (int)strlen(b);
    }
    int keep = strchr(rel, '?') == NULL && query[0];
    snprintf(out, URL_MAX, "%.*s%s%s", n, b, rel, keep ? query : "");
}

/* first playlist entry (a line that is not a tag) after p */
static int next_uri(const char *p, char *out, int max) {
    while (*p) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        int n = (int)(e - p);
        if (n > max - 1) n = max - 1;
        memcpy(out, p, n);
        out[n] = 0;
        trim(out);
        if (out[0] && out[0] != '#') return 1;
        p = *e ? e + 1 : e;
    }
    return 0;
}

static void parse_media(HlsState *h) {
    h->nseg = 0;
    const char *p = h->pl;
    while (*p) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        char line[URL_MAX];
        int n = (int)(e - p);
        if (n > URL_MAX - 1) n = URL_MAX - 1;
        memcpy(line, p, n);
        line[n] = 0;
        trim(line);
        if (line[0] && line[0] != '#') {
            /* keep the newest MAX_SEGS entries of a long live window */
            if (h->nseg == MAX_SEGS) {
                memmove(h->segs[0], h->segs[1], sizeof h->segs[0] * (MAX_SEGS - 1));
                h->nseg--;
            }
            resolve(h->media, line, h->query, h->segs[h->nseg++]);
        }
        p = *e ? e + 1 : e;
    }
}

/* 1 = master playlist (media is now its variant), 0 = media playlist read, -1 = failed */
static int load_playlist(HlsState *h) {
    int status = 0;
    if (net_get(h->media, h->pl, PL_SIZE, &status) <= 0) return -1;
    char *m = strstr(h->pl, "#EXT-X-STREAM-INF");
    if (m) {
        char line[URL_MAX], url[URL_MAX];
        if (!next_uri(m, line, sizeof line)) return -1;
        resolve(h->media, line, h->query, url);
        snprintf(h->media, URL_MAX, "%s", url);
        return 1;
    }
    parse_media(h);
    h->ended = strstr(h->pl, "#EXT-X-ENDLIST") != NULL;
    return 0;
}

/* the segment after the last one taken; live streams start near the newest */
static int peek_next(HlsState *h, char *out) {
    int idx = -1;
    if (h->last[0])
        for (int i = 0; i < h->nseg; i++)
            if (!strcmp(h->segs[i], h->last)) {
                idx = i + 1;
                break;
            }
    if (idx < 0) idx = h->nseg > 3 ? h->nseg - 3 : 0;
    if (idx >= h->nseg) return 0;
    snprintf(out, URL_MAX, "%s", h->segs[idx]);
    return 1;
}

static int wait_for_segments(HlsState *h) {
    char url[URL_MAX];
    for (int tries = 0; tries < 8; tries++) {
        sceKernelDelayThread(LIVE_WAIT_US);
        if (load_playlist(h) == 0 && peek_next(h, url)) return 1;
    }
    return 0;
}

static int src_hls(void *ctx, uint8_t *buf, int max) {
    HlsState *h = ctx;
    for (int guard = 0; guard < 100000; guard++) {
        if (h->pend_pos < h->pend_len) {
            int k = h->pend_len - h->pend_pos;
            if (k > max) k = max;
            memcpy(buf, h->pend + h->pend_pos, k);
            h->pend_pos += k;
            return k;
        }
        if (h->seg_pos < h->seg_len) {
            int n = ts_next(&h->ts, (const uint8_t *)h->seg, h->seg_len, &h->seg_pos, h->pend, sizeof h->pend);
            if (n > 0) {
                h->pend_len = n;
                h->pend_pos = 0;
            }
            continue;
        }
        char url[URL_MAX];
        if (!peek_next(h, url)) {
            if (h->ended || !wait_for_segments(h)) return 0;
            continue;
        }
        snprintf(h->last, sizeof h->last, "%s", url);
        int status = 0;
        int n = net_get(url, h->seg, SEG_SIZE, &status);
        h->seg_len = n > 0 ? n : 0;
        h->seg_pos = 0;
    }
    return 0;
}

static void h_free(HlsState *h) {
    if (!h) return;
    free(h->pl);
    free(h->seg);
    free(h);
}

static int h_open(Decoder *d, const char *url, TrackInfo *ti) {
    if (!net_online()) return -1;
    HlsState *h = calloc(1, sizeof *h);
    if (!h) return -1;
    h->pl = malloc(PL_SIZE);
    h->seg = malloc(SEG_SIZE);
    if (!h->pl || !h->seg) {
        h_free(h);
        return -1;
    }
    snprintf(h->media, sizeof h->media, "%s", url);
    const char *q = strchr(url, '?');
    if (q) snprintf(h->query, sizeof h->query, "%s", q);
    ts_init(&h->ts);

    int ok = -1;
    for (int k = 0; k < 3 && ok != 0; k++) {
        int r = load_playlist(h);
        if (r < 0) break;
        if (r == 0) ok = h->nseg && !strstr(h->pl, "METHOD=AES") ? 0 : -1;
    }
    if (ok != 0 || aac_open(&h->aac, src_hls, h) != 0) {
        if (h->aac.h) aac_close(&h->aac);
        h_free(h);
        return -1;
    }
    ti->rate = h->aac.rate;
    ti->channels = h->aac.ch;
    ti->bits = 16;
    ti->total = 0;
    ti->bitrate = 0;
    ti->codec = "HLS AAC";
    snprintf(ti->artist, sizeof ti->artist, "%s", "Internet radio");
    d->priv = h;
    return 0;
}

static int h_read(Decoder *d, int16_t *out, int frames) {
    HlsState *h = d->priv;
    if (!h) return -1;
    return aac_read(&h->aac, out, frames);
}

static int h_seek(Decoder *d, int64_t frame) { return -1; }

static void h_close(Decoder *d) {
    HlsState *h = d->priv;
    if (!h) return;
    aac_close(&h->aac);
    h_free(h);
    d->priv = NULL;
}

const Decoder dec_hls = {h_open, h_read, h_seek, h_close, NULL, NULL};
