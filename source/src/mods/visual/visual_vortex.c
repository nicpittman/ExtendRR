/* visual_vortex.c -- ExtendRR: the visualiser, scenes VORTEX and PRISM: two more ways to feed a picture on itself.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As in TUNNEL the last picture, moved a little, is the ground for the next one, and new light is drawn in the middle. That
 * ground is one byte per place here, and its colour is carried along in a small picture of its own.
 *   VORTEX  the middle turns fast and the outside slowly, so what the arms draw winds up into a galaxy. Lows make the
 *           arms bright, a kick lights their tips, a build winds it up, and at a drop it is thrown outwards.
 *   PRISM   a tunnel in a kaleidoscope: 4 to 8 wedges, each the mirror of the one beside it. Pens driven by lows, mids and highs draw in one of
 *           them, so a small move is a whole flower; every kick sends out a star.
 */
#include "visual_int.h"

static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 34, T_DEEP, 160 }, { 95, T_MAIN, 205 }, { 170, T_MAIN, 255 }, { 220, T_HOT, 255 }, { 255, T_PALE, 255 } };

static void carry(struct vis_priv *p, float (*node)[2], unsigned keep, unsigned less)     /* the light and its colour, one picture on */
{
    struct lite *l = &p->l; int from = l->front; l->front ^= 1;
    vis_warp8(l->b.full[from], l->b.full[l->front], LW, LH, 4, node, keep, less);
    vis_warp8(l->hue[from], l->hue[l->front], QW, QH, 2, node, 256 - 1, 0);
}
/* the colour of a place and what is around it */
static void dye(struct vis_priv *p, float x, float y, float r, int hue)
{
    uint8_t *q = p->l.hue[p->l.front]; x *= 0.25f; y *= 0.25f; r *= 0.25f;
    for (int j = imax((int)(y - r), 0); j <= imin((int)(y + r + 1), QH - 1); j++)
        for (int i = imax((int)(x - r), 0); i <= imin((int)(x + r + 1), QW - 1); i++) { float dx = (float)i - x, dy = (float)j - y; if (dx * dx + dy * dy < r * r) q[j * QW + i] = (uint8_t)hue; }
}
void vis_feed_row(const struct lite *l, int y, uint8_t *v, uint8_t *h)      /* the picture that feeds on itself, as it is */
{
    uint8_t a[2][HW + 16]; const uint8_t *hue = l->hue[l->front];
    memcpy(v, l->b.full[l->front] + y * LW, LW);
    vis_up_row(hue, y >> 1, QW, QH, a[0]); vis_up_row(hue, imin((y >> 1) + (y & 1), HH - 1), QW, QH, a[1]);      /* 100 x 60 -> 200 -> 400 */
    for (int i = 0; i < HW; i += 4) { uint32_t s, t; memcpy(&s, a[0] + i, 4); memcpy(&t, a[1] + i, 4); s = (s & t) + (((s ^ t) & 0xfefefefeu) >> 1); memcpy(a[0] + i, &s, 4); }
    vis_up_row(a[0], 0, HW, 1, h);
}

