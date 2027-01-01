/* riser_dsp.h -- ExtendRR: the noise riser DSP (pure math; used by src/mods/riser and the bench).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One knob (0..1) plays a white-noise wash into the master, after the idea of a noise source
 * that feeds a reverb (as on TEILE's Revolo): the noise goes through a fixed low-cut and into a
 * long, bright hall, and is heard mostly through it; the hall is on the noise only, never on the
 * music. The colour and the hall never change: the low-cut stays at riser_hz (default 1 kHz,
 * 24 dB/oct: no bass, no low mids, but body above), each side's noise goes through its own four
 * input diffusers (Dattorro's lengths, allpass g 0.70) into its own side of the hall (largest,
 * brightest: room 0.965, damping 0.10), so the wash is dense, smooth and wide, and a +5 dB shelf
 * at 6 kHz adds air on top. The knob sets only the volume, a^2 x the ceiling (-12 dB at half way).
 *
 * Turning it back to 0 stops the noise at once but lets the hall ring out (about 1.7 s to
 * -60 dB), so a fast turn down gives a wash that fades away. After 0.5 s below -90 dBFS the
 * riser goes idle and costs nothing.
 *
 * Output: added to the music in place, the riser itself soft-limited to its ceiling; while
 * the riser sounds, a soft clip above 0.95 keeps the sum from hard clipping.
 * Hall: Freeverb (8 damped combs + 4 allpasses per side, +23 samples stereo spread), the
 * same tank as Color FX Space (cfx_dsp.h), with its own memory.
 *
 * Everything runs a chunk at a time, the combs four together (core/pairbq.h, riser_apd_blk, cfx_comb4_blk): the same sound
 * bit for bit, a third of the work. Turned full up: about 20,000 instructions for 64 frames.
 *
 * Stereo, interleaved L R; audio thread safe (no allocation, no locks, no libm).
 */
#ifndef XRR_RISER_DSP_H
#define XRR_RISER_DSP_H
#include <stdint.h>
#include <string.h>
#include "../colorfx/cfx_dsp.h"
#include "../../core/pairbq.h"

#define RISER_FC        1000.0f     /* the fixed low-cut (Hz), riser_hz: no bass, no low mids */
#define RISER_AIR_HZ    6000.0f     /* "air": a high shelf on the wash ...           */
#define RISER_AIR_DB    5.0f        /* ... of +5 dB                                  */
#define RISER_ND        4           /* input diffusers per side (allpass, g 0.70)    */
#define RISER_FB        0.965f      /* hall: room (comb feedback), always the largest */
#define RISER_DAMP      0.10f       /* hall: damping, always the brightest          */
#define RISER_DRY       0.22f       /* a little dry noise; the wash is mostly the hall (noise feeds the hall) */
#define RISER_TANK_IN   0.015f      /* Freeverb's fixed input gain                 */
#define RISER_WET       0.36f       /* hall level (riser_test: full knob, RMS about 8..12 dB under the ceiling) */
#define RISER_KNOB_MS   25.0f       /* knob chase                                  */
#define RISER_QUIET_DB  -90.0f
#define RISER_QUIET_S   0.5f
#define RISER_CLIP      0.95f       /* soft clip of the sum above this, while sounding */

static const int riser_diff44[RISER_ND] = { 142, 107, 379, 277 };   /* Dattorro's input diffusers */
typedef struct { float *buf; int len, idx; } riser_apd;
typedef struct {
    float fs, ceil;
    riser_apd dl[RISER_ND], dr[RISER_ND];
    xrr_pairbq air;
    uint32_t sl, sr;
    xrr_pairbq hp1, hp2;
    float fc;
    cfx_chase knob;
    cfx_comb cl[CFX_SPACE_NC], cr[CFX_SPACE_NC];
    cfx_ap al[CFX_SPACE_NA], ar[CFX_SPACE_NA];
    int ok, active, quiet, quiet_max;
    float lvl, fb, damp, a;
    uint32_t blocks, clipped;   /* counters for the poll thread's log */
} riser_t;

