/* ctc_voice.h -- ExtendRR: CATCH: the clock of the loops, and one voice for each pad. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Sound thread only, and plain arithmetic: no lock, no memory request, no call.
 *
 * THE CLOCK counts beats. While the deck it follows plays, its speed is that song's, and what is left of a difference is taken away at 1 %
 * at most, too little to be heard as a pitch. So nothing adds up, however long a loop plays. The song jumps, and stays there: after 0.14 s the
 * clock is there too, by a short crossfade. Under a hand on the jog wheel it goes on by itself, and with no deck at all as well.
 *
 * A LOOP is not started somewhere: it is thought to run along all the time, its first bar on a bar of the room, and the pad opens it. So it is
 * always in its place in the bar. Opened within a quarter of a beat after a beat it is there at once, else on the next beat; the same for closing.
 * Where it is comes from the clock in every block, never from adding up its own steps.
 */
#ifndef XRR_CTC_VOICE_H
#define XRR_CTC_VOICE_H
#include <math.h>
#include <string.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include "ctc_int.h"

static inline double ctc_floor(double x) { int32_t i = (int32_t)x; return x < i ? i - 1.0 : i; }        /* beats: they fit */

/* ---- the clock ---- */
#define CLK_PULL  700                     /* blocks, 1 s: so slowly a small difference goes */
#define CLK_MOST  0.01                    /* of the speed */
#define CLK_FAR   (1.0 / 16)              /* beats: more than that is a jump and not a hand on the slider */
#define CLK_STAYS 96                      /* blocks, 0.14 s: so long it has to stay there */
struct ctc_clock { double q, each, err, far; int set, stays, r; double since; };

/* n frames. is, each: the song's beat now and the beats of one frame, each 0 = there is no song. unheard: no loop sounds, so it may jump.
 * -> the beat at the beginning of this block; *dq: how far it goes */
static inline double ctc_clock_run(struct ctc_clock *c, int n, double is, double each, int unheard, double *dq)
{
    double q, pull = 0;
    if (each > 0) {
        if (!c->set) { *c = (struct ctc_clock){ .q = is, .each = each, .set = 1 }; }
        double off = is - c->q, r = ctc_floor(off + 0.5), e = off - r;
        if (e <= CLK_FAR && e >= -CLK_FAR) c->err += (e - c->err) * (unheard ? 0.1 : 1.0 / 64);
        c->each += (each - c->each) / 16;
        if (e > CLK_FAR || e < -CLK_FAR) {
            double by = e - c->far;
            if (by > CLK_FAR / 2 || by < -CLK_FAR / 2) { c->far = e; c->stays = 0; }           /* it still moves */
            else if (++c->stays >= (unheard ? 8 : CLK_STAYS) && (unheard || c->stays * n * each > 1)) { c->q += e; c->err = c->far = 0; c->stays = 0; }
        } else {
            c->far = 0; c->stays = 0;
            pull = c->err * n / (CTC_BLOCK * (unheard ? 40.0 : CLK_PULL));
            double most = CLK_MOST * each * n; if (unheard) most *= 20;
            pull = pull > most ? most : pull < -most ? -most : pull;
        }
        /* the bar: a song that jumped by single beats is on another one now. Taken over at a bar's end, once it went on like that for a bar */
        int m = (int)((int32_t)r & 3);
        if (m != c->r) { c->r = m; c->since = 0; } else c->since += each * n;
        if (m && (unheard || (c->since > 4 && ctc_floor((c->q + each * n) / 4) > ctc_floor(c->q / 4)))) { c->q += m; c->r = 0; }
    }
    q = c->q; *dq = c->each * n + pull; c->q += *dq;
    return q;
}

