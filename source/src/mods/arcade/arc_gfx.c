/* arc_gfx.c -- ExtendRR: RR Arcade, the canvas: numbers, the ground, spans of pixels, light, begin and end of a picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Drawn straight into the picture CDJ View copies to the screen, in its own RGB565. The small version of a
 * full = 0 game lies in the last 400 x 240 pixels of the same memory and is doubled in place, from the top.
 * No C library but memcpy and memset: the pictures do not depend on the player's libm.
 */
#include "arc_int.h"
#include "arc_music.h"

typedef uint64_t __attribute__((may_alias)) four;             /* four pixels in one store */

/* ---------------------------------- numbers --------------------------------- */
float arc_sqrt(float v)
{
    if (!(v > 0)) return 0;
#if defined(__arm__) && defined(__ARM_FP)
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(v));
    return r;
#else
    union { float f; uint32_t u; } x = { v };
    x.u = (x.u >> 1) + 0x1fbb67aeu;                            /* half the exponent, then three steps of Newton */
    for (int i = 0; i < 3; i++) x.f = 0.5f * (x.f + v / x.f);
    return x.f;
#endif
}
float arc_sin(float t)
{
    if (!(t > -1e6f && t < 1e6f)) return 0;
    t -= (float)down(t);
    float s = t < 0.5f ? 1 : -1;
    if (t >= 0.5f) t -= 0.5f;
    if (t > 0.25f) t = 0.5f - t;
    t *= 6.2831853f;
    float q = t * t;
    return s * t * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72))));
}
float arc_cos(float t) { return t > -1e6f && t < 1e6f ? arc_sin(t + 0.25f) : 1; }
uint32_t arc_hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
uint32_t arc_rand(uint32_t *s) { *s += 0x9e3779b9u; return arc_hash(*s); }
arc_rgb arc_mix(arc_rgb a, arc_rgb b, float f)
{
    unsigned k = (unsigned)(arc_clamp(f, 0, 1) * 256 + 0.5f);
    return ((((a & 0xff00ffu) * (256 - k) + (b & 0xff00ffu) * k + 0x800080u) >> 8) & 0xff00ffu) |
           ((((a & 0xff00u) * (256 - k) + (b & 0xff00u) * k + 0x8000u) >> 8) & 0xff00u);
}

/* ---------------------------------- the canvas ------------------------------ */
_Static_assert(sizeof(struct arc_canvas) + ARC_STATE_MAX + sizeof(struct arc_song) + 4096 <= 1024 * 1024, "picture, sprites, song and a game's memory: 1 MB");
size_t arc_canvas_bytes(void) { return sizeof(struct arc_canvas); }
uint16_t *arc_canvas_px(struct arc_canvas *c) { return c->px; }
void arc_canvas_clear(struct arc_canvas *c) { c->nsprites = 0; c->used = 0; c->nsaid = 0; c->al = NULL; c->far = NULL; c->film.px = NULL; }
void arc_whole(struct arc_canvas *c, uint16_t *to, uint8_t *al, int w, int h, float k)
{
    c->to = to; c->al = al; c->w = w; c->h = h; c->k = k; c->x0 = c->y0 = 0; c->x1 = w; c->y1 = h;
}
void arc_canvas_begin(struct arc_canvas *c, int full)
{
    c->full = full != 0; c->nsaid = c->went = 0; c->film.px = NULL;
    if (full) arc_whole(c, c->px, NULL, ARC_PX_W, ARC_PX_H, 2);
    else arc_whole(c, c->px + ARC_PX_W * ARC_PX_H - ARC_W * ARC_H, NULL, ARC_W, ARC_H, 1);
}
static uint32_t avg2(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xf7def7deu) >> 1); }      /* two pixels at once */
static void widen(const uint16_t *s, uint32_t *o)              /* one row to twice its width, the pixels between mixed */
{
    for (int x = 0; x < ARC_W; x++) { uint16_t two[2] = { s[x], (uint16_t)avg2(s[x], s[x < ARC_W - 1 ? x + 1 : x]) }; memcpy(o + x, two, 4); }
}
void arc_canvas_end(struct arc_canvas *c)
{
    if (c->full) return;
    uint32_t line[2][ARC_W]; const uint16_t *s = c->px + ARC_PX_W * ARC_PX_H - ARC_W * ARC_H;
    widen(s, line[0]);
    for (int y = 0; y < ARC_H; y++) {                          /* row y + 1 is read before row y is written: 1600 y + 1600 <= 288000 + 400 (y + 2) for every y */
        uint32_t *a = line[y & 1], *b = line[(y + 1) & 1]; uint16_t *o = c->px + y * 2 * ARC_PX_W;
        if (y < ARC_H - 1) widen(s + (y + 1) * ARC_W, b); else b = a;
        memcpy(o, a, sizeof line[0]); o += ARC_PX_W;
        for (int x = 0; x < ARC_W; x++) { uint32_t m = avg2(a[x], b[x]); memcpy(o + 2 * x, &m, 4); }
    }
    arc_whole(c, c->px, NULL, ARC_PX_W, ARC_PX_H, 2);
    for (int i = 0; i < c->nsaid; i++) arc_say(c, &c->said[i]);
    c->nsaid = 0;
}
void arc_unclip(struct arc_canvas *c) { c->x0 = c->y0 = 0; c->x1 = c->w; c->y1 = c->h; }
void arc_clip(struct arc_canvas *c, float x, float y, float w, float h)
{
    arc_unclip(c);
    x *= c->k; y *= c->k; w *= c->k; h *= c->k;
    if (!sane(x) || !sane(y) || !sane(w) || !sane(h)) return;
    c->x0 = imax(down(x + 0.5f), 0); c->y0 = imax(down(y + 0.5f), 0);
    c->x1 = imin(down(x + w + 0.5f), c->w); c->y1 = imin(down(y + h + 0.5f), c->h);
}