static inline float riser_noise(uint32_t *s)          /* xorshift32 -> uniform -1..1 */
{
    uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
/* the same for both sides at once: v = n frames of noise x lvl */
static inline void riser_noise_blk(uint32_t *l, uint32_t *r, float lvl, float *v, int n)
{
#if defined(__ARM_NEON__) && !defined(FX_PLAIN)
    uint32_t s[2] = { *l, *r };
    uint32x2_t x = vld1_u32(s);
    const float32x2_t k = vdup_n_f32(1.0f / 2147483648.0f), g = vdup_n_f32(lvl);
    for (int i = 0; i < n; i++) {
        x = veor_u32(x, vshl_n_u32(x, 13)); x = veor_u32(x, vshr_n_u32(x, 17)); x = veor_u32(x, vshl_n_u32(x, 5));
        vst1_f32(v + 2 * i, vmul_f32(g, vmul_f32(vcvt_f32_s32(vreinterpret_s32_u32(x)), k)));
    }
    vst1_u32(s, x); *l = s[0]; *r = s[1];
#else
    for (int i = 0; i < n; i++) { v[2 * i] = lvl * riser_noise(l); v[2 * i + 1] = lvl * riser_noise(r); }
#endif
}
/* knob 0..1 -> amount 0..1 with a small dead zone at the bottom */
static inline float riser_amount(float v)
{
    if (!(v > 0.03f)) return 0.0f;
    return cfx_clamp((v - 0.03f) / 0.97f, 0.0f, 1.0f);
}
/* smooth limiter: unity up to knee, then knee + (c - knee) * u / (1 + u), never above c */
static inline float riser_soft(float x, float knee, float c)
{
    float a = x < 0 ? -x : x;
    if (a <= knee) return x;
    float w = c - knee, u = (a - knee) / w, o = knee + w * u / (1.0f + u);
    return x < 0 ? -o : o;
}
static inline void riser_ctrl(riser_t *x)
{
    float a = cfx_chase_step(&x->knob);
    x->a = a;
    x->lvl = x->ceil * a * a;                             /* volume only: a^2 */
}

static inline int riser_floats(float fs)
{
    int t = cfx_space_floats(fs);
    for (int i = 0; i < RISER_ND; i++) t += 2 * (cfx_space_len(riser_diff44[i], fs) + 7);
    return t;
}
/* Schroeder allpass, g = 0.70, over a chunk in place. The line is longer than a chunk, so no value read was written in it */
static inline void riser_apd_blk(riser_apd *a, float *x, int n)
{
    int i = 0;
    while (i < n) {                                      /* split where the line wraps */
        int e = a->len - a->idx < n - i ? a->len - a->idx : n - i, j = 0;
        float *b = a->buf + a->idx, *v = x + i;
#if defined(__ARM_NEON)
        for (float32x4_t g = vdupq_n_f32(0.70f); j + 4 <= e; j += 4) {
            float32x4_t d = vld1q_f32(b + j), w = vaddq_f32(vld1q_f32(v + j), vmulq_f32(g, d));
            vst1q_f32(b + j, w); vst1q_f32(v + j, vsubq_f32(d, vmulq_f32(g, w)));
        }
#endif
        for (; j < e; j++) { float d = b[j], w = v[j] + 0.70f * d; b[j] = w; v[j] = d - 0.70f * w; }
        i += e; a->idx += e;
        if (a->idx >= a->len) a->idx = 0;
    }
}
/* RBJ high shelf, S = 1 */
static inline void riser_shelf(cfx_bq *q, float fc, float db, float fs)
{
    float A = cfx_exp2(db / 12.0411998f), s, c;
    cfx_sincos(2.0f * CFX_PI * fc / fs, &s, &c);
    float al = s * 0.70710678f, sq = 2.0f * cfx_exp2(0.5f * cfx_log2(A)) * al;
    float a0 = (A + 1) - (A - 1) * c + sq;
    q->b0 = A * ((A + 1) + (A - 1) * c + sq) / a0; q->b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0;
    q->b2 = A * ((A + 1) + (A - 1) * c - sq) / a0; q->a1 = 2 * ((A - 1) - (A + 1) * c) / a0;
    q->a2 = ((A + 1) - (A - 1) * c - sq) / a0;
    cfx_bq_clear(q);
}

/* mem: riser_floats(fs) floats (contents don't matter: cleared here). ceil_db: the riser's peak
 * ceiling; fc: the low-cut (Hz, 1000..16000; RISER_FC by default). */
static inline void riser_init_fc(riser_t *x, float fs, float ceil_db, float fc, float *mem, int cap)
{
    memset(x, 0, sizeof *x);
    x->fs = fs;
    x->ceil = cfx_exp2(cfx_clamp(ceil_db, -30.0f, -1.0f) / 6.0205999f);
    x->sl = 0x9e3779b9u; x->sr = 0x7f4a7c15u;
    cfx_chase_init(&x->knob, fs, 0.0f);
    x->knob.k = 1.0f - cfx_exp(-(float)CFX_CTRL / (RISER_KNOB_MS * 0.001f * fs));
    x->fc = cfx_clamp(fc, 300.0f, 16000.0f);
    cfx_bq f;
    riser_shelf(&f, RISER_AIR_HZ, RISER_AIR_DB, fs); xrr_pairbq_from(&x->air, &f);
    cfx_bq_set(&f, 1, x->fc, 0.70710678f, fs); xrr_pairbq_from(&x->hp1, &f); xrr_pairbq_from(&x->hp2, &f);
    x->fb = RISER_FB; x->damp = RISER_DAMP;
    x->quiet_max = (int)(RISER_QUIET_S * fs);
    riser_ctrl(x);
    if (!mem || riser_floats(fs) > cap) return;
    memset(mem, 0, sizeof(float) * (size_t)riser_floats(fs));
    float *p = mem;
    for (int i = 0; i < CFX_SPACE_NC; i++) {
        int n = cfx_space_len(cfx_space_comb44[i], fs);
        x->cl[i].buf = p; x->cl[i].len = n; p += n;
        x->cr[i].buf = p; x->cr[i].len = n + CFX_SPACE_SPREAD; p += n + CFX_SPACE_SPREAD;
    }
    for (int i = 0; i < CFX_SPACE_NA; i++) {
        int n = cfx_space_len(cfx_space_ap44[i], fs);
        x->al[i].buf = p; x->al[i].len = n; p += n;
        x->ar[i].buf = p; x->ar[i].len = n + CFX_SPACE_SPREAD; p += n + CFX_SPACE_SPREAD;
    }
    for (int i = 0; i < RISER_ND; i++) {                  /* the right side 7 samples longer: wider */
        int n = cfx_space_len(riser_diff44[i], fs);
        x->dl[i].buf = p; x->dl[i].len = n; p += n;
        x->dr[i].buf = p; x->dr[i].len = n + 7; p += n + 7;
    }
    x->ok = 1;
}
static inline void riser_init(riser_t *x, float fs, float ceil_db, float *mem, int cap)
{ riser_init_fc(x, fs, ceil_db, RISER_FC, mem, cap); }
static inline void riser_set(riser_t *x, float amount) { x->knob.target = cfx_clamp(amount, 0.0f, 1.0f); }

/* n frames of it on top of the music, with a soft end at full scale */
static inline void riser_sum(riser_t *x, float *music, const float *o, int n)
{
    for (int j = 0; j < 2 * n; j += 2) {
        float sl = music[j] + o[j], sr = music[j + 1] + o[j + 1];
        if (cfx_absf(sl) > RISER_CLIP || cfx_absf(sr) > RISER_CLIP) x->clipped++;
        music[j] = cfx_den(riser_soft(sl, RISER_CLIP, 1.0f)); music[j + 1] = cfx_den(riser_soft(sr, RISER_CLIP, 1.0f));
    }
}
/* Adds the riser to music (n stereo frames, in place). Returns 1 if anything was added. */
static inline int riser_process(riser_t *x, float *music, int n)
{
    if (!x->ok) return 0;
    if (!x->active) {
        if (!(x->knob.target > 0.0f)) return 0;          /* idle: nothing to do */
        x->active = 1; x->quiet = 0;
    }
    float tl[CFX_CTRL], tr[CFX_CTRL], nz[2 * CFX_CTRL], wl[CFX_CTRL], wr[CFX_CTRL];
    const float qthr = 3.1622777e-5f;                    /* RISER_QUIET_DB */
    int i = 0;
    while (i < n) {
        riser_ctrl(x);
        int m = n - i < CFX_CTRL ? n - i : CFX_CTRL;
        float lvl = x->lvl;
        if (lvl > 0.0f) { riser_noise_blk(&x->sl, &x->sr, lvl, nz, m); xrr_pairbq_run(&x->hp1, nz, m); xrr_pairbq_run(&x->hp2, nz, m); }
        else memset(nz, 0, sizeof nz);
        if (m < CFX_CTRL) memset(nz + 2 * m, 0, sizeof(float) * 2 * (size_t)(CFX_CTRL - m));      /* whole fours from here on */
        for (int j = 0; j < CFX_CTRL; j += 4) { fx_v4 l, r; v4_split(nz + 2 * j, &l, &r); v4_put(tl + j, l); v4_put(tr + j, r); v4_put(wl + j, v4_all(0.0f)); v4_put(wr + j, v4_all(0.0f)); }
        for (int k = 0; k < RISER_ND; k++) { riser_apd_blk(&x->dl[k], tl, m); riser_apd_blk(&x->dr[k], tr, m); }      /* each side its own noise through its own diffusers */
        for (int j = 0; j < CFX_CTRL; j += 4) {
            const fx_v4 g = v4_all(2.0f * RISER_TANK_IN), tiny = v4_all(CFX_SPACE_ANTIDN);
            v4_put(tl + j, v4_add(v4_mul(v4_get(tl + j), g), tiny)); v4_put(tr + j, v4_add(v4_mul(v4_get(tr + j), g), tiny));
        }
        for (int k = 0; k < CFX_SPACE_NC; k += 4) {
            cfx_comb4_blk(&x->cl[k], tl, wl, m, x->fb, x->damp);
            cfx_comb4_blk(&x->cr[k], tr, wr, m, x->fb, x->damp);
        }
        for (int k = 0; k < CFX_SPACE_NA; k++) { cfx_ap_blk(&x->al[k], wl, m); cfx_ap_blk(&x->ar[k], wr, m); }
        for (int j = 0; j < CFX_CTRL; j += 4) {
            const fx_v4 dry = v4_all(RISER_DRY), wet = v4_all(RISER_WET); fx_v4 l, r;
            v4_split(nz + 2 * j, &l, &r);
            v4_join(nz + 2 * j, v4_mla(v4_mul(dry, l), wet, v4_get(wl + j)), v4_mla(v4_mul(dry, r), wet, v4_get(wr + j)));
        }
        xrr_pairbq_run(&x->air, nz, m);
        fx_v4 most = v4_all(0.0f);
        float *mu = music + 2 * i; int j = 0;
        for (; j + 4 <= 2 * m; j += 4) {                 /* two frames; the limiter's sums only where one of the four needs it */
            fx_v4 o = v4_get(nz + j);
            if (v4_top(v4_abs(o)) > 0.5f * x->ceil) { for (int k = j; k < j + 4; k++) nz[k] = riser_soft(nz[k], 0.5f * x->ceil, x->ceil); o = v4_get(nz + j); }
            most = v4_max(most, v4_abs(o));
            fx_v4 y = v4_add(v4_get(mu + j), o);
            if (v4_top(v4_abs(y)) > RISER_CLIP) riser_sum(x, mu + j, nz + j, 2); else v4_put(mu + j, cfx_den4(y));
        }
        float pk = v4_top(most);
        if (j < 2 * m) {
            for (int k = j; k < j + 2; k++) { nz[k] = riser_soft(nz[k], 0.5f * x->ceil, x->ceil); if (cfx_absf(nz[k]) > pk) pk = cfx_absf(nz[k]); }
            riser_sum(x, mu + j, nz + j, 1);
        }
        if (x->knob.target <= 0.0f && x->a <= 0.0f && pk < qthr) {
            x->quiet += m;
            if (x->quiet >= x->quiet_max) { x->active = 0; x->quiet = 0; i += m; break; }
        } else x->quiet = 0;
        i += m;
    }
    x->blocks++;
    return 1;
}
#endif
