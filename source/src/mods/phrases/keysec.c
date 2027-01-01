/* keysec.c -- ExtendRR: the key sections of a song, named by its sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * THE RULE
 *  1. A bar is measured against the song's own loud bars. The bass is IN from 68 % of their low band, OUT up to 58 %, and also
 *     without the kick. A section is what three quarters of its bars are, else it has no name.
 *  2. The edges are rekordbox's, no others. One within 2 bars of the place where the bass clearly goes or comes moves there,
 *     the others move to the next line of the song's own count of 4 bars, where that is clear.
 *  3. IN is FULL, OUT is BREAK. OUT before the first FULL is the INTRO, after the last one the OUTRO; so are the parts there
 *     that have the bass but not yet, or no longer, 80 % of the song's level, neither low nor above.
 *  4. The BREAK before a FULL is BUILD from where it is a third louder than its quietest part, and stays so.
 *  5. Neighbours of one name are one section; the edges inside it stay as small ones.
 *
 * Measured on 76 songs of a DJ's stick: 1618 of rekordbox's 1623 edges are on the first beat of a bar, but of the 363 places
 * where the bass clearly goes or comes 26 are a bar beside the edge, 16 two bars, and 32 have none. In its two demo songs the
 * music changes at bars 9 and 33, and the edges are at 10 and 32. The FULL bars of these songs are at 90 to 105 % of the loud
 * level (a fifth of the bars are above that), hardly any at 80 to 90, the others spread below.
 *
 * The bands (PWV7) are low below 300 Hz, mid to 1.2 kHz, high from 2.7 kHz, 0 .. 127, up at once and slowly down (0.92 per
 * entry for the low one). So a kick is a rise of the low band, and what is there between the kicks, its lowest quarter, is the
 * bass line. The level of the bass is the mean and that quarter together.
 */
#include "keysec.h"
#include <stdlib.h>
#include <string.h>

enum { FAR = 2, SIDE = 4, LINE = 4, NEAR = 24, SHORT = 3 };      /* bars: an edge moves; looked at on each side of a place; the count; to each side for its count; a section has at least so many */
enum { OUT = -1, UNSURE, IN };
struct bar { uint32_t beat; uint16_t low, mid, high, bass, kick, step; int8_t is, solid; };          /* means and the bass are x 8 */

#ifndef KEYSEC_ADD
#define KEYSEC_ADD 0                        /* 1: a place where the bass clearly goes or comes and no edge is near gets one of ours */
#endif

static uint32_t ms_of(uint32_t g) { return g >> 3; }
static uint32_t diff(uint32_t a, uint32_t b) { return a > b ? a - b : b - a; }

