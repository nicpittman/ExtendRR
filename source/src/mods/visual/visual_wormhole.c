/* visual_wormhole.c -- ExtendRR: the visualiser, scene WORMHOLE: TUNNEL's walls, and the song written on them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A tube that bends away into the dark. What comes next in the song is far down in it and runs towards you: each kick is a
 * ring of light that arrives exactly when it is heard. The ribs turn with the mids, a drop is seen coming from far away.
 *
 * The idea is the classic tunnel of the demo scene (a table of angles and one of depths, a pattern looked up by both);
 * new here are the bend and that the depth is the song's own time. The two tables are worked out at half size, for every
 * other row, and enlarged; the pattern is looked up at full size, so its lines stay sharp.
 */
#include "visual_int.h"

#define FAR 23.0f                         /* the tables go to this depth, */
#define END 14.0f                         /* the walls are black from 10 on, and nothing is deeper than this */

void vis_wormhole_start(struct vis_priv *p)
{
    struct lite *l = &p->l; const int ribs = 8 + p->variant % 3 * 4;
    for (int i = 0; i < 1024; i++) {                          /* distance from the middle in quarter pixels -> depth x 2800 */
        float z = 236.0f / fclamp((float)i / 4, 9, 400); l->s.tube.deep[i] = (uint16_t)(fclamp(z - 0.6f, 0, END) * 2800);
    }
    for (int i = 0; i < 1024; i++) l->s.tube.inv[i] = 4.0f / fclamp((float)i, 6, 1024);
    for (int i = 0; i < 4096; i++) {                          /* once around: bright ribs with a soft edge, the plates between them hollow */
        float a = ffrac((float)i * (float)ribs / 4096), q = a > 0.5f ? 1 - a : a, r = f01(1 - q * 1024 / (float)ribs / 7), s = f01(1 - ffrac(a + 0.5f) * 2);
        l->tile[i] = (uint8_t)(34 + 118 * r * r + 40 * q * q * 4 + (p->variant & 4 ? 22 * s : 0));
    }
}
/* Distance (x 64) and angle (65536 = a turn) of a place in 1/256 pixels from the middle: the table's pixel, and the small way from its middle */
static inline unsigned polar(const struct vis_priv *p, int x, int y, unsigned *turn)
{
    int ax = (x < 0 ? -x : x) - 128, ay = (y < 0 ? -y : y) - 128, xi = iclamp(ax >> 8, 0, LW / 2 - 1), yi = iclamp(ay >> 8, 0, POLAR_H - 1); const uint16_t *q = p->polar[yi][xi];
    float inv = p->l.s.tube.inv[imin(q[0] >> 4, 1023)], fx = (float)(ax - xi * 256) * (1 / 256.0f) * inv, fy = (float)(ay - yi * 256) * (1 / 256.0f) * inv, px = (float)xi + 0.5f, py = (float)yi + 0.5f;
    int r = q[0] + (int)((px * fx + py * fy) * 64), a = q[1] + (int)((px * fy - py * fx) * inv * 10430.4f);
    if (x < 0) a = 32768 - a;
    *turn = (unsigned)(y < 0 ? 65536 - a : a) & 0xffffu;
    return (unsigned)imax(r, 0);
}