/* ---- a place between two samples: 16 of them around it, times a low-pass ---- */
#define TAPS 16
#define ROWS 128
struct ctc_taps { float row[ROWS + 1][TAPS]; };
static inline double ctc_bessel(double x) { double s = 1, t = 1; for (int k = 1; k < 30; k++) { t *= x / (2 * k) * (x / (2 * k)); s += t; } return s; }
static inline void ctc_taps_make(struct ctc_taps *t)      /* not on the sound thread */
{
    const double pi = 3.14159265358979323846, beta = 6.2, cut = 0.93, i0 = ctc_bessel(beta);
    for (int f = 0; f <= ROWS; f++) {
        double v[TAPS], sum = 0;
        for (int k = 0; k < TAPS; k++) {
            double at = k - (TAPS / 2 - 1) - (double)f / ROWS, w = at / (TAPS / 2.0), x = pi * cut * at;
            v[k] = w <= -1 || w >= 1 ? 0 : (x == 0 ? 1 : sin(x) / x) * ctc_bessel(beta * sqrt(1 - w * w)) / i0;
            sum += v[k];
        }
        for (int k = 0; k < TAPS; k++) t->row[f][k] = (float)(v[k] / sum);
    }
}
static inline void ctc_at(const struct ctc_taps *t, const int16_t *pcm, uint64_t at, float *l, float *r)
{
    const int16_t *s = pcm + 2 * ((int32_t)(at >> 32) - (TAPS / 2 - 1)); const float *a = t->row[(unsigned)at >> 25], *b = a + TAPS;
    float f = (float)((unsigned)at & 0x1ffffff) * (1.f / 33554432.f);
#ifdef __ARM_NEON
    float32x4_t sl = vdupq_n_f32(0), sr = sl;
    for (int k = 0; k < TAPS; k += 8) {
        int16x8x2_t x = vld2q_s16(s + 2 * k);
        float32x4_t c = vld1q_f32(a + k), d = vld1q_f32(a + k + 4);
        c = vmlaq_n_f32(c, vsubq_f32(vld1q_f32(b + k), c), f); d = vmlaq_n_f32(d, vsubq_f32(vld1q_f32(b + k + 4), d), f);
        sl = vmlaq_f32(sl, vcvtq_f32_s32(vmovl_s16(vget_low_s16(x.val[0]))), c); sl = vmlaq_f32(sl, vcvtq_f32_s32(vmovl_s16(vget_high_s16(x.val[0]))), d);
        sr = vmlaq_f32(sr, vcvtq_f32_s32(vmovl_s16(vget_low_s16(x.val[1]))), c); sr = vmlaq_f32(sr, vcvtq_f32_s32(vmovl_s16(vget_high_s16(x.val[1]))), d);
    }
    float32x2_t p = vpadd_f32(vadd_f32(vget_low_f32(sl), vget_high_f32(sl)), vadd_f32(vget_low_f32(sr), vget_high_f32(sr)));
    *l = vget_lane_f32(p, 0); *r = vget_lane_f32(p, 1);
#else
    *l = *r = 0;
    for (int k = 0; k < TAPS; k++) { float c = a[k] + (b[k] - a[k]) * f; *l += c * s[2 * k]; *r += c * s[2 * k + 1]; }
#endif
}