/* --------------------------------- the bars -------------------------------- */
static void measure(struct bar *b, uint32_t from, uint32_t to, const uint8_t *bands)
{
    uint16_t hist[128] = { 0 }; uint32_t s[3] = { 0, 0, 0 }, rise = 0, n = to - from, seen = 0; int v = 0;
    const uint8_t *q = bands + (size_t)from * 3; unsigned last = from ? q[-3] : 0;
    for (uint32_t i = 0; i < n; i++, q += 3) {
        s[0] += q[0]; s[1] += q[1]; s[2] += q[2]; hist[q[0] & 127]++;
        if (q[0] > last + 2) rise += q[0] - last;                /* a tone that stands trembles by one or two */
        last = q[0];
    }
    while (v < 127 && (seen += hist[v]) * 4 < n) v++;            /* the lowest quarter of the low band */
    b->low = (uint16_t)(s[0] * 8 / n); b->mid = (uint16_t)(s[1] * 8 / n); b->high = (uint16_t)(s[2] * 8 / n);
    b->bass = (uint16_t)(b->low + v * 8); b->kick = (uint16_t)(rise > 2047 ? 4095 : rise * 2);
}
/* the bars of the song, from each first beat to the next. Bars without waveform end the list */
static unsigned bars_of(struct bar *b, unsigned room, const uint32_t *grid, uint32_t beats, const uint8_t *bands, uint32_t count)
{
    unsigned n = 0; uint32_t from = 0, at = 0; int open = 0;
    for (uint32_t i = 0; i <= beats; i++) {
        if (i < beats && (grid[i] & 7) != 1) continue;
        uint64_t e = i < beats ? (uint64_t)ms_of(grid[i]) * 3 / 20 : count;      /* the last one: to the end of the song */
        if (e > count) e = count;
        if (open && (n == room || e < from + 30 || e - from > 60000)) break;
        if (open) { b[n].beat = at; measure(&b[n++], from, (uint32_t)e, bands); }
        from = (uint32_t)e; at = i; open = 1;
    }
    return n;
}
enum { BASS, KICK, UPPER };
static uint32_t level(const struct bar *b, int what) { return what == BASS ? b->bass : what == KICK ? b->kick : (uint32_t)b->mid + b->high; }
/* the level that a fifth of the bars are above: the song's own loud bars */
static uint32_t loud(const struct bar *b, unsigned n, int what)
{
    uint16_t h[256] = { 0 }; unsigned over = 0; int v = 255;
    for (unsigned i = 0; i < n; i++) { uint32_t x = level(&b[i], what) >> 4; h[x > 255 ? 255 : x]++; }
    while (v > 0 && (over += h[v]) * 5 <= n) v--;
    return ((uint32_t)v << 4) + 8;
}
/* How much the sound changes at bar i, all bands: 4 bars from it on against the 4 before it */
static uint32_t change(const struct bar *b, unsigned n, unsigned i)
{
    uint32_t s[6] = { 0 };
    if (i < SIDE || i + SIDE > n) return 0;
    for (unsigned k = i - SIDE; k < i + SIDE; k++) { uint32_t *q = s + (k < i ? 0 : 3); q[0] += b[k].low; q[1] += b[k].mid; q[2] += b[k].high; }
    return (diff(s[0], s[3]) + diff(s[1], s[4]) + diff(s[2], s[5])) / SIDE;
}
static void judge(struct bar *b, unsigned n, struct key_info *k)
{
    uint32_t bass = loud(b, n, BASS), kick = loud(b, n, KICK), upper = loud(b, n, UPPER), all = 0;
    for (unsigned i = 0; i < n; i++) all += (uint32_t)b[i].low + b[i].mid + b[i].high;
    all /= n;                                                   /* the song's average bar */
    k->no_bass = bass < 8 * 12 || bass * 5 < all * 2;           /* nearly nothing below 300 Hz, also where it is loud */
    k->no_beat = kick * 2 < bass;                               /* a tone that stands has no rises: pads, an organ, noise */
    for (unsigned i = 0; i < n; i++) {
        uint32_t v = b[i].bass * 100u, c = b[i].kick * 100u;
        b[i].is = (int8_t)(k->no_bass || k->no_beat ? UNSURE : v <= bass * 58 || c <= kick * 25 ? OUT : v >= bass * 68 && c >= kick * 50 ? IN : UNSURE);
        b[i].solid = v >= bass * 80 || level(&b[i], UPPER) * 100 >= upper * 80;
        uint32_t s = change(b, n, i); int top = s && s * 16 >= all;                 /* at least 6 % of the average bar */
        for (unsigned j = 1; j <= FAR && top; j++) top = (i < j || change(b, n, i - j) < s) && change(b, n, i + j) <= s;
        b[i].step = (uint16_t)(!top ? 0 : s < all / 3 ? s : all / 3);       /* one great change does not decide alone */
    }
}

