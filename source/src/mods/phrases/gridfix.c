/* gridfix.c -- ExtendRR: where the beat lines of a song belong. See gridfix.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 1 The low band's jumps are a list of times, a few hundred to a thousand a song.
 * 2 Tempo: how well do they fall on beats, halves, thirds and quarters of a beat, for every tempo within 2.6 % of the grid's? All at once
 *   over the whole song, so two tempos 0.01 % apart can be told from each other.
 * 3 Which place in the beat is the beat? The one with the most, loudest and most clicking hits; the grid's own if it is nearly as good.
 * 4 A straight line through the hits there: least squares, thrown out what is further away than 25, then 12 ms.
 * 5 Is it one tempo? Every 16 beats alone have to say the same place, to 8 ms.
 * Without a grid (gridnew.c) 2 goes over one whole doubling of tempos, and 3 has nobody to agree with.
 * The numbers in say() and grid_line_sure() are from 18 kinds of made-up songs, each at the edge where nothing right is made wrong.
 */
#include "gridfix.h"
#include "gridfit.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY 6.6666667f                 /* ms */
#define ROOM  8192                       /* hits: a restless bass makes thousands, most of them too small to count. More: nothing is said */
#define MOST  4096                       /* of these for the tempo: its time grows with them */
#define TAU   6.283185307
#define RIGHT 12                         /* ms; below that a grid is right: a flam is heard from about 20 */
struct hit { float ms, w, click; };      /* w: beside the loudest around it, 0 .. 1; click: the same for mid and high */
struct work { struct hit raw[ROOM], h[ROOM]; float a[ROOM], b[ROOM], c[ROOM], d[ROOM]; };

static double down(double x) { int k = (int)x; return k - (x < k); }                       /* floor() and fmod() are slow on this processor */
static double off(double ms, double first, double beat) { double p = (ms - first) / beat; return (p - down(p + .5)) * beat; }        /* ms from the nearest line */
static float top(const float *u, int i, int n, int far) { float m = 0; for (int k = i - far < 0 ? 0 : i - far; k <= i + far && k < n; k++) if (u[k] > m) m = u[k]; return m; }

/* 1 */
static int hits(const uint8_t *b, uint32_t count, struct work *q)
{
    enum { BACK = 4, GROW = 3 };         /* 27 and 20 ms, in entries */
    struct hit *h = q->raw; int n = 0, kept = 0;
    for (uint32_t i = BACK; i + 1 < count && n < ROOM; ) {
        int was = 0, most = b[i * 3], click = 0, up;
        for (uint32_t k = 1; k <= BACK; k++) if (b[(i - k) * 3] > was) was = b[(i - k) * 3];      /* over all of the last 27 ms: a deep tone trembles in the entries, that is no hit */
        if ((up = b[i * 3] - was) < 5) { i++; continue; }
        for (uint32_t k = 1; k <= GROW && i + k < count; k++) if (b[(i + k) * 3] > most) most = b[(i + k) * 3];
        for (uint32_t k = i - 2; k <= i && k + 2 < count; k++) for (uint32_t s = 1; s < 3; s++) { int u = b[(k + 2) * 3 + s] - b[k * 3 + s]; if (u > click) click = u; }
        float all = (float)(most - was), part = (float)up / all;                                /* a jump late in an entry shows only a little of itself there */
        h[n++] = (struct hit){ ((float)i + 1 - .5f * part - .5f * part * part) * ENTRY, all, (float)click };
        i += GROW;
    }
    for (int i = 0; i < n; i++) { q->a[i] = h[i].w; q->b[i] = h[i].click; }
    for (int i = 0, lo = 0, hi = 0; i < n; i++) {                                               /* beside the loudest within 0.6 s; less than a quarter of it is nothing */
        while (h[i].ms - h[lo].ms > 600 && lo < i) lo++;
        while (hi + 1 < n && h[hi + 1].ms - h[i].ms < 600) hi++;
        int far = i - lo > hi - i ? i - lo : hi - i; float w = q->a[i] / top(q->a, i, n, far), s = top(q->b, i, n, far);
        if (w >= .25f) q->h[kept++] = (struct hit){ h[i].ms, w, s > 12 ? q->b[i] / s : 0 };
    }
    memcpy(h, q->h, (size_t)kept * sizeof *h);
    return n < ROOM ? kept : 0;
}
/* A grid may have more than one tempo and be right. So the hits are taken in the grid's own time: a hit half way between two lines is half
 * way there too, but all lines are the same way apart. In a grid with one tempo nothing changes */
