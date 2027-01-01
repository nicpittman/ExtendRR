/* visual_hive.c -- ExtendRR: the visualiser, scenes HIVE and CRYSTAL: solid things with bright edges.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   HIVE     a floor of six-sided pillars, seen from right above. What has just played runs outwards through them, ring by
 *            ring: lows, mids and highs lift different ones. The camera turns and breathes; a drop pulls it down.
 *   CRYSTAL  a gem of twenty faces that turns in the dark. The lows push its faces apart and the light inside comes out,
 *            the mids are its core, the highs the splinters around it. A drop bursts it open, then it closes again.
 *            In a mix there are two, one for each deck.
 *
 * Both are made of flat pieces, far ones first (vis_poly8): a flat piece costs one short memset for each of its rows.
 */
#include "visual_int.h"

static void plane_row(const struct lite *l, int y, uint8_t *v, uint8_t *h) { memcpy(v, l->b.full[0] + y * LW, LW); memcpy(h, l->b.full[1] + y * LW, LW); }

/* ------------------------------------ HIVE ---------------------------------- */
#define RINGS 9
void vis_hive_start(struct vis_priv *p) { p->l.a[0] = (float)p->variant / 16; p->l.a[2] = 1; }
void vis_hive_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 45, T_DEEP, 200 }, { 110, T_MAIN, 215 }, { 180, T_HOT, 255 }, { 255, T_WHITE, 255 } };
    struct lite *l = &p->l; float dt = f->dt; int two = f->both > 0.1f;
    vis_ramps(p, RAMP, 5, two);
    l->a[0] = ffrac(l->a[0] + dt * (0.006f + 0.014f * f->level + 0.03f * f->build) * (vis_drift(p, 2) > 0 ? 1 : -1));
    l->a[1] = ffrac(l->a[1] + dt * 0.02f); l->a[2] += (1 + 0.22f * vis_drift(p, 1) + 0.5f * f->drop * f->drop - 0.16f * f->build - l->a[2]) * f01(dt * 2);
    const float size = 25 * l->a[2] * (1 + 0.03f * f->kick), cx = LW / 2 + 30 * fsin(p, l->a[1]), cy = LH / 2 + 18 * fsin(p, l->a[1] * 2 + 0.2f); float co[7][2];
    for (int i = 0; i < 7; i++) { co[i][0] = size * fcos(p, l->a[0] + (float)i / 6); co[i][1] = size * fsin(p, l->a[0] + (float)i / 6); }
    float ux = co[0][0] + co[1][0], uy = co[0][1] + co[1][1], vx = co[1][0] + co[2][0], vy = co[1][1] + co[2][1];      /* from one cell to the next */
    memset(l->b.full[0], 0, LW * LH);
    for (int ring = RINGS; ring >= 0; ring--)                 /* from the edge to the middle: a near pillar hides what is behind it */
        for (int q = -ring; q <= ring; q++)
            for (int r = imax(-ring, -q - ring); r <= imin(ring, -q + ring); r++) {
                int k = imax(imax(q < 0 ? -q : q, r < 0 ? -r : r), q + r < 0 ? -q - r : q + r); if (k != ring) continue;
                float x = ux * (float)q + vx * (float)r, y = uy * (float)q + vy * (float)r;
                if (cx + x < -size * 1.2f || cx + x > LW + size * 1.2f || cy + y < -size * 1.2f || cy + y > LH + size * 1.2f) continue;
                uint32_t own = vis_hash((uint32_t)((q + 40) * 131 + r + 40)); int d = two ? x > 0 : p->m.lead, band = (int)(own % 3), e = BACK - 1 - ring * 11; const struct sig *g = &p->m.d[d]; const uint8_t *b = g->win[band];
                float now = (float)(b[e] + b[e - 3] + b[e - 6] + b[e - 9]) / 1020 * g->w, calm = 0.5f + 0.5f * fsin(p, l->a[1] * 5 - (float)ring * 0.09f + (float)(own >> 8 & 63) / 400), high = now * now * (0.8f + 0.3f * f->drop) + 0.16f * calm;
                float s = 1 + 0.34f * high, pt[4][2], top[6][2], in[6][2], bx = cx + x, by = cy + y, tx = cx + x * s, ty = cy + y * s; int fam = two ? d * 255 : iclamp((int)(128 + 126 * fsin(p, (float)ring * 0.07f - l->a[1] * 2 + (float)band * 0.12f)), 0, 255);
                unsigned rim = (unsigned)(52 + 170 * f01(high * 1.1f)), fill = (unsigned)(10 + (band ? 60 : 100) * high * high);
                for (int i = 0; i < 6; i++) { top[i][0] = tx + co[i][0] * 0.95f * s; top[i][1] = ty + co[i][1] * 0.95f * s; in[i][0] = tx + co[i][0] * 0.80f * s; in[i][1] = ty + co[i][1] * 0.80f * s; }
                for (int i = 0; i < 6 && ring; i++) {         /* the sides that face the middle */
                    float ex = co[i][0] + co[i + 1][0], ey = co[i][1] + co[i + 1][1], to = ex * x + ey * y; int j = (i + 1) % 6; if (to >= 0) continue;
                    pt[0][0] = bx + co[i][0] * 0.95f; pt[0][1] = by + co[i][1] * 0.95f; pt[1][0] = bx + co[i + 1][0] * 0.95f; pt[1][1] = by + co[i + 1][1] * 0.95f; pt[2][0] = top[j][0]; pt[2][1] = top[j][1]; pt[3][0] = top[i][0]; pt[3][1] = top[i][1];
                    vis_poly8(l->b.full[0], l->b.full[1], (const float (*)[2])pt, 4, (unsigned)(14 + (float)rim * 0.42f * f01(-to / (size * 1.8f * vis_sqrt(x * x + y * y + 1)))), fam);
                }
                vis_poly8(l->b.full[0], l->b.full[1], (const float (*)[2])top, 6, rim, fam); vis_poly8(l->b.full[0], NULL, (const float (*)[2])in, 6, fill, 0);
            }
}
void vis_hive_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { plane_row(&p->l, y, v, h); }