/* ----------------------------------- pixels --------------------------------- */
void arc_pixel(struct arc_canvas *c, uint16_t *q, uint32_t ink, unsigned a)    /* over what the sprite has there: its colour counts by its solidity */
{
    uint8_t *s = c->al + (q - c->to); unsigned was = *s, now = was + (((255 - was) * a + 16) >> 5), share;
    if (!a || !now) return;
    share = (a * 255 + now / 2) / now;
    *q = mix565(*q, ink, share > 32 ? 32 : share);
    *s = (uint8_t)now;
}
/* as many times 32 pixels as fit before e, all the same four; the next one */
static inline uint16_t *many(uint16_t *q, const uint16_t *e, uint64_t vv)
{
#ifdef ARC_NEON
    const uint16x8_t v = vreinterpretq_u16_u64(vdupq_n_u64(vv));
    for (; e - q >= 32; q += 32) { vst1q_u16(q, v); vst1q_u16(q + 8, v); vst1q_u16(q + 16, v); vst1q_u16(q + 24, v); }
#else
    (void)e; (void)vv;
#endif
    return q;
}
void arc_span(struct arc_canvas *c, int y, int x0, int x1, uint32_t ink, unsigned a)
{
    if (x0 < c->x0) x0 = c->x0;
    if (x1 > c->x1) x1 = c->x1;
    if (x0 >= x1 || y < c->y0 || y >= c->y1 || !a) return;
    uint16_t *q = c->to + y * c->w + x0, *e = q + (x1 - x0);
    if (a >= 32) {
        uint16_t v = pack(ink); const uint64_t vv = v * 0x0001000100010001ull;
        if (c->al) memset(c->al + (q - c->to), 255, (size_t)(e - q));
        while (q < e && (uintptr_t)q & 7) *q++ = v;
        q = many(q, e, vv);
        for (; e - q >= 16; q += 16) { four *f = (four *)(void *)q; f[0] = vv; f[1] = vv; f[2] = vv; f[3] = vv; }
        for (; e - q >= 4; q += 4) *(four *)(void *)q = vv;
        while (q < e) *q++ = v;
        return;
    }
    if (c->al) { for (; q < e; q++) arc_pixel(c, q, ink, a); return; }
#ifdef ARC_NEON
    if (e - q >= 8) {                                          /* the same sum for each channel by itself */
        const uint16x8_t r = vdupq_n_u16((uint16_t)((ink >> 11 & 31) * a + 16)), g = vdupq_n_u16((uint16_t)((ink >> 21 & 63) * a + 16)), b = vdupq_n_u16((uint16_t)((ink & 31) * a + 16)), n = vdupq_n_u16((uint16_t)(32 - a)), low = vdupq_n_u16(31), mid = vdupq_n_u16(63);
        for (; e - q >= 8; q += 8) {
            uint16x8_t v = vld1q_u16(q), vr = vshrq_n_u16(vmlaq_u16(r, vshrq_n_u16(v, 11), n), 5), vg = vshrq_n_u16(vmlaq_u16(g, vandq_u16(vshrq_n_u16(v, 5), mid), n), 5), vb = vshrq_n_u16(vmlaq_u16(b, vandq_u16(v, low), n), 5);
            vst1q_u16(q, vorrq_u16(vorrq_u16(vshlq_n_u16(vr, 11), vshlq_n_u16(vg, 5)), vb));
        }
    }
#endif
    ink = ink * a + 0x02008010u; a = 32 - a;
    for (; q < e; q++) *q = pack(((spread(*q) * a + ink) >> 5) & SPREAD);
}