static double wide(const uint32_t *ms, uint32_t beats) { return (double)(ms[beats - 1] - ms[0]) / (beats - 1); }
static int own_time(const struct hit *h, int n, const uint32_t *ms, uint32_t beats, struct hit *to)
{
    double one = wide(ms, beats); uint32_t k = 0; int m = 0;
    for (int i = 0; i < n; i++) {
        while (k + 2 < beats && ms[k + 1] <= h[i].ms) k++;
        double w = (double)ms[k + 1] - ms[k]; if (w <= 0) continue;
        to[m] = h[i]; to[m++].ms = (float)(ms[0] + (k + (h[i].ms - ms[k]) / w) * one);
    }
    return m;
}
/* 2: each hit's own hand is turned on by a fixed step, two multiplications instead of a sine */
static double tempo(struct work *q, int n, double from, double wide_, float *peak, float *each, int *many)      /* beats a ms; each: how well each step does, NULL = not wanted */
{
    const struct hit *h = q->h; float *cr = q->a, *ci = q->b, *sr = q->c, *si = q->d;
    double all = 0, len = h[n - 1].ms - h[0].ms, step = 1 / (8 * len), best = from, high = -1;
    int steps = (int)(wide_ / step) + 1; if (n > MOST) n = MOST;
    for (int i = 0; i < n; i++) {
        double t = h[i].ms - h[0].ms, a = t * from, d = t * step * TAU; a = (a - down(a)) * TAU;
        cr[i] = (float)cos(a); ci[i] = (float)sin(a); sr[i] = (float)cos(d); si[i] = (float)sin(d); all += h[i].w;
    }
    for (int k = 0; k < steps; k++) {
        float x1 = 0, y1 = 0, x2 = 0, y2 = 0, x3 = 0, y3 = 0, x4 = 0, y4 = 0;
        for (int i = 0; i < n; i++) {
            float c = cr[i], s = ci[i], w = h[i].w, c2 = c * c - s * s, s2 = 2 * c * s;
            x1 += w * c; y1 += w * s; x2 += w * c2; y2 += w * s2; x3 += w * (c2 * c - s2 * s); y3 += w * (s2 * c + c2 * s);
            x4 += w * (c2 * c2 - s2 * s2); y4 += w * 2 * c2 * s2;
            cr[i] = c * sr[i] - s * si[i]; ci[i] = s * sr[i] + c * si[i];
        }
        double v = (double)x1 * x1 + (double)y1 * y1 + (double)x2 * x2 + (double)y2 * y2 + (double)x3 * x3 + (double)y3 * y3 + (double)x4 * x4 + (double)y4 * y4;
        if (v > high) { high = v; best = from + k * step; }
        if (each) each[k] = (float)v;
    }
    if (many) *many = steps;
    *peak = (float)(sqrt(high) / all);
    return 1 / best;
}
/* 4 */
struct fit { double first, beat, spread; float share, bad; };
static void line(const struct hit *h, int n, struct fit *f, double far)
{
    for (int turn = 0; turn < 4; turn++) {
        double sw = 0, sk = 0, st = 0, skk = 0, skt = 0, e = 0; int used = 0;
        for (int i = 0; i < n; i++) {
            double p = off(h[i].ms, f->first, f->beat); if (fabs(p) > far) continue;
            double k = down((h[i].ms - f->first) / f->beat + .5), w = h[i].w;
            sw += w; sk += w * k; st += w * p; skk += w * k * k; skt += w * k * p; e += w * p * p; used++;
        }
        double q = sw * skk - sk * sk; if (used < 16 || q <= 0) return;
        double b = (sw * skt - sk * st) / q, a = (st - b * sk) / sw; f->first += a; f->beat += b; f->spread = sqrt(e / sw);
    }
}
/* the line through the hits at one place, how many beats have one there, and 5 */
static struct fit fit_at(const struct hit *h, int n, double first, double beat)
{
    struct fit o = { first, beat, 99, 0, 1 }; int parts = 0, bad = 0, has = 0, could = 0; double t = h[0].ms;
    line(h, n, &o, 25); line(h, n, &o, 12);
    for (int i = 0, k; i < n; i = k) {
        int m = 0; double w = 0, p = 0, last = -1;
        for (k = i; k < n && h[k].ms < t + 16 * o.beat; k++) {
            double q = off(h[k].ms, o.first, o.beat), b = down((h[k].ms - o.first) / o.beat + .5);
            if (fabs(q) < 40 && h[k].w > .5f) { w += h[k].w; p += h[k].w * q; if (fabs(q) < 14 && b != last) { m++; last = b; } }
        }
        if (k - i >= 8 && w > 2) { parts++; bad += fabs(p / w) > 8; has += m; could += 16; }
        if (k == i) k++;
        t += 16 * o.beat; if (k < n && h[k].ms > t) t = h[k].ms;
    }
    if (could) o.share = (float)has / (float)could;
    if (parts) o.bad = (float)bad / (float)parts;
    return o;
}
enum { PL = 96 };                        /* places in a beat */
static int spot(double ms, double first, double beat) { double p = (ms - first) / beat; return (int)((p - down(p)) * PL) % PL; }
/* the share of the song whose hits lie elsewhere in the beat than those of the whole song: another tempo from there on */
static float odd_parts(const struct hit *h, int n, const struct fit *f)
{
    float much[PL] = { 0 }, hill[PL], all = 0, w = 0, mine = 0, mw = 0; int odd = 0, parts = 0; double t = h[0].ms + 16 * f->beat;
    for (int i = 0; i < n; i++) much[spot(h[i].ms, f->first, f->beat)] += h[i].w;
    for (int k = 0; k < PL; k++) { hill[k] = 0; for (int j = -2; j <= 2; j++) hill[k] += much[(k + j + PL) % PL]; }
    for (int i = 0; i < n; i++) { all += h[i].w * hill[spot(h[i].ms, f->first, f->beat)]; w += h[i].w; }
    all /= w;
    for (int i = 0; i <= n; i++) {
        if (i == n || h[i].ms >= t) {
            if (mw >= 4) { parts++; odd += mine / mw < .4f * all; }
            mine = mw = 0; if (i == n) break;
            while (h[i].ms >= t) t += 16 * f->beat;
        }
        mine += h[i].w * hill[spot(h[i].ms, f->first, f->beat)]; mw += h[i].w;
    }
    return parts ? (float)odd / (float)parts : 1;
}
static int say(const struct grid_line *o, double by, double run)
{
    int four = o->share >= .7f; double a = fabs(by), z = fabs(by + run), most = a > z ? a : z;
    if (o->peak < .95f || o->bad > .15f || o->odd > .25f) return o->peak >= .3f && o->share >= .15f ? GF_CHANGES : GF_CANNOT;
    if (o->spread > (four ? 6.5f : 2.7f) && !(!four && o->peak > 1.25f && o->spread < 4)) return GF_CANNOT;
    if (o->own ? o->near < .5f || (!four && a > 30) : !four || o->margin < 2) return GF_CANNOT;
    return most < RIGHT ? GF_FITS : fabs(run) < RIGHT ? GF_MOVE : GF_BPM;
}
static void find(struct work *q, int n, const uint32_t *ms, uint32_t beats, int alone, struct grid_line *o)      /* alone: that grid is only a tempo to look at, its place means nothing */
{
    const struct hit *h = q->h; double grid = wide(ms, beats), len = h[n - 1].ms - h[0].ms;
    if (grid < 200 || grid > 1500 || len < 60000) return;
    double beat = tempo(q, n, 1 / grid * .974, 1 / grid * .052, &o->peak, NULL, NULL);
    float much[PL] = { 0 }, hill[PL], best = 0, near = 0, next = 0; int at = 0, by = -1;                /* 3; by: the best place within an eighth of the grid's own */
    for (int i = 0; i < n; i++) much[spot(h[i].ms, ms[0], beat)] += h[i].w * (.35f + .65f * h[i].click);
    for (int k = 0; k < PL; k++) { hill[k] = 0; for (int j = -3; j <= 3; j++) hill[k] += much[(k + j + PL) % PL] * (float)(4 - abs(j)) / 4; if (hill[k] > best) { best = hill[k]; at = k; } }
    for (int d = -PL / 8; d <= PL / 8; d++) { int k = (d + PL) % PL; if (hill[k] > near && hill[k] >= hill[(k + 1) % PL] && hill[k] >= hill[(k + PL - 1) % PL]) { near = hill[k]; by = k; } }
    for (int k = 0; k < PL; k++) { int d = abs(k - at); if (d > PL / 2) d = PL - d; if (d > PL / 12 && hill[k] > next) next = hill[k]; }
    o->margin = best / (next + 1e-3f); o->near = near / best;
    struct fit f = fit_at(h, n, ms[0] + (at + .5) * beat / PL, beat), g = by >= 0 && by != at ? fit_at(h, n, ms[0] + (by + .5) * beat / PL, beat) : f;
    int own = !alone && by >= 0 && !(o->margin >= 2.5f && f.share >= .8f) && o->near >= .35f && g.share >= .2f;
    if (own) f = g;
    o->own = !alone && (own || by == at); o->share = f.share; o->bad = f.bad; o->spread = (float)f.spread; o->odd = odd_parts(h, n, &f);
    double t = f.first - down((f.first - h[0].ms) / f.beat) * f.beat, first = off(t, ms[0], grid), run = (f.beat / grid - 1) * len;       /* at the first hit, and what comes on top of it until the last */
    o->what = say(o, first, run); o->move = (int)down(first + run / 2 + .5); o->bpm_x100 = (int)(6000000 / f.beat + .5);
    o->worst = (int)(fabs(first) > fabs(first + run) ? fabs(first) : fabs(first + run));
    o->first = t; o->beat = f.beat;
}
int grid_line(const uint32_t *ms, uint32_t beats, const uint8_t *bands, uint32_t count, struct grid_line *o)
{
    memset(o, 0, sizeof *o);
    while (beats && !ms[0]) { ms++; beats--; }               /* GRID ADJUST put these before the song's start: they stand at 0, not where they belong */
    if (beats < 64 || count < 64) return 0;
    struct work *q = malloc(sizeof *q); if (!q) return -1;
    int n = hits(bands, count, q);
    if (n >= 64 && (n = own_time(q->raw, n, ms, beats, q->h)) >= 64) find(q, n, ms, beats, 0, o);
    free(q);
    return 0;
}
/* The tempos of one doubling, from low (BPM) up to twice as much: the best, and the best of those that are 4 % and more away from it */
int grid_first(const uint8_t *bands, uint32_t count, double low, struct grid_first o[2])
{
    enum { SPAN = 600000 };                                  /* ms: ten minutes say it, and the time grows with the square */
    memset(o, 0, 2 * sizeof *o);
    struct work *q = count < 64 ? NULL : malloc(sizeof *q); float *each = q ? malloc(sizeof *each * (size_t)(low / 60000 * 8 * SPAN + 16)) : NULL;
    if (!each) { free(q); return count < 64 ? 0 : -1; }
    int n = hits(bands, count, q), a = 0, z = n, many = 0; const double from = low / 60000;
    if (n > 1 && q->raw[n - 1].ms - q->raw[0].ms > SPAN) {      /* its middle */
        const float mid = (q->raw[n - 1].ms + q->raw[0].ms) / 2;
        while (q->raw[a].ms < mid - SPAN / 2) a++;
        while (q->raw[z - 1].ms > mid + SPAN / 2) z--;
    }
    n = z - a > MOST ? MOST : z - a;
    if (n >= 64 && q->raw[a + n - 1].ms - q->raw[a].ms >= 60000) {
        memcpy(q->h, q->raw + a, (size_t)n * sizeof *q->h);
        o[0].beat = tempo(q, n, from, from, &o[0].peak, each, &many);
        const double step = from / (many - 1); int best = 0, next = -1; double all = 0;
        for (int k = 0; k < many; k++) if (each[k] > each[best]) best = k;
        for (int k = 0; k < many; k++) {
            const double r = (from + k * step) * o[0].beat;
            if ((r < .96 || r > 1.04) && (r < 1.92 && r > .52) && (next < 0 || each[k] > each[next])) next = k;      /* the doubling's two ends are one tempo */
        }
        for (int i = 0; i < n; i++) all += q->h[i].w;
        if (next >= 0) { o[1].beat = 1 / (from + next * step); o[1].peak = (float)(sqrt(each[next]) / all); }
    }
    free(each); free(q);
    return 0;
}
int grid_line_alone(double beat, const uint8_t *bands, uint32_t count, struct grid_line *o)
{
    memset(o, 0, sizeof *o);
    const uint32_t beats = beat > 0 && count >= 64 ? (uint32_t)((double)count * 20 / 3 / beat) + 1 : 0;
    if (beats < 32) return 0;
    struct work *q = malloc(sizeof *q); uint32_t *ms = q ? malloc(beats * sizeof *ms) : NULL;
    if (!ms) { free(q); return -1; }
    for (uint32_t i = 0; i < beats; i++) ms[i] = (uint32_t)(i * beat + .5);
    int n = hits(bands, count, q); memcpy(q->h, q->raw, (size_t)n * sizeof *q->h);
    if (n >= 64) find(q, n, ms, beats, 1, o);
    free(ms); free(q);
    return 0;
}
int grid_line_sure(const struct grid_line *o)
{
    return o->what != GF_CANNOT && o->what != GF_CHANGES && o->share >= .9f && o->peak >= 1.3f && o->bad <= .08f && o->odd <= .15f && o->spread <= 3
        && (o->margin >= 2.5f || (o->own && o->near >= .98f && o->margin >= 1.5f));
}
int grid_line_bpm(const struct grid_line *o, const uint32_t *ms, uint32_t beats, int *song, int *grid)
{
    while (beats && !ms[0]) { ms++; beats--; }
    if (o->what != GF_BPM || o->worst < GRID_LIMIT_MS || beats < 2) return 0;
    double one = wide(ms, beats);
    for (uint32_t i = 1; i < beats; i++) if (fabs((double)ms[i] - ms[i - 1] - one) > 2) return 0;       /* several tempos: there is no one BPM to name */
    *song = o->bpm_x100; *grid = (int)(6000000 / one + .5);
    return *song != *grid;
}
