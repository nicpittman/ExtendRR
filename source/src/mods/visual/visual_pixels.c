/* visual_pixels.c -- ExtendRR: the visualiser, the five loops that touch every pixel.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each one twice: plain C, and NEON for the player's processor, about four times fewer
 * instructions. Both give the same picture to the last bit; tests/visual_test.sh compares them.
 * -DVIS_PLAIN builds the plain ones for ARM too.
 */
#include "visual_int.h"

#define FIX 65536.0f
/* Between four nodes the source place changes evenly. The nodes are held inside the picture first,
 * so every place between them is inside too and no pixel needs a check. */
static void hold_inside(float (*node)[2], int32_t (*n)[2])
{
    static const float LO = 0.02f, HX = LW - 1.02f, HY = LH - 1.02f;
    for (int i = 0; i < MESH_W * MESH_H; i++) {
        float x = node[i][0], y = node[i][1];
        n[i][0] = (int32_t)((x > LO ? x < HX ? x : HX : LO) * FIX); n[i][1] = (int32_t)((y > LO ? y < HY ? y : HY : LO) * FIX);
    }
}
struct run { int32_t u, v, du, dv; };                          /* 16 pixels: where from, x 65536 */
static struct run run_of(const int32_t (*n)[2], int y, int c)
{
    const int32_t (*a)[2] = n + (y >> 4) * MESH_W + c, (*b)[2] = a + MESH_W; int f = y & 15; struct run r;
    r.u = a[0][0] + ((b[0][0] - a[0][0]) >> 4) * f; r.v = a[0][1] + ((b[0][1] - a[0][1]) >> 4) * f;
    r.du = (a[1][0] + ((b[1][0] - a[1][0]) >> 4) * f - r.u) >> 4; r.dv = (a[1][1] + ((b[1][1] - a[1][1]) >> 4) * f - r.v) >> 4;
    return r;
}