/* ----------------------------------- light ---------------------------------- */
static const uint8_t BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };       /* of 16 */
void arc_ground(struct arc_canvas *c, arc_rgb top, arc_rgb bottom)
{
    int32_t a[3] = { top >> 16 & 255, top >> 8 & 255, top & 255 }, b[3] = { bottom >> 16 & 255, bottom >> 8 & 255, bottom & 255 };
    for (int y = c->y0; y < c->y1; y++) {
        int32_t v[3], f = (y << 12) / c->h;
        for (int i = 0; i < 3; i++) v[i] = (a[i] << 12) + (b[i] - a[i]) * f;                 /* 8.12 */
        uint16_t p[4]; uint64_t pp;
        for (int x = 0; x < 4; x++) {                          /* four pixels, then the same again: no steps in dark slopes */
            int32_t t = BAYER[y & 3][x] * 2 + 1;               /* of 32 */
            int r = (v[0] + t * 1024) >> 15, g = (v[1] + t * 512) >> 14, bl = (v[2] + t * 1024) >> 15;
            p[x] = (uint16_t)(imin(r, 31) << 11 | imin(g, 63) << 5 | imin(bl, 31));
        }
        memcpy(&pp, p, 8);
        uint16_t *q = c->to + y * c->w; int x = c->x0;
        for (; x < c->x1 && x & 3; x++) q[x] = p[x & 3];
        x = (int)(many(q + x, q + c->x1, pp) - q);
        for (; x + 16 <= c->x1 && !((uintptr_t)(q + x) & 7); x += 16) { four *f = (four *)(void *)(q + x); f[0] = pp; f[1] = pp; f[2] = pp; f[3] = pp; }
        for (; x + 4 <= c->x1; x += 4) memcpy(q + x, &pp, 8);
        for (; x < c->x1; x++) q[x] = p[x & 3];
        if (c->al && c->x1 > c->x0) memset(c->al + y * c->w + c->x0, 255, (size_t)(c->x1 - c->x0));
    }
}
void arc_film(struct arc_canvas *c, float x, float y, const uint8_t *px, int w, int h, const uint16_t pal[256], int high)
{
    const int x0 = (int)(x * c->k), y0 = (int)(y * c->k);
    if (!c->full || c->al || c->film.px || w <= 0 || h <= 0 || high < h || x0 < 0 || y0 < 0 || x0 + 2 * w > ARC_PX_W || y0 + high > ARC_PX_H) return;
    c->film.px = px; c->film.pal = pal; c->film.x = x0; c->film.y = y0; c->film.w = w; c->film.h = h; c->film.high = high;
    if (!c->far) arc_film_out(c, 0);
}
void arc_canvas_far(struct arc_canvas *c, uint16_t *far) { c->far = far; }
int arc_film_waits(const struct arc_canvas *c) { return c->film.px != NULL; }
int arc_canvas_went(const struct arc_canvas *c) { return c->went; }
uint16_t arc_film_at(const struct arc_canvas *c, int x, int y)
{
    const int i = x - c->film.x, j = y - c->film.y;
    if (i < 0 || j < 0 || i >= 2 * c->film.w || j >= c->film.high) return c->px[y * ARC_PX_W + x];
    return c->film.pal[c->film.px[j * c->film.h / c->film.high * c->film.w + i / 2]];
}
void arc_film_out(struct arc_canvas *c, int far)
{
    uint16_t line[ARC_PX_W]; const int x0 = c->film.x, wide = 2 * c->film.w; int was = -1;
    if (!c->film.px) return;
    far = far && c->far;
    for (int y = far ? 0 : c->film.y, end = far ? ARC_PX_H : c->film.y + c->film.high; y < end; y++) {
        const int j = y - c->film.y, in = j >= 0 && j < c->film.high; uint16_t *own = c->px + y * ARC_PX_W;
        if (in && j * c->film.h / c->film.high != was) {        /* else the same row again */
            was = j * c->film.h / c->film.high; const uint8_t *p = c->film.px + was * c->film.w; const uint16_t *pal = c->film.pal;
            for (int i = 0; i < c->film.w; i++) line[x0 + 2 * i] = line[x0 + 2 * i + 1] = pal[p[i]];
        }
        if (!far) { memcpy(own + x0, line + x0, (size_t)wide * 2); continue; }
        uint16_t *to = c->far + y * ARC_PX_W;                   /* front to back, and never read */
        if (!in) { memcpy(to, own, ARC_PX_W * 2); continue; }
        for (int i = 0; i < x0; i++) line[i] = own[i];
        for (int i = x0 + wide; i < ARC_PX_W; i++) line[i] = own[i];
        memcpy(to, line, ARC_PX_W * 2);
    }
    c->film.px = NULL; c->went = (uint8_t)far;
}

