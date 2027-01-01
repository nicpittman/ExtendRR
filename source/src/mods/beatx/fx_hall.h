/* fx_hall.h -- ExtendRR: the hall every reverb of the FX page is made of.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * high-pass 200 Hz -> 22 ms before the room answers -> six all-passes a side that make many small
 * reflections of one, heard as the first answer -> eight delay lines (48 .. 122 ms) that feed each other through a Hadamard
 * matrix. Left goes into four of them and right into the other four, and each side is heard from its
 * own four: true stereo. Four of the lines move slowly, 10 frames to and fro, each at its own pace, so
 * no single tone can ring on. In every line a low-pass and a gain are worked out from the time the
 * tail should take, low and high apart: the highs go first.
 */
#ifndef XRR_FX_HALL_H
#define XRR_FX_HALL_H
#include "fx_core.h"

#define HALL_N    8
#define HALL_ROOM 8192u                  /* floats of one line */
#define HALL_PRE  2048u                  /* of the way before the room, one side */
#define HALL_APS  6                      /* all-passes a side */
#define HALL_AP   1024u                  /* floats of one */
#define HALL_MOVE 10.f                   /* frames, at 44.1 kHz */

struct fx_hall {
    float *line, *pre, *ap;              /* parts of the effect's delay memory */
    uint32_t w, have;
    uint16_t len[HALL_N], aplen[2 * HALL_APS], prelen;
    float for60[HALL_N];                 /* the tail each line's values were worked out for */
    float g[HALL_N], damp[HALL_N], lp[HALL_N];          /* each line: gain (its low-pass included), low-pass factor and value */
    float c5k;                           /* cos of 5 kHz */
    float turn[4], pace[4], off[4];      /* the moving lines: where in their cycle, how fast, how far now */
    cfx_bq hp;
    float t60, k;                        /* the tail asked for; sample rate / 44100 */
    int next;                            /* the line whose values are worked out next */
};

/* one line's gain and low-pass for a tail of t60 seconds, 40 % of that at 5 kHz */
static inline void fx_hall_values(struct fx_hall *h, int i, float sr)
{
    if (h->for60[i] == h->t60) return;
    h->for60[i] = h->t60;
    float a = -9.96578f * (float)h->len[i] / (sr * h->t60);              /* log2(0.001) x turns of the loop per tail */
    float r = cfx_exp2(2.f * a * 1.5f);                                  /* how much lower 5 kHz is after one turn, squared */
    /* one-pole (1-d) / (1 - d/z): |H|^2 = r at 5 kHz */
    float p = (1.f - r * h->c5k) / (1.f - r);
    h->damp[i] = p - fx_sqrt(p * p - 1.f);
    h->g[i] = cfx_exp2(a) * (1.f - h->damp[i]);
}
static inline void fx_hall_start(struct fx_hall *h, float *mem, float sr, float t60)
{
    static const uint16_t LEN[HALL_N] = { 2111, 2531, 2909, 3373, 3793, 4231, 4787, 5399 };
    static const uint16_t AP[2 * HALL_APS] = { 53, 131, 241, 337, 479, 613,  61, 149, 227, 359, 461, 587 };
    static const float PACE[4] = { 0.31f, 0.47f, 0.61f, 0.79f };
    memset(h, 0, sizeof *h);
    h->k = sr / 44100.f; h->t60 = t60;
    h->line = mem; h->pre = mem + HALL_N * HALL_ROOM; h->ap = h->pre + 2 * HALL_PRE;
    h->prelen = (uint16_t)(0.022f * sr);
    float s;
    cfx_sincos(2.f * CFX_PI * 5000.f / sr, &s, &h->c5k);
    for (int i = 0; i < HALL_N; i++) {
        h->len[i] = (uint16_t)((float)LEN[i] * h->k);
        fx_hall_values(h, i, sr);
    }
    for (int i = 0; i < 2 * HALL_APS; i++) h->aplen[i] = (uint16_t)((float)AP[i] * h->k);
    for (int i = 0; i < 4; i++) { h->pace[i] = PACE[i] / sr; h->turn[i] = 0.25f * (float)i; h->off[i] = HALL_MOVE * h->k * (1.f + fx_sin1(h->turn[i])); }
    cfx_bq_set(&h->hp, 1, 200.f, 0.707f, sr);
}
/* Values past n fall on the oldest ones of a ring, which no delay reaches (up to 48 kHz the rings are longer). */
/* a piece out of a ring, from place k on; into a ring */
static inline void fx_ring_get(const float *m, uint32_t mask, uint32_t k, float *o, int n)
{
    k &= mask;
    if (k + FX_PIECE <= mask + 1) fx_copy(o, m + k);
    else for (int i = 0; i < n; i++) o[i] = m[(k + (uint32_t)i) & mask];
}
static inline void fx_ring_put(float *m, uint32_t mask, uint32_t k, const float *x, int n)
{
    k &= mask;
    if (k + FX_PIECE <= mask + 1) fx_copy(m + k, x);
    else for (int i = 0; i < n; i++) m[(k + (uint32_t)i) & mask] = x[i];
}
/* n values that were written len frames ago; what was never written is silence */
static inline void fx_hall_read(const float *m, uint32_t mask, uint32_t w, uint32_t have, uint32_t len, float *o, int n)
{
    if (have + (uint32_t)n <= len) { EACH4(i, n) v4_put(o + i, v4_all(0.f)); return; }
    fx_ring_get(m, mask, w - len, o, n);
    if (have < len) for (int i = 0; i < n && have + (uint32_t)i < len; i++) o[i] = 0.f;
}
static inline void fx_hall_ap(float *m, uint32_t w, uint32_t have, uint32_t len, float g, float *x, int n)
{
    float d[FX_PIECE], v[FX_PIECE];
    const fx_v4 k = v4_all(g);
    fx_hall_read(m, HALL_AP - 1, w, have, len, d, n);
    EACH4(i, n) {
        fx_v4 a = v4_get(d + i), b = v4_mls(v4_get(x + i), k, a);
        v4_put(v + i, b); v4_put(x + i, v4_mla(a, k, b));
    }
    fx_ring_put(m, HALL_AP - 1, w, v, n);
}
/* a moving line: read len + a frames back, a goes on by st a frame. a is 0 .. 100 or so: a float would be too
 * coarse for the whole delay (a 2000th of a frame at 5000: heard as noise) */
