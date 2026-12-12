/* Equalizer and audio enhancer: RBJ biquads in float, soft limiter at the end.
 * Runs on the decode thread, so the filter memory is never shared. */
#include "dsp.h"
#include <math.h>
#include <string.h>

#define PIF 3.14159265f
#define NF (EQ_BANDS + 2)  /* 10 EQ bands, bass shelf, clarity shelf */
#define BASS_HZ 100.0f
#define CLARITY_HZ 7000.0f

typedef struct { float b0, b1, b2, a1, a2; } Coef;
typedef struct { float x1, x2, y1, y2; } Mem;

static const float k_band_hz[EQ_BANDS] = {31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};

/* dB per band, same order as k_band_hz */
static const int k_presets[EQ_PRESETS][EQ_BANDS] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},          /* Flat */
    {-1, 2, 4, 4, 2, -1, -1, 0, 1, 1},       /* Pop */
    {4, 3, 1, -1, -2, -1, 1, 3, 4, 4},       /* Rock */
    {3, 2, 1, 2, -2, -2, 0, 1, 2, 3},        /* Jazz */
    {4, 3, 2, 1, -1, -1, 0, 2, 3, 4},        /* Classical */
    {5, 4, 1, 0, 0, -3, -4, -3, 0, 1},       /* Dance */
    {5, 4, 1, 3, -1, -1, 1, -1, 2, 3},       /* Hip-Hop */
    {4, 4, 3, 1, 2, 2, 3, 3, 3, 2},          /* Acoustic */
    {6, 5, 4, 2, 0, 0, 0, 0, 0, 0},          /* Bass Booster */
    {-2, -2, -1, 2, 4, 4, 3, 1, 0, -1},      /* Vocal Booster */
};

static Coef g_c[NF];
static int g_on[NF];
static Mem g_m[NF][2];
static int g_eq, g_enh;
static float g_width = 1, g_gain = 1;
static int g_ms;
static int g_active, warmth;
static float dc[2], dc_step;
/* Asymmetric transfer introduces a second harmonic. Track and subtract
   just the generated DC component, leaving the dry low end intact. */
static float saturate(float x, int channel) {
    float q = x * x;
    float even = .095f * q / (1 + q);
    dc[channel] += dc_step * (even - dc[channel]);
    return x / sqrtf(1 + .20f*q) + even - dc[channel];
}

static void calc_peak(Coef *c, float f, float fs, float db) {
    float A = powf(10.0f, db / 40.0f), w = 2 * PIF * f / fs, cs = cosf(w), al = sinf(w) / 2.0f;
    float a0 = 1 + al / A;
    c->b0 = (1 + al * A) / a0;
    c->b1 = -2 * cs / a0;
    c->b2 = (1 - al * A) / a0;
    c->a1 = -2 * cs / a0;
    c->a2 = (1 - al / A) / a0;
}

static void calc_shelf(Coef *c, float f, float fs, float db, int high) {
    float A = powf(10.0f, db / 40.0f), w = 2 * PIF * f / fs, cs = cosf(w);
    float al = sinf(w) / 2.0f * sqrtf(2.0f), sA = 2 * sqrtf(A) * al, a0;
    if (!high) {
        a0 = (A + 1) + (A - 1) * cs + sA;
        c->b0 = A * ((A + 1) - (A - 1) * cs + sA) / a0;
        c->b1 = 2 * A * ((A - 1) - (A + 1) * cs) / a0;
        c->b2 = A * ((A + 1) - (A - 1) * cs - sA) / a0;
        c->a1 = -2 * ((A - 1) + (A + 1) * cs) / a0;
        c->a2 = ((A + 1) + (A - 1) * cs - sA) / a0;
    } else {
        a0 = (A + 1) - (A - 1) * cs + sA;
        c->b0 = A * ((A + 1) + (A - 1) * cs + sA) / a0;
        c->b1 = -2 * A * ((A - 1) + (A + 1) * cs) / a0;
        c->b2 = A * ((A + 1) + (A - 1) * cs - sA) / a0;
        c->a1 = 2 * ((A - 1) - (A + 1) * cs) / a0;
        c->a2 = ((A + 1) - (A - 1) * cs - sA) / a0;
    }
}

static inline float biquad(const Coef *c, Mem *m, float x) {
    float y = c->b0 * x + c->b1 * m->x1 + c->b2 * m->x2 - c->a1 * m->y1 - c->a2 * m->y2;
    m->x2 = m->x1;
    m->x1 = x;
    m->y2 = m->y1;
    m->y1 = y;
    return y;
}