/* One row of light. w: 2^24 in its brightest place, falling as a square; the light is (w / 2^24)^2 of r, g, b (0 .. 255 each).
 * d, dd: how w changes from pixel to pixel, and that change. t shifts the rounding from pixel to pixel, so no steps show. */
struct light { uint32_t r, g, b, ink; unsigned much; int add; };
static void light_row(struct arc_canvas *c, int y, int x, int e, int32_t w, int32_t d, int32_t dd, const struct light *l)
{
    const uint8_t *t = BAYER[y & 3]; uint16_t *q = c->to + y * c->w + x;
#ifdef ARC_NEON
    if (l->add && e - x >= 4) {                                /* eight at a time, the last ones too: what is past the end gets no light */
        static const int32_t I[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }, TRI[8] = { 0, 0, 1, 3, 6, 10, 15, 21 }; static const uint8_t PART[16] = { 255, 255, 255, 255, 255, 255, 255, 255 };
        const int32x4_t i0 = vld1q_s32(I), i1 = vld1q_s32(I + 4); uint32_t four; memcpy(&four, t, 4); four = x & 3 ? four >> (x & 3) * 8 | four << (32 - (x & 3) * 8) : four;
        int32x4_t w0 = vmlaq_n_s32(vmlaq_n_s32(vdupq_n_s32(w), i0, d), vld1q_s32(TRI), dd), w1 = vmlaq_n_s32(vmlaq_n_s32(vdupq_n_s32(w), i1, d), vld1q_s32(TRI + 4), dd), dv = vdupq_n_s32(8 * d + 28 * dd), d0 = vmlaq_n_s32(dv, i0, 8 * dd), d1 = vmlaq_n_s32(dv, i1, 8 * dd), d2 = vdupq_n_s32(64 * dd);
        uint16x8_t tr = vaddq_u16(vshlq_n_u16(vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(four))), 7), vdupq_n_u16(64)), tg = vshrq_n_u16(tr, 1), m5 = vdupq_n_u16(31), m6 = vdupq_n_u16(63);
        uint8x8_t r = vdup_n_u8((uint8_t)l->r), g = vdup_n_u8((uint8_t)l->g), b = vdup_n_u8((uint8_t)l->b);
        for (; x < e && x + 8 <= c->w; x += 8, q += 8) {
            uint8x8_t f8 = vqmovn_u16(vcombine_u16(vqshrun_n_s32(w0, 16), vqshrun_n_s32(w1, 16))); uint16x8_t p = vld1q_u16(q);
            if (e - x < 8) f8 = vand_u8(f8, vld1_u8(PART + 8 - (e - x)));
            f8 = vshrn_n_u16(vmull_u8(f8, f8), 8);
            uint16x8_t rr = vminq_u16(vaddq_u16(vshrq_n_u16(p, 11), vshrq_n_u16(vqaddq_u16(vmull_u8(f8, r), tr), 11)), m5);
            uint16x8_t gg = vminq_u16(vaddq_u16(vandq_u16(vshrq_n_u16(p, 5), m6), vshrq_n_u16(vqaddq_u16(vmull_u8(f8, g), tg), 10)), m6);
            uint16x8_t bb = vminq_u16(vaddq_u16(vandq_u16(p, m5), vshrq_n_u16(vqaddq_u16(vmull_u8(f8, b), tr), 11)), m5);
            vst1q_u16(q, vsliq_n_u16(vsliq_n_u16(bb, gg, 5), rr, 11));
            w0 = vaddq_s32(w0, d0); w1 = vaddq_s32(w1, d1); d0 = vaddq_s32(d0, d2); d1 = vaddq_s32(d1, d2);
        }
        if (x >= e) return;
        w = vgetq_lane_s32(w0, 0); d = (vgetq_lane_s32(d0, 0) - 28 * dd) / 8;
    }
