/* visual_ripple.c -- ExtendRR: the visualiser, scene RIPPLE: a dark pool, seen from above.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A kick is a stone, the highs are rain, the mids a finger that is drawn through the water. The waves run and cross as
 * water does; they shine in one colour towards the light and in another away from it. In a breakdown the pool grows calm, before a
 * drop it trembles, and the drop is a wave from the middle.
 *
 * The water is the wave equation at half size: the new height of a place is the mean of its four neighbours twice, less
 * what it was before. Three such steps for a picture are 24,000 additions each, eight at a time.
 */
#include "visual_int.h"

#define MAXH 6000                         /* no wave is higher: far from the limits of 16 bits */

static void calm_down(const int16_t *now, int16_t *was, int part)       /* one step of time; was -> the new heights. part: 1/2^part of a wave is lost */
{
    for (int y = 1; y < HH - 1; y++) {
        const int16_t *q = now + y * HW; int16_t *o = was + y * HW; int x = 0;
#ifdef VIS_NEON
        const int16x8_t top = vdupq_n_s16(MAXH), low = vdupq_n_s16(-MAXH), s = vdupq_n_s16((int16_t)-part);
        for (; x < HW; x += 8) {                              /* the two ends of a row take a neighbour from the next one; they are put right below */
            int16x8_t n = vaddq_s16(vhaddq_s16(vld1q_s16(q + x - 1), vld1q_s16(q + x + 1)), vhaddq_s16(vld1q_s16(q + x - HW), vld1q_s16(q + x + HW)));
            n = vsubq_s16(n, vld1q_s16(o + x)); n = vsubq_s16(n, vshlq_s16(n, s)); vst1q_s16(o + x, vminq_s16(vmaxq_s16(n, low), top));
        }
#else
        for (; x < HW; x++) { int n = ((q[x - 1] + q[x + 1]) >> 1) + ((q[x - HW] + q[x + HW]) >> 1) - o[x]; n -= n >> part; o[x] = (int16_t)iclamp(n, -MAXH, MAXH); }
#endif
        o[0] = q[1]; o[HW - 1] = q[HW - 2];                   /* a wave leaves here and does not come back */
    }
    memcpy(was, now + HW, HW * 2); memcpy(was + (HH - 1) * HW, now + (HH - 2) * HW, HW * 2);
}
static void stone(int16_t *w, float x, float y, float r, float deep)
{
    for (int j = imax((int)(y - r), 1); j <= imin((int)(y + r), HH - 2); j++)
        for (int i = imax((int)(x - r), 1); i <= imin((int)(x + r), HW - 2); i++) {
            float dx = (float)i - x, dy = (float)j - y, f = 1 - (dx * dx + dy * dy) / (r * r);
            if (f > 0) w[j * HW + i] = (int16_t)iclamp(w[j * HW + i] - (int)(deep * f * f), -MAXH, MAXH);
        }
}
void vis_ripple_start(struct vis_priv *p) { stone(p->l.b.wave[0], HW * 0.4f, HH * 0.45f, 12, 900); memset(p->l.hue[0], 128, sizeof p->l.hue[0]); }
void vis_ripple_step(struct vis_priv *p, const struct feel *f)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 20, T_DEEP, 90 }, { 56, T_MAIN, 150 }, { 120, T_MAIN, 255 }, { 200, T_HOT, 235 }, { 255, T_PALE, 245 } };
    struct lite *l = &p->l; float dt = f->dt, bottom = HH;
    vis_ramps(p, RAMP, 6, 0);
    for (int d = 0; d < 2; d++) {
        int hit = vis_hit(p, d); int16_t *w = l->b.wave[l->front]; float t = f->t + (float)d * 40;
        if (f->d[d].w <= 0.03f) continue;
        if (hit > 40) {                                       /* where a stone falls is a walk of its own in each 4 beats */
            uint32_t k = vis_hash((uint32_t)(f->no % 8 * 77 + d + p->variant * 5) + (uint32_t)(f->no / 32) * 13);
            stone(w, 24 + (float)(k % 152), 16 + (float)((k >> 9) % (unsigned)(bottom - 32)), 10 + 5 * f->low, (float)hit * 8 + 500);
        }
        if (f->drop > 0.8f && f->drop_s < dt * 1.01f) stone(w, HW / 2, bottom / 2, 34, 5000);
        for (int i = (int)(f->d[d].snap * 1.2f + f->d[d].high * 0.6f); i > 0; i--) stone(w, (float)(vis_rnd(p) % HW), (float)(vis_rnd(p) % HH), 5, 160 + 300 * f->d[d].snap);
        float x = HW / 2 + 74 * fsin(p, t / 11) + 14 * fsin(p, t / 3.1f), y = bottom / 2 + 40 * fsin(p, t / 7.3f + 0.2f);      /* the finger */
        stone(w, x, y, 9, (60 + 330 * f->d[d].mid) * fsin(p, f->beat * 2));
    }
    if (f->build > 0.1f) for (int x = 3; x < HW - 3; x += 9) stone(l->b.wave[l->front], (float)x, bottom - 4 - (float)(x % 3), 3, 500 * f->build * fsin(p, f->t * 6 + (float)x * 0.03f));      /* it trembles from below */
    for (int k = 0; k < 3; k++) { calm_down(l->b.wave[l->front], l->b.wave[l->front ^ 1], 5 + (f->level < 0.5f)); l->front ^= 1; }
    /* A slope towards the light shines in one colour family, a slope away from it in the other; crests are a little lighter */
    const int16_t *q = l->b.wave[l->front]; uint8_t *v = l->b.half[8], *h = l->b.half[9];
    for (int y = 0; y < HH; y++) {
        const int16_t *a = q + y * HW, *up = y ? a - HW : a, *dn = y < HH - 1 ? a + HW : a; int x = 0;
#ifdef VIS_NEON                                               /* nothing stands in front of the first place: the first eight are their own neighbour */
        for (; x < HW; x += 8) {
            int16x8_t c = vld1q_s16(a + x), s = vaddq_s16(vsubq_s16(vld1q_s16(a + x - (y > 0 || x > 0)), vld1q_s16(a + x + 1)), vsubq_s16(vld1q_s16(up + x), vld1q_s16(dn + x)));
            vst1_u8(v + y * HW + x, vqmovun_s16(vaddq_s16(vdupq_n_s16(16), vaddq_s16(vshrq_n_s16(vabsq_s16(s), 2), vshrq_n_s16(c, 6))))); vst1_u8(h + y * HW + x, vqmovun_s16(vaddq_s16(vdupq_n_s16(128), vshrq_n_s16(s, 1))));
        }
#else
        for (; x < HW; x++) { int s = a[x - (y > 0 || x > 7)] - a[x + 1] + up[x] - dn[x]; v[y * HW + x] = (uint8_t)iclamp(16 + ((s < 0 ? -s : s) >> 2) + (a[x] >> 6), 0, 255); h[y * HW + x] = (uint8_t)iclamp(128 + (s >> 1), 0, 255); }
#endif
        v[y * HW] = v[y * HW + 1]; v[y * HW + HW - 1] = v[y * HW + HW - 2];
    }
}
void vis_ripple_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { vis_up_row(p->l.b.half[8], y, HW, HH, v); vis_up_row(p->l.b.half[9], y, HW, HH, h); }
