/* visual_nebula.c -- ExtendRR: the visualiser, scene NEBULA.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Coloured smoke in slow water. Three lights wander and give off smoke as loud as their part of the music; what
 * they gave off is carried away by whirls that never repeat. A kick is a puff, a drop fills the whole sky.
 */
#include "visual_int.h"

/* ----------------------------------- NEBULA --------------------------------- */
void vis_nebula_start(struct vis_priv *p)
{
    struct lite *l = &p->l; l->a[0] = (float)(p->variant * 11);
    memset(l->hue[0], 110, sizeof l->hue[0]);
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) { int n = vis_noise(p, (unsigned)x / 3, (unsigned)y / 3 + 40) - 120; l->b.full[0][y * LW + x] = (uint8_t)(n > 0 ? imin(n, 90) : 0); }     /* not from an empty sky */
}
void vis_nebula_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_DEEP, 14 }, { 50, T_DEEP, 150 }, { 120, T_MAIN, 200 }, { 190, T_HOT, 235 }, { 255, T_PALE, 255 } };
    struct lite *l = &p->l; float node[MESH_W * MESH_H][2], (*n)[2] = node, hill[MESH_H + 2][MESH_W + 2], dt = f->dt;
    vis_ramps(p, RAMP, 5, 0);
    l->a[0] += dt * (0.55f + 1.1f * f->level + 0.8f * f->build); if (l->a[0] > 60000) l->a[0] = 0;
    /* whirls: the water runs along the contour lines of slow random hills, so it never piles up anywhere */
    for (int j = 0; j < MESH_H + 2; j++)
        for (int i = 0; i < MESH_W + 2; i++) {
            float x = (float)i * 0.33f, y = (float)j * 0.33f, t = l->a[0];
            hill[j][i] = 40 * (fsin(p, x * 0.31f + 0.23f * fsin(p, y * 0.27f + t * 0.021f) + t * 0.013f) * fsin(p, y * 0.36f + 0.2f * fsin(p, x * 0.21f - t * 0.017f) - t * 0.011f)) + 13 * fsin(p, x * 0.83f - t * 0.043f) * fsin(p, y * 0.91f + t * 0.037f);
        }
    float push = dt * (1.1f + 1.5f * f->level + 1.6f * f->low + 3 * f->drop), grow = 1 / (1 + dt * (0.03f + 0.35f * f->drop));
    for (int j = 0; j < MESH_H; j++)
        for (int i = 0; i < MESH_W; i++, n++) {
            float vx = hill[j + 1][i] - hill[j][i], vy = hill[j][i] - hill[j][i + 1];
            (*n)[0] = LW / 2 + ((float)(i * 16) - LW / 2) * grow - vx * push * 1.6f; (*n)[1] = LH / 2 + ((float)(j * 16) - LH / 2) * grow - vy * push * 1.6f;
        }
    int from = l->front, stay = (l->a[2] += 1.2f - f->level) >= 1; if (stay) l->a[2] -= 1;       /* quiet smoke stays longer: x 255 instead of 254 in so many pictures */
    l->front ^= 1;
    vis_warp8(l->b.full[from], l->b.full[l->front], LW, LH, 4, node, stay ? 255 : 254, 0);
    vis_warp8(l->hue[from], l->hue[l->front], QW, QH, 2, node, 255, 0);
    uint8_t *to = l->b.full[l->front], *hue = l->hue[l->front];
    for (int i = 0; i < 4; i++) {
        int d = f->both > 0.1f ? i & 1 : p->m.lead, band = i % 3; float fi = (float)i, power = band == 0 ? f->d[d].low : band == 1 ? f->d[d].mid : f->d[d].high, t = l->a[0] * 0.035f;
        float x = LW / 2 + 150 * fsin(p, t * (1 + 0.13f * fi) + fi * 0.27f), y = LH / 2 + 80 * fsin(p, t * (1.31f - 0.1f * fi) + fi * 0.41f), r = 13 + 16 * power + (band == 0 ? 22 * f->kick : 0);
        vis_blob8(to, LW, LH, x, y, r, (unsigned)(f->d[d].w * dt * 20 * (24 + 36 * power * power + (band == 0 ? 46 * f->kick : 0))));
        int own = f->both > 0.1f ? d * 255 : i * 85, x0 = (int)x / 4, y0 = (int)y / 4;
        for (int b = -5; b <= 5; b++) for (int a = -5; a <= 5; a++) { int xx = x0 + a, yy = y0 + b; if (a * a + b * b > 26 || xx < 0 || yy < 0 || xx >= QW || yy >= QH) continue; uint8_t *q = hue + yy * QW + xx; *q = (uint8_t)(*q + (own - *q) / 4); }
    }
    l->a[1] = 60 + 195 * f->high;
}
void vis_nebula_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    uint32_t k = vis_hash((uint32_t)y * 31 + 7); vis_feed_row(&p->l, y, v, h);
    for (int i = 0; i < 2; i++, k = vis_hash(k)) {            /* the stars behind: one or two in each row, the highs make some twinkle */
        int x = (int)(k % LW), s = (int)(k >> 12 & 127) * (k & 0x100000 ? (int)p->l.a[1] : 150) >> 7;
        if (k & 0x600000 && s > v[x]) v[x] = (uint8_t)s;
    }
}
