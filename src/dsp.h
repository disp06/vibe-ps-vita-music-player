#ifndef VIBE_DSP_H
#define VIBE_DSP_H
#include <stdint.h>

#define EQ_BANDS 10
#define EQ_PRESETS 10

/* what the decoder applies to the stereo stream; ver bumps on every change */
typedef struct {
    int ver;
    int eq_on;
    int warmth;
    int crossfeed, tape, hiss;
    int eq_db[EQ_BANDS];          /* -12..12 */
    int enh_on;
    int bass;                     /* 0..10 */
    int width;                    /* percent, 100 = unchanged */
    int clarity;                  /* 0..10 */
    int gain;                     /* dB, -12..6 */
} DspParams;

int dsp_preset_gains(int preset, int *db); /* built-in presets 0..EQ_PRESETS-1 */
void dsp_configure(const DspParams *p, int rate);
void dsp_reset(void);                       /* clears filter memory (new track) */
int dsp_enabled(void);
void dsp_process(int16_t *s, int frames);   /* interleaved stereo, in place */

#endif
