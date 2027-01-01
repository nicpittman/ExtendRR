/* visual_julia.c -- ExtendRR: the visualiser, scene JULIA: a flower out of one formula.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * z -> z x z + c, over and over, for every place; how soon a place runs away says which band it is in, and how close it came
 * to the middle on its way hangs pearls into it. c walks around the edge of the set where the shapes are richest, once in
 * some minutes; the lows push it outwards. What has just played runs from the edge of the picture into the flower, band by
 * band. The set looks the same turned by half a turn, so half of a picture at half size is worked out, every second row in
 * turn: 6,000 places. The music's light is laid over the whole of it for every picture.
 */
#include "visual_int.h"

#define DEPTH 26                          /* so many rounds at most */
void vis_julia_start(struct vis_priv *p) { p->l.a[0] = (float)p->variant / 16; p->l.a[4] = 1; }

static float log2_near(float v) { union { float f; uint32_t u; } k = { v }; float e = (float)(int)(k.u >> 23) - 127; k.u = (k.u & 0x7fffffu) | 0x3f800000u; return e + (k.f - 1) * (1.3465f - 0.3465f * (k.f - 1)); }      /* to 0.01 */
void vis_julia_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 40, T_DEEP, 150 }, { 110, T_MAIN, 200 }, { 180, T_HOT, 245 }, { 255, T_WHITE, 255 } };
    struct lite *l = &p->l; float dt = f->dt; int first = l->age <= dt * 1.01f; const struct sig *g = &p->m.d[p->m.lead];
    vis_ramps(p, RAMP, 5, 0);
    l->a[0] = ffrac(l->a[0] + dt * (0.0030f + 0.0045f * f->level + 0.004f * f->build)); l->a[1] = ffrac(l->a[1] + dt * (0.004f + 0.006f * f->level) * (vis_drift(p, 2) > 0 ? 1 : -1));
    l->a[2] += (f->low * 0.6f + 0.4f * f->kick - l->a[2]) * f01(dt * 8); l->a[4] += (1 + 0.16f * vis_drift(p, 1) - 0.3f * f->drop - 0.05f * f->kick - l->a[4]) * f01(dt * 4);
    float a = l->a[0], out = 1.04f + 0.018f * l->a[2], cr = out * (0.5f * fcos(p, a) - 0.25f * fcos(p, 2 * a)), ci = out * (0.5f * fsin(p, a) - 0.25f * fsin(p, 2 * a)), k = 1.72f / (HW / 2) * l->a[4], dx = k * fcos(p, l->a[1]), dy = k * fsin(p, l->a[1]);
    uint8_t *band = l->b.half[0], *pearl = l->b.half[1];
    l->front ^= 1;
    for (int y = first ? 0 : l->front; y < HH / 2; y += first ? 1 : 2) {
        float fx = 0.5f - HW / 2, fy = (float)y + 0.5f - HH / 2, ur = fx * dx - fy * dy, ui = fx * dy + fy * dx;
        for (int x = 0; x < HW; x++, ur += dx, ui += dy) {
            float zr = ur, zi = ui, rr = zr * zr, ii = zi * zi, near = 9; int n = 0;
            while (n < DEPTH && rr + ii < 16) { zi = 2 * zr * zi + ci; zr = rr - ii + cr; rr = zr * zr; ii = zi * zi; n++; if (rr + ii < near) near = rr + ii; }
            int b = 255; if (n < DEPTH) { float nu = (float)n + 1 - log2_near(log2_near(rr + ii) * 0.25f); b = (int)(fclamp(nu, 0, DEPTH - 1) * (250.0f / DEPTH)); }
            int o = (int)(200 * f01(1 - near * 16) * f01(1 - near * 16)), at = y * HW + x, other = (HH - 1 - y) * HW + HW - 1 - x;
            band[at] = band[other] = (uint8_t)b; pearl[at] = pearl[other] = (uint8_t)o;
        }
    }
    /* light and family of a band: the edge of the picture is now, the flower half a second ago */
    for (int b = 0; b < 256; b++) {
        float n = (float)b * DEPTH / 250, v = 0; int e = BACK - 2 - imin((int)(n * 4.5f), 200);
        for (int d = 0; d < 2; d++) { const struct sig *q = &p->m.d[d]; if (q->w > 0.02f) v += (float)(q->win[0][e] * 2 + q->win[0][e - 3] * 2 + q->win[1][e] * 2 + q->win[2][e]) / 1785 * q->w * p->m.share[d]; }
        float up = f01(n / 9), wave = 0.5f + 0.5f * fsin(p, n * 0.5f - f->t * 0.06f);
        l->line[0][b] = (uint8_t)(b == 255 ? 10 + 26 * f->low : 255 * f01(up * up * (0.12f + 0.18f * wave + 0.8f * v * v * (0.35f + 0.65f * wave)) + 0.10f * f01(n / 20)));
        l->line[1][b] = (uint8_t)(128 + 126 * fsin(p, n * 0.055f + f->t * 0.017f));
    }
    l->a[5] = 70 + 150 * f01(0.7f * g->mid + 0.4f * g->snap);
}
void vis_julia_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    const struct lite *l = &p->l; uint8_t b[LW + 16], q[LW + 16]; unsigned bright = (unsigned)l->a[5];
    vis_up_row(l->b.half[0], y, HW, HH, b); vis_up_row(l->b.half[1], y, HW, HH, q);
    for (int x = 0; x < LW; x++) { unsigned o = l->line[0][b[x]] + (q[x] * bright >> 8); v[x] = (uint8_t)(o > 255 ? 255 : o); h[x] = l->line[1][b[x]]; }
}