/* -------------------------------- the edges -------------------------------- */
static int with(const struct bar *b, unsigned from, unsigned to, int is) { int k = 0; for (; from < to; from++) k += b[from].is == is; return k; }
/* How clearly the bass goes or comes at bar i: 0 = not, else how many of the 4 bars on each side agree (6 .. 8). At least 3 do on each side; near the song's ends there are fewer */
static int turn(const struct bar *b, unsigned n, unsigned i)
{
    unsigned a = i > SIDE ? i - SIDE : 0, z = i + SIDE < n ? i + SIDE : n;
    if (i < 2 || z < i + 2) return 0;
    int l = (int)(i - a), r = (int)(z - i), li = with(b, a, i, IN), lo = with(b, a, i, OUT), ri = with(b, i, z, IN), ro = with(b, i, z, OUT);
    int up = lo * 4 >= l * 3 && ri * 4 >= r * 3, down = li * 4 >= l * 3 && ro * 4 >= r * 3;
    return up ? lo + SIDE - l + ri + SIDE - r : down ? li + SIDE - l + ro + SIDE - r : 0;
}
/* The song's own count of 4 around bar i: on which of the 4 it changes, -1 = not clear. step is not 0 where a change is greater than those next to it */
static int count_of(const struct bar *b, unsigned n, unsigned i)
{
    uint32_t s[LINE] = { 0 }, all = 0; int best = 0;
    for (unsigned k = i > NEAR ? i - NEAR : 0; k < n && k <= i + NEAR; k++) { s[k % LINE] += b[k].step; all += b[k].step; }
    for (int r = 1; r < LINE; r++) if (s[r] > s[best]) best = r;
    return all && s[best] * 3 >= all * 2 ? best : -1;           /* two thirds of what happens there */
}
/* The place where the bass goes or comes, at most FAR bars from i; 0 = none. That is where its level jumps most. But it often
 * leaves a bar before the part ends, for a fill: then the line of the count is the place, if it is as clear but for one bar */
static unsigned bass_near(const struct bar *b, unsigned n, unsigned i, int line)
{
    int top = 0; uint32_t best = 0; unsigned to = 0;
    for (unsigned j = i > FAR ? i - FAR : 0; j <= i + FAR && j < n; j++) { int t = turn(b, n, j); if (t > top) top = t; }
    for (unsigned j = i > FAR ? i - FAR : 0; top && j <= i + FAR && j < n; j++) {
        int t = turn(b, n, j);
        if (!t || t < top - 1) continue;
        uint32_t s = 1 + diff(b[j].bass, b[j - 1].bass) + diff(b[j].kick, b[j - 1].kick) / 2;
        if (line >= 0 && (int)(j % LINE) == line && with(b, j, j + 2, OUT)) s += 1u << 20;
        if (s > best) { best = s; to = j; }
    }
    return to;
}
static unsigned settle(const struct bar *b, unsigned n, unsigned i, struct key_info *k)          /* where the edge at bar i belongs */
{
    int line = count_of(b, n, i); unsigned to = bass_near(b, n, i, line);
    if (to) { k->to_bass++; k->by_bars[diff(i, to)]++; return to; }
    if (i < 2 || line < 0) return i;
    unsigned past = (i + LINE - (unsigned)line) % LINE;
    to = past <= FAR ? i - past : i + LINE - past;
    if (to == i || to >= n) return i;
    k->to_line++;
    return to;
}
/* the edges, as bars, rising: rekordbox's where they belong. at has room for n + 1 */
static unsigned edges(const struct bar *b, unsigned n, const struct xrr_phrases *raw, uint32_t *at, struct key_info *k)
{
    uint8_t *on = (uint8_t *)at + n * 3;                        /* a mark for each bar, in the last quarter of at. at grows by 4 bytes for every SHORT marks at most, so it never gets to one that is still to be read */
    unsigned j = 0, e = 0, end = n, first = 0;
    memset(on, 0, n);
    k->edges = raw->n;
    for (unsigned i = 0; i < raw->n; i++) {
        unsigned beat = raw->p[i].beat;
        if (i && beat >= b[n - 1].beat + 4u) break;             /* the waveform ends before it: nothing is known there */
        while (j + 1 < n && b[j + 1].beat <= beat) j++;
        unsigned bar = b[j].beat < beat && beat - b[j].beat > 2 && j + 1 < n ? j + 1 : j;       /* the nearest first beat */
        if (b[bar].beat != beat) k->off_one++;
        if (!i) first = bar;                                    /* the first one stays: the song's sections begin there */
        else bar = settle(b, n, bar, k);
        if (bar >= first) on[bar] = 1;
    }
    for (unsigned i = 1; i + 1 < n; i++) {
        int t = turn(b, n, i), alone = t >= 7;
        if (!alone || turn(b, n, i - 1) >= t || turn(b, n, i + 1) > t) continue;
        for (unsigned m = i > FAR ? i - FAR : 0; m <= i + FAR && m < n; m++) if (on[m]) alone = 0;
        if (alone && i > first) { k->alone++; if (KEYSEC_ADD) on[i] = 1; }
    }
    while (end > 1 && b[end - 1].beat >= raw->end) end--;       /* the song's sections end here */
    at[e++] = first;                                            /* on[] of the bars up to first is not needed any more */
    for (unsigned i = first + 1; i < end; i++) {
        if (!on[i]) continue;
        if (i - at[e - 1] >= SHORT) at[e++] = i;
        else if (e > 1 && turn(b, n, i) > turn(b, n, at[e - 1])) at[e - 1] = i;         /* two so close: the one with the bass */
    }
    if (e > 1 && end - at[e - 1] < 2) e--;
    at[e] = end > at[e - 1] ? end : at[e - 1] + 1;
    return e;
}