/* ----------------------------------- VORTEX --------------------------------- */
void vis_vortex_start(struct vis_priv *p) { p->l.a[0] = p->variant & 1 ? 1 : -1; memset(p->l.hue[0], 96, sizeof p->l.hue[0]); }
void vis_vortex_step(struct vis_priv *p, const struct feel *f)
{
    struct lite *l = &p->l; float node[MESH_W * MESH_H][2], (*n)[2] = node, dt = f->dt, t = f->t; int arms = 2 + p->variant / 2 % 3;
    float way = vis_drift(p, 1) > -0.2f ? 1.0f : -1.0f; if (p->variant & 1) way = -way;
    l->a[0] += (way - l->a[0]) * f01(dt * 0.9f);              /* it slows down, stands, and turns the other way */
    float cx = LW / 2 + 22 * fsin(p, t / 19), cy = LH / 2 + 12 * fsin(p, t / 14), spin = l->a[0] * (0.10f + 0.10f * f->level + 0.22f * f->build + 0.10f * f->low) * dt, zoom = (0.10f + 0.34f * f->low + 0.14f * f->level + 1.5f * f->drop - 0.22f * f->build) * dt;
    vis_ramps(p, RAMP, 6, 0);
    for (int j = 0; j < MESH_H; j++)
        for (int i = 0; i < MESH_W; i++, n++) {
            float x = (float)(i * 16) - cx, y = (float)(j * 16) - cy, r = vis_sqrt(x * x + y * y) * (1.0f / 200), a = spin / (0.16f + r * 1.1f), k = 1 / (1 + zoom * (1.25f - 0.5f * r)), s = fsin(p, a), c = fcos(p, a);
            (*n)[0] = cx + (x * c + y * s) * k; (*n)[1] = cy + (y * c - x * s) * k;
        }
    carry(p, node, 253, 1);
    uint8_t *to = l->b.full[l->front]; l->a[1] = ffrac(l->a[1] + l->a[0] * dt * (0.16f + 0.24f * f->level + 0.5f * f->build));
    vis_blob8(to, LW, LH, cx, cy, 9 + 9 * f->level + 12 * f->kick, (unsigned)(24 + 50 * f->kick));
    for (int i = 0; i < arms * 2; i++) {                      /* the arms: long ones of the lows, between them short ones of the mids */
        int d = f->both > 0.1f ? (i >> 1) & 1 : p->m.lead, low = !(i & 1); const uint8_t *w = p->m.d[d].win[low ? 0 : 1]; float a = l->a[1] + (float)i / (float)(arms * 2), x0 = 0, y0 = 0;
        float power = low ? f->d[d].low : f->d[d].mid; int hue = f->both > 0.1f ? d * 255 : (i >> 1) * 255 / imax(arms - 1, 1);
        for (int k = 0; k <= 8; k++) {
            float r = (low ? 13.0f : 10.0f) + (float)k * (low ? 8.5f + 2 * f->drop : 5.0f), v = (float)(w[BACK - k * 3] + w[BACK - k * 3 - 1] + w[BACK - k * 3 - 2]) / 765, b = a - l->a[0] * (float)k * 0.028f + 0.02f * v, x = cx + r * fcos(p, b), y = cy + r * fsin(p, b);
            if (k) { vis_line8(to, LW, LH, x0, y0, x, y, 1.6f + (low ? 3.2f : 1.4f) * v, (unsigned)(f->d[d].w * 34 + (float)(low ? 90 : 70) * power + 130 * v)); dye(p, x, y, 9, hue); }
            x0 = x; y0 = y;
        }
        if (low && f->kick > 0.25f) vis_blob8(to, LW, LH, x0, y0, 5 + 9 * f->kick, (unsigned)(200 * f->kick));
    }
    for (int i = (int)(f->snap * 9 + f->high * 3); i > 0; i--) {      /* stars, thrown off by the highs */
        float a = (float)(vis_rnd(p) & 1023) / 1024, r = 30 + (float)(vis_rnd(p) & 127); vis_blob8(to, LW, LH, cx + r * fcos(p, a), cy + r * 0.8f * fsin(p, a), 2.2f, 230);
    }
}
void vis_vortex_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { vis_feed_row(&p->l, y, v, h); }

