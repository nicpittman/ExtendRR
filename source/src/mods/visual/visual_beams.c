/* visual_beams.c -- ExtendRR: the visualiser, the parts of a laser show (visual_beams.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Light and not lines: a beam is a thin core in the full picture and a wide glow in the half one. Both fall off along the way, the core
 * gets wider as it comes towards us, and the smoke makes them rough. A sheet is a ceiling of light: the smoke in it is two layers of
 * the same soft hills, one pushed aside by the other, near above us and far away at the stage. It is thin where both are alike.
 */
#include "visual_beams.h"

#define FALL 64                           /* places along a beam */
enum { ACROSS, GLOW, ALONG, WISP };       /* l->line[]: light across a beam, across its glow, along it, and of a place in the smoke */

static float mag(float v) { return v < 0 ? -v : v; }
void vis_beams_start(struct vis_priv *p)
{
    struct lite *l = &p->l;
    for (int i = 0; i < 128; i++) {
        float t = (float)i / 64, c = f01(1 - t * 0.62f), g = 1 - (float)i / 128;
        l->line[ACROSS][i] = (uint8_t)(255 * c * c * (t < 0.45f ? 1 : f01(1.25f - t * 0.55f))); l->line[GLOW][i] = (uint8_t)(255 * g * g * g);
    }
    for (int i = 0; i <= FALL; i++) { float t = (float)i / FALL; l->line[ALONG][i] = (uint8_t)(255 * f01((0.30f + 0.70f / (1 + 5 * t)) * f01((1 - t) * 2.4f))); }
    for (int i = 0; i < 256; i++) { float s = f01(1 - mag((float)i - 125) / 51); l->line[WISP][i] = (uint8_t)(26 + 190 * s * s); }
}
void vis_beams_clear(struct vis_priv *p, const struct feel *f)
{
    struct lite *l = &p->l;
    l->a[BM_SMOKE] += f->dt * (9 + 12 * f->level); if (l->a[BM_SMOKE] > 12800) l->a[BM_SMOKE] -= 12800;
    l->a[BM_CLOCK] = ffrac(l->a[BM_CLOCK] / 10 + f->dt * 0.0045f * (1 + f->level)) * 10;
    memset(l->b.full[0], 0, sizeof l->b.full[0]); memset(l->b.half[8], 0, HW * HH * 3);
}