/* -------------------------------- the names -------------------------------- */
/* IN with up to two bars without bass at its end, the fill before the next part, is IN */
static int most(const struct bar *b, unsigned a, unsigned z)
{
    int n = (int)(z - a), in = with(b, a, z, IN), out = with(b, a, z, OUT), fill = n > 5 ? with(b, z - 2, z, OUT) : 0;
    return in * 4 >= (n - fill) * 3 ? IN : out * 4 >= n * 3 ? OUT : UNSURE;
}
static int solid(const struct bar *b, unsigned a, unsigned z) { int n = (int)(z - a), k = 0; for (; a < z; a++) k += b[a].solid; return k * 4 >= n * 3; }
/* how loud it is without its kick and bass, mostly */
static uint32_t rest(const struct bar *b, unsigned a, unsigned z)
{
    uint32_t s = 0, n = z - a;
    for (; a < z; a++) s += (uint32_t)b[a].mid + b[a].high + b[a].low / 2;
    return n ? s / n : 0;
}
/* a BREAK of the sections from .. to - 1, and FULL comes next: which of them the BUILD begins with; to = none */
static unsigned build(const struct bar *b, const uint32_t *at, unsigned from, unsigned to)
{
    unsigned z = at[to], start = to;
    if (z - at[from] > 4) z--;                                  /* the last bar is often empty, for the effect */
    if (to - from > 1 && at[to] - at[to - 1] <= 4 && rest(b, at[to - 1], z) < rest(b, at[to - 2], at[to - 1])) z = at[to - 1];      /* or the last four */
    uint32_t low = ~0u;
    for (unsigned i = from; i < to && at[i] < z; i++) {
        unsigned end = at[i + 1] < z ? at[i + 1] : z, half = at[i] + (end - at[i]) / 2;
        uint32_t a = rest(b, at[i], half > at[i] ? half : end), c = rest(b, half, end), all = rest(b, at[i], end);
        if (start < to && all * 100 < rest(b, at[start], at[start + 1] < z ? at[start + 1] : z) * 85) start = to;       /* it fell again */
        if (start == to && (i > from ? all * 3 >= low * 4 || c * 3 >= a * 4 : to == from + 1 && end - at[i] >= 4 && c * 3 >= a * 4)) start = i;       /* a long break begins as one */
        if (a < low) low = a;
        if (all < low) low = all;
    }
    return start;
}
static void names(const struct bar *b, const uint32_t *at, int8_t *is, unsigned e)
{
    int first = -1, last = -1, solid0 = -1, solid1 = -1;
    for (unsigned i = 0; i < e; i++) {
        is[i] = (int8_t)most(b, at[i], at[i + 1]);
        if (is[i] != IN) continue;
        if (first < 0) first = (int)i;
        last = (int)i;
        if (!solid(b, at[i], at[i + 1])) continue;
        if (solid0 < 0) solid0 = (int)i;
        solid1 = (int)i;
    }
    if (first < 0) { memset(is, PHR_NONE, e); return; }
    if (solid0 < 0) { solid0 = first; solid1 = last; }
    for (unsigned i = 0; i < e; i++) {                          /* not clear, but not IN, next to a part that is OUT: the same BREAK */
        int x = with(b, at[i], at[i + 1], IN) * 4 <= (int)(at[i + 1] - at[i]);
        if (is[i] == UNSURE && x && ((i && is[i - 1] == OUT) || (i + 1 < e && is[i + 1] == OUT))) is[i] = OUT;
    }
    for (int i = 0; i < (int)e; i++) {
        int s = is[i];
        is[i] = (int8_t)(i < first || (s == IN && i < solid0) ? PHR_INTRO : i > last || (s == IN && i > solid1) ? PHR_OUTRO : s == IN ? PHR_FULL : s == OUT ? PHR_BREAK : PHR_NONE);
    }
    for (int i = solid0 - 1; i > first; i--) if (is[i] == PHR_BREAK && is[i + 1] == PHR_INTRO) is[i] = PHR_INTRO;       /* it goes on */
    for (int i = solid1 + 1; i < last; i++) if (is[i] == PHR_BREAK && is[i - 1] == PHR_OUTRO) is[i] = PHR_OUTRO;
    for (unsigned i = 0, from = 0; i < e; i++) {
        if (is[i] != PHR_BREAK) { from = i + 1; continue; }
        if (i + 1 < e && is[i + 1] == PHR_FULL) for (unsigned s = build(b, at, from, i + 1); s <= i; s++) is[s] = PHR_BUILD;
    }
}

