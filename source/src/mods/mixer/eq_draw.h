/* eq_draw.h -- ExtendRR: what the two pictures of the EQ share: the one below the rows of "EQ and knobs" (eq_page.c) and the page
 * EQ style (eq_big.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A curve is a row of heights from the top of its graph in 1/16 pixel, one a pixel and one more. Worked out from the very numbers the
 * sound uses; drawing is integers only. Menu thread.
 */
#ifndef XRR_EQ_DRAW_H
#define XRR_EQ_DRAW_H
#include "../../ask/page.h"

#define DB_TOP  12
#define DB_LOW  (-30)
#define SUB     16                               /* a pixel has 16 levels: soft edges */
#define OUT_DB  (-60)                            /* from here down a band is silent */

/* eq_page.c. knob: HIGH, MID, LOW as the player's steps 0..255; iso: UTILITY's EQ CURVE is ISOLATOR; v: eqp_points of w + 1 places */
int eqd_curve(int style, const int *custom, const int knob[3], int iso, const float *v, int w, int h, short *y);      /* 1 = done */
int eqd_level(int style, const int *custom, const int knob[3], int band, int iso);      /* what a knob does to its band in whole dB; at or under OUT_DB: silence */
int eqd_centred(const int *knob);                /* on the player's flat steps */

static inline uint16_t eqd_mix(uint16_t a, uint16_t b, int t)      /* a .. b, t of 16 */
{
    uint32_t x = (a | (uint32_t)a << 16) & 0x07e0f81fu, y = (b | (uint32_t)b << 16) & 0x07e0f81fu;
    x = ((x * (uint32_t)(16 - t) + y * (uint32_t)t) >> 4) & 0x07e0f81fu;
    return (uint16_t)(x | x >> 16);
}
/* the ground between a curve and 0 dB gets t/16 of its colour */
static inline void eqd_tint(const page_pen *p, int gx, int gy, int gw, int gh, const short *y, int t, uint16_t c)
{
    int zero = DB_TOP * gh / (DB_TOP - DB_LOW);
    for (int i = 0; i < gw; i++) {
        uint16_t *px = p->px + gy * p->stride + gx + i;
        for (int j = y[i] / SUB < zero ? y[i] / SUB : zero; j < (y[i] / SUB < zero ? zero : y[i] / SUB); j++) px[j * p->stride] = eqd_mix(px[j * p->stride], c, t);
    }
}
/* a line of `thick` (1/16 pixel) along a curve */
static inline void eqd_line(const page_pen *p, int gx, int gy, int gw, int gh, const short *y, int thick, uint16_t c)
{
    for (int i = 0; i < gw; i++) {
        int a = y[i], b = y[i + 1], top, low;
        uint16_t *px = p->px + gy * p->stride + gx + i;
        if (a > b) { int t = a; a = b; b = t; }
        top = a - thick / 2; low = b + thick / 2;
        if (top < 0) top = 0;
        if (low > gh * SUB) low = gh * SUB;
        for (int j = top / SUB; j * SUB < low; j++) {
            int f = j * SUB < top ? top : j * SUB, t = (j + 1) * SUB > low ? low : (j + 1) * SUB;
            if (t > f) px[j * p->stride] = eqd_mix(px[j * p->stride], c, t - f);
        }
    }
}
#endif