static inline int16_t to_s16(float x) {
    float a = fabsf(x);
    if (a > 0.9f) {
        /* soft knee: boosted peaks bend towards full scale instead of clipping hard */
        a = 0.9f + 0.1f * tanhf((a - 0.9f) / 0.1f);
        x = x < 0 ? -a : a;
    }
    float v = x * 32767.0f;
    if (v > 32767.0f) v = 32767.0f;
    if (v < -32768.0f) v = -32768.0f;
    return (int16_t)v;
}

int dsp_preset_gains(int preset, int *db) {
    if (preset < 0 || preset >= EQ_PRESETS) return -1;
    memcpy(db, k_presets[preset], sizeof k_presets[preset]);
    return 0;
}

/* Circular stereo delay followed by a 700 Hz one-pole filter. */
static float delay[64][2], low[2], pole;
static int head, length;
static void clear_feed(void) {
    memset(delay, 0, sizeof delay);
    low[0] = low[1] = 0;
    head = 0;
}

void dsp_configure(const DspParams *p, int rate) {
    float fs = rate > 0 ? (float)rate : 44100.0f, nyq = 0.45f * fs;
    memset(g_on, 0, sizeof g_on);
    g_eq = p->eq_on;
    g_enh = p->enh_on;
    if (g_eq) {
        for (int b = 0; b < EQ_BANDS; b++) {
            float db = (float)p->eq_db[b];
            if (fabsf(db) < 0.05f || k_band_hz[b] > nyq) continue;
            calc_peak(&g_c[b], k_band_hz[b], fs, db);
            g_on[b] = 1;
        }
    }
    g_width = 1;
    g_gain = 1;
    g_ms = 0;
    if (g_enh) {
        float bass = p->bass * 1.2f, clar = p->clarity * 0.8f;
        if (bass >= 0.05f) {
            calc_shelf(&g_c[EQ_BANDS], BASS_HZ, fs, bass, 0);
            g_on[EQ_BANDS] = 1;
        }
        if (clar >= 0.05f && CLARITY_HZ < nyq) {
            calc_shelf(&g_c[EQ_BANDS + 1], CLARITY_HZ, fs, clar, 1);
            g_on[EQ_BANDS + 1] = 1;
        }
        g_width = p->width / 100.0f;
        g_ms = p->width != 100;
        g_gain = powf(10.0f, p->gain / 20.0f);
    }
    int n = p->crossfeed ? (int)(fs * .00025f + .5f) : 0;
    if (n > 64) n = 64;
    if (length != n) clear_feed();
    length = n;
    pole = 1 - expf(-2 * PIF * 700 / fs);
    if (p->warmth != warmth) dc[0] = dc[1] = 0;
    warmth = p->warmth;
    dc_step = 1 - expf(-2 * PIF * 8 / fs);
    g_active = warmth || g_eq || g_enh || length;
}

void dsp_reset(void) { dc[0] = dc[1] = 0; clear_feed(); memset(g_m, 0, sizeof g_m); }

int dsp_enabled(void) { return g_active; }

void dsp_process(int16_t *s, int frames) {
    if (!g_active) return;
    for (int i = 0; i < frames; i++) {
        float l = s[2 * i] * (1 / 32768.0f), r = s[2 * i + 1] * (1 / 32768.0f);
        for (int k = 0; k < NF; k++) {
            if (!g_on[k]) continue;
            l = biquad(&g_c[k], &g_m[k][0], l);
            r = biquad(&g_c[k], &g_m[k][1], r);
        }
        if (g_ms) {
            float m = 0.5f * (l + r), d = 0.5f * (l - r) * g_width;
            l = m + d;
            r = m - d;
        }
        if (g_enh) {
            l *= g_gain;
            r *= g_gain;
        }
        if (length) {
            for (int c = 0; c < 2; ++c)
                low[c] += pole * (delay[head][c] - low[c]);
            delay[head][0] = l;
            delay[head][1] = r;
            if (++head == length) head = 0;
            l = .84f * l + .16f * low[1];
            r = .84f * r + .16f * low[0];
        }
        if (warmth) {
            l = saturate(l, 0);
            r = saturate(r, 1);
        }
        s[2 * i] = to_s16(l);
        s[2 * i + 1] = to_s16(r);
    }
}