static inline void fx_hall_glide(const float *m, uint32_t w, uint32_t have, uint32_t len, float a, float st, float *o, int n)
{
    const uint32_t mask = HALL_ROOM - 1, up = (uint32_t)(a + st) + 1, whole = len + up, k = (w - whole - 1) & mask;
    if (have + (uint32_t)n <= len) { EACH4(i, n) v4_put(o + i, v4_all(0.f)); return; }       /* it has only just started: nothing has come back yet */
    if (up == (uint32_t)(a + st * (float)n) + 1 && k + FX_PIECE + 3 <= mask + 1 && have >= whole + 2) {
        const float *p = m + k;                                          /* all between the same frames: the usual case */
        const fx_v4 half = v4_all(0.5f), c25 = v4_all(2.5f), two = v4_all(2.f), c15 = v4_all(1.5f), four = v4_all(4.f * st);
        float t0 = (float)up - a, tt[4] = { t0 - st, t0 - 2.f * st, t0 - 3.f * st, t0 - 4.f * st };
        fx_v4 t = v4_get(tt);
        EACH4(i, n) {                                                    /* fx_cubic, four at once */
            fx_v4 p0 = v4_get(p + i), p1 = v4_get(p + i + 1), p2 = v4_get(p + i + 2), p3 = v4_get(p + i + 3);
            fx_v4 k1 = v4_mul(half, v4_sub(p2, p0)), k2 = v4_mls(v4_mla(v4_mls(p0, c25, p1), two, p2), half, p3);
            fx_v4 k3 = v4_mla(v4_mul(half, v4_sub(p3, p0)), c15, v4_sub(p1, p2));
            v4_put(o + i, v4_mla(p1, t, v4_mla(k1, t, v4_mla(k2, t, k3))));
            t = v4_sub(t, four);
        }
        return;
    }
    for (int i = 0; i < n; i++) {
        float at = a + st * (float)(i + 1);
        uint32_t b = (uint32_t)at + 1, q = w + (uint32_t)i - b - len;
        o[i] = have + (uint32_t)i < len + b + 2 ? 0.f : fx_cubic(m[(q - 1) & mask], m[q & mask], m[(q + 1) & mask], m[(q + 2) & mask], (float)b - at);
    }
}
/* the hall's answer to l, r (which are used up) */
static inline void fx_hall_run(struct fx_hall *h, float *l, float *r, float *wl, float *wr, int n, float sr)
{
    float v[HALL_N][FX_PIECE], d[FX_PIECE], g0[HALL_N], p0[HALL_N];
    const uint32_t w = h->w;
    EACH4(k, HALL_N) { v4_put(g0 + k, v4_get(h->g + k)); v4_put(p0 + k, v4_get(h->damp + k)); }
    fx_hall_values(h, h->next, sr); h->next = (h->next + 1) % HALL_N;                             /* one line a piece gets new values, and glides to them */

    fx_bq_run(&h->hp, l, r, n);
    for (int s = 0; s < 2; s++) {
        float *x = s ? r : l, *p = h->pre + (s ? HALL_PRE : 0);
        fx_hall_read(p, HALL_PRE - 1, w, h->have, h->prelen, d, n);
        fx_ring_put(p, HALL_PRE - 1, w, x, n);
        fx_copy(x, d);
        for (int j = s * HALL_APS; j < (s + 1) * HALL_APS; j++) fx_hall_ap(h->ap + (uint32_t)j * HALL_AP, w, h->have, h->aplen[j], 0.7f, x, n);
    }
    for (int k = 0; k < HALL_N; k++) {
        const float *m = h->line + (uint32_t)k * HALL_ROOM;
        if (k & 1) { fx_hall_read(m, HALL_ROOM - 1, w, h->have, h->len[k], v[k], n); continue; }
        int j = k / 2;                                                   /* a moving one */
        h->turn[j] += h->pace[j] * (float)n; if (h->turn[j] >= 1.f) h->turn[j] -= 1.f;
        float a = h->off[j], b = HALL_MOVE * h->k * (1.f + fx_sin1(h->turn[j]));
        h->off[j] = b;
        fx_hall_glide(m, w, h->have, h->len[k], a, (b - a) / (float)n, v[k], n);
    }
    const fx_v4 part = v4_all(1.f / (float)n), tiny = v4_all(FX_TINY), half = v4_all(0.5f), even = v4_all(0.35355339f);
    for (int k = 0; k < HALL_N; k += 4) {                                /* four lines at once, frame by frame */
        fx_v4 y = v4_get(h->lp + k), g = v4_get(g0 + k), p = v4_get(p0 + k);
        const fx_v4 dg = v4_mul(v4_sub(v4_get(h->g + k), g), part), dp = v4_mul(v4_sub(v4_get(h->damp + k), p), part);
        float *a = v[k], *b = v[k + 1], *c = v[k + 2], *e = v[k + 3];
        #define STEP(x) (g = v4_add(g, dg), p = v4_add(p, dp), x = y = v4_add(v4_mla(v4_mul(g, x), p, y), tiny))
        int i = 0;
        for (; i + 4 <= n; i += 4) {
            fx_v4 q = v4_get(a + i), r1 = v4_get(b + i), s = v4_get(c + i), t = v4_get(e + i);
            v4_turn(&q, &r1, &s, &t); STEP(q); STEP(r1); STEP(s); STEP(t); v4_turn(&q, &r1, &s, &t);
            v4_put(a + i, q); v4_put(b + i, r1); v4_put(c + i, s); v4_put(e + i, t);
        }
        for (; i < n; i++) { fx_v4 q = v4_from(a + i, b + i, c + i, e + i); STEP(q); v4_to(q, a + i, b + i, c + i, e + i); }
        #undef STEP
        v4_put(h->lp + k, y);
    }
    EACH4(i, n) {
        fx_v4 a = v4_get(v[0] + i), b = v4_get(v[1] + i), c = v4_get(v[2] + i), e = v4_get(v[3] + i), t;
        fx_v4 A = v4_get(v[4] + i), B = v4_get(v[5] + i), C = v4_get(v[6] + i), E = v4_get(v[7] + i), x = v4_get(l + i), y = v4_get(r + i);
        v4_put(wl + i, v4_mul(half, v4_sub(v4_add(v4_sub(v4_add(x, a), c), A), C)));
        v4_put(wr + i, v4_mul(half, v4_sub(v4_add(v4_sub(v4_add(y, b), e), B), E)));
        #define TURN(p, q) (t = v4_sub(p, q), p = v4_add(p, q), q = t)   /* the matrix: every line into every other, three times sum and difference */
        TURN(a, b); TURN(c, e); TURN(A, B); TURN(C, E);
        TURN(a, c); TURN(b, e); TURN(A, C); TURN(B, E);
        TURN(a, A); TURN(b, B); TURN(c, C); TURN(e, E);
        #undef TURN
        x = v4_mul(half, x); y = v4_mul(half, y);
        v4_put(v[0] + i, v4_mla(x, even, a)); v4_put(v[1] + i, v4_mla(y, even, b)); v4_put(v[2] + i, v4_mla(x, even, c)); v4_put(v[3] + i, v4_mla(y, even, e));
        v4_put(v[4] + i, v4_mla(x, even, A)); v4_put(v[5] + i, v4_mla(y, even, B)); v4_put(v[6] + i, v4_mla(x, even, C)); v4_put(v[7] + i, v4_mla(y, even, E));
    }
    for (int k = 0; k < HALL_N; k++) fx_ring_put(h->line + (uint32_t)k * HALL_ROOM, HALL_ROOM - 1, w, v[k], n);
    h->w = w + (uint32_t)n;
    if (h->have < 0x10000u) h->have += (uint32_t)n;
}
#endif
