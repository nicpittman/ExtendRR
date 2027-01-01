/* gridfit.c -- ExtendRR: do the lines of a song's beat grid stand where its kicks are? See gridfit.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song is taken in parts of 32 beats. In each, all beats are laid over each other from half a beat before the line to half a beat
 * after it, and the places where the low band jumps up are added there (each beat counts the same, however loud it is). A kick on every
 * beat makes one sharp hill. Is there one at the line: this part fits, whatever else plays (a bass line between the kicks makes hills too).
 * Is there none there but one elsewhere: this part is off by that much. Without a hill that nearly every beat has a share in, a part says nothing.
 * One part alone never decides: a wrong word about a right grid is worse than none.
 */
#include "gridfit.h"
#include <string.h>

#define PART    32                       /* beats */
#define PARTS   192                      /* of a song: 6144 beats, 48 minutes at 128 BPM; what is after that is not looked at */
#define STEP_US 3333                     /* half an entry */
#define SIDE    225                      /* steps to each side: half a beat at 40 BPM */
#define NEAR    4                        /* steps: so close to a hill's top a jump belongs to it (13 ms) */
#define AT_LINE 6                        /* steps: 20 ms */
#define NONE    0x7fff
struct part { int off; int kicks; };     /* off in steps of 1/8, NONE = heard nothing */

