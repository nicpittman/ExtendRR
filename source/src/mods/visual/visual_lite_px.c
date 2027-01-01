/* visual_lite_px.c -- ExtendRR: the visualiser, the light way's loops over many pixels.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As in visual_pixels.c each one is there twice, plain C and NEON, and both give the same to the last bit
 * (tests/visual_test.sh arm compares them). One byte per place, so eight or sixteen go through at once.
 */
#include "visual_int.h"

/* ------------------------------ lines and light ------------------------------ */
/* the brighter of the two stays: crossings do not glare. Width in pixels, soft edges */
void vis_line8(uint8_t *to, int w, int h, float x0, float y0, float x1, float y1, float width, unsigned light)
{
    float dx = x1 - x0, dy = y1 - y0, half = width * 0.5f + 0.5f;
    if (!(x0 > -800 && x0 < 1200 && x1 > -800 && x1 < 1200 && y0 > -800 && y0 < 1040 && y1 > -800 && y1 < 1040) || !light) return;
    int steep = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx);
    if (steep) { float s = x0; x0 = y0; y0 = s; s = x1; x1 = y1; y1 = s; s = dx; dx = dy; dy = s; }
    if (dx < 0) { float s = x0; x0 = x1; x1 = s; s = y0; y0 = y1; y1 = s; dx = -dx; dy = -dy; }
    float k = dx > 0.001f ? dy / dx : 0; int along = steep ? h : w, across = steep ? w : h;
    half *= vis_sqrt(1 + k * k);
    int a = imax((int)(x0 + 0.5f), 0), b = imin((int)(x1 + 0.5f), along - 1), fix = (int)(half * 256), top = light > 255 ? 255 : (int)light;
    int32_t y = (int32_t)((dx <= 0.001f ? y0 : y0 + ((float)a - x0) * k) * 65536), step = (int32_t)(k * 65536);
    for (; a <= b; a++, y += step) {
        int mid = y >> 8, from = imax((mid - fix) / 256, 0), to_j = imin((mid + fix) >> 8, across - 1);
        for (int j = from; j <= to_j; j++) {
            int d = j * 256 - mid, c = fix - (d < 0 ? -d : d);
            if (c <= 0) continue;
            uint8_t *q = steep ? to + a * w + j : to + j * w + a; int l = c >= 256 ? top : top * c >> 8;
            if (*q < l) *q = (uint8_t)l;
        }
    }
}
/* soft round light, added */
void vis_blob8(uint8_t *to, int w, int h, float x, float y, float r, unsigned light)
{
    if (!(x > -600 && x < 1000 && y > -600 && y < 900 && r > 0.3f && r < 500)) return;
    int x0 = imax((int)(x - r), 0), x1 = imin((int)(x + r + 1), w - 1), y0 = imax((int)(y - r), 0), y1 = imin((int)(y + r + 1), h - 1);
    float k = 256.0f / (r * r);
    for (int j = y0; j <= y1; j++) {
        float dy = (float)j - y, dx = (float)x0 - x; int32_t base = (int32_t)((256.0f - dy * dy * k) * 256);
        int32_t e = (int32_t)(dx * dx * k * 256), de = (int32_t)((2 * dx + 1) * k * 256), dde = (int32_t)(2 * k * 256);     /* (dx + 1)^2 from dx^2 */
        if (base <= 0) continue;
        for (uint8_t *q = to + j * w + x0, *end = to + j * w + x1; q <= end; q++, e += de, de += dde) {
            int32_t f = (base - e) >> 8;
            if (f > 0) { unsigned v = *q + ((unsigned)(f * f) >> 8) * light / 256; *q = (uint8_t)(v > 255 ? 255 : v); }
        }
    }
}

void vis_dark8(uint8_t *to, int w, int h, float x, float y, float r, unsigned keep)
{
    if (!(x > -600 && x < 1000 && y > -600 && y < 900 && r > 0.3f && r < 500)) return;
    int x0 = imax((int)(x - r), 0), x1 = imin((int)(x + r + 1), w - 1), y0 = imax((int)(y - r), 0), y1 = imin((int)(y + r + 1), h - 1); float k = 512.0f / (r * r);
    for (int j = y0; j <= y1; j++)
        for (int i = x0; i <= x1; i++) {
            float dx = (float)i - x, dy = (float)j - y; int f = 512 - (int)((dx * dx + dy * dy) * k);        /* all of it in the inner half */
            if (f > 0) to[j * w + i] = (uint8_t)(to[j * w + i] * (256 - ((unsigned)imin(f, 256) * (256 - keep) >> 8)) >> 8);
        }
}

