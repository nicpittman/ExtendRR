/* fade_dsp.h -- ExtendRR: one mixer channel turned down and up, its bass, mids and highs taken out, in the
 * finished samples of the channel (automix). Plain C, no player addresses: tests/host_fade_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One thread gives orders (fade_order, fade_tone, fade_echo), the audio thread carries them out (fade_block). An order is one
 * 64-bit word, so the audio thread always sees a whole one and never waits. Every change is a straight
 * line over at least FADE_MIN_MS, moved on with every sample and starting from what is heard now.
 *   volume 1, bass, mids and highs 1: the samples are not touched at all (not multiplied by 1: not touched).
 *   volume 0: the samples are 0.
 *   bass: two equal low shelves, y = x - c * (what a 12 dB per octave high-pass takes away), c = 0 .. 1.
 *     c = 0 is x itself, so the filter comes in and goes out without a click. c = 1 is a 24 dB per octave
 *     high-pass at FADE_BASS_HZ (-6 dB there, about -48 dB two octaves lower).
 *   mids and highs: one more filter for both, at FADE_MID_HZ: y = x - m * (its band) - h * (all above it), m, h = 0 .. 1. With both
 *     at 0 that is x itself again. m = 1: a wide dip, -7 dB an octave away from its middle. h = 1: -4 dB at 4.4 kHz, -9 dB at 9 kHz.
 *   echo: the last beat of the song without its bass, again and again, each time FADE_ECHO_BACK as loud: echo_dsp.h.
 * The same order again only says "still here": the line goes on as it was. An order is good for FADE_LEASE_MS. If the thread that gives them stops, the channel goes back to
 * volume, bass, mids and highs 1 by itself, over FADE_BACK_MS: it is never left silent. */
#ifndef FADE_DSP_H
#define FADE_DSP_H
#include <stdint.h>
#include <string.h>

#define FADE_RATE     44100                      /* the mixer's rate: DjEngineIF::OVER_SAMPLING_RATE */
#define FADE_MIN_MS   20
#define FADE_LEASE_MS 2000
#define FADE_BACK_MS  1000
#define FADE_BASS_HZ  200.0f
#define FADE_MID_HZ   1100.0f
#define FADE_MID_K    3.0f                       /* 1 / Q: wide */

#if defined(__ARM_NEON) || defined(__ARM_NEON__)  /* as the player's own mixer; NEON also turns denormals into 0 */
#include <arm_neon.h>
typedef float32x2_t fade_f2;
#define F2_ADD(a, b) vadd_f32(a, b)
#define F2_SUB(a, b) vsub_f32(a, b)
#define F2_MUL(a, k) vmul_n_f32(a, k)
#define F2_LOAD(p)   vld1_f32(p)
#define F2_STORE(p, v) vst1_f32(p, v)
#define F2_ZERO      vdup_n_f32(0.0f)
#else
typedef float fade_f2 __attribute__((vector_size(8)));
#define F2_ADD(a, b) ((a) + (b))
#define F2_SUB(a, b) ((a) - (b))
#define F2_MUL(a, k) ((a) * (fade_f2){ (k), (k) })
static inline fade_f2 F2_LOAD(const float *p) { fade_f2 v; memcpy(&v, p, 8); return v; }
static inline void F2_STORE(float *p, fade_f2 v) { memcpy(p, &v, 8); }
#define F2_ZERO      ((fade_f2){ 0.0f, 0.0f })
#endif

typedef struct { float now, to, step; int left; } fade_line;
static inline void fade_aim(fade_line *l, float to, int samples)
{
    if (l->to == to && !l->left && l->now == to) return;
    l->to = to; l->left = samples; l->step = (to - l->now) / (float)samples;
}
static inline float fade_next(fade_line *l)
{
    if (l->left) { l->left--; l->now = l->left ? l->to - l->step * (float)l->left : l->to; }
    return l->now;
}
/* g = tan(pi * f / rate), k = 1 / Q: a state variable filter, exact at low frequencies in float. a1, a2: its memory */
typedef struct { float q1, q2, q3, k; } fade_filter;
static inline fade_filter fade_filter_at(float hz, float k)
{
    const float p = 3.14159265f * hz / (float)FADE_RATE, g = p + p * p * p / 3.0f, q1 = 1.0f / (1.0f + g * (g + k));
    return (fade_filter){ q1, g * q1, g * g * q1, k };
}
static inline void fade_split(const fade_filter *f, fade_f2 y, fade_f2 *a1, fade_f2 *a2, fade_f2 *band, fade_f2 *low)      /* y = what is above + k * band + low */
{
    fade_f2 d = F2_SUB(y, *a2);
    *band = F2_ADD(F2_MUL(*a1, f->q1), F2_MUL(d, f->q2));
    *low = F2_ADD(*a2, F2_ADD(F2_MUL(*a1, f->q2), F2_MUL(d, f->q3)));
    *a1 = F2_SUB(F2_ADD(*band, *band), *a1);
    *a2 = F2_SUB(F2_ADD(*low, *low), *a2);
}
static inline int fade_sane(fade_f2 a, fade_f2 b)        /* 0: a sample that is not a number got into it */
{
    float m[4]; F2_STORE(m, a); F2_STORE(m + 2, b);
    for (int i = 0; i < 4; i++) if (!(m[i] < 1e6f && m[i] > -1e6f)) return 0;
    return 1;
}
#include "echo_dsp.h"

