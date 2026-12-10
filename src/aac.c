#include "aac.h"
#include <neaacdec.h>
#include <string.h>

/* appends source bytes to acc; -1 once the source has ended */
static int fill(AacDec *a) {
    if (a->eof) return -1;
    if (a->acc_len >= (int)sizeof a->acc) return 0;
    int n = a->src(a->ctx, a->acc + a->acc_len, (int)sizeof a->acc - a->acc_len);
    if (n <= 0) {
        a->eof = 1;
        return -1;
    }
    a->acc_len += n;
    return 0;
}

static void drop(AacDec *a, int n) {
    memmove(a->acc, a->acc + n, a->acc_len - n);
    a->acc_len -= n;
}

/* moves acc so that it starts at an ADTS header; keeps one trailing byte in case
 * the sync word is split across reads */
static void resync(AacDec *a) {
    int k = 0;
    while (k + 1 < a->acc_len && !(a->acc[k] == 0xFF && (a->acc[k + 1] & 0xF6) == 0xF0)) k++;
    if (k > 0) drop(a, k);
}

static int adts_len(const uint8_t *h) { return ((h[3] & 3) << 11) | (h[4] << 3) | (h[5] >> 5); }

/* decodes one ADTS frame into pcm; 1 = pcm ready, -1 = source ended */
static int decode_one(AacDec *a) {
    for (;;) {
        resync(a);
        if (a->acc_len >= 7) {
            int flen = adts_len(a->acc);
            if (flen < 7) {
                drop(a, 1);
                continue;
            }
            if (a->acc_len >= flen) {
                NeAACDecFrameInfo fi;
                memset(&fi, 0, sizeof fi);
                void *out = NeAACDecDecode(a->h, &fi, a->acc, flen);
                drop(a, flen);
                if (fi.error || !out || !fi.samples || fi.samples > sizeof a->pcm / sizeof a->pcm[0]) continue;
                memcpy(a->pcm, out, fi.samples * sizeof(int16_t));
                a->pcm_len = (int)fi.samples;
                a->pcm_pos = 0;
                a->rate = (int)fi.samplerate;
                a->ch = fi.channels;
                return 1;
            }
        }
        if (fill(a) != 0) return -1;
    }
}

int aac_open(AacDec *a, AacSource src, void *ctx) {
    memset(a, 0, sizeof *a);
    a->src = src;
    a->ctx = ctx;
    a->h = NeAACDecOpen();
    if (!a->h) return -1;
    NeAACDecConfigurationPtr cfg = NeAACDecGetCurrentConfiguration(a->h);
    cfg->outputFormat = FAAD_FMT_16BIT;
    NeAACDecSetConfiguration(a->h, cfg);
    for (int i = 0; i < 50 && a->acc_len < 2048; i++)
        if (fill(a) != 0) break;
    resync(a);
    if (a->acc_len < 7) return -1;
    unsigned long rate = 0;
    unsigned char ch = 0;
    if (NeAACDecInit(a->h, a->acc, a->acc_len, &rate, &ch) < 0) return -1;
    return decode_one(a) == 1 ? 0 : -1;
}

int aac_read(AacDec *a, int16_t *out, int frames) {
    if (a->ch <= 0) return 0;
    int want = frames * a->ch, got = 0;
    while (got < want) {
        if (a->pcm_pos < a->pcm_len) {
            int take = want - got;
            if (take > a->pcm_len - a->pcm_pos) take = a->pcm_len - a->pcm_pos;
            memcpy(out + got, a->pcm + a->pcm_pos, take * sizeof(int16_t));
            got += take;
            a->pcm_pos += take;
            continue;
        }
        if (decode_one(a) != 1) break;
    }
    return got / a->ch;
}

void aac_close(AacDec *a) {
    if (a->h) NeAACDecClose(a->h);
    a->h = NULL;
}