void vis_fade8(uint8_t *to, int n, unsigned keep, unsigned less)
{
#ifdef VIS_NEON
    uint8x8_t k = vdup_n_u8((uint8_t)keep); uint8x16_t l = vdupq_n_u8((uint8_t)less);
    for (int i = 0; i < n; i += 16) { uint8x16_t c = vld1q_u8(to + i); vst1q_u8(to + i, vqsubq_u8(vcombine_u8(vshrn_n_u16(vmull_u8(vget_low_u8(c), k), 8), vshrn_n_u16(vmull_u8(vget_high_u8(c), k), 8)), l)); }
#else
    for (int i = 0; i < n; i++) { unsigned v = to[i] * keep >> 8; to[i] = (uint8_t)(v > less ? v - less : 0); }
#endif
}
/* The left and right end of every row from the edges, then rows of one value; the ends are as light as they are covered */
void vis_poly8(uint8_t *to, uint8_t *hue, const float (*pt)[2], int n, unsigned light, int family)
{
    float top = 1e9f, foot = -1e9f; int32_t l[LH], r[LH];
    for (int i = 0; i < n; i++) { if (!(pt[i][0] > -900 && pt[i][0] < 1300 && pt[i][1] > -900 && pt[i][1] < 1140)) return; if (pt[i][1] < top) top = pt[i][1]; if (pt[i][1] > foot) foot = pt[i][1]; }
    int y0 = imax((int)(top + 1), 0), y1 = imin((int)foot, LH - 1);
    if (foot < 0 || top > LH - 1) return;
    for (int y = y0; y <= y1; y++) { l[y] = 0x7fffffff; r[y] = -0x7fffffff; }
    for (int i = 0; i < n; i++) {
        const float *a = pt[i], *b = pt[i + 1 < n ? i + 1 : 0]; if (a[1] > b[1]) { const float *s = a; a = b; b = s; }
        int from = imax((int)(a[1] + 1), y0), end = imin((int)b[1], y1); float dy = b[1] - a[1];
        if (a[1] < 0 && b[1] < 0) continue;
        if (dy < 0.001f) continue;
        float k = (b[0] - a[0]) / dy; int32_t x = (int32_t)((a[0] + ((float)from - a[1]) * k) * 256), step = (int32_t)(k * 256);
        for (int y = from; y <= end; y++, x += step) { if (x < l[y]) l[y] = x; if (x > r[y]) r[y] = x; }
    }
    for (int y = y0; y <= y1; y++) {
        int a = l[y], b = r[y]; if (a > b || b < 0 || a >= LW * 256) continue;
        int x0 = a >> 8, x1 = b >> 8; uint8_t *q = to + y * LW;
        if (a < 0) x0 = -1;
        if (x1 >= LW) x1 = LW;
        if (x0 >= 0) q[x0] = (uint8_t)((q[x0] * (a & 255) + light * (256 - (a & 255))) >> 8);
        if (x1 < LW && x1 > x0) q[x1] = (uint8_t)((q[x1] * (256 - (b & 255)) + light * (b & 255)) >> 8);
        if (x1 - x0 > 1) { memset(q + x0 + 1, (int)light, (size_t)(x1 - x0 - 1)); }
        if (hue && imin(x1, LW - 1) >= imax(x0, 0)) memset(hue + y * LW + imax(x0, 0), family, (size_t)(imin(x1, LW - 1) - imax(x0, 0) + 1));
    }
}