void vis_wormhole_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 24, T_DEEP, 60 }, { 90, T_DEEP, 255 }, { 150, T_MAIN, 255 }, { 210, T_HOT, 255 }, { 255, T_PALE, 255 } };
    struct lite *l = &p->l; const struct mus *m = &p->m; int first = l->age <= f->dt * 1.01f;
    vis_ramps(p, RAMP, 6, 0);
    l->a[0] = ffrac(l->a[0] + f->dt * (0.012f + 0.05f * f->mid) * (vis_drift(p, 3) > 0 ? 1 : -1));      /* the ribs turn */
    l->a[1] += (0.30f * vis_drift(p, 1) + 0.3f * f->build - l->a[1]) * f01(f->dt * 1.2f);                /* and wind */
    l->a[2] = ffrac(l->a[2] + f->dt * (0.03f + 0.03f * f->level));                                        /* the bend wanders */
    /* Depth 0 .. FAR is 0 .. 1000 entries ahead, 6.7 s: brighter where it is louder, and a thin ring on every beat. Beside it how dark the wall is there */
    float step = 65536.0f / 1024 / (2800 * FAR) * 1000, beat = f->bps / EPS;
    for (int i = 0; i < 1024; i++) {
        float at = (float)i * step, z = (float)i * 64 / 2800, dark = f01(1.12f - z / 9), v = 0, b = ffrac(f->beat + at * beat), wide = (0.6f + z * z * 0.012f) * step * beat * 9; int e = BACK + imin((int)at, AHEAD - 8);
        for (int d = 0; d < 2; d++) { const struct sig *g = &m->d[d]; if (g->w > 0.02f) v += (float)(g->win[0][e] * 2 + g->win[0][e + 2] * 2 + g->win[0][e + 4] * 2 + g->win[1][e] + g->win[2][e]) / 2040.0f * m->share[d] * g->w; }
        b = b > 0.5f ? 1 - b : b; dark *= dark;
        float line = f01(1 - b / wide);
        l->s.tube.ring[i] = (uint8_t)fclamp((96 * v * v + 50 * v + (150 - 50 * f->level) * line + 26 * f->kick * f01(1 - z / 4)) * dark, 0, 255); l->b.full[1][i] = (uint8_t)(255 - 255 * f01(dark * (0.86f + 0.14f * f->level)));
    }
    /* the far wall is seen small: what lies close together there is one light, or it would glitter */
    uint8_t *ring = l->s.tube.ring, was[1024]; memcpy(was, ring, sizeof was); int sum = 0, from = 0, end = 0;
    for (int i = 0; i < 1024; i++) { int wide = 5 + i / 48, lo = imax(i - wide, 0), hi = imin(i + wide, 1023); while (end <= hi) sum += was[end++]; while (from < lo) sum -= was[from++]; ring[i] = (uint8_t)(sum / (end - from)); }
    for (int i = 0; i < 257; i++) {                           /* how far the middle has moved away at each depth: always less than the ring there is smaller, so no part hides another */
        float z = (float)i / 256, k = f01((236.0f / ((float)i * 256 / 2800 + 0.6f) - 22) / 214); k = 1 - k * k;
        l->s.tube.bx[i] = (int16_t)(256 * k * (64 * fsin(p, l->a[2] + z * 0.12f) + 20 * fsin(p, l->a[2] * 2 + z * 0.2f))); l->s.tube.by[i] = (int16_t)(256 * k * 34 * fsin(p, l->a[2] * 3 + 0.3f + z * 0.12f));
    }
    l->s.tube.turn = (int)(l->a[0] * 65536); l->s.tube.wind = (int)(l->a[1] * 256); uint16_t *au = (uint16_t *)l->b.wave[0], *az = (uint16_t *)l->b.wave[1];
    for (int y = 0; y < HH; y += y == HH - 2 ? 1 : 2) {      /* every other row and the last one */
        for (int x = 0; x < HW; x++) {
            int x0 = (x * 2 - LW / 2) * 256, y0 = (y * 2 - LH / 2) * 256, dx = x0, dy = y0; unsigned a = 0, deep = az[y * HW + x];
            for (int k = first ? 4 : 1; k > 0; k--) {         /* the middle at the depth that was there in the last picture; the first one has to look for it */
                int i = (int)(deep >> 8), f = (int)(deep & 255); if (k < 4) { dx = x0 - l->s.tube.bx[i] - ((l->s.tube.bx[i + 1] - l->s.tube.bx[i]) * f >> 8); dy = y0 - l->s.tube.by[i] - ((l->s.tube.by[i + 1] - l->s.tube.by[i]) * f >> 8); }
                deep = l->s.tube.deep[imin((int)(polar(p, dx, dy, &a) >> 4), 1023)];
            }
            au[y * HW + x] = (uint16_t)a; az[y * HW + x] = (uint16_t)deep;
        }
        if (y > 1 && !(y & 1)) for (int x = (y - 1) * HW; x < y * HW; x++) { au[x] = (uint16_t)(au[x - HW] + (int16_t)(au[x + HW] - au[x - HW]) / 2); az[x] = (uint16_t)((az[x - HW] + az[x + HW]) >> 1); }      /* the rows between */
    }
    for (int i = 0; i < 1024; i++) l->s.tube.wall[i] = (uint16_t)(l->b.full[1][i] << 8 | ring[i]);
}

void vis_wormhole_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    const struct lite *l = &p->l; const uint8_t *rib = l->tile; const uint16_t *wall = l->s.tube.wall; uint16_t u[LW], z[LW];
    vis_up_row16((const uint16_t *)l->b.wave[0], y, u); vis_up_row16((const uint16_t *)l->b.wave[1], y, z);
    for (int x = 0; x < LW; x++) u[x] = (uint16_t)(u[x] + l->s.tube.turn + ((int)z[x] * l->s.tube.wind >> 8));
    vis_turn8(u, h);
    for (int x = 0; x < LW; x++) { unsigned w = wall[z[x] >> 6], c = rib[u[x] >> 4], dark = w >> 8; c = (c > dark ? c - dark : 0) + (w & 255); v[x] = (uint8_t)(c > 255 ? 255 : c); }
}
