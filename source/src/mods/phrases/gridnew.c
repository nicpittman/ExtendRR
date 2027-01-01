/* gridnew.c -- ExtendRR: a beat grid for a song that has none. See gridnew.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * gridfix.c does the measuring: it finds the best tempo of one doubling (grid_first) and then the line through the kicks at that tempo and at half of it
 * (grid_line_alone): of a song with 87 BPM only every other line of 174 has a kick, and at 87 each has one. Here is only what follows from that.
 * SURE   one of the two lines is as good as gridfix.c asks for before it would move a grid, no other tempo is nearly as good, and hats, claps and the rest
 *        agree: they fall on halves and quarters of the beat. A bass line that plays every third sixteenth has the most even low band there is, at 4/3
 *        of the tempo, and only its hats give it away: they are on the thirds of that beat. So a song in triplets is never SURE. And nothing in the low band
 *        half way between the beats comes near those on them: a bass off the beat can be louder than the kick, and then its line is the better one.
 * MAYBE  one tempo in the whole song and one place in the beat that is clearly the best, but too many beats without a kick to be sure.
 * NONE   everything else. A drummer who drifts, a song with two tempos, a broken beat whose kicks are as often between the beats as on them.
 * The 1  where parts begin and end the loudness changes, and that is at the beginning of a bar. At least four such places, nearly all on the same beat of
 *        the bar, else it is not known. The clap on 2 and 4 may contradict, and then it is not known either.
 */
#include "gridnew.h"
#include "gridfix.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define RIVAL .4f                        /* see rival(). Made-up songs: right ones to .29, wrong ones from .93 */
enum { SIDE = 8 };                       /* beats before and after a place, whose loudness is compared */
struct beat { float mean[3], low, clap; };       /* loudness of the beat; how much the low band and the mid and high ones jump on it */

static struct beat *each_beat(const uint8_t *b, uint32_t count, double first, double beat, int n)
{
    struct beat *q = calloc((size_t)n, sizeof *q);
    for (int i = 0; q && i < n; i++) {
        const uint32_t a = (uint32_t)((first + i * beat) * .15), z = (uint32_t)((first + (i + 1) * beat) * .15); int was[3] = { 0, 0, 0 }, top[3] = { 0, 0, 0 };
        for (uint32_t k = a; k < z && k < count; k++) for (int c = 0; c < 3; c++) q[i].mean[c] += b[k * 3 + (uint32_t)c];
        for (int c = 0; c < 3; c++) q[i].mean[c] /= (float)(z - a);
        for (int k = -6; k <= 6; k++) for (int c = 0; c < 3; c++) {          /* 40 ms on each side of the line */
            const int64_t at = (int64_t)a + k; if (at < 0 || at >= (int64_t)count) continue;
            const int v = b[at * 3 + c]; if (k < -2) { if (v > was[c]) was[c] = v; } else if (v > top[c]) top[c] = v;
        }
        q[i].low = (float)(top[0] > was[0] ? top[0] - was[0] : 0); q[i].clap = (float)((top[1] > was[1] ? top[1] - was[1] : 0) + (top[2] > was[2] ? top[2] - was[2] : 0));
    }
    return q;
}
/* Hats, claps and the rest between the beats: do they stand on halves and quarters of it? Each is a hand that turns four times a beat: on a quarter it points
 * up, and those on thirds or fifths cancel each other. Fewer than one for each second beat, or hardly any in
 * the second half of it (there a bass note only ends): nobody agrees */