/* ------------------------------- feedback ------------------------------------ */
struct run8 { int32_t u, v, du, dv; };
static struct run8 run_of(const int32_t (*n)[2], int y, int c, int shift)
{
    const int32_t (*a)[2] = n + (y >> shift) * MESH_W + c, (*b)[2] = a + MESH_W; int f = y & ((1 << shift) - 1); struct run8 r;
    r.u = a[0][0] + ((b[0][0] - a[0][0]) >> shift) * f; r.v = a[0][1] + ((b[0][1] - a[0][1]) >> shift) * f;
    r.du = (a[1][0] + ((b[1][0] - a[1][0]) >> shift) * f - r.u) >> shift; r.dv = (a[1][1] + ((b[1][1] - a[1][1]) >> shift) * f - r.v) >> shift;
    return r;
}
static inline unsigned mix5(unsigned a, unsigned b, unsigned f) { return (a * (32 - f) + b * f + 16) >> 5; }
/* to[x, y] = from[the place between the nodes] x keep / 256 - less. The nodes say places in the 400 x 240 picture;
 * w, h: 400, 240, shift 4 / 200, 120, shift 3 / 100, 60, shift 2: so many pixels lie between two nodes */
void vis_warp8(const uint8_t *from, uint8_t *to, int w, int h, int shift, float (*node)[2], unsigned keep, unsigned less)
{
    int32_t n[MESH_W * MESH_H][2]; const float hx = (float)w - 1.02f, hy = (float)h - 1.02f, k = (float)w / LW * 65536.0f; const int run = 1 << shift;
    for (int i = 0; i < MESH_W * MESH_H; i++) {               /* held inside, so no pixel needs a check */
        float x = node[i][0] * k, y = node[i][1] * k;
        n[i][0] = (int32_t)(x > 1311.0f ? x < hx * 65536 ? x : hx * 65536 : 1311.0f); n[i][1] = (int32_t)(y > 1311.0f ? y < hy * 65536 ? y : hy * 65536 : 1311.0f);
    }
    for (int y = 0; y < h; y++)
        for (int c = 0; c < MESH_W - 1; c++) {
            struct run8 r = run_of((const int32_t (*)[2])n, y, c, shift); uint8_t *o = to + y * w + c * run; int i = 0;
#ifdef VIS_NEON
            static const uint16_t NTH[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }; const uint8x8_t full = vdup_n_u8(32), kp = vdup_n_u8((uint8_t)keep), ls = vdup_n_u8((uint8_t)less);
            for (; i + 8 <= run; i += 8, o += 8) {
                uint16x4_t t0 = vdup_n_u16(0), t1 = t0, b0 = t0, b1 = t0;
                uint8x8_t fu = vmovn_u16(vshrq_n_u16(vmlaq_n_u16(vdupq_n_u16((uint16_t)r.u), vld1q_u16(NTH), (uint16_t)r.du), 11));
                uint8x8_t fv = vmovn_u16(vshrq_n_u16(vmlaq_n_u16(vdupq_n_u16((uint16_t)r.v), vld1q_u16(NTH), (uint16_t)r.dv), 11));
                #define GET(t, b, l) { const uint8_t *q = from + (r.v >> 16) * w + (r.u >> 16); t = vld1_lane_u16((const uint16_t *)(const void *)q, t, l); b = vld1_lane_u16((const uint16_t *)(const void *)(q + w), b, l); r.u += r.du; r.v += r.dv; }
                GET(t0, b0, 0) GET(t0, b0, 1) GET(t0, b0, 2) GET(t0, b0, 3) GET(t1, b1, 0) GET(t1, b1, 1) GET(t1, b1, 2) GET(t1, b1, 3)
                #undef GET
                uint8x8x2_t t = vuzp_u8(vreinterpret_u8_u16(t0), vreinterpret_u8_u16(t1)), b = vuzp_u8(vreinterpret_u8_u16(b0), vreinterpret_u8_u16(b1));
                uint8x8_t gu = vsub_u8(full, fu), gv = vsub_u8(full, fv);
                uint8x8_t p = vrshrn_n_u16(vmlal_u8(vmull_u8(t.val[0], gu), t.val[1], fu), 5), q = vrshrn_n_u16(vmlal_u8(vmull_u8(b.val[0], gu), b.val[1], fu), 5);
                vst1_u8(o, vqsub_u8(vshrn_n_u16(vmull_u8(vrshrn_n_u16(vmlal_u8(vmull_u8(p, gv), q, fv), 5), kp), 8), ls));
            }
#endif
            for (; i < run; i++, r.u += r.du, r.v += r.dv) {
                const uint8_t *q = from + (r.v >> 16) * w + (r.u >> 16); unsigned fu = (unsigned)r.u >> 11 & 31, fv = (unsigned)r.v >> 11 & 31;
                unsigned v = mix5(mix5(q[0], q[1], fu), mix5(q[w], q[w + 1], fu), fv) * keep >> 8;
                *o++ = (uint8_t)(v > less ? v - less : 0);
            }
        }
}

