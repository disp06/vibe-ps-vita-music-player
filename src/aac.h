#ifndef VIBE_AAC_H
#define VIBE_AAC_H
#include <stdint.h>

/* gives the next bytes of an ADTS stream; returns > 0 bytes, 0 at the end */
typedef int (*AacSource)(void *ctx, uint8_t *buf, int max);

/* AAC (ADTS) decoder on top of faad2 */
typedef struct {
    void *h;                 /* NeAACDecHandle */
    AacSource src;
    void *ctx;
    uint8_t acc[32768];      /* compressed bytes not yet decoded */
    int acc_len;
    int eof;
    int16_t pcm[16384];      /* decoded interleaved samples not yet handed out */
    int pcm_len, pcm_pos;
    int rate, ch;
} AacDec;

/* reads and decodes the first frame, so rate and ch are known afterwards */
int aac_open(AacDec *a, AacSource src, void *ctx);
/* interleaved s16 frames; returns frames, 0 at the end */
int aac_read(AacDec *a, int16_t *out, int frames);
void aac_close(AacDec *a);

#endif