/* ----------------------------------- beams ---------------------------------- */
struct beam { float x, y, dx, dy, major, len; int steep; unsigned light; float w0, w1; int own; };
static void core(struct vis_priv *p, const struct beam *b)
{
    const struct lite *l = &p->l; uint8_t *to = p->l.b.full[0]; int n = imax((int)(b->len * b->major), 1), drift = (int)l->a[BM_SMOKE];
    int32_t fx = (int32_t)(b->x * 256), fy = (int32_t)(b->y * 256), ix = (int32_t)(b->dx / b->major * 256), iy = (int32_t)(b->dy / b->major * 256), at = 0, step = FALL * 65536 / n, wide = (int32_t)(b->w0 * 65536), more = (int32_t)((b->w1 - b->w0) * 65536) / n;
    const int gap = b->steep ? 1 : LW, slant = (int)(b->major * 64 * 256);
    for (int i = 0; i < n; i++, fx += ix, fy += iy, at += step, wide += more) {
        int px = fx >> 8, py = fy >> 8; if (py < 0 || px < 0 || px >= LW) break;
        if (py >= LH) continue;
        int w = wide >> 8, inv = slant / w, mist = l->noise[((unsigned)(py + drift) & 127) * NOISE + ((unsigned)(px + drift / 2) & 127)], v = (int)b->light * l->line[ALONG][at >> 16] >> 8;
        v = v * (184 + (mist * 72 >> 8)) >> 9; if (w < 192) v = v * w / 192;                 /* thinner than a pixel: less light instead */
        if (i < 12) v = v * (4 + i) >> 4;                      /* at the head all beams of a fan lie on each other */
        if (v < 2) continue;
        int c = b->steep ? fx : fy, reach = (w * 2 >> 8) + 1, k = (c >> 8) - reach, end = (c >> 8) + reach + 1, most = b->steep ? LW - 1 : LH - 1;
        if (k < 0) k = 0;
        if (end > most) end = most;
        uint8_t *q = b->steep ? to + py * LW + k : to + k * LW + px;
        for (int d = k * 256 - c; k <= end; k++, d += 256, q += gap) {
            int id = (d < 0 ? -d : d) * inv >> 8; if (id > 127) continue;
            int add = l->line[ACROSS][id] * v >> 8, was = *q & 127, s = was + add; *q = (uint8_t)((s > 127 ? 127 : s) | (add > was ? b->own : *q & 128));
        }
    }
}
static void glow(struct vis_priv *p, const struct beam *b)
{
    const struct lite *l = &p->l; uint8_t *to = p->l.b.half[b->own ? 9 : 8]; int n = imax((int)(b->len / 2 * b->major), 1), drift = (int)l->a[BM_SMOKE];
    int32_t fx = (int32_t)(b->x * 128), fy = (int32_t)(b->y * 128), ix = (int32_t)(b->dx / b->major * 256), iy = (int32_t)(b->dy / b->major * 256), at = 0, step = FALL * 65536 / n, more = (int32_t)((b->w1 - b->w0) * 3.2f * 256 / b->major * 256) / n, wide = (int32_t)((4 + b->w0 * 3.2f) / b->major * 65536);
    const int gap = b->steep ? 1 : HW;
    for (int i = 0; i < n; i++, fx += ix, fy += iy, at += step, wide += more) {
        int px = fx >> 8, py = fy >> 8; if (py < 0 || px < 0 || px >= HW) break;
        if (py >= HH) continue;
        int mist = l->noise[((unsigned)(py * 2 + drift) & 127) * NOISE + ((unsigned)(px * 2 + drift / 2) & 127)], v = (int)b->light * l->line[ALONG][at >> 16] >> 8;
        v = v * (32 + (mist * 78 >> 8)) >> 8; if (v < 2) continue;
        int w = wide >> 8, inv = 128 * 256 / w, c = b->steep ? fx : fy, reach = w >> 8, k = (c >> 8) - reach, end = (c >> 8) + reach + 1, most = b->steep ? HW - 1 : HH - 1;
        if (k < 0) k = 0;
        if (end > most) end = most;
        uint8_t *q = b->steep ? to + py * HW + k : to + k * HW + px;
        for (int d = k * 256 - c; k <= end; k++, d += 256, q += gap) { int id = (d < 0 ? -d : d) * inv >> 8, s; if (id > 127) continue; s = *q + (l->line[GLOW][id] * v >> 8); *q = (uint8_t)(s > 255 ? 255 : s); }
    }
}
void vis_beam(struct vis_priv *p, float x, float y, float turns, float len, float light, float w0, float w1, int own)
{
    struct beam b = { x, y, fsin(p, turns), -fcos(p, turns), 0, len, 0, (unsigned)(255 * f01(light)), w0, w1, own };
    if (b.light < 6 || !(len > 2 && len < 900)) return;
    b.steep = mag(b.dy) > mag(b.dx); b.major = b.steep ? mag(b.dy) : mag(b.dx);
    core(p, &b); glow(p, &b);
}
void vis_beam_head(struct vis_priv *p, float x, float y, float light, int own)
{
    uint8_t *h = p->l.b.half[own ? 9 : 8]; float hx = x / 2, hy = y / 2, wide = 20 + 50 * light; int j = (int)hy;
    vis_blob8(h, HW, HH, hx, hy, 26 + 16 * light, (unsigned)(70 * light)); vis_blob8(h, HW, HH, hx, hy, 5 + 3 * light, (unsigned)(255 * f01(light * 1.2f)));
    if (j < 1 || j >= HH - 1) return;
    for (int i = imax((int)(hx - wide), 0); i <= imin((int)(hx + wide), HW - 1); i++) {
        float d = 1 - mag((float)i - hx) / wide; int v = (int)(150 * light * d * d); if (d <= 0) continue;
        for (int k = -1; k <= 1; k++) { uint8_t *q = h + (j + k) * HW + i; int s = *q + (k ? v / 3 : v); *q = (uint8_t)(s > 255 ? 255 : s); }
    }
}
float vis_heard(const struct sig *g, int band, int ago) { const uint8_t *e = g->win[band] + BACK - 2 - ago; return (float)(e[0] + e[-2] + e[-4]) / 765; }

