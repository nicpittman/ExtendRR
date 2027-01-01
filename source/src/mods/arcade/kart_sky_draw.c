/* kart_sky_draw.c -- ExtendRR: RR Arcade, RACERR: stage lights over a crowd, behind the road.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Seven soft beams as wide as this would cost more than the whole race as shapes. Here every row of the screen is a few
 * pieces of one colour, and such pieces cost next to nothing. JOIN: uses arc_span() of the drawing kit, like the kit's own shapes.
 */
#include "kart.h"
#include "arc_gfx.h"
#include "arc_int.h"
#include "kart_look.h"

#define F(v) ((float)(v))
#define STEPS 4                           /* a soft edge: so many pieces from outside to inside */

/* A colour for one row. Every other pair of rows rounds the other way, so that a slow change over the sky shows no bands */
static uint32_t ink(arc_rgb c, int odd)
{
    int r = (int)(c >> 16 & 255) + (odd ? 5 : 1), g = (int)(c >> 8 & 255) + (odd ? 3 : 1), b = (int)(c & 255) + (odd ? 1 : 5);
    return spread(to565(ARC_RGB(imin(r, 255), imin(g, 255), imin(b, 255))));
}
void ka_sky(struct arc_canvas *c, float left, float w, float horizon, int32_t head, float beat, float bass, float glow, arc_rgb edge, arc_rgb line)
{
    static const float WIDE[STEPS] = { 3.2f, 1.5f, -.1f, -1.7f }, MUCH[STEPS] = { .13f, .42f, .76f, 1 };
    int n = w > 250 ? 7 : 4, first = (int)(head >> 8), rows = (int)(horizon * c->k), x0 = (int)(left * c->k), x1 = (int)((left + w) * c->k); float gap = w / F(n), shift = F(head & 255) / 256, power = (.2f + .24f * glow) * (.72f + .28f * bass), foot[9], lean[9]; uint32_t col[2][3][STEPS], air[2] = { 0, 0 };
    arc_rgb haze = arc_mix(0x05060f, line, .3f + .12f * glow), three[3] = { edge, 0x7c3cff, 0xff3c96 };
    for (int k = -1; k <= n; k++) { float at = (F(k) + .5f - shift) * gap; foot[k + 1] = (left + at) * c->k; lean[k + 1] = ((at / w - .5f) * gap * 2.8f + 8 * arc_sin(beat / 16 + F((first + k) & 7) * .31f)) * c->k; }
    for (int y = 0; y < rows; y += 2) {                                   /* every second row is a copy of the one above: the edges are soft enough */
        float high = 1 - F(y) / F(rows), h = (1.5f + 11.5f * high) * c->k; int odd = y >> 1 & 1;
        if (!(y & 4)) {                                                   /* and the colours change slowly */
            arc_rgb back = arc_mix(0x05060f, haze, arc_clamp(1 - high * horizon / 78, 0, 1)); air[odd] = ink(back, odd);
            for (int i = 0; i < 3; i++) for (int j = 0; j < STEPS; j++) col[odd][i][j] = ink(arc_mix(back, three[i], power * MUCH[j]), odd);
        }
        arc_span(c, y, x0, x1, air[odd], 32);
        for (int k = 0; k < n + 2; k++) {                                 /* the feet stand apart and the tops wider: no two beams ever cross */
            float x = foot[k] + high * lean[k]; const uint32_t *q = col[odd][(unsigned)(first + k + 299) % 3];
            if (x + h + 8 < F(x0) || x - h - 8 > F(x1)) continue;
            for (int j = 0; j < STEPS; j++) { float r = h + WIDE[j] * c->k; if (r > 0) arc_span(c, y, (int)(x - r + .5f), (int)(x + r + .5f), q[j], 32); }
        }
        if (y + 1 < imin(rows, c->y1) && y >= c->y0) { int i0 = imax(x0, c->x0), i1 = imin(x1, c->x1); if (i1 > i0) memcpy(c->to + (y + 1) * c->w + i0, c->to + y * c->w + i0, (size_t)(i1 - i0) * 2); }
    }
    float s = F(head & 63) / 64, wide = 7;                                /* the crowd: half of it jumps with the kick */
    for (int k = -1, at = (int)(head >> 6); k <= (int)(w / wide) + 1; k++) {
        static const float HALF[8] = { 2.8f, 4.7f, 5.8f, 6.6f, 7.2f, 7.6f, 7.9f, 8 };                      /* the upper half of a disc of 8 pixels, row by row: far less work than arc_disc */
        unsigned r = (unsigned)(at + k) * 2654435761u; float x = (left + (F(k) - s) * wide) * c->k; int y = (int)((horizon - 1.5f - F(r >> 28) * .22f - bass * (r >> 20 & 1 ? 1.7f : .6f)) * c->k) - 8; const uint32_t dark = spread(to565(0x03040a));
        for (int j = 0; y + j < rows; j++) {
            float half = HALF[j < 8 ? j : 7], a = x - half, b = x + half; int i0 = up(a), i1 = down(b);
            arc_span(c, y + j, i0, i1, dark, 32); if (j > 7) continue;
            arc_span(c, y + j, i0 - 1, i0, dark, (unsigned)((F(i0) - a) * 32)); arc_span(c, y + j, i1, i1 + 1, dark, (unsigned)((b - F(i1)) * 32));
        }
    }
    arc_rect(c, left, horizon - 3, w, 3, 0x03040a, 255);
}
