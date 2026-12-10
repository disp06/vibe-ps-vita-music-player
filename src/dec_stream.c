/* Internet radio over HTTP(S): AAC (ADTS) or MP3 served as a plain stream. The codec
 * is sniffed from the first bytes. Dropped connections are reopened a few times;
 * ICY StreamTitle updates come through the meta hook. Streams have no length, so
 * seeking is not possible. */
#include <mpg123.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aac.h"
#include "decoder.h"
#include "net.h"

enum { CODEC_MP3 = 1, CODEC_AAC = 2 };

typedef struct {
    NetStream ns;
    char url[400];
    int fails;
    char title[256];
    int title_new;
    int codec;
    int ch;                  /* MP3 channels */
    uint8_t pre[8192];       /* bytes read while sniffing, handed out first */
    int pre_len, pre_pos;
    mpg123_handle *mh;
    AacDec *aac;
} StreamState;

static int g_inited;

static void parse_meta(StreamState *s) {
    /* block looks like: StreamTitle='Artist - Song';StreamUrl='';  */
    const char *p = strstr(s->ns.meta, "StreamTitle='");
    if (!p) return;
    p += 13;
    const char *e = strstr(p, "';");
    if (!e) e = p + strlen(p);
    char t[256];
    int n = (int)(e - p);
    if (n > (int)sizeof t - 1) n = sizeof t - 1;
    memcpy(t, p, n);
    t[n] = 0;
    if (!t[0]) return;
    ti_set(s->title, t, sizeof s->title);
    s->title_new = 1;
}

static int reconnect(StreamState *s) {
    net_stream_close(&s->ns);
    return net_stream_open(&s->ns, s->url, NULL);
}

/* the compressed bytes of the stream: sniffed bytes first, then the network,
 * reconnecting a few times when the connection drops; 0 = the stream is over */
static int src_net(void *ctx, uint8_t *buf, int max) {
    StreamState *s = ctx;
    if (s->pre_pos < s->pre_len) {
        int k = s->pre_len - s->pre_pos;
        if (k > max) k = max;
        memcpy(buf, s->pre + s->pre_pos, k);
        s->pre_pos += k;
        return k;
    }
    for (;;) {
        int n = net_stream_read(&s->ns, buf, max);
        if (s->ns.meta_new) {
            s->ns.meta_new = 0;
            parse_meta(s);
        }
        if (n > 0) {
            s->fails = 0;
            return n;
        }
        if (++s->fails > 3 || reconnect(s) != 0) return 0;
    }
}

static int open_aac(StreamState *s, TrackInfo *ti) {
    s->aac = calloc(1, sizeof *s->aac);
    if (!s->aac || aac_open(s->aac, src_net, s) != 0) return -1;
    ti->rate = s->aac->rate;
    ti->channels = s->aac->ch;
    ti->codec = "AAC stream";
    return 0;
}

static int open_mp3(StreamState *s, TrackInfo *ti) {
    int err = 0;
    s->mh = mpg123_new(NULL, &err);
    if (!s->mh) return -1;
    mpg123_format_none(s->mh);
    const long *rates;
    size_t nr;
    mpg123_rates(&rates, &nr);
    for (size_t i = 0; i < nr; i++) mpg123_format(s->mh, rates[i], MPG123_MONO | MPG123_STEREO, MPG123_ENC_SIGNED_16);
    mpg123_open_feed(s->mh);

    uint8_t buf[4096];
    unsigned char tmp[4096];
    for (int tries = 0; tries < 200; tries++) {
        size_t done = 0;
        int r = mpg123_decode(s->mh, NULL, 0, tmp, sizeof tmp, &done);
        if (r == MPG123_NEW_FORMAT) break;
        if (r == MPG123_NEED_MORE) {
            int n = src_net(s, buf, sizeof buf);
            if (n <= 0) break;
            mpg123_feed(s->mh, buf, n);
        } else if (r != MPG123_OK) break;
    }
    long rate = 0;
    int ch = 0, enc = 0;
    if (mpg123_getformat(s->mh, &rate, &ch, &enc) != MPG123_OK || rate <= 0 || ch <= 0) return -1;
    mpg123_format_none(s->mh);
    mpg123_format(s->mh, rate, ch, MPG123_ENC_SIGNED_16);
    s->ch = ch;
    ti->rate = (int)rate;
    ti->channels = ch;
    ti->codec = "MP3 stream";
    return 0;
}