#endif
    for (; x < e; x++, q++, w += d, d += dd) {
        uint32_t f = w > 0 ? (uint32_t)w >> 16 : 0, th = t[x & 3];
        if (f > 255) f = 255;
        f = f * f >> 8;
        if (!l->add) { f = (f * l->much * 33 / 255 + th * 16) >> 8; if (f) dab(c, q, l->ink, f > 32 ? 32 : f); continue; }
        th = th * 128 + 64;
        uint32_t s = spread(*q) + (((l->r * f + th) >> 11) << 11 | (l->b * f + th) >> 11 | ((l->g * f + th / 2) >> 10) << 21), o = s & 0x10020u, og = s & 0x08000000u;
        s |= (o - (o >> 5)) | (og - (og >> 6));                /* a channel that ran over is full */
        *q = pack(s & SPREAD);
    }
}
static struct light light_of(const struct arc_canvas *c, arc_rgb col, int much, int add)
{
    unsigned m = (unsigned)imin(much, 255);
    return (struct light){ (col >> 16 & 255) * m / 255, (col >> 8 & 255) * m / 255, (col & 255) * m / 255, spread(to565(col)), m, add && !c->al };      /* a sprite has nothing under it to add to */
}
static void soft(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int much, int add)
{
    x *= c->k; y *= c->k; rx *= c->k; ry *= c->k;
    if (!sane(x) || !sane(y) || !(rx > 1 && rx < 3000 && ry > 1 && ry < 3000) || much <= 0) return;
    const struct light l = light_of(c, col, much, add); float kx = 16777216.0f / (rx * rx), ky = 1 / (ry * ry);
    for (int j = imax(down(y - ry), c->y0), y1 = imin(up(y + ry), c->y1); j < y1; j++) {
        float dy = (float)j + 0.5f - y, left = 1 - dy * dy * ky;
        if (left <= 0) continue;
        float half = rx * arc_sqrt(left); int i = imax(down(x - half), c->x0), e = imin(up(x + half), c->x1); float dx = (float)i + 0.5f - x;
        if (i < e) light_row(c, j, i, e, (int32_t)(left * 16777216.0f - dx * dx * kx), -(int32_t)((2 * dx + 1) * kx), -(int32_t)(2 * kx), &l);
    }
}
void arc_glow(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int strength) { soft(c, x, y, rx, ry, col, strength, 1); }
void arc_shadow(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int alpha) { soft(c, x, y, rx, ry, col, alpha, 0); }

/* The light is a band along the line, strongest in its middle, flat at both ends */
void arc_neon(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, float reach, arc_rgb col, int alpha)
{
    float ax = x0 * c->k, ay = y0 * c->k, bx = x1 * c->k, by = y1 * c->k, dx = bx - ax, dy = by - ay, half = (width / 2 + reach) * c->k, len = arc_sqrt(dx * dx + dy * dy);
    if (sane(ax) && sane(ay) && sane(bx) && sane(by) && len > 0.01f && half > 1 && half < 200 && alpha > 0) {
        const struct light l = light_of(c, col, imin(alpha, 255) * 110 / 255, 1);
        dx /= len; dy /= len;                                  /* along; across is (-dy, dx) */
        float wy = half * (dx < 0 ? -dx : dx), top = (ay < by ? ay : by) - wy, bottom = (ay > by ? ay : by) + wy, s = -dy / half;
        for (int j = imax(down(top), c->y0), e = imin(up(bottom), c->y1); j < e; j++) {
            float qy = (float)j + 0.5f - ay, lo = -9000, hi = 9000;      /* the part of this row inside the band: two pairs of limits, both straight in x */
            if (dy > 1e-4f || dy < -1e-4f) { float m = qy * dx / dy, h = half / (dy < 0 ? -dy : dy); lo = m - h; hi = m + h; }
            else if (qy * dx > half || qy * dx < -half) continue;
            if (dx > 1e-4f || dx < -1e-4f) { float a = -qy * dy / dx, z = (len - qy * dy) / dx; if (a > z) { float o = a; a = z; z = o; } if (a > lo) lo = a; if (z < hi) hi = z; }
            else if (qy * dy < 0 || qy * dy > len) continue;
            int i = imax(up(arc_clamp(ax + lo - 0.5f, -9000, 9000)), c->x0), e1 = imin(up(arc_clamp(ax + hi - 0.5f, -9000, 9000)), c->x1);
            float d = ((float)i + 0.5f - ax) * s + qy * dx / half;      /* distance from the line, 1 at the edge of the light */
            if (i < e1) light_row(c, j, i, e1, (int32_t)((1 - d * d) * 16777216.0f), -(int32_t)((2 * d + s) * s * 16777216.0f), -(int32_t)(2 * s * s * 16777216.0f), &l);
        }
    }
    arc_beam(c, x0, y0, x1, y1, width, col, alpha);
}