/* ----------------------------------- a sheet -------------------------------- */
/* Light by angle, from what has just played: now in the middle, a moment ago at the sides, slow folds through it, and an edge */
void vis_beam_rays(const struct vis_priv *p, const struct sig *g, uint8_t rays[256], float base, float amp)
{
    for (int i = 0; i < 256; i++) {
        int s = i < 128 ? 128 - i : i - 128, e = BACK - 2 - s * 2 / 3; float v = (float)(g->win[0][e] + g->win[1][e - 2] + g->win[0][e - 4] + g->win[1][e - 6]) / 1020, fold = 0.62f + 0.38f * fsin(p, 2.4f * (float)i / 256 + p->l.a[BM_CLOCK]);
        rays[i] = (uint8_t)(255 * f01((base + amp * v * v) * fold * f01((float)(128 - s) / 7) + 0.55f * base * f01(1 - mag((float)s - 122) / 5)));
    }
}
void vis_beam_sky(struct vis_priv *p, float x, float y, const uint8_t rays[256], float light, float open, float lean, float height)
{
    const uint8_t *noise = p->l.noise, *wisp = p->l.line[WISP]; const int cy = imin((int)(y / 2), HH); float t = p->l.a[BM_SMOKE], cx = x / 2;
    if (light < 0.02f) return;
    for (int j = 0; j < cy; j++) {
        float dy = (float)(cy - j), z = height / (dy + 12), mid = cx + lean * dy, half = open * dy + 1; int x0 = imax((int)(mid - half), 0), x1 = imin((int)(mid + half) + 1, HW - 1), k = (int)(256 * light * f01(dy / 9) * (0.42f + 0.58f / (1 + dy / 40))), clear = (int)(256 * fsmooth(dy / 26));
        int32_t u = (int32_t)((((float)x0 - cx) * z * 0.8f + 400 + t * 0.35f) * 65536), du = (int32_t)(z * 0.8f * 65536), a = (int32_t)((((float)x0 - mid) / half * 127 + 128) * 65536), da = (int32_t)(127 / half * 65536);
        int v1 = (int)((z * 46 + t * 1.3f) * 256), v2 = (int)((z * 78 - t * 0.6f + 40) * 256), f1 = v1 & 255, f2 = v2 & 255; uint8_t *q = p->l.b.half[10] + j * HW + x0; int was = 0;
        const uint8_t *a0 = noise + ((unsigned)(v1 >> 8) & 127) * NOISE, *a1 = noise + ((unsigned)((v1 >> 8) + 1) & 127) * NOISE, *b0 = noise + ((unsigned)(v2 >> 8) & 127) * NOISE, *b1 = noise + ((unsigned)((v2 >> 8) + 1) & 127) * NOISE;
        for (int i = x0; i <= x1; i += 2, u += 2 * du, a += 2 * da, q += 2) {      /* every other place; it is soft, so one between is the mean of both */
            int ang = a >> 16, lit = ang < 0 || ang > 255 ? 0 : rays[ang]; if (lit < 4) { was = 0; continue; }
            unsigned c = (unsigned)(u >> 16), d; int f = u >> 8 & 255, n, m, w;
            #define SOFT(r0, r1, c, f, g) (((r0[(c) & 127] * (256 - (f)) + r0[((c) + 1) & 127] * (f)) * (256 - (g)) + (r1[(c) & 127] * (256 - (f)) + r1[((c) + 1) & 127] * (f)) * (g)) >> 16)
            n = SOFT(a0, a1, c, f, f1); w = (u >> 7) + n * 40; d = (unsigned)(w >> 8); f = w & 255;
            m = SOFT(b0, b1, d, f, f2); w = wisp[(n + m) >> 1] + (n * n >> 10);
            #undef SOFT
            w = 100 + ((w - 100) * clear >> 8); w = imin((w * lit >> 8) * k >> 8, 255);           /* far away it is one grey */
            q[0] = (uint8_t)w; if (i > x0) q[-1] = (uint8_t)((was + w) >> 1);
            was = w;
        }
        if ((x1 - x0) & 1) q[-1] = (uint8_t)was;               /* the last one has nobody after it */
    }
}