struct xrr_phrases *key_sections(const struct xrr_phrases *raw, const uint32_t *grid, uint32_t beats, const uint8_t *bands, uint32_t count, struct key_info *info)
{
    struct key_info none, *k = info ? info : &none;
    memset(k, 0, sizeof *k);
    if (!raw || !raw->n || beats < 8 || beats > 65535 || !grid || !bands || !count) return NULL;
    unsigned room = beats / 4 + 2, n = 0, e, i;
    struct bar *b = malloc(room * sizeof *b); uint32_t *at = malloc((room + 1) * sizeof *at); int8_t *is = malloc(room + 1); struct xrr_phrases *o = NULL;
    if (b && at && is) n = bars_of(b, room, grid, beats, bands, count);
    if (n >= 8) {
        judge(b, n, k);
        e = edges(b, n, raw, at, k);
        names(b, at, is, e);
        o = malloc(sizeof *o + e * sizeof o->p[0]);
    }
    if (o) {                                                    /* a song without any name keeps all its edges; the small ones follow behind the sections */
        int named = 0; for (i = 0; i < e; i++) named |= is[i];
        o->n = o->ticks = o->none = 0; o->end = raw->end;
        for (int small = 0; small < 2; small++) for (i = 0; i < e; i++) {
            int same = i && is[i] == is[i - 1] && (is[i] || named);
            if (!small) k->bars[is[i]] = (uint16_t)(k->bars[is[i]] + at[i + 1] - at[i]);
            if (same != small) continue;
            o->p[o->n + o->ticks] = (struct xrr_phrase){ (uint16_t)(i ? b[at[i]].beat : raw->p[0].beat), (uint16_t)is[i] };
            if (small) o->ticks++; else o->n++;
        }
    }
    free(b); free(at); free(is);
    return o;
}
