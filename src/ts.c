#include "ts.h"
#include <string.h>

#define PKT 188

void ts_init(TsState *t) {
    t->pid_pmt = -1;
    t->pid_audio = -1;
}

/* PAT: picks the first real program's PMT pid */
static void parse_pat(TsState *t, const uint8_t *p, int n) {
    if (n < 1 || 1 + p[0] >= n) return;
    const uint8_t *s = p + 1 + p[0];
    int sn = n - 1 - p[0];
    if (sn < 8 || s[0] != 0x00) return;
    int len = ((s[1] & 0x0F) << 8) | s[2];
    int end = 3 + len - 4;
    if (end > sn) end = sn;
    for (int i = 8; i + 4 <= end; i += 4) {
        int prog = (s[i] << 8) | s[i + 1];
        if (prog != 0) {
            t->pid_pmt = ((s[i + 2] & 0x1F) << 8) | s[i + 3];
            return;
        }
    }
}

/* PMT: the first stream of type 0x0F (AAC in ADTS) is the audio */
static void parse_pmt(TsState *t, const uint8_t *p, int n) {
    if (n < 1 || 1 + p[0] >= n) return;
    const uint8_t *s = p + 1 + p[0];
    int sn = n - 1 - p[0];
    if (sn < 12 || s[0] != 0x02) return;
    int len = ((s[1] & 0x0F) << 8) | s[2];
    int pil = ((s[10] & 0x0F) << 8) | s[11];
    int i = 12 + pil;
    int end = 3 + len - 4;
    if (end > sn) end = sn;
    while (i + 5 <= end) {
        int type = s[i];
        int pid = ((s[i + 1] & 0x1F) << 8) | s[i + 2];
        int esl = ((s[i + 3] & 0x0F) << 8) | s[i + 4];
        if (type == 0x0F && t->pid_audio < 0) t->pid_audio = pid;
        i += 5 + esl;
    }
}

int ts_next(TsState *t, const uint8_t *seg, int len, int *pos, uint8_t *out, int max) {
    while (*pos + PKT <= len) {
        const uint8_t *p = seg + *pos;
        *pos += PKT;
        if (p[0] != 0x47) {
            /* lost sync: step forward one byte and look again */
            *pos -= PKT - 1;
            continue;
        }
        int pid = ((p[1] & 0x1F) << 8) | p[2];
        int pusi = (p[1] & 0x40) != 0;
        int afc = (p[3] >> 4) & 3;
        int off = 4;
        if (afc & 2) off += 1 + p[4];
        if (!(afc & 1) || off >= PKT) continue;
        const uint8_t *pay = p + off;
        int plen = PKT - off;
        if (pusi && pid == 0) {
            parse_pat(t, pay, plen);
            continue;
        }
        if (pusi && pid == t->pid_pmt) {
            parse_pmt(t, pay, plen);
            continue;
        }
        if (pid == 0 || pid == t->pid_pmt) continue;

        int is_audio = pid == t->pid_audio;
        if (pusi) {
            if (plen < 9 || pay[0] || pay[1] || pay[2] != 1) continue;
            int sid = pay[3];
            if (!is_audio) {
                /* no PMT seen: the first PES with an audio stream id is the audio */
                if (t->pid_audio < 0 && sid >= 0xC0 && sid <= 0xDF) {
                    t->pid_audio = pid;
                    is_audio = 1;
                } else {
                    continue;
                }
            }
            int hdr = 9 + pay[8];
            if (hdr >= plen) continue;
            pay += hdr;
            plen -= hdr;
        } else if (!is_audio) {
            continue;
        }
        if (plen <= 0) continue;
        if (plen > max) plen = max;
        memcpy(out, pay, plen);
        return plen;
    }
    return 0;
}
