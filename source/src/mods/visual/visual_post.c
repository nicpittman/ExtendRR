/* visual_post.c -- ExtendRR: the visualiser, from a scene's picture to the screen's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 1. Glow: the picture at a quarter of its size, blurred, added on top: light spills over its edges.
 * 2. The flash limit: the mean brightness of the screen may rise by 7 % of full white or more at most
 *    three times in any 1.1 s. A flash is a rise and a fall, so there are never more than three a
 *    second. A picture that would start a fourth rise is shown darker until there is room for it.
 * 3. Every pixel becomes 2 x 2, with the ones between mixed, and 24 bits become RGB565 with an
 *    ordered dither, so dark slopes show no steps.
 */
#include "visual_int.h"
#include "../../core/xrr_span.h"

/* ----------------------------------- glow ----------------------------------- */
static void blur(px_t *a, px_t *b)                            /* 1 4 6 4 1 both ways; a -> a, b is scratch */
{
    for (int pass = 0; pass < 2; pass++) {
        const px_t *from = pass ? b : a; px_t *to = pass ? a : b; int n = pass ? GH : GW, step = pass ? GW : 1, lines = pass ? GW : GH, next = pass ? 1 : GW;
        for (int l = 0; l < lines; l++) {
            const px_t *q = from + l * next; px_t *o = to + l * next;
            for (int i = 0; i < n; i++, o += step) {
                px_t p0 = q[imax(i - 2, 0) * step], p1 = q[imax(i - 1, 0) * step], p2 = q[i * step], p3 = q[imin(i + 1, n - 1) * step], p4 = q[imin(i + 2, n - 1) * step];
                px_t rb = (p0 & 0xff00ffu) + (p4 & 0xff00ffu) + 4 * ((p1 & 0xff00ffu) + (p3 & 0xff00ffu)) + 6 * (p2 & 0xff00ffu);
                px_t g = (p0 & 0xff00u) + (p4 & 0xff00u) + 4 * ((p1 & 0xff00u) + (p3 & 0xff00u)) + 6 * (p2 & 0xff00u);
                *o = (rb >> 4 & 0xff00ffu) | (g >> 4 & 0xff00u);
            }
        }
    }
}

/* ---------------------------------- flashes --------------------------------- */
#define RISE   0.07f                      /* of white; the usual definition of a flash starts at 0.10 */
#define WINDOW 1.1f
/* mean luminance of the picture with its glow; (f + g)^2 = f^2 + 2 f g + g^2 per channel */
static float brightness(const struct vis_priv *p)
{
    uint32_t sum = 0;
    for (int i = 0; i < GW * GH; i++) {
        px_t f = p->small[i], g = p->glow[i];
        uint32_t r = g >> 16, gg = g >> 8 & 255, b = g & 255, l = p->light[i];
        l += (r * (r + 2 * (f >> 16)) * 54 + gg * (gg + 2 * (f >> 8 & 255)) * 183 + b * (b + 2 * (f & 255)) * 19) >> 8;
        sum += l < 65025 ? l : 65025;
    }
    return (float)sum * (1.0f / (GW * GH * 65025.0f));
}
/* -> how bright the picture may be shown, 0..1 of its own mean "now" */
float vis_hold_down(struct vis_priv *p, float now)
{
    float t = p->m.t, to = now;
    if (p->lim.rising) {
        if (now > p->lim.low) p->lim.low = now;               /* low holds the last turning point: here the highest */
        else if (now <= p->lim.low - RISE) { p->lim.rising = 0; p->lim.low = now; }
    } else if (now < p->lim.low) p->lim.low = now;
    else if (now >= p->lim.low + RISE) {
        int busy = 0;
        for (int i = 0; i < 3; i++) { float s = t - p->lim.rise_t[i]; if (s < 0) s += 36000; if (p->lim.rises > i && s < WINDOW) busy++; }     /* t starts again after 10 h */
        if (busy < 3) {
            for (int i = 2; i; i--) p->lim.rise_t[i] = p->lim.rise_t[i - 1];
            p->lim.rise_t[0] = t; p->lim.rises = imin(p->lim.rises + 1, 3);
            p->lim.rising = 1; p->lim.low = now;
        } else to = p->lim.low + RISE * 0.9f;
    }
    return to;
}

/* --------------------------------- the screen ------------------------------- */
static const uint8_t DITHER[4][4] = { { 0, 4, 1, 5 }, { 6, 2, 7, 3 }, { 1, 5, 0, 4 }, { 7, 3, 6, 2 } };       /* of 8 */

static void with_glow(const struct vis_priv *p, int y, unsigned gain, px_t *o)      /* one row of the picture as it will show */
{
    int foot = LH - p->lift / 2;
    if (p->title_light > 0 && y > foot - 88) {                   /* darker towards the bottom, behind a title */
        float f = fsmooth((float)(y - (foot - 88)) / 50); gain = (unsigned)((float)gain * (1 - 0.72f * f * p->title_light));
    }
    /* the glow's cells are 4 pixels wide and their middles lie between pixels 1 and 2 */
    const px_t *q = p->pic + y * LW; px_t g[GW + 2]; int gy = (y * 2 - 3) >> 3; unsigned f = (unsigned)((y * 2 - 3) & 7) * 32;
    const px_t *a = p->glow + imax(gy, 0) * GW, *b = p->glow + imin(gy + 1, GH - 1) * GW;
    for (int x = 0; x < GW; x++) g[x + 1] = px_mix(a[x], b[x], f);
    g[0] = g[1]; g[GW + 1] = g[GW];
    vis_add_glow(q, g, gain, o);
    o[LW] = o[LW - 1];
}

void vis_post(struct vis_canvas *c, struct vis_priv *p)
{
    long span = xrr_span_in();
    vis_shrink(p->pic, p->small, p->light);
    unsigned glow = (unsigned)(150 * (p->scene != VIS_CLIP ? p->halo : p->fade_len > 0 ? 1 - f01(p->fade) : 0));      /* a film is shown as it was made */
    for (int i = 0; i < GW * GH; i++) p->glow[i] = px_mul(p->small[i], glow);
    if (glow) blur(p->glow, p->glow2);
    float now = brightness(p), to = vis_hold_down(p, now);
    unsigned gain = now > to ? (unsigned)(256 * vis_sqrt(to / now)) : 256;
    c->gain_q8 = (uint16_t)gain; c->light_q16 = (uint32_t)(to * 65536);
    int first = p->up, end = LH - p->up;
    xrr_span_out(SP_VGLOW, span); span = xrr_span_in();
    with_glow(p, first, gain, p->row[first & 1]);
    for (int y = first; y < end; y++) {
        const px_t *a = p->row[y & 1], *b = p->row[(y + 1) & 1];
        if (y < LH - 1) with_glow(p, y + 1, gain, p->row[(y + 1) & 1]); else b = a;
        vis_put_row(a, b, 0, DITHER[y * 2 & 3], vis_to(c, (y - first) * 2)); vis_put_row(a, b, 1, DITHER[(y * 2 + 1) & 3], vis_to(c, (y - first) * 2 + 1));
    }
    xrr_span_out(SP_VGROW, span);
}
