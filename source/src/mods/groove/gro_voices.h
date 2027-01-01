/* gro_voices.h -- ExtendRR: the groovebox: the four sounds of the field SYNTH that no kit has, calculated. Plain C, only for gro_stab.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   PAD    four saws a note, two on each side, behind a filter that breathes. It comes slowly and stays: its end goes on at its loop place,
 *          and all its tones fit into the loop a whole number of times, so nothing is heard there
 *   PLUCK  short and bright, and most of it goes into the echo, which is in the song's time (gro_play.c)
 *   SUB    the root of the chord two octaves down, one tone, the same on both sides, with a little drive so that small speakers have it too
 *   ACID   one saw behind a sharp filter, in eight places from closed to open. gro_play.c makes the line out of it
 * All are brought to one loudness, measured as an ear does (the two filters of ITU-R BS.1770), so every voice and every key is as loud as
 * the others. DIV: a dark sound is kept in half or a quarter of the frames, which costs that much less time and memory.
 */
#ifndef XRR_GRO_VOICES_H
#define XRR_GRO_VOICES_H
#include "gro_synth.h"

#define PAD_IN    16500                   /* frames before the loop: it comes, and the room fills */
#define PAD_LEAST 36000                   /* the loop, 1.6 to 1.9 s: as long as the tones of the chord want it */
#define PAD_MOST  42000
#define PAD_MEET  3300                    /* the loop's end goes over into what is before its start */
#define PEAK_MOST 0.84f                   /* the kits' chords go up to 0.86 */
static const struct form { uint32_t frames; uint8_t div, plays, sets, each, steps; float send, loud, room, dark, wide, cut, press; } FORM[GRO_SYNTHS] = {      /* sets x each = its sounds; steps to make one set; loud: what an ear gets, dB; press: how much its first moment is pressed together, else it could not be as loud as the others; the rest as in gro_stab.c */
    [GRO_Y_STAB]  = { GRO_STAB_N, 1, GRO_ONCE, 8, 1, 5, 0.5f, -14.1f },
    [GRO_Y_KEYS]  = { GRO_STAB_N, 1, GRO_ONCE, 8, 1, 5, 0.5f, -14.5f },
    [GRO_Y_ORGAN] = { GRO_STAB_N, 1, GRO_ONCE, 8, 1, 5, 0.5f, -14.2f },
    [GRO_Y_DUB]   = { GRO_STAB_N, 1, GRO_ONCE, 8, 1, 5, 0.5f, -14 },
    [GRO_Y_PAD]   = { PAD_IN + PAD_MOST + 1, 2, GRO_HOLD, 8, 1, 6, 0.2f, -13.3f, 0.22f, 0.5f, 0.8f, 200 },
    [GRO_Y_PLUCK] = { 24000, 1, GRO_ONCE, 8, 1, 5, 0.9f, -15.2f, 0.10f, 0.8f, 1.35f, 420, 1.5f },
    [GRO_Y_SUB]   = { 13800, 4, GRO_MONO, 8, 1, 1, 0.06f, -13.9f, 0, 0, 0, 20 },
    [GRO_Y_ACID]  = { 11900, 1, GRO_LINE, GRO_CHORDS, GRO_OPENS, GRO_OPENS, 0.3f, -17.8f, 0.08f, 0.6f, 0.8f, 190 },
};