/* ------------------------------ onto the screen ------------------------------ */
void vis_up_row(const uint8_t *half, int y, int w, int h, uint8_t *o)
{
    const uint8_t *a = half + (y >> 1) * w, *b = y & 1 && (y >> 1) + 1 < h ? a + w : a;
#ifdef VIS_NEON
    for (int x = 0; x < w; x += 8) {
        uint8x8_t l = vhadd_u8(vld1_u8(a + x), vld1_u8(b + x)), r = vhadd_u8(vld1_u8(a + x + 1), vld1_u8(b + x + 1)); uint8x8x2_t z = { { l, vhadd_u8(l, r) } };
        vst2_u8(o + x * 2, z);
    }
#else
    for (int x = 0; x < w; x++) { unsigned l = (a[x] + b[x]) >> 1, r = (a[x + 1] + b[x + 1]) >> 1; o[x * 2] = (uint8_t)l; o[x * 2 + 1] = (uint8_t)((l + r) >> 1); }
#endif
    o[w * 2 - 1] = o[w * 2 - 2];
}
void vis_up_row16(const uint16_t *half, int y, uint16_t *o)
{
    const uint16_t *a = half + (y >> 1) * HW, *b = y & 1 && y < LH - 1 ? a + HW : a;
#ifdef VIS_NEON
    for (int x = 0; x < HW; x += 8) {
        #define MID(p, q) vaddq_u16(p, vreinterpretq_u16_s16(vshrq_n_s16(vreinterpretq_s16_u16(vsubq_u16(q, p)), 1)))
        uint16x8_t p0 = vld1q_u16(a + x), p1 = vld1q_u16(b + x), q0 = vld1q_u16(a + x + 1), q1 = vld1q_u16(b + x + 1); uint16x8x2_t z;
        z.val[0] = MID(p0, p1); q0 = MID(q0, q1); z.val[1] = MID(z.val[0], q0); vst2q_u16(o + x * 2, z);
        #undef MID
    }
#else
    #define MID(p, q) (uint16_t)((p) + ((int16_t)(uint16_t)((q) - (p)) >> 1))
    for (int x = 0; x < HW; x++) { uint16_t p = MID(a[x], b[x]), q = MID(a[x + 1], b[x + 1]); o[x * 2] = p; o[x * 2 + 1] = MID(p, q); }
    #undef MID
#endif
    o[LW - 1] = o[LW - 2];
}
void vis_turn8(const uint16_t *turn, uint8_t *o)
{
#ifdef VIS_NEON
    for (int x = 0; x < LW; x += 8) { int16x8_t t = vreinterpretq_s16_u16(vld1q_u16(turn + x)); vst1_u8(o + x, vshrn_n_u16(vreinterpretq_u16_s16(veorq_s16(t, vshrq_n_s16(t, 15))), 7)); }
#else
    for (int x = 0; x < LW; x++) { unsigned t = turn[x]; o[x] = (uint8_t)((t & 0x8000 ? ~t & 0xffff : t) >> 7); }
#endif
}
/* Light and family of 400 places as one number each: dither << 11 | ramp 0..7 << 8 | light. The ramps are mixed by a 4 x 4 dither */
static const uint8_t D4[4][4] = { { 0, 16, 4, 20 }, { 24, 8, 28, 12 }, { 6, 22, 2, 18 }, { 30, 14, 26, 10 } };
void vis_codes(const uint8_t *v, const uint8_t *h, int y, uint16_t *code)
{
    const uint8_t *d = D4[y & 3];
#ifdef VIS_NEON
    uint32_t four = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24; uint8x16_t dd = vreinterpretq_u8_u32(vdupq_n_u32(four)), odd = vreinterpretq_u8_u16(vdupq_n_u16(y & 1 ? 0x0008 : 0x0800));
    for (int x = 0; x < LW; x += 16) {
        uint8x16x2_t z; z.val[0] = vld1q_u8(v + x); z.val[1] = h ? vorrq_u8(vshrq_n_u8(vqaddq_u8(vld1q_u8(h + x), dd), 5), odd) : odd;
        vst2q_u8((uint8_t *)(code + x), z);
    }
#else
    for (int x = 0; x < LW; x++) { unsigned hh = h ? h[x] + (unsigned)d[x & 3] : 0; if (hh > 255) hh = 255; code[x] = (uint16_t)((unsigned)((x ^ y) & 1) << 11 | (hh >> 5) << 8 | v[x]); }
#endif
}
void vis_look_up(const uint16_t *code, const uint16_t *pal, uint16_t *o)
{
    for (int x = 0; x < LW; x += 4, code += 4, o += 4) {       /* two at a time out of the memory and back into it */
        uint32_t a, b; memcpy(&a, code, 4); memcpy(&b, code + 2, 4);
        a = pal[a & 0xffff] | (uint32_t)pal[a >> 16] << 16; b = pal[b & 0xffff] | (uint32_t)pal[b >> 16] << 16;
        memcpy(o, &a, 4); memcpy(o + 2, &b, 4);
    }
}
/* a finished row, darker: gain of 256, with its own dither so that dark slopes show no steps */
void vis_dim565(uint16_t *row, unsigned gain, int y)
{
    static const uint16_t D[2][8] = { { 0, 128, 32, 160, 0, 128, 32, 160 }, { 192, 64, 224, 96, 192, 64, 224, 96 } }; const uint16_t *d = D[y & 1];
#ifdef VIS_NEON
    uint16x8_t dd = vld1q_u16(d), m6 = vdupq_n_u16(63), m5 = vdupq_n_u16(31);
    for (int x = 0; x < LW; x += 8) {
        uint16x8_t c = vld1q_u16(row + x);
        uint16x8_t r = vshrq_n_u16(vmlaq_n_u16(dd, vshrq_n_u16(c, 11), (uint16_t)gain), 8), g = vshrq_n_u16(vmlaq_n_u16(dd, vandq_u16(vshrq_n_u16(c, 5), m6), (uint16_t)gain), 8), b = vshrq_n_u16(vmlaq_n_u16(dd, vandq_u16(c, m5), (uint16_t)gain), 8);
        vst1q_u16(row + x, vorrq_u16(vorrq_u16(vshlq_n_u16(r, 11), vshlq_n_u16(g, 5)), b));
    }
#else
    for (int x = 0; x < LW; x++) { unsigned c = row[x], k = d[x & 7]; row[x] = (uint16_t)(((c >> 11) * gain + k) >> 8 << 11 | ((c >> 5 & 63) * gain + k) >> 8 << 5 | ((c & 31) * gain + k) >> 8); }
#endif
}
#define HALVE 0xf7deu
/* The middle of two colours. Down across a row and up between two rows: always down would take twice as much from red and blue
 * as from green, and the dark would turn green */