/* --------------------------------- together --------------------------------- */
void vis_beam_colours(struct vis_priv *p, const px_t main[2], px_t sky)
{
    static const struct stop RAMP[] = { { 0, T_BLACK, 0 }, { 58, T_MAIN, 78 }, { 128, T_MAIN, 214 }, { 196, T_HOT, 255 }, { 255, T_WHITE, 255 } };
    static const uint16_t NEAR[HUES] = { 0, 90, 180, 256, 256, 180, 90, 0 };      /* ramp 0 is deck 1's, the last one deck 2's, the two in the middle the sheet's */
    for (int k = 0; k < HUES; k++) { px_t c[7] = { 0 }; c[T_MAIN] = px_mix(main[k >= HUES / 2], sky, NEAR[k]); c[T_HOT] = px_mix(c[T_MAIN], 0xffffff, 110); c[T_WHITE] = 0xffffff; vis_ramp(p, k, RAMP, 5, c); }
}
/* Once a picture, at half size: all glows on top of each other in half[8], and whose colour in half[9]: that of the stronger glow, else the sheet's.
 * A row then has two fields to enlarge, not three, and no colour to work out */
void vis_beams_join(struct vis_priv *p)
{
    uint8_t *a8 = p->l.b.half[8], *b8 = p->l.b.half[9]; const uint8_t *k8 = p->l.b.half[10];
    for (int i = 0; i < HW * HH; i += 4) {                    /* four places at once */
        uint32_t a, b, k; memcpy(&a, a8 + i, 4); memcpy(&b, b8 + i, 4); memcpy(&k, k8 + i, 4);
        uint32_t light = px_add(px_add(a, b), k), hue = 0x80808080u;
        if (a | b) {
            uint32_t more = ~px_add(~b, a), less = ~px_add(~a, b);           /* by how much one glow is above the other */
            more = px_add(more, more); more = px_add(more, more); more = px_add(more, more); less = px_add(less, less); less = px_add(less, less); less = px_add(less, less);
            hue = ~px_add(~px_add(hue, more), less);
        }
        memcpy(a8 + i, &light, 4); memcpy(b8 + i, &hue, 4);
    }
}
/* The glows and on them the cores with their own colour. Below the floor's edge the glows once more, upside down and faint */
void vis_beams_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h, int floor)
{
    const struct lite *l = &p->l; const int under = y > floor, r = under ? floor - (y - floor) * 2 : y; const uint8_t *q = l->b.full[0] + y * LW;
    if (r < 0) { memset(v, 0, LW); memset(h, 128, LW); return; }
    vis_up_row(l->b.half[8], r, HW, HH, v); vis_up_row(l->b.half[9], r, HW, HH, h);
    for (int x = 0; x < LW; x += 4) {
        uint32_t c, light, hue;
        if (under) { memcpy(&light, v + x, 4); light = (light >> 2 & 0x3f3f3f3fu) + (light >> 3 & 0x1f1f1f1fu); memcpy(v + x, &light, 4); continue; }
        memcpy(&c, q + x, 4); if (!c) continue;                /* most places have no core */
        memcpy(&light, v + x, 4); memcpy(&hue, h + x, 4);
        uint32_t is = (((c & 0x7f7f7f7fu) + 0x68686868u) >> 7 & 0x01010101u) * 255, own = (c >> 7 & 0x01010101u) * 255;
        light = px_add(light, (c & 0x7f7f7f7fu) << 1); hue = (own & is) | (hue & ~is); memcpy(v + x, &light, 4); memcpy(h + x, &hue, 4);
    }
}