/* ----------------------------------- CRYSTAL -------------------------------- */
struct v3 { float x, y, z; };
static const int8_t CORNER[12][3] = { { -1, 2, 0 }, { 1, 2, 0 }, { -1, -2, 0 }, { 1, -2, 0 }, { 0, -1, 2 }, { 0, 1, 2 }, { 0, -1, -2 }, { 0, 1, -2 }, { 2, 0, -1 }, { 2, 0, 1 }, { -2, 0, -1 }, { -2, 0, 1 } };      /* 2: the golden ratio */
static const uint8_t FACE[20][3] = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 }, { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 }, { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
static struct v3 turned(const float (*m)[3], float x, float y, float z) { struct v3 r = { m[0][0] * x + m[0][1] * y + m[0][2] * z, m[1][0] * x + m[1][1] * y + m[1][2] * z, m[2][0] * x + m[2][1] * y + m[2][2] * z }; return r; }

static void gem(struct vis_priv *p, const struct feel *f, int d, float cx, float cy, float size)
{
    struct lite *l = &p->l; const struct sig *g = &p->m.d[d]; float w = f->d[d].w, open = l->a[4 + d], a = l->a[0] + (float)d * 0.3f, b = l->a[1], c = l->a[2], m[3][3]; struct v3 at[12], mid[20]; uint8_t order[20], *to = l->b.full[0], *hue = l->b.full[1];
    const float sa = fsin(p, a), ca = fcos(p, a), sb = fsin(p, b), cb = fcos(p, b), sc = fsin(p, c), cc = fcos(p, c), phi = 0.8506508f, one = 0.5257311f;
    m[0][0] = ca * cc - sa * sb * sc; m[0][1] = -cb * sc; m[0][2] = sa * cc + ca * sb * sc; m[1][0] = ca * sc + sa * sb * cc; m[1][1] = cb * cc; m[1][2] = sa * sc - ca * sb * cc; m[2][0] = -sa * cb; m[2][1] = sb; m[2][2] = ca * cb;
    #define N(v) ((v) > 1 ? phi : (v) < -1 ? -phi : (float)(v) * one)
    for (int i = 0; i < 12; i++) at[i] = turned((const float (*)[3])m, N(CORNER[i][0]), N(CORNER[i][1]), N(CORNER[i][2]));
    #undef N
    for (int i = 0; i < 20; i++) {
        const struct v3 *q = &at[FACE[i][0]], *r = &at[FACE[i][1]], *s = &at[FACE[i][2]]; mid[i].x = (q->x + r->x + s->x) / 3; mid[i].y = (q->y + r->y + s->y) / 3; mid[i].z = (q->z + r->z + s->z) / 3;
        int j = i; for (; j > 0 && mid[order[j - 1]].z > mid[i].z; j--) order[j] = order[j - 1];
        order[j] = (uint8_t)i;
    }
    #define SEE(v, k) { float z = 3.4f / (3.4f - (v).z * (k)); pt[n][0] = cx + (v).x * (k) * size * z; pt[n][1] = cy + (v).y * (k) * size * z; n++; }
    for (int i = 0; i < 20; i++) {
        int k = order[i], n = 0; struct v3 v; float pt[3][2], part = 1 - 0.16f * f01(open * 2), away = open * (0.75f + 0.5f * (float)(vis_hash((uint32_t)k + 9) & 255) / 255), lit = mid[k].x * -0.45f + mid[k].y * -0.62f + mid[k].z * 0.64f, back = mid[k].z < 0;
        if (i == 10) {                                        /* the light inside, between the far and the near faces */
            vis_blob8(to, LW, LH, cx, cy, size * (0.5f + 0.35f * open + 0.3f * g->mid), (unsigned)(w * (24 + 50 * f01(open * 1.2f + 0.4f * g->mid))));
            vis_blob8(to, LW, LH, cx, cy, size * (0.16f + 0.2f * g->mid + 0.1f * g->kick), (unsigned)(w * 120));
        }
        for (int j = 0; j < 3; j++) { const struct v3 *q = &at[FACE[k][j]]; v.x = mid[k].x + (q->x - mid[k].x) * part + mid[k].x * away; v.y = mid[k].y + (q->y - mid[k].y) * part + mid[k].y * away; v.z = mid[k].z + (q->z - mid[k].z) * part + mid[k].z * away; SEE(v, 1) }
        lit = f01(lit * 0.62f + 0.42f); float e = (float)g->win[k % 3][BACK - 2 - k] / 255; int fam = f->both > 0.1f ? d * 255 : k * 73 & 255;
        if (back) vis_poly8(to, hue, (const float (*)[2])pt, 3, (unsigned)(w * (18 + 40 * (1 - lit) + 60 * open)), fam);
        else vis_poly8(to, hue, (const float (*)[2])pt, 3, (unsigned)(w * (16 + 120 * lit * lit * lit + 70 * e * e * lit)), fam);
        unsigned edge = (unsigned)(w * (back ? 70 + 60 * e : 120 + 110 * e));
        for (int j = 0; j < 3; j++) vis_line8(to, LW, LH, pt[j][0], pt[j][1], pt[(j + 1) % 3][0], pt[(j + 1) % 3][1], back ? 1.0f : 1.6f, edge);
    }
    for (int i = 0; i < 16; i++) {                            /* splinters on their own paths, as bright as the highs were a moment ago */
        uint32_t k = vis_hash((uint32_t)i * 7 + 3); float t = l->a[3] * (0.6f + (float)(k & 63) / 90) + (float)(k >> 6 & 255) / 256, tilt = (float)(k >> 14 & 255) / 256, r = 1.45f + (float)(k >> 22 & 255) / 340 + 0.5f * open; struct v3 v; float pt[3][2]; int n = 0;
        float x = r * fcos(p, t), z = r * fsin(p, t), y = z * fsin(p, tilt) * 0.8f; z *= fcos(p, tilt); float e = (float)g->win[2][BACK - 2 - i * 5] / 255;
        for (int j = 0; j < 3; j++) { float q = t * 3 + (float)j / 3 + tilt; v.x = x + 0.13f * fcos(p, q); v.y = y + 0.13f * fsin(p, q) * fcos(p, t * 2); v.z = z + 0.08f * fsin(p, q + 0.2f); SEE(v, 1) }
        vis_poly8(to, hue, (const float (*)[2])pt, 3, (unsigned)(w * (z > 0 ? 70 : 34) + w * 170 * e), f->both > 0.1f ? d * 255 : (int)(k >> 9 & 255));
    }
    #undef SEE
}
void vis_crystal_start(struct vis_priv *p) { p->l.a[0] = (float)p->variant / 16; memset(p->l.b.full[1], 110, LW * LH); }
void vis_crystal_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 50, T_DEEP, 220 }, { 120, T_MAIN, 235 }, { 190, T_HOT, 255 }, { 255, T_WHITE, 255 } };
    struct lite *l = &p->l; float dt = f->dt, go = 0.5f + f->level + 1.6f * f->build + 1.2f * f->drop, side = 92 * f->both, y = LH / 2 + 4 * fsin(p, f->t / 9), size = (74 + 8 * vis_drift(p, 1)) * (1 - 0.3f * f->both);
    vis_ramps(p, RAMP, 5, f->both > 0.1f);
    l->a[0] = ffrac(l->a[0] + dt * go * 0.047f); l->a[1] = ffrac(l->a[1] + dt * go * 0.031f); l->a[2] = ffrac(l->a[2] + dt * go * 0.019f * vis_drift(p, 2)); l->a[3] += dt * (0.05f + 0.09f * f->level); if (l->a[3] > 900) l->a[3] -= 900;
    for (int d = 0; d < 2; d++) { float to = 0.05f + 0.30f * p->m.d[d].kick * p->m.d[d].low + 0.16f * p->m.d[d].low + 0.75f * p->m.d[d].drop * p->m.d[d].drop - 0.05f * p->m.d[d].build, *o = &l->a[4 + d]; *o += (to - *o) * f01(dt * (to > *o ? 22 : 7)); }
    vis_fade8(l->b.full[0], LW * LH, 196, 3);                 /* what was there glows on for a moment */
    int back = p->m.share[1] > p->m.share[0];                  /* the leading one in front */
    for (int i = 0; i < 2; i++) { int d = back ? i : 1 - i; if (f->d[d].w > 0.02f) gem(p, f, d, LW / 2 + (d ? side : -side), y, size * (0.7f + 0.3f * f->d[d].w)); }
}
void vis_crystal_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { plane_row(&p->l, y, v, h); }
