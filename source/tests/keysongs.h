/* keysongs.h -- ExtendRR tests: songs made in code whose sections are known, and the waveform data rekordbox would write.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each song is a list of parts; a part says what plays: kick, bass line, hats, clap, pad, lead, voice, noise riser, snare roll,
 * drone. It is made as sound at 11025 Hz and then measured the way rekordbox does it, as far as an open frequency sweep and two
 * songs show it: low = 2nd order low pass at 300 Hz, mid = 245 to 1190 Hz, high = 4th order high pass at 2750 Hz, linear, a tone
 * of the same strength gives 80 / 88 / 127, at once up and 0.92 / 0.86 / 0.67 per entry down, at most 127, 150 entries a second.
 * A deep tone that stands does not tremble there (78 to 81), so a peak is held for 30 ms before it falls.
 *
 * rekordbox's edges are made with the mistakes seen in those two songs: a third of them a bar beside the change, more edges where nothing changes.
 */
#ifndef KEYSONGS_H
#define KEYSONGS_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/phrases/keysec.h"

#define KS_SR 11025
enum { K_FOUR = 1, K_BREAKS, K_HALF, K_SPARSE };                   /* kick patterns: every beat; breakbeat; half time; first beat only */
enum { B_OFF = 1, B_ROLL, B_LONG, B_SUB, B_PLUCK };                  /* bass lines: between the kicks; 16ths; long notes; deep and long; short on the beat */
struct ks_part {
    uint8_t is, bars;                    /* what it is: PHR_, 0 = any name will do */
    uint8_t kick, bass, hats, clap, pad, lead, voice, riser, roll, drone;       /* kick and bass: pattern | strength in tenths << 4 (0 = 10); the others 0 .. 10 */
    uint8_t flag;
};
enum { F_GAP = 1, F_REST = 2, F_FADE = 4, F_FILTER = 8, F_UP = 16, F_DOWN = 32 };       /* last bar without kick and bass; the bass rests in bar 4; fades out; low cut closes the bass slowly; everything grows; everything shrinks */
struct ks_song { const char *name; uint16_t bpm10; uint8_t gain, lead_in; const struct ks_part *p; int n; };        /* gain in tenths; lead_in: beats before the first bar */
struct ks_data { uint8_t *bands; uint32_t count, beats, *grid; struct xrr_phrases *raw; uint8_t *truth; unsigned bars; uint32_t *edge; unsigned edges; };       /* truth: PHR_ of each bar; edge: bars where it changes */

static uint32_t ks_seed = 1;
static uint32_t ks_rnd(void) { ks_seed ^= ks_seed << 13; ks_seed ^= ks_seed >> 17; ks_seed ^= ks_seed << 5; return ks_seed; }
static float ks_noise(void) { return (float)(int32_t)ks_rnd() / 2147483648.f; }

struct ks_bq { float b0, b1, b2, a1, a2, x1, x2, y1, y2; };
static void ks_filter(struct ks_bq *f, int high, float fc, float q)
{
    float w = 6.2831853f * fc / KS_SR, c = cosf(w), al = sinf(w) / (2 * q), a0 = 1 + al;
    memset(f, 0, sizeof *f);
    f->b0 = f->b2 = (high ? 1 + c : 1 - c) / 2 / a0; f->b1 = (high ? -(1 + c) : 1 - c) / a0; f->a1 = -2 * c / a0; f->a2 = (1 - al) / a0;
}
static float ks_run(struct ks_bq *f, float x)
{
    float y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y;
    return y;
}