/* where the low band jumps up within entries a .. b, as steps from the line at us; -> how many, their weights add up to 256 */
static int jumps(const uint8_t *w, uint32_t count, int64_t line, int half, int16_t *at, uint16_t *much, int room)
{
    int64_t a = (line - (int64_t)half * STEP_US) * 3 / 20000, b = (line + (int64_t)half * STEP_US) * 3 / 20000; int n = 0, top = 0;
    if (a < 2) a = 2;
    if (b >= count) b = (int64_t)count - 1;
    for (int64_t i = a; i <= b && n < room; i++) {
        int up = w[i * 3] - (w[i * 3 - 3] > w[i * 3 - 6] ? w[i * 3 - 3] : w[i * 3 - 6]);
        if (up < 6) continue;
        int64_t off = (i * 20000 / 3 + 3333 - line) / (STEP_US / 8);          /* the middle of that entry, in 1/8 steps */
        if (off < -8 * half || off > 8 * half) continue;
        at[n] = (int16_t)off; much[n++] = (uint16_t)up; if (up > top) top = up;
    }
    int k = 0;
    for (int i = 0; i < n; i++) if (much[i] * 4 >= top) { at[k] = at[i]; much[k++] = (uint16_t)(much[i] * 256 / top); }       /* beside a kick a quarter of it is nothing */
    return k;
}
static struct part part_fit(const uint32_t *ms, uint32_t n, const uint8_t *w, uint32_t count)
{
    enum { ROOM = 40 };
    static const struct part NOTHING = { NONE, 0 };
    uint32_t sum[2 * SIDE + 1]; int16_t at[PART][ROOM]; uint16_t much[PART][ROOM]; int cnt[PART], used = 0, half = SIDE;
    uint32_t beat = (ms[n] - ms[0]) / n;                                      /* ms[n] is the first of the next part */
    if (beat < 200 || beat > 1500) return NOTHING;
    if ((int)(beat * 1000 / 2 / STEP_US) < half) half = (int)(beat * 1000 / 2 / STEP_US);
    memset(sum, 0, sizeof sum);
    for (uint32_t b = 0; b < n; b++) {
        if (ms[b + 1] < ms[b] || ms[b + 1] - ms[b] > beat * 3 / 2 || (ms[b + 1] - ms[b]) * 2 < beat) return NOTHING;       /* no even beat */
        cnt[b] = jumps(w, count, (int64_t)ms[b] * 1000, half, at[b], much[b], ROOM); used += cnt[b] > 0;
        for (int i = 0; i < cnt[b]; i++) { int s = (at[b][i] + 8 * SIDE + 4) / 8; if (s >= 0 && s <= 2 * SIDE) sum[s] += much[b][i]; }
    }
    if (used * 4 < (int)n * 3) return NOTHING;
    int best = -1; uint32_t high = 0;
    for (int pass = 0; pass < 2; pass++) {                                    /* first at the line, then anywhere */
        int from = pass ? SIDE - half : SIDE - AT_LINE, to = pass ? SIDE + half : SIDE + AT_LINE; best = -1; high = 0;
        for (int s = from; s <= to; s++) {
            uint32_t v = 0;
            for (int j = -NEAR; j <= NEAR; j++) if (s + j >= 0 && s + j <= 2 * SIDE) v += sum[s + j] * (uint32_t)(NEAR + 1 - (j < 0 ? -j : j));
            if (v > high) { high = v; best = s; }
        }
        if (best < 0) continue;
        int has = 0; int64_t w8 = 0, wn = 0, mid = (best - SIDE) * 8;
        for (uint32_t b = 0; b < n; b++) {
            int m = 0;
            for (int i = 0; i < cnt[b]; i++) { int far = at[b][i] - (int)mid; if (far < 0) far = -far; if (far <= NEAR * 8) { m = 1; w8 += (int64_t)at[b][i] * much[b][i]; wn += much[b][i]; } }
            has += m;
        }
        if (has * 100 >= (int)n * (pass ? 80 : 60) && wn) return (struct part){ (int)(w8 / wn), has };
    }
    return NOTHING;
}
static int in_ms(int off) { return (off * (STEP_US / 8) + (off < 0 ? -500 : 500)) / 1000; }
static int middle(const int *v, int n)                                         /* of up to PARTS numbers */
{
    for (int i = 0; i < n; i++) { int less = 0, same = 0; for (int j = 0; j < n; j++) { less += v[j] < v[i]; same += v[j] == v[i]; } if (less <= n / 2 && less + same > n / 2) return v[i]; }
    return 0;
}
void grid_fit(const uint32_t *ms, uint32_t beats, const uint8_t *bands, uint32_t count, struct grid_fit *o)
{
    int off[PARTS], first[PARTS], n = 0, fits = 0, between = 0, half_ms = 0;
    memset(o, 0, sizeof *o);
    if (!ms || !bands || beats < PART * 3 + 1 || count < 450) return;
    for (uint32_t b = 0; b + PART < beats && o->parts < PARTS; b += PART) {
        struct part p = part_fit(ms + b, PART, bands, count); o->parts++;
        if (p.off == NONE) continue;
        off[n] = in_ms(p.off); first[n] = (int)b; n++;
    }
    o->heard = (uint16_t)n;
    if (n < 3 || n * 4 < o->parts) return;
    int k = 0;
    for (int i = 0; i < n; i++) {
        int half = (int)(ms[first[i] + PART] - ms[first[i]]) / PART / 2, far = off[i] < 0 ? -off[i] : off[i];
        fits += far < GRID_LIMIT_MS; half_ms = half;
        if (far * 10 > half * 6) { between += far * 10 >= half * 8; off[i] = NONE; }      /* far from any line: the bass between the kicks, in a part without them */
        else k++;
    }
    o->fits = (uint16_t)fits;
    if (!fits && between * 10 >= n * 9) { o->what = GRID_BETWEEN; o->off_ms = half_ms; return; }
    if (k < 3 || k * 2 < n) return;
    int v[PARTS], m = 0;
    for (int i = 0; i < n; i++) if (off[i] != NONE) { v[m] = off[i]; first[m++] = first[i]; }
    int mid = middle(v, m), like = 0, apart = mid < 0 ? -mid : mid;
    for (int i = 0; i < m; i++) { int far = v[i] - mid; if (far < 0) far = -far; like += far <= 12; }
    if (apart >= GRID_LIMIT_MS && like * 10 >= m * 8) { o->what = GRID_SHIFTED; o->off_ms = -mid; return; }
    int run = 0, most = 0, end = 0;                                            /* the longest stretch that is off, all to one side */
    for (int i = 0; i < m; i++) {
        int bad = v[i] >= GRID_LIMIT_MS ? 1 : v[i] <= -GRID_LIMIT_MS ? -1 : 0;
        run = !bad ? 0 : run && (v[i - 1] > 0) == (bad > 0) ? run + 1 : 1;
        if (run > most) { most = run; end = i; }
    }
    if (most >= 3 && most * 100 >= m * 15) { o->what = GRID_PART; o->from_ms = ms[first[end - most + 1]]; o->off_ms = -middle(v + end - most + 1, most); return; }
    if (fits * 10 >= n * 6) { o->what = GRID_FITS; o->off_ms = -mid; }
}