static void s_close_state(StreamState *s) {
    if (s->mh) {
        mpg123_close(s->mh);
        mpg123_delete(s->mh);
    }
    if (s->aac) {
        aac_close(s->aac);
        free(s->aac);
    }
    net_stream_close(&s->ns);
    free(s);
}

static int s_open(Decoder *d, const char *url, TrackInfo *ti) {
    if (!g_inited) {
        mpg123_init();
        g_inited = 1;
    }
    if (!net_online()) return -1;
    StreamState *s = calloc(1, sizeof *s);
    if (!s) return -1;
    snprintf(s->url, sizeof s->url, "%s", url);
    if (net_stream_open(&s->ns, s->url, NULL) != 0) {
        free(s);
        return -1;
    }
    for (int tries = 0; tries < 50 && s->pre_len < 4096; tries++) {
        int n = net_stream_read(&s->ns, s->pre + s->pre_len, sizeof s->pre - s->pre_len);
        if (s->ns.meta_new) {
            s->ns.meta_new = 0;
            parse_meta(s);
        }
        if (n <= 0) break;
        s->pre_len += n;
    }

    /* an ADTS sync word near the start means AAC; MP3 never uses layer bits 00 */
    int aac = 0;
    for (int i = 0; i + 1 < s->pre_len && i < 8192; i++)
        if (s->pre[i] == 0xFF && (s->pre[i + 1] & 0xF6) == 0xF0) { aac = 1; break; }
    s->codec = aac ? CODEC_AAC : CODEC_MP3;
    if ((aac ? open_aac(s, ti) : open_mp3(s, ti)) != 0) {
        s_close_state(s);
        return -1;
    }
    ti->bits = 16;
    ti->total = 0;
    ti->bitrate = 0;
    snprintf(ti->artist, sizeof ti->artist, "%s", "Internet radio");
    d->priv = s;
    return 0;
}

static int s_read(Decoder *d, int16_t *out, int frames) {
    StreamState *s = d->priv;
    if (!s) return -1;
    int got;
    if (s->codec == CODEC_AAC) {
        got = aac_read(s->aac, out, frames);
    } else {
        size_t want = (size_t)frames * s->ch * 2, bytes = 0;
        uint8_t buf[4096];
        for (int guard = 0; bytes < want && guard < 10000; guard++) {
            size_t done = 0;
            int r = mpg123_decode(s->mh, NULL, 0, (unsigned char *)out + bytes, want - bytes, &done);
            bytes += done;
            if (r == MPG123_NEED_MORE) {
                int n = src_net(s, buf, sizeof buf);
                if (n <= 0) break;
                mpg123_feed(s->mh, buf, n);
            } else if (r != MPG123_OK && r != MPG123_NEW_FORMAT) {
                break;
            }
        }
        got = (int)(bytes / (size_t)(s->ch * 2));
    }
    if (s->ns.meta_new) {
        s->ns.meta_new = 0;
        parse_meta(s);
    }
    return got;
}

static int s_seek(Decoder *d, int64_t frame) { return -1; }

static void s_close(Decoder *d) {
    StreamState *s = d->priv;
    if (!s) return;
    s_close_state(s);
    d->priv = NULL;
}

static int s_meta(Decoder *d, char *title, int max) {
    StreamState *s = d->priv;
    if (!s || !s->title_new) return 0;
    s->title_new = 0;
    snprintf(title, max, "%s", s->title);
    return 1;
}

const Decoder dec_stream = {s_open, s_read, s_seek, s_close, NULL, s_meta};