static int upper_agrees(const uint8_t *b, uint32_t count, double first, double beat, int n)
{
    double up4 = 0, all = 0, late = 0; int many = 0, was = 0;
    for (uint32_t j = (uint32_t)(first * .15) + 2; j + 3 < count; j++) {
        int up = 0, next = 0;
        for (int c = 1; c < 3; c++) {
            const int u = b[(j + 1) * 3 + (uint32_t)c] - b[(j - 1) * 3 + (uint32_t)c], v = b[(j + 2) * 3 + (uint32_t)c] - b[j * 3 + (uint32_t)c];
            if (u > up) up = u;
            if (v > next) next = v;
        }
        if (up >= 6 && up >= was && up > next) {
            double at = (j / .15 - first) / beat; at -= floor(at);
            if (at > .12 && at < .88) { up4 += up * cos(at * 4 * 6.283185307); all += up; many++; if (at > .4) late += up; }
        }
        was = up;
    }
    return many * 2 >= n && up4 > .6 * all && late > .25 * all;
}
/* How loud the low band jumps half way between two beats, beside how loud on them: a bass off the beat can be as even as the kick, and louder */
static float rival(const uint8_t *b, uint32_t count, const struct beat *on, double first, double beat, int n)
{
    struct beat *q = each_beat(b, count, first + beat / 2, beat, n - 1); double at = 0, off = 0;
    for (int i = 0; q && i < n - 1; i++) { at += on[i].low; off += q[i].low; }
    free(q);
    return q && at > 0 ? (float)(off / at) : 1;
}
static int parity(double even, double odd, double clear) { return even > clear * odd ? 0 : odd > clear * even ? 1 : -1; }
static void the_one(const struct beat *q, int n, struct grid_new *o)
{
    double low[2] = { 0, 0 }, clap[2] = { 0, 0 }, by[8] = { 0 }, all = 0, most = 0; int places = 0, best4 = 0, best8 = 0; float *step = calloc((size_t)n, sizeof *step);
    for (int i = 0; i < n; i++) { low[i & 1] += q[i].low; clap[i & 1] += q[i].clap; }
    o->strong = parity(low[0], low[1], 1.3);
    const int claps = parity(clap[0], clap[1], 1.5);
    for (int i = SIDE; step && i + SIDE <= n; i++) {
        for (int c = 0; c < 3; c++) { float d = 0; for (int k = 0; k < SIDE; k++) d += q[i + k].mean[c] - q[i - 1 - k].mean[c]; step[i] += fabsf(d) / SIDE; }
        if (step[i] > most) most = step[i];
    }
    for (int i = SIDE; step && i + SIDE <= n; i++) {
        int top = step[i] > .3 * most && step[i] > 6;
        for (int k = -SIDE; k <= SIDE && top; k++) if (i + k >= 0 && i + k < n && (step[i + k] > step[i] || (step[i + k] == step[i] && k < 0))) top = 0;
        if (top) { by[i & 7] += step[i]; all += step[i]; places++; }
    }
    free(step);
    for (int k = 1; k < 8; k++) { if (by[k] > by[best8]) best8 = k; if (k < 4 && by[k] + by[k + 4] > by[best4] + by[best4 + 4]) best4 = k; }
    if (places < 4 || by[best4] + by[best4 + 4] < .8 * all) return;
    if (claps >= 0 && claps == (best4 & 1)) return;            /* a clap on the 1 and the 3: one of the two is wrong */
    o->of = by[best8] >= .8 * all ? 8 : 4; o->one = o->of == 8 ? best8 : best4;
}
/* Set on 993 real songs with a rekordbox grid, tried on 1000 others: 41 of 100 songs get a grid, and in 96 of 100 of these every line is within 30 ms of rekordbox's */
static int likely(const struct grid_line *l)
{
    const float clear = l->margin < 1 ? 1 : l->margin > 8 ? 8 : l->margin;
    if (l->odd > .3f || l->bad > .3f) return 0;                /* another tempo from somewhere on, or one that runs away: no line fits all of it */
    return 1.8f * (float)log(clear) + 1.5f * l->share + 1.35f * l->peak - 3 * l->odd > 3.6f;
}
int grid_new(const uint8_t *bands, uint32_t count, struct grid_new *o)
{
    struct grid_first f[2]; struct grid_line one, two;
    memset(o, 0, sizeof *o); o->strong = -1;
    if (grid_first(bands, count, GN_LOW, f)) return -1;
    o->next = f[1].beat;
    if (!f[0].beat || grid_line_alone(f[0].beat, bands, count, &one) || grid_line_alone(f[0].beat * 2, bands, count, &two)) return f[0].beat ? -1 : 0;
    const int clear = f[1].peak <= .8f * f[0].peak, slow = !grid_line_sure(&one) && grid_line_sure(&two);
    const struct grid_line *l = slow ? &two : &one;
    if (clear && grid_line_sure(l)) o->sure = GN_SURE;
    else if (likely(l)) o->sure = GN_MAYBE;
    else return 0;
    o->beat = slow ? l->beat / 2 : l->beat; o->first = l->first;
    int bpm = (int)(6000000 / o->beat + .5);                   /* in hundredths: 99.998 is 100, and 199.998 is 200, which is 100 */
    if (bpm < GN_LOW * 100) o->beat /= 2; else if (bpm >= GN_LOW * 200) o->beat *= 2;
    const double len = count * 20. / 3;
    while (o->first < 0) o->first += o->beat;
    const int n = (int)((len - o->first) / o->beat);
    struct beat *q = n > 4 * SIDE ? each_beat(bands, count, o->first, o->beat, n) : NULL;
    if (q) the_one(q, n, o);
    if (o->sure == GN_SURE && (!q || !upper_agrees(bands, count, o->first, o->beat, n) || rival(bands, count, q, o->first, o->beat, n) > RIVAL)) o->sure = GN_MAYBE;
    free(q);
    return 0;
}
void grid_fold(const struct grid_new *g, int low, struct grid_fold *o)
{
    int one = g->of ? g->one : -1, of = g->of;
    *o = (struct grid_fold){ g->first, g->beat, -1 };
    if (g->sure == GN_NONE || !(g->beat > 0) || low < 20) return;
    while ((int)(6000000 / o->beat + .5) < low * 100) { o->beat /= 2; if (of) one *= 2, of *= 2; }
    while ((int)(6000000 / o->beat + .5) >= low * 200) {
        const int stays = of ? one & 1 : g->strong > 0;
        o->first += stays * o->beat; o->beat *= 2;
        if (of) { one = (one - stays) / 2; of /= 2; }
    }
    if (of >= 4) o->one = one & 3;
}