typedef struct {
    uint64_t order;                              /* written by the thread that gives orders         */
    uint32_t heard;                              /* written by the audio thread: volume | bass << 16 */
    uint32_t lost;                               /* times the orders stopped                        */
    /* audio thread only */
    unsigned seq; int age;                       /* the order carried out, samples since it came    */
    uint64_t what; int gave_up;                  /* its volume, bass and time; the orders stopped   */
    fade_line vol, cut;                          /* cut = c above: 0 bass as it is, 1 out           */
    fade_f2 a1[2], a2[2];                        /* the two filters' memory                         */
    uint64_t tone; uint32_t tones;               /* as order and heard, for the mids and the highs  */
    unsigned tseq; fade_line eq[2]; fade_f2 b1, b2;      /* audio thread: m and h above, their filter */
    struct fade_echo echo;                       /* echo_dsp.h                                      */
} fade_ch;

static inline float fade_unit(float v) { return v >= 1.0f ? 1.0f : v > 0.0f ? v : 0.0f; }   /* not a number: 0 */
static inline float fade_root(float v)            /* square root by Newton: no libm in the library's audio code */
{
    if (v <= 0.0f) return 0.0f;
    float r = v < 0.01f ? 0.1f : 1.0f;
    for (int i = 0; i < 12; i++) r = 0.5f * (r + v / r);
    return r > 1.0f ? 1.0f : r;
}

/* volume and bass 0 .. 1 (bass = what is left of it, as a gain), ms to get there. Any one thread. */
static inline void fade_order(fade_ch *c, float volume, float bass, int ms)
{
    uint64_t was = __atomic_load_n(&c->order, __ATOMIC_RELAXED);
    unsigned seq = ((unsigned)(was >> 48) + 1u) & 0xffffu;
    if (!seq) seq = 1;
    if (volume != volume) volume = 1.0f;         /* a wrong number must never make a silence */
    if (bass != bass) bass = 1.0f;
    ms = ms < FADE_MIN_MS ? FADE_MIN_MS : ms > 65535 ? 65535 : ms;
    uint64_t w = (uint64_t)(fade_unit(volume) * 65535.0f + 0.5f) | (uint64_t)(fade_unit(bass) * 65535.0f + 0.5f) << 16 |
                 (uint64_t)ms << 32 | (uint64_t)seq << 48;
    __atomic_store_n(&c->order, w, __ATOMIC_RELEASE);
}

/* what is left of mids and highs, 0 .. 1. The same thread as fade_order */
static inline void fade_tone(fade_ch *c, float mid, float high, int ms)
{
    unsigned seq = ((unsigned)(__atomic_load_n(&c->tone, __ATOMIC_RELAXED) >> 48) + 1u) & 0xffffu;
    if (!seq) seq = 1;
    if (mid != mid) mid = 1.0f;
    if (high != high) high = 1.0f;
    ms = ms < FADE_MIN_MS ? FADE_MIN_MS : ms > 65535 ? 65535 : ms;
    uint64_t w = (uint64_t)(fade_unit(mid) * 65535.0f + 0.5f) | (uint64_t)(fade_unit(high) * 65535.0f + 0.5f) << 16 | (uint64_t)ms << 32 | (uint64_t)seq << 48;
    __atomic_store_n(&c->tone, w, __ATOMIC_RELEASE);
}