static float ks_part_strength(uint8_t v) { int s = v >> 4; return s ? s / 10.f : 1.f; }
/* one song; small: every sample of the slow voices is still made, only the parts are cut to this share of their bars (0 = as they are) */
static void ks_make(const struct ks_song *s, struct ks_data *o, uint32_t seed)
{
    static const float NOTE[8] = { 1, 1, 1.189f, 1, .891f, 1, 1.335f, .891f };
    double spb = KS_SR * 600. / s->bpm10; unsigned bars = 0, bar = 0;
    memset(o, 0, sizeof *o); ks_seed = seed * 2654435761u | 1;
    for (int i = 0; i < s->n; i++) bars += s->p[i].bars;
    o->bars = bars; o->truth = malloc(bars); o->edge = malloc((bars + 1) * sizeof *o->edge);
    uint32_t total = (uint32_t)((bars * 4 + s->lead_in) * spb) + KS_SR / 2;
    o->count = (uint32_t)((uint64_t)total * 150 / KS_SR); o->bands = calloc(o->count + 1, 3);
    struct ks_bq lo, m1, m2, h1, h2, pl, bl, rh; float env[3] = { 0, 0, 0 }; int held[3] = { 0, 0, 0 }; const float fall[3] = { powf(.92f, 150.f / KS_SR), powf(.86f, 150.f / KS_SR), powf(.67f, 150.f / KS_SR) };
    ks_filter(&lo, 0, 300, .707f); ks_filter(&m1, 1, 245, .707f); ks_filter(&m2, 0, 1190, .707f); ks_filter(&h1, 1, 2750, .54f); ks_filter(&h2, 1, 2750, 1.31f);
    ks_filter(&pl, 0, 900, .7f); ks_filter(&bl, 0, 500, .9f); ks_filter(&rh, 1, 1500, .7f);
    float kp = 0, bp = 0, sp = 0, dp = 0, lp = 0, vp = 0, pp[3] = { 0, 0, 0 }; int part = 0; unsigned into = 0; float root = 42.f + (float)(seed % 12);
    long lead = lround(s->lead_in * spb), old = -1; uint32_t entry = 0;
    for (uint32_t t = 0; t < total; t++) {
        double at = ((double)t - lead) / spb; float x = 0;
        if (at >= 0 && at < bars * 4) {
            unsigned b = (unsigned)(at / 4); float beat = (float)(at - b * 4.), fb = beat - floorf(beat), sec = (float)(spb / KS_SR);
            if ((long)b != old) { old = b; for (part = 0, into = b; into >= s->p[part].bars; into -= s->p[part++].bars) { } bar = b; }
            const struct ks_part *p = &s->p[part]; float way = (float)(into + beat / 4) / p->bars; int n16 = (int)(beat * 4), nb = (int)beat;
            int gap = p->flag & F_GAP && into + 1 == p->bars, rest = p->flag & F_REST && into % 8 == 3;
            float f16 = beat * 4 - (float)n16, duck = 1, note = root * NOTE[(bar / 2) & 7], thin = p->flag & F_FILTER ? 1 - way : 1;
            float kick = 0, since = 9;                                   /* beats since the last kick */
            int kp_ = p->kick & 15;
            if (kp_ && !gap) {
                since = kp_ == K_FOUR ? fb : kp_ == K_HALF ? fmodf(beat, 2) : kp_ == K_SPARSE ? beat : beat < 1.5f ? beat : beat < 2.5f ? beat - 1.5f : beat - 2.5f;
                float q = since * sec; kp = since < .001f + 1.f / (float)spb ? 0 : kp + (45 + 110 * expf(-q * 38)) / KS_SR; kick = sinf(6.2831853f * kp) * expf(-q * 9) * .8f * ks_part_strength(p->kick);
                if (q < .004f) kick += .3f * ks_noise();
                duck = since < .5f ? .35f + 1.3f * since : 1;
            }
            x += kick;
            if (p->bass & 15 && !gap && !rest) {
                int bk = p->bass & 15; float g = ks_part_strength(p->bass) * thin, a;
                bp += note * (bk == B_SUB ? 1.f : 1.5f) / KS_SR; bp -= floorf(bp);
                a = bk == B_OFF ? (fb > .45f && fb < .95f) : bk == B_ROLL ? (n16 % 4 ? expf(-f16 * 1.6f) : .25f) : bk == B_PLUCK ? expf(-fb * 2.5f) : 1;
                float w = bk == B_SUB ? sinf(6.2831853f * bp) : ks_run(&bl, (bp * 2 - 1) * .8f + .5f * sinf(6.2831853f * bp));
                x += w * a * g * duck * .55f;
            }
            if (p->drone) { dp += root / KS_SR; dp -= floorf(dp); x += sinf(6.2831853f * dp) * p->drone * .05f; }
            if (p->hats) { float h = expf(-f16 * 7) * (n16 % 4 == 2 ? 1.f : .45f); x += ks_noise() * h * p->hats * .035f; }
            if (p->clap && (nb == 1 || nb == 3)) x += ks_noise() * expf(-fb * 9) * p->clap * .05f;
            if (p->pad) { float g = 0; for (int i = 0; i < 3; i++) { pp[i] += root * (i == 0 ? 4 : i == 1 ? 4.76f : 5.99f) * NOTE[(bar / 2) & 7] / KS_SR; pp[i] -= floorf(pp[i]); g += pp[i] * 2 - 1; } x += ks_run(&pl, g) * p->pad * .012f * (kp_ ? duck : 1); }
            if (p->lead) { lp += root * 8 * NOTE[(n16 * 5 + (int)bar) & 7] / KS_SR; lp -= floorf(lp); x += (lp < .5f ? 1 : -1) * expf(-f16 * 1.5f) * p->lead * .022f; }
            if (p->voice) { float sy = fmodf(beat * 1.5f + (float)(bar % 3) * .3f, 1), a = sy < .75f && bar % 4 != 3 ? sinf(sy * 4.18879f) : 0; vp += (165 + 30 * sinf(beat * 2)) / KS_SR; vp -= floorf(vp); x += (vp < .2f ? 1 - vp * 5 : 0) * a * p->voice * .07f + ks_noise() * a * p->voice * .004f; }
            if (p->riser) x += ks_run(&rh, ks_noise()) * way * way * p->riser * .06f;
            if (p->roll) { float d = way < .5f ? 1 : way < .75f ? 2 : 4, r = beat * d - floorf(beat * d); sp += 190.f / KS_SR; sp -= floorf(sp); x += (ks_noise() * .6f + sinf(6.2831853f * sp) * .4f) * expf(-r * 4) * p->roll * .05f * (.3f + .7f * way); }
            if (p->flag & F_FADE) x *= 1 - way;
            if (p->flag & F_UP) x *= .15f + .85f * way;
            if (p->flag & F_DOWN) x *= 1 - .8f * way;
        }
        x *= s->gain / 10.f; if (s->gain > 10) x = tanhf(x);              /* a loud master */
        float v[3] = { fabsf(ks_run(&lo, x)) * 100, fabsf(ks_run(&m2, ks_run(&m1, x))) * 112, fabsf(ks_run(&h2, ks_run(&h1, x))) * 160 };
        for (int c = 0; c < 3; c++) {
            if (v[c] >= env[c]) { env[c] = v[c]; held[c] = KS_SR / (c ? 150 : 33); } else if (held[c]) held[c]--; else env[c] *= fall[c];
        }
        uint32_t e = (uint32_t)((uint64_t)t * 150 / KS_SR);
        if (e != entry) { for (int c = 0; c < 3; c++) o->bands[entry * 3 + (unsigned)c] = (uint8_t)(env[c] > 127 ? 127 : env[c]); entry = e; if (entry >= o->count) break; }
    }
    o->beats = bars * 4 + s->lead_in; o->grid = malloc(o->beats * sizeof *o->grid);
    for (uint32_t i = 0; i < o->beats; i++) o->grid[i] = (uint32_t)(i * spb * 1000 / KS_SR) << 3 | ((i + 4 - s->lead_in % 4) % 4 + 1);
    bar = 0;
    for (int i = 0; i < s->n; i++) for (int k = 0; k < s->p[i].bars; k++) { o->truth[bar] = s->p[i].is; if (!bar || o->truth[bar - 1] != o->truth[bar]) o->edge[o->edges++] = bar; bar++; }
    /* rekordbox's edges: every change of the parts, a third of them beside it; some more in between */
    unsigned at = 0, n = 0, last = 0; o->raw = calloc(1, sizeof *o->raw + (bars + 1) * sizeof(struct xrr_phrase));
    for (int i = 0; i < s->n; i++) {
        unsigned r = ks_rnd() % 100, w = at + (r < 18 && at ? 1 : 0) - (r >= 18 && r < 33 && at > 2 ? 1 : 0) + (r >= 33 && r < 36 && at ? 2 : 0);
        if (n && w <= last) w = last + 1;
        if (w < bars) { o->raw->p[n].beat = (uint16_t)(w * 4 + s->lead_in % 4); o->raw->p[n++].kind = (uint16_t)(ks_rnd() % 7 + 1); last = w; }
        unsigned end = at + s->p[i].bars;
        while (last + 12 <= end) { static const uint8_t L[] = { 8, 8, 4, 7, 9, 5, 12, 8 }; w = last + L[ks_rnd() & 7]; if (w + 3 > end) break; o->raw->p[n].beat = (uint16_t)(w * 4 + s->lead_in % 4); o->raw->p[n++].kind = (uint16_t)(ks_rnd() % 7 + 1); last = w; }
        at = end;
    }
    o->raw->n = (uint16_t)n; o->raw->end = (uint16_t)(bars * 4 + s->lead_in % 4);
}
static void ks_free(struct ks_data *o) { free(o->bands); free(o->grid); free(o->raw); free(o->truth); free(o->edge); memset(o, 0, sizeof *o); }
#endif