#ifdef VIS_NEON
void vis_fade(px_t *fb, unsigned keep, unsigned less)
{
    uint8x8_t k = vdup_n_u8((uint8_t)keep); uint8x16_t l = vdupq_n_u8((uint8_t)less);
    for (int i = 0; i < LW * LH; i += 4) {
        uint8x16_t c = vreinterpretq_u8_u32(vld1q_u32(fb + i));
        c = vcombine_u8(vshrn_n_u16(vmull_u8(vget_low_u8(c), k), 8), vshrn_n_u16(vmull_u8(vget_high_u8(c), k), 8));
        vst1q_u32(fb + i, vreinterpretq_u32_u8(vqsubq_u8(c, l)));
    }
}
void vis_warp(const px_t *from, px_t *to, float (*node)[2], unsigned keep_rb, unsigned keep_g)
{
    int32_t n[MESH_W * MESH_H][2];
    const uint8x8_t keep = vreinterpret_u8_u32(vdup_n_u32(keep_rb * 0x010001u | keep_g << 8)), full = vdup_n_u8(32);
    hold_inside(node, n);
    for (int y = 0; y < LH; y++)
        for (int c = 0; c < MESH_W - 1; c++) {
            struct run r = run_of((const int32_t (*)[2])n, y, c); px_t *o = to + y * LW + c * 16;
            for (int k = 0; k < 8; k++, o += 2) {              /* two at a time */
                uint8x8_t half[2];
                for (int j = 0; j < 2; j++, r.u += r.du, r.v += r.dv) {
                    const px_t *q = from + (r.v >> 16) * LW + (r.u >> 16);
                    uint8x8_t fu = vdup_n_u8((uint8_t)(r.u >> 11 & 31)), fv = vdup_n_u8((uint8_t)(r.v >> 11 & 31));
                    uint8x8_t m = vshrn_n_u16(vmlal_u8(vmull_u8(vreinterpret_u8_u32(vld1_u32(q)), vsub_u8(full, fv)), vreinterpret_u8_u32(vld1_u32(q + LW)), fv), 5);
                    half[j] = vshrn_n_u16(vmull_u8(vshrn_n_u16(vmlal_u8(vmull_u8(m, vsub_u8(full, fu)), vreinterpret_u8_u64(vshr_n_u64(vreinterpret_u64_u8(m), 32)), fu), 5), keep), 8);
                }
                vst1_u32(o, vtrn_u32(vreinterpret_u32_u8(half[0]), vreinterpret_u32_u8(half[1])).val[0]);
            }
        }
}
void vis_shrink(const px_t *fb, px_t *out, uint16_t *light)
{
    static const uint16_t W[4] = { 19, 183, 54, 0 }; const uint16x4_t w = vld1_u16(W);
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            const px_t *q = fb + y * 4 * LW + x * 4; uint16x8_t s = vdupq_n_u16(0); uint32x4_t l = vdupq_n_u32(0);
            for (int j = 0; j < 4; j++, q += LW) {
                uint32x4_t v = vld1q_u32(q); uint8x8_t a = vreinterpret_u8_u32(vget_low_u32(v)), b = vreinterpret_u8_u32(vget_high_u32(v));
                s = vaddw_u8(vaddw_u8(s, a), b);
                if (!(j & 1)) continue;
                uint8x8_t t = vreinterpret_u8_u32(vtrn_u32(vget_low_u32(v), vget_high_u32(v)).val[0]); uint16x8_t sq = vmull_u8(t, t);
                l = vmlal_u16(vmlal_u16(l, vget_low_u16(sq), w), vget_high_u16(sq), w);
            }
            uint16x4_t m = vshr_n_u16(vadd_u16(vget_low_u16(s), vget_high_u16(s)), 4);
            out[y * GW + x] = vget_lane_u32(vreinterpret_u32_u8(vmovn_u16(vcombine_u16(m, m))), 0);
            uint32x2_t h = vadd_u32(vget_low_u32(l), vget_high_u32(l));
            light[y * GW + x] = (uint16_t)(vget_lane_u32(vpadd_u32(h, h), 0) >> 10);
        }
}
void vis_add_glow(const px_t *q, const px_t *g, unsigned gain, px_t *o)
{
    uint8x8_t k = vdup_n_u8((uint8_t)gain);
    for (int x = 0; x < GW; x++, q += 4, o += 4) {
        uint8x16_t m = vreinterpretq_u8_u32(vdupq_n_u32(g[x + 1])), s = vreinterpretq_u8_u32(vcombine_u32(vld1_u32(g + x), vld1_u32(g + x + 1)));
        uint8x16_t c = vqaddq_u8(vreinterpretq_u8_u32(vld1q_u32(q)), vhaddq_u8(vhaddq_u8(m, s), m));
        if (gain < 256) c = vcombine_u8(vshrn_n_u16(vmull_u8(vget_low_u8(c), k), 8), vshrn_n_u16(vmull_u8(vget_high_u8(c), k), 8));
        vst1q_u32(o, vreinterpretq_u32_u8(c));
    }
}
static inline uint16x8_t pack565(uint8x8_t r, uint8x8_t g, uint8x8_t b)
{
    return vsriq_n_u16(vsriq_n_u16(vshll_n_u8(r, 8), vshll_n_u8(g, 8), 5), vshll_n_u8(b, 8), 11);
}
void vis_put_row(const px_t *a, const px_t *b, int half, const uint8_t *dither, uint16_t *o)
{
    uint8x8_t d0 = vreinterpret_u8_u16(vdup_n_u16((uint16_t)(dither[0] | dither[2] << 8))), d1 = vreinterpret_u8_u16(vdup_n_u16((uint16_t)(dither[1] | dither[3] << 8)));
    uint8x8_t e0 = vshr_n_u8(d0, 1), e1 = vshr_n_u8(d1, 1);
    for (int x = 0; x < LW; x += 8, a += 8, b += 8, o += 16) {
        uint8x8x4_t l = vld4_u8((const uint8_t *)a), r = vld4_u8((const uint8_t *)(a + 1));        /* 0 blue, 1 green, 2 red */
        if (half) {
            uint8x8x4_t l2 = vld4_u8((const uint8_t *)b), r2 = vld4_u8((const uint8_t *)(b + 1));
            for (int k = 0; k < 3; k++) { l.val[k] = vhadd_u8(l.val[k], l2.val[k]); r.val[k] = vhadd_u8(r.val[k], r2.val[k]); }
        }
        uint16x8x2_t p;
        p.val[0] = pack565(vqadd_u8(l.val[2], d0), vqadd_u8(l.val[1], e0), vqadd_u8(l.val[0], d0));
        p.val[1] = pack565(vqadd_u8(vhadd_u8(l.val[2], r.val[2]), d1), vqadd_u8(vhadd_u8(l.val[1], r.val[1]), e1), vqadd_u8(vhadd_u8(l.val[0], r.val[0]), d1));
        vst2q_u16(o, p);
    }
}
#else
/* every channel x keep / 256, then "less" off it, stopping at 0: nothing stays for ever. keep < 256 */
void vis_fade(px_t *fb, unsigned keep, unsigned less)
{
    px_t off = less * 0x010101u;
    for (int i = 0; i < LW * LH; i++) if (fb[i]) fb[i] = ~px_add(~px_mul(fb[i], keep), off) & 0xffffffu;       /* 255 - (255 - c + off) */
}
/* to[x, y] = from[the place between the nodes], the four pixels there mixed in steps of 1/32, x keep / 256 */
void vis_warp(const px_t *from, px_t *to, float (*node)[2], unsigned keep_rb, unsigned keep_g)
{
    int32_t n[MESH_W * MESH_H][2];
    hold_inside(node, n);
    for (int y = 0; y < LH; y++)
        for (int c = 0; c < MESH_W - 1; c++) {
            struct run r = run_of((const int32_t (*)[2])n, y, c); px_t *o = to + y * LW + c * 16;
            for (int k = 0; k < 16; k++, r.u += r.du, r.v += r.dv) {
                const px_t *q = from + (r.v >> 16) * LW + (r.u >> 16);
                if (!(q[0] | q[1] | q[LW] | q[LW + 1])) { *o++ = 0; continue; }
                unsigned fu = (unsigned)(r.u >> 11 & 31) * 8, fv = (unsigned)(r.v >> 11 & 31) * 8;
                px_t p = px_mix(px_mix(q[0], q[LW], fv), px_mix(q[1], q[LW + 1], fv), fu);
                *o++ = (((p & 0xff00ffu) * keep_rb >> 8) & 0xff00ffu) | (((p & 0xff00u) * keep_g >> 8) & 0xff00u);
            }
        }
}
/* out: mean of 4 x 4 pixels. light: mean relative luminance of 4 of them (gamma 2, white = 65025) */
void vis_shrink(const px_t *fb, px_t *out, uint16_t *light)
{
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            const px_t *q = fb + y * 4 * LW + x * 4; uint32_t rb = 0, g = 0, l = 0;
            for (int j = 0; j < 4; j++, q += LW) {
                rb += (q[0] & 0xff00ffu) + (q[1] & 0xff00ffu) + (q[2] & 0xff00ffu) + (q[3] & 0xff00ffu);
                g += (q[0] >> 8 & 255) + (q[1] >> 8 & 255) + (q[2] >> 8 & 255) + (q[3] >> 8 & 255);
                if (j & 1)
                    for (int k = 0; k < 4; k += 2) { uint32_t r = q[k] >> 16 & 255, gg = q[k] >> 8 & 255, b = q[k] & 255; l += r * r * 54 + gg * gg * 183 + b * b * 19; }
            }
            out[y * GW + x] = (rb >> 4 & 0xff00ffu) | (g << 4 & 0xff00u);
            light[y * GW + x] = (uint16_t)(l >> 10);
        }
}
/* one row: o = (q + glow) x gain / 256. g: GW + 2 cells, each 4 pixels wide */
void vis_add_glow(const px_t *q, const px_t *g, unsigned gain, px_t *o)
{
    for (int x = 0; x < GW; x++, q += 4, o += 4) {
        px_t m = g[x + 1];
        o[0] = px_add(q[0], px_avg(px_avg(m, g[x]), m)); o[1] = px_add(q[1], m); o[2] = px_add(q[2], m); o[3] = px_add(q[3], px_avg(px_avg(m, g[x + 2]), m));
        if (gain < 256) for (int k = 0; k < 4; k++) o[k] = px_mul(o[k], gain);
    }
}
/* one row of the screen from row a, or half = 1: from between a and b. dither: 4 values 0..7. a, b: LW + 1 pixels */
void vis_put_row(const px_t *a, const px_t *b, int half, const uint8_t *dither, uint16_t *o)
{
    px_t left = half ? px_avg(a[0], b[0]) : a[0], dt[4];
    for (int i = 0; i < 4; i++) dt[i] = RGB(dither[i], dither[i] >> 1, dither[i]);
    for (int x = 0; x < LW; x++) {
        px_t right = half ? px_avg(a[x + 1], b[x + 1]) : a[x + 1], c = px_add(left, dt[x * 2 & 3]), d = px_add(px_avg(left, right), dt[(x * 2 + 1) & 3]);
        *o++ = (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu)); *o++ = (uint16_t)((d >> 8 & 0xf800u) | (d >> 5 & 0x7e0u) | (d >> 3 & 0x1fu));
        left = right;
    }
}
#endif