/* The audio thread, once per block: n stereo samples in place. */
static inline void fade_block(fade_ch *c, float *x, int n)
{
    uint64_t w = __atomic_load_n(&c->order, __ATOMIC_ACQUIRE);
    unsigned seq = (unsigned)(w >> 48);
    if (n <= 0) return;
    uint64_t tw = __atomic_load_n(&c->tone, __ATOMIC_ACQUIRE);
    if ((unsigned)(tw >> 48) != c->tseq) {
        int s = (int)((int64_t)(tw >> 32 & 0xffff) * FADE_RATE / 1000);
        float m = 1.0f - (float)(tw & 0xffff) / 65535.0f, h = 1.0f - (float)(tw >> 16 & 0xffff) / 65535.0f;
        c->tseq = (unsigned)(tw >> 48);
        if (m != c->eq[0].to || c->gave_up) fade_aim(&c->eq[0], m, s);
        if (h != c->eq[1].to || c->gave_up) fade_aim(&c->eq[1], h, s);
    }
    if (echo_order(&c->echo)) fade_aim(&c->vol, 0.0f, FADE_ECHO_RAMP);           /* from here on only the echo of it */
    if (seq != c->seq) {
        int ms = (int)(w >> 32 & 0xffff), s = (int)((int64_t)ms * FADE_RATE / 1000);
        float v = (float)(w & 0xffff) / 65535.0f, b = (float)(w >> 16 & 0xffff) / 65535.0f;
        if (!c->seq) { c->vol.now = c->vol.to = 1.0f; }          /* the first order of all */
        c->seq = seq; c->age = 0;
        if (c->what != (w & 0xffffffffffffull) || c->gave_up) { fade_aim(&c->vol, v, s); fade_aim(&c->cut, 1.0f - fade_root(b), s); }
        c->what = w & 0xffffffffffffull; c->gave_up = 0;
    } else if (!seq) return;                                      /* never used */
    int plain = c->vol.to == 1.0f && c->cut.to == 0.0f && c->eq[0].to == 0.0f && c->eq[1].to == 0.0f;
    if (plain && !c->vol.left && !c->cut.left && !c->eq[0].left && !c->eq[1].left && !c->echo.on) return;            /* back at the player's own samples */
    if (!plain && (c->age += n) > FADE_LEASE_MS * (FADE_RATE / 100) / 10) {
        const int back = FADE_BACK_MS * (FADE_RATE / 100) / 10;
        fade_aim(&c->vol, 1.0f, back); fade_aim(&c->cut, 0.0f, back); fade_aim(&c->eq[0], 0.0f, back); fade_aim(&c->eq[1], 0.0f, back);
        if (!c->gave_up) echo_close(&c->echo);
        c->gave_up = 1; __atomic_store_n(&c->lost, c->lost + 1, __ATOMIC_RELAXED);
    }
    if (c->cut.left || c->cut.now != 0.0f) {
        const fade_filter f = fade_filter_at(FADE_BASS_HZ, 1.41421356f);
        for (int i = 0; i < n; i++) {
            fade_f2 y = F2_LOAD(x + 2 * i), band, low;
            float cut = fade_next(&c->cut);
            for (int s = 0; s < 2; s++) { fade_split(&f, y, &c->a1[s], &c->a2[s], &band, &low); y = F2_SUB(y, F2_MUL(F2_ADD(F2_MUL(band, f.k), low), cut)); }
            F2_STORE(x + 2 * i, y);
        }
        if (!fade_sane(c->a1[0], c->a2[0]) || !fade_sane(c->a1[1], c->a2[1]) || (!c->cut.left && c->cut.now == 0.0f)) for (int s = 0; s < 2; s++) c->a1[s] = c->a2[s] = F2_ZERO;
    }
    if (c->eq[0].left || c->eq[1].left || c->eq[0].now != 0.0f || c->eq[1].now != 0.0f) {
        const fade_filter f = fade_filter_at(FADE_MID_HZ, FADE_MID_K);
        for (int i = 0; i < n; i++) {
            fade_f2 y = F2_LOAD(x + 2 * i), band, low;
            float m = fade_next(&c->eq[0]), h = fade_next(&c->eq[1]);
            fade_split(&f, y, &c->b1, &c->b2, &band, &low);
            band = F2_MUL(band, f.k);
            F2_STORE(x + 2 * i, F2_SUB(F2_SUB(y, F2_MUL(band, m)), F2_MUL(F2_SUB(F2_SUB(y, band), low), h)));
        }
        if (!fade_sane(c->b1, c->b2) || (!c->eq[0].left && !c->eq[1].left && c->eq[0].now == 0.0f && c->eq[1].now == 0.0f)) c->b1 = c->b2 = F2_ZERO;
    }
    if (c->echo.on) echo_listen(&c->echo, x, n);
    if (!c->vol.left && c->vol.now == 0.0f) memset(x, 0, (size_t)n * 8);
    else if (c->vol.left || c->vol.now != 1.0f) for (int i = 0; i < n; i++) F2_STORE(x + 2 * i, F2_MUL(F2_LOAD(x + 2 * i), fade_next(&c->vol)));
    if (c->echo.on) echo_sound(&c->echo, x, n);
    __atomic_store_n(&c->tones, (uint32_t)((1.0f - c->eq[0].now) * 65535.0f + 0.5f) | (uint32_t)((1.0f - c->eq[1].now) * 65535.0f + 0.5f) << 16, __ATOMIC_RELAXED);
    float left = 1.0f - c->cut.now;
    __atomic_store_n(&c->heard, (uint32_t)(c->vol.now * 65535.0f + 0.5f) | (uint32_t)(left * left * 65535.0f + 0.5f) << 16, __ATOMIC_RELAXED);
}
#endif