/* ---- a voice ---- */
#define V_OPEN   48                       /* frames, 1.1 ms: it opens so long before the beat, so the beat has its beginning */
#define V_CLOSE  300                      /* 6.8 ms: closed when the beat comes */
struct ctc_voice {
    const struct ctc_loop *l;             /* it plays this one until it is silent */
    double from, k, next;                 /* the bar it began on; its beats to one of the room, 1/2, 1 or 2; where it goes on, in its own beats */
    float env; int open, was, cross, swap; double old;     /* how far it is open; should be; was asked for; frames left of a crossfade; another length of it comes at once; where that crossfade is from */
};
static inline double ctc_within(double x, double m) { x -= ctc_floor(x / m) * m; return x >= m || x < 0 ? 0 : x; }
/* frames from beat `at` of the loop on, added to out */
static inline void ctc_play(const struct ctc_taps *t, const struct ctc_loop *l, double at, double each, int n, float *out, float g, float dg)
{
    double f = l->len / (4.0 * l->bars);                   /* frames for each beat */
    uint64_t p = (uint64_t)(at * f * 4294967296.0), step = (uint64_t)(each * f * 4294967296.0), end = (uint64_t)(uint32_t)l->len << 32;
    for (int i = 0; i < n; i++, p += step, g += dg) {
        float a, b;
        if (p >= end) p -= end;
        ctc_at(t, l->pcm, p, &a, &b); out[2 * i] += a * g; out[2 * i + 1] += b * g;
    }
}
/* n frames at most CTC_BLOCK, from beat q of the room on, which goes dq. want: bit 0 it should sound, bit 1 at once. Returns CTC_SILENT .. */
static inline int ctc_voice_run(struct ctc_voice *v, const struct ctc_taps *t, const struct ctc_loop *l, unsigned want, double q, double dq, int n, float *out)
{
    int other = v->l && v->l != l, on = l && (want & 1) && !other, now = !l || other || (want & 2), event = -1;        /* another loop: this one ends first */
    if (other && l && (want & 1)) v->swap = 1;
    if (!v->l && !on) { v->was = v->swap = 0; return CTC_SILENT; }
    if (on != v->open) {                                    /* at this block's beginning, or at the beat that is in it */
        double in = q - ctc_floor(q), to = 1 - in - dq / n * (on ? V_OPEN : V_CLOSE);
        if (now || (on && v->swap) || (in < 0.25 && v->was != on)) event = 0;
        else if (to < dq) event = to > 0 ? (int)(to / dq * n) : 0;
    }
    v->was = on;
    if (event < 0 && !v->open && !(v->env > 0)) return on ? CTC_COMES : CTC_SILENT;
    if (event >= 0 && on && !(v->env > 0)) {                /* it comes in, from its place in the bar on */
        double at = q + dq * event / n, ratio = dq / n * l->beat;                /* 1 = as fast as it was */
        v->l = l; v->k = ratio > 1.5 ? 0.5 : ratio < 0.75 ? 2 : 1; v->from = ctc_floor((at + dq / n * (V_OPEN + 1)) / 4) * 4; v->cross = v->swap = 0; v->next = -1;
    }
    if (!v->l) return CTC_SILENT;
    double all = 4.0 * v->l->bars, each = dq / n * v->k, at = ctc_within((q - v->from) * v->k, all);
    if (v->next >= 0) {                                     /* the clock jumped */
        double off = at - v->next; if (off > all / 2) off -= all; else if (off < -all / 2) off += all;
        off *= v->l->beat; if ((off > 1 || off < -1) && !v->cross) { v->cross = CTC_SEAM; v->old = v->next; }
    }
    for (int i = 0, k; i < n; i += k) {                     /* up to the event, up to the end of what changes, and the rest */
        if (i == event) v->open = on;
        k = event > i ? event - i : n - i;
        float to = v->open, dg = to > v->env ? 1.f / V_OPEN : to < v->env ? -1.f / V_CLOSE : 0;
        if (dg != 0) { int m = (int)((to - v->env) / dg + 0.999f); if (m < 1) m = 1; if (m < k) k = m; }
        if (v->cross && v->cross < k) k = v->cross;
        if (v->env > 0 || dg > 0) {
            float g = v->l->gain / 32768; double p = ctc_within(at + each * i, all);
            if (!v->cross) ctc_play(t, v->l, p, each, k, out + 2 * i, v->env * g, dg * g);
            else {
                float x = (float)v->cross / CTC_SEAM, dx = 1.f / CTC_SEAM, y = 1 - x, e = v->env + dg * (float)k;
                ctc_play(t, v->l, v->old, each, k, out + 2 * i, v->env * x * g, (e * (x - dx * (float)k) - v->env * x) / (float)k * g);
                ctc_play(t, v->l, p, each, k, out + 2 * i, v->env * y * g, (e * (y + dx * (float)k) - v->env * y) / (float)k * g);
                v->cross -= k; v->old = ctc_within(v->old + each * k, all);
            }
        }
        v->env += dg * (float)k;
        if ((dg > 0 && v->env > to) || (dg < 0 && v->env < to)) v->env = to;
    }
    v->next = ctc_within(at + dq * v->k, all);
    if (!v->open && !(v->env > 0)) { v->l = NULL; v->next = -1; return on ? CTC_COMES : CTC_SILENT; }
    return on && v->open ? CTC_SOUNDS : on ? CTC_COMES : v->open ? CTC_GOES : CTC_SILENT;
}

/* ---- the lows away: 24 dB for each octave below 200 Hz. One for all loops together ---- */
struct ctc_lows { float z[2][4], cut; };                    /* cut: 0 all of it is there .. 1 no lows */
static inline void ctc_lows_run(struct ctc_lows *f, float *s, int n, int want)
{
    static const float C[2][5] = {                          /* Butterworth of the fourth order: two sections, b0 b1 b2 a1 a2 */
        { 0.9741548f, -1.9483096f, 0.9741548f, -1.9479140f, 0.9487051f }, { 0.9890137f, -1.9780274f, 0.9890137f, -1.9776257f, 0.9784289f } };
    float to = want ? 1 : 0, by = to > f->cut ? 1.f / 2048 : to < f->cut ? -1.f / 2048 : 0;               /* 46 ms */
    if (to == 0 && f->cut == 0) { memset(f->z, 0, sizeof f->z); return; }
    for (int i = 0; i < n; i++) {
        f->cut += by; if (f->cut < 0) f->cut = 0; if (f->cut > 1) f->cut = 1;
        for (int c = 0; c < 2; c++) {
            float x = s[2 * i + c], y = x;
            for (int b = 0; b < 2; b++) {
                float *z = f->z[b] + 2 * c, v = y; y = C[b][0] * v + z[0]; z[0] = C[b][1] * v - C[b][3] * y + z[1]; z[1] = C[b][2] * v - C[b][4] * y;
            }
            s[2 * i + c] = x + (y - x) * f->cut;
        }
    }
}
#endif
