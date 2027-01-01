/* ctc_cut.c -- ExtendRR: CATCH: where the last whole bars are in what a deck just played. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The sound thread wrote down for every block where the song was in its beats. That place goes in small jumps with Master Tempo on, so a
 * bar's line is not taken from one block: a straight line through all blocks of the loop says where it begins and how long a beat is.
 *
 * What counts is what was heard, not where it is in the song: a loop or a beat jump by whole beats goes on in time and may be in it. A jump
 * by anything else, a stop, or a hand on the jog wheel is not: then it takes fewer bars, those after it.
 */
#include "ctc_int.h"

#define JUMP   (CTC_ONE / 8)              /* more than that in one block is a jump */
#define NEAR   (CTC_ONE / 16)             /* so near to whole beats it stays in time */
#define EARLY  (CTC_ONE / 2)              /* pressed so long before the bar's end, that bar is meant */
#define OFF    0.1                        /* beats: further from the straight line, and somebody moved the song */
#define KEEP   (CTC_LOG - 256u)           /* the oldest blocks are written over while we copy */

static int64_t down(int64_t x, int64_t unit) { int64_t m = x % unit; return x - (m < 0 ? m + unit : m); }
/* from block i + 1 to block i: *x is its place in what was heard. 0 = that was not in one go */
static int before(const int32_t *log, uint32_t i, int32_t step, int64_t *x)
{
    int32_t a = log[i % CTC_LOG], b = log[(i + 1) % CTC_LOG];
    if (a == CTC_NO || b == CTC_NO) return 0;
    int64_t by = (int64_t)b - a, off = by - step, whole = 0;
    if (off >= JUMP || off <= -JUMP) {
        whole = down(off + CTC_ONE / 2, CTC_ONE);
        if (!whole || off - whole > NEAR || off - whole < -NEAR) return 0;
    }
    *x -= by - whole;
    return 1;
}
/* A line through the blocks from bar's line `end` back to `begin`. 0 = straight enough */
static int fit(const int32_t *log, uint32_t n, int32_t step, int64_t last, int64_t begin, int64_t end, double *at, double *beat)
{
    double a = 0, b = 1;
    for (int pass = 0; pass < 2; pass++) {
        double k = 0, sx = 0, sy = 0, sxx = 0, sxy = 0, worst = 0; int64_t x = last;
        for (uint32_t i = n - 1; ; i--) {
            if (x <= end && x >= begin) {
                double u = (double)(x - end) / CTC_ONE, y = -(double)(n - i) * CTC_BLOCK;
                if (pass) { double off = (a + b * u - y) / b; if (off < 0) off = -off; if (off > worst) worst = off; }
                else { k++; sx += u; sy += y; sxx += u * u; sxy += u * y; }
            }
            if (x < begin || !i || n - i >= KEEP || !before(log, i - 1, step, &x)) break;
        }
        if (pass) return worst > OFF;
        double all = k * sxx - sx * sx;
        if (k < 100 || all <= 0) return 1;
        b = (k * sxy - sx * sy) / all; a = (sy - b * sx) / k;
        if (b < 8000 || b > 90000) return 1;                 /* 330 and 29 BPM */
        *at = a; *beat = b;
    }
    return 1;
}
int ctc_cut(const int32_t *log, uint32_t n, int32_t step, int bars, struct ctc_cut *o)
{
    if (n < 256 || step <= 0 || log[(n - 1) % CTC_LOG] == CTC_NO) return CTC_STANDS;
    int64_t last = log[(n - 1) % CTC_LOG], now = last + step, end = down(now + EARLY, 4 * CTC_ONE), x = last;
    if (end > now) { o->wait = (uint32_t)((end - now) / step) + 1; return CTC_WAIT; }
    uint32_t i = n - 1;
    while (n - i < KEEP && i > 0 && x > end - (int64_t)bars * 4 * CTC_ONE && before(log, i - 1, step, &x)) i--;
    int why = CTC_SHORT;
    for (; bars; bars /= 2) {
        int64_t begin = end - (int64_t)bars * 4 * CTC_ONE;
        if (x > begin) continue;                             /* so much was not heard, or there is no room for it */
        double at = 0, beat = 0;
        if (fit(log, n, step, last, begin, end, &at, &beat)) { why = CTC_UNEVEN; continue; }
        o->bars = bars; o->beat = beat;
        o->len = (int32_t)(4 * bars * beat + 0.5); o->back = (int32_t)(4 * bars * beat - at + 0.5);
        if (o->back + CTC_SEAM + CTC_EDGE > (int32_t)(KEEP * CTC_BLOCK)) { why = CTC_SHORT; continue; }
        if (o->back < o->len) { o->wait = (uint32_t)(o->len - o->back) / CTC_BLOCK + 1; return CTC_WAIT; }       /* its last frames are still to come */
        return CTC_OK;
    }
    return why;
}