/* ---- how loud: the mean of both sides together from one frame to another, through the ear's two filters ---- */
static float ear(const float *w, uint32_t from, uint32_t to, int div)
{
    struct flt up[2], hi[2]; double sum = 0; memset(up, 0, sizeof up); memset(hi, 0, sizeof hi);
    for (int c = 0; c < 2; c++) { flt_set(&up[c], 1682.f * (float)div, 0.7072f); flt_set(&hi[c], 38.1f * (float)div, 0.5f); }
    for (uint32_t i = from; i < to; i++) for (int c = 0; c < 2; c++) {
        flt_run(&up[c], w[2 * i + (uint32_t)c]); flt_run(&hi[c], up[c].low + 1.2589f * up[c].band + 1.5849f * up[c].high);
        sum += hi[c].high * hi[c].high;
    }
    return (float)(sum / (double)(to - from));
}
#define EAR_N ((uint32_t)(0.4f * GRO_RATE))
static float even_by(const struct form *f, float all) { return powf(10, (f->loud + 0.691f) / 20) / sqrtf(all + 1e-12f); }
/* the room, how wide, nothing low, the loop, and to its loudness */
static void ready(const struct form *f, float *w, int16_t *to, uint32_t n, uint32_t loop, struct room *r)
{
    struct flt cut[2]; float top = 1e-6f, all, by; uint32_t tail = f->div == 4 ? 1400 : 1764; memset(cut, 0, sizeof cut); memset(r, 0, sizeof *r); r->dark = f->dark;
    for (int c = 0; c < 2; c++) flt_set(&cut[c], f->cut * (float)f->div, 0.7071f);
    for (uint32_t i = 0; i < n; i++) {
        float wet[2] = { 0, 0 }, end = !loop && n - i < tail ? (float)(n - 1 - i) / (float)tail : 1;
        if (f->room > 0) room_run(r, 0.5f * (w[2 * i] + w[2 * i + 1]), &wet[0], &wet[1]);
        float a = w[2 * i] + f->room * wet[0], b = w[2 * i + 1] + f->room * wet[1], mid = 0.5f * (a + b), side = 0.5f * (a - b) * f->wide;
        for (int c = 0; c < 2; c++) { flt_run(&cut[c], c ? mid - side : mid + side); w[2 * i + (uint32_t)c] = cut[c].high * end; }
    }
    if (f->press > 0) {
        for (uint32_t i = 0; i < 2 * n; i++) if (fabsf(w[i]) > top) top = fabsf(w[i]);
        for (uint32_t i = 0; i < 2 * n; i++) w[i] = tanhf(w[i] / top * f->press);
        top = 1e-6f;
    }
    if (loop) {
        for (uint32_t i = 0; i < PAD_MEET; i++) for (uint32_t c = 0; c < 2; c++) { float u = (float)(i + 1) / PAD_MEET, *x = &w[2 * (n - PAD_MEET + i) + c]; *x += (w[2 * (loop + 1 - PAD_MEET + i) + c] - *x) * u; }
        all = ear(w, loop / 2, n, f->div);
    } else { uint32_t part = EAR_N / f->div; all = ear(w, 0, n < part ? n : part, f->div) * (n < part ? (float)n / (float)part : 1); }
    for (uint32_t i = 0; i < 2 * n; i++) if (fabsf(w[i]) > top) top = fabsf(w[i]);
    by = even_by(f, all); if (by * top > PEAK_MOST) by = PEAK_MOST / top;
    for (uint32_t i = 0; i < 2 * n; i++) to[i] = (int16_t)(w[i] * by * 32767);
}

