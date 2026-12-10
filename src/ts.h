#ifndef VIBE_TS_H
#define VIBE_TS_H
#include <stdint.h>

/* MPEG-TS demux for HLS audio: finds the PMT, then the audio PID (AAC ADTS) */
typedef struct {
    int pid_pmt;
    int pid_audio;
} TsState;

void ts_init(TsState *t);
/* walks packets of seg from *pos; returns the audio payload of the next audio
 * packet (at most max bytes, advancing *pos past it), or 0 when seg is used up */
int ts_next(TsState *t, const uint8_t *seg, int len, int *pos, uint8_t *out, int max);

#endif