static inline unsigned avg565(unsigned a, unsigned b) { return (a & b) + (((a ^ b) & HALVE) >> 1); }
static inline unsigned avg565_up(unsigned a, unsigned b) { return (a | b) - (((a ^ b) & HALVE) >> 1); }
/* one row of the screen from row a, or half = 1: from between a and b */
void vis_twice(const uint16_t *a, const uint16_t *b, int half, uint16_t *o)
{
#ifdef VIS_NEON
    uint16x8_t m = vdupq_n_u16(HALVE);
    #define AVG(p, q) vaddq_u16(vandq_u16(p, q), vshrq_n_u16(vandq_u16(veorq_u16(p, q), m), 1))
    #define AVG_UP(p, q) vsubq_u16(vorrq_u16(p, q), vshrq_n_u16(vandq_u16(veorq_u16(p, q), m), 1))
    for (int x = 0; x < LW; x += 8, o += 16) {
        uint16x8_t l = vld1q_u16(a + x), r = vld1q_u16(a + x + 1); uint16x8x2_t z;
        if (half) { l = AVG_UP(l, vld1q_u16(b + x)); r = AVG_UP(r, vld1q_u16(b + x + 1)); }
        z.val[0] = l; z.val[1] = AVG(l, r); vst2q_u16(o, z);
    }
    #undef AVG
    #undef AVG_UP
#else
    for (int x = 0; x < LW; x++) { unsigned l = a[x], r = a[x + 1]; if (half) { l = avg565_up(l, b[x]); r = avg565_up(r, b[x + 1]); } *o++ = (uint16_t)l; *o++ = (uint16_t)avg565(l, r); }
#endif
}