/* ---- PAD ---- */
/* the length of the loop into which the four notes fit best: a hundredth of a semitone at most is what they are moved by */
static uint32_t pad_loop(const float hz[4])
{
    uint32_t best = PAD_LEAST; float least = 1e9f;
    for (uint32_t n = PAD_LEAST; n < PAD_MOST; n++) {
        float worst = 0;
        for (int k = 0; k < 4; k++) { float x = hz[k] * (float)n * (2.f / GRO_RATE), d = fabsf(x - floorf(x + 0.5f)) / x; if (d > worst) worst = d; }
        if (worst < least) { least = worst; best = n; }
    }
    return best;
}
static void pad(float *to, uint32_t n, uint32_t loop, float hz, int nth)
{
    static const float APART[4] = { -0.0062f, 0.0025f, 0.0060f, -0.0028f }; float p[4], d[4], whole = floorf(hz * (float)loop * (2.f / GRO_RATE) + 0.5f); struct flt f[2] = { { 0 } };
    for (int k = 0; k < 4; k++) { float more = floorf(fabsf(whole * APART[k]) + 0.5f); if (more < 1) more = 1; d[k] = (whole + (APART[k] < 0 ? -more : more)) / (float)loop; p[k] = fmodf(0.31f * (float)(k + 1) + 0.23f * (float)nth, 1.f); }
    for (uint32_t i = 0; i < n; i++) {
        float t = (float)i * (2.f / GRO_RATE), u = t < 0.34f ? t / 0.34f : 1, e = u * u * (3 - 2 * u);
        if (i % 32 == 0) for (int c = 0; c < 2; c++) flt_set(&f[c], 2 * (420 + 780 * e + (c ? 260.f : -260.f) * e * sinf(PI2 * (float)i / (float)loop)), 0.8f);       /* the two sides breathe against each other */
        flt_run(&f[0], (saw(&p[0], d[0]) + saw(&p[1], d[1])) * e); flt_run(&f[1], (saw(&p[2], d[2]) + saw(&p[3], d[3])) * e);
        to[2 * i] += f[0].low; to[2 * i + 1] += f[1].low;
    }
}
/* ---- PLUCK ---- */
static void pluck(float *to, uint32_t n, float hz, int nth)
{
    float p[3], e = 1, down = fall(80), o = 1, shut = fall(70); struct flt f[2] = { { 0 } };
    for (int k = 0; k < 3; k++) p[k] = fmodf((k == 2 ? 0.46f : 0.33f * (float)(k + 1)) + 0.19f * (float)nth, 1.f);       /* the two saws meet while it sounds, they never cancel */
    for (uint32_t i = 0; i < n; i++) {
        float in = i < 40 ? (float)i / 40 : 1;
        if (i % 16 == 0) { for (int c = 0; c < 2; c++) flt_set(&f[c], 2600 + 8000 * o * o, 1); }
        float m = 0.9f * square(&p[0], 2 * hz / GRO_RATE), a = saw(&p[1], hz * 0.9978f / GRO_RATE), b = saw(&p[2], hz * 1.0022f / GRO_RATE);
        flt_run(&f[0], a + m); flt_run(&f[1], b + m);
        to[2 * i] += f[0].low * e * in; to[2 * i + 1] += f[1].low * e * in; e *= down; o *= shut;
    }
}
/* ---- SUB ---- */
static void sub(float *to, uint32_t n, float hz)
{
    float p = 0, q = 0, bend = 0.8f, drop = fall(9 / 4.f), e = 1, down = fall(330 / 4.f);
    for (uint32_t i = 0; i < n; i++) {
        float d = 4 * hz * (1 + bend) / GRO_RATE, t = 4.f * (float)i / GRO_RATE, u = t < 0.006f ? t / 0.006f : 1, x = tanhf(1.25f * (sine(&p, d) + 0.10f * sine(&q, 2 * d)));
        if (t > 0.16f) e *= down;
        bend *= drop; to[2 * i] = to[2 * i + 1] = x * u * u * (3 - 2 * u) * e;
    }
}
/* ---- ACID ---- */
/* The further it is open the sharper the filter is and the less of the root is left under it, a quarter at the end, or its tone would hide what opens */
static void acid(float *to, uint32_t n, float hz, int open)
{
    float p = 0.5f, e = 1, down = fall(62), o = 1, shut = fall(45), place = hz * 1.3f * powf(2, 0.45f * (float)open), sharp = 3.5f + 0.5f * (float)open; struct flt f = { 0 }, g = { 0 }, h = { 0 };
    flt_set(&h, 0.33f * place, 0.7071f);
    for (uint32_t i = 0; i < n; i++) {
        if (i % 16 == 0) { float at = place * (1 + 1.5f * o); if (at > 7500) at = 7500; flt_set(&f, at, sharp); flt_set(&g, 1.8f * at, 0.6f); }
        flt_run(&f, saw(&p, hz / GRO_RATE)); flt_run(&h, f.low); flt_run(&g, tanhf(1.4f * (h.high + 0.7071f * h.band + 0.25f * h.low)));
        to[2 * i] = to[2 * i + 1] = g.low * e * (i < 50 ? (float)i / 50 : 1); e *= down; o *= shut;
    }
}
/* the line: which note of the chord (as gro_chord_notes has them) and how many octaves up; no root again on 4, 9 and 14: there it breathes */
static void acid_line(struct gro_set *s)
{
    static const int8_t STEP[16][2] = { { 0, 0 }, { 0, 0 }, { 0, 1 }, { -1, 0 }, { 3, 0 }, { 0, 0 }, { 0, 1 }, { 0, 0 }, { -1, 0 }, { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 0 }, { -1, 0 }, { 2, 0 }, { 0, 0 } };
    s->loud = 1u << 0 | 1u << 2 | 1u << 6 | 1u << 12;
    for (int c = 0; c < GRO_CHORDS; c++) {
        int note[4]; gro_chord_notes(s->key, s->which, c, 0, note);
        for (int i = 0; i < 16; i++) s->line[c][i] = STEP[i][0] < 0 ? 0 : (int32_t)(65536 * powf(2, (float)(note[STEP[i][0]] - note[0] + 12 * STEP[i][1] - 12) / 12) + 0.5f);        /* its sound is made an octave above the root */
    }
}
#endif