/* ----------------------------------- PRISM ---------------------------------- */
void vis_prism_start(struct vis_priv *p) { memset(p->l.hue[0], 60, sizeof p->l.hue[0]); }
void vis_prism_step(struct vis_priv *p, const struct feel *f)
{
    struct lite *l = &p->l; float node[MESH_W * MESH_H][2], (*n)[2] = node, dt = f->dt, t = f->t; const int wedges = 3 + p->variant % 4; const float cx = LW / 2, cy = LH / 2;
    float zoom = (0.34f + 0.75f * f->low + 0.25f * f->level + 1.3f * f->drop - 0.2f * f->build) * dt, turn = (0.05f * vis_drift(p, 1) + 0.06f * f->mid * fsin(p, t / 8) + 0.16f * f->build) * dt;
    vis_ramps(p, RAMP, 6, 0);
    l->a[0] = ffrac(l->a[0] + dt * (0.012f + 0.02f * f->level));                                         /* the mirrors turn slowly */
    for (int j = 0; j < MESH_H; j++)
        for (int i = 0; i < MESH_W; i++, n++) {
            float x = (float)(i * 16) - cx, y = (float)(j * 16) - cy, r = vis_sqrt(x * x + y * y), a = ffrac(vis_atan2(y, x) - l->a[0]) * (float)wedges, q = ffrac(a);
            q = q > 0.5f ? 1 - q : q;                         /* into the first half wedge, mirrored */
            q = q / (float)wedges + turn * (1.2f - r / 260) + 0.004f * fsin(p, r / 120 - t / 5); r /= 1 + zoom * (0.75f + 0.5f * fsin(p, r / 170 + t / 9));
            (*n)[0] = cx + r * fcos(p, q + l->a[0]); (*n)[1] = cy + r * fsin(p, q + l->a[0]);
        }
    carry(p, node, 252, 1);
    uint8_t *to = l->b.full[l->front];
    dye(p, cx, cy, 16, f->no % 8 * 255 / 7);
    vis_dark8(to, LW, LH, cx, cy, 19 + 7 * f->level, 60);                                           /* the mouth stays dark, as in TUNNEL */
    /* Pens draw in one half wedge, and every other one shows it: a small move is a whole flower */
    for (int i = 0; i < 4; i++) {
        int d = f->both > 0.1f ? i & 1 : p->m.lead, hue = f->both > 0.1f ? d * 255 : i * 85, band = i % 3; const struct sig *g = &p->m.d[d]; float w = f->d[d].w, power = band == 0 ? g->low : band == 1 ? g->mid : g->high, *at = &l->a[4 + i * 2], fi = (float)i;
        if (w <= 0.03f) continue;
        l->a[12] += dt * (0.7f + 0.9f * f->level + 0.8f * f->build) * 0.25f; float s = l->a[12];
        float r = 22 + 24 * fi + (24 + 6 * fi) * fsin(p, s * (0.19f + 0.05f * fi) + fi * 0.3f) + 16 * power, q = 0.25f + 0.25f * fsin(p, s * (0.31f - 0.04f * fi) + fi * 0.21f); q = (q + 0.05f * power) / (float)wedges;
        int fresh = at[0] > 0; float light = w * (105 + 150 * power), width = 1.8f + 3.6f * power;
        for (int k = 0; k < wedges * 2; k++) {
            float side = k & 1 ? -1.0f : 1.0f, turn0 = l->a[0] + (float)((k + 1) / 2) / (float)wedges, a0 = turn0 + side * at[1], a1 = turn0 + side * q;
            float x0 = cx + at[0] * fcos(p, a0), y0 = cy + at[0] * fsin(p, a0), x1 = cx + r * fcos(p, a1), y1 = cy + r * fsin(p, a1);
            if (fresh) vis_line8(to, LW, LH, x0, y0, x1, y1, width, (unsigned)light);
            if (band == 0 && g->kick > 0.3f) vis_blob8(to, LW, LH, x1, y1, 4 + 7 * g->kick, (unsigned)(150 * g->kick * w));
            dye(p, x1, y1, 7 + width, hue);
        }
        at[0] = r; at[1] = q;
    }
    for (int d = 0; d < 2; d++) {                             /* and each kick a star around the middle */
        const struct sig *g = &p->m.d[d]; float w = f->d[d].w, x0 = 0, y0 = 0, r0 = 13 + 10 * f->level;
        if (w <= 0.03f || !vis_hit(p, d) || (f->t - l->a[2 + d] < 0.35f && f->t > l->a[2 + d])) continue;
        l->a[2 + d] = f->t;
        for (int i = 0; i <= wedges * 2; i++) {
            float r = i & 1 ? r0 * 0.62f : r0 * 1.5f, a = l->a[0] + (float)i / (float)(wedges * 2), x = cx + r * fcos(p, a), y = cy + r * fsin(p, a);
            if (i) vis_line8(to, LW, LH, x0, y0, x, y, 3.6f, (unsigned)(w * (170 + 85 * g->low)));
            x0 = x; y0 = y;
        }
    }
}
void vis_prism_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { vis_feed_row(&p->l, y, v, h); }
