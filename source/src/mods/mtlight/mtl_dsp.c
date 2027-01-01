/* mtl_dsp.c -- the dear loops of the player's Master Tempo again, four numbers at a time (NEON), with the same result to the bit.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's functions take one number at a time. These do the same sums in the same order for each number that comes out, only for four
 * or eight of them side by side. So nothing is rounded another way, and all that is left behind in the player's object is the same as well:
 * from one call to the next either may do the work.
 *
 * Settings: none (mtlight.c).
 * Threads:  the Master Tempo workers "FGPR:n", several at once. Nothing here is written but the caller's object and the stack (5.5 KB at
 *           most), after mtl_fft_table() has run once on the poll thread. No lock, no memory request, no log.
 * State:    the player's objects, laid out as rr108.h says (MTL_*). The filters' numbers are read there, none are kept here.
 * Failure:  what does not look as expected is not done: 0, and nothing was touched.
 * Limits:   one difference is possible: NEON takes numbers under 1.2e-38 (-758 dB) for 0.
 * Evidence: host_mtlight_test.c against the plain sums; the player's own functions in the emulator. Not yet run on a player.
 */
#include "mtl_dsp.h"
#ifdef __ARM_NEON
#include <arm_neon.h>
#include <string.h>
#include "../../abi/rr108.h"

/* a + b * c, rounded twice as the player's vmla does. On a 64 bit computer (the host tests) vmla would round once */
#ifdef __aarch64__
#define MLA(a, b, c)         vaddq_f32(a, vmulq_f32(b, c))
#define MLS(a, b, c)         vsubq_f32(a, vmulq_f32(b, c))
#define MLA_LANE(a, b, d, l) vaddq_f32(a, vmulq_lane_f32(b, d, l))
#else
#define MLA(a, b, c)         vmlaq_f32(a, b, c)
#define MLS(a, b, c)         vmlsq_f32(a, b, c)
#define MLA_LANE(a, b, d, l) vmlaq_lane_f32(a, b, d, l)
#endif
#define INLINE static inline __attribute__((always_inline))

/* ---- 1. eight times fewer frames: 14 times 8 taps ---- */
enum { TAPS = 14, DS_J = 64, DS_ROW = TAPS + DS_J + 2 };      /* rows of 80: the past, 64 new ones */
INLINE void four(const float *p, float *l[8], float *r[8], int j)                /* 4 x 8 frames, left and right apart, one row for each of the 8 */
{
    for (int half = 0; half < 8; half += 4) {
        const float32x4x2_t a = vld2q_f32(p + 2 * half), b = vld2q_f32(p + 16 + 2 * half), c = vld2q_f32(p + 32 + 2 * half), d = vld2q_f32(p + 48 + 2 * half);
        for (int ch = 0; ch < 2; ch++) {
            float **o = (ch ? r : l) + half;
            const float32x4x2_t x = vtrnq_f32(a.val[ch], b.val[ch]), y = vtrnq_f32(c.val[ch], d.val[ch]);
            vst1q_f32(o[0] + j, vcombine_f32(vget_low_f32(x.val[0]), vget_low_f32(y.val[0])));
            vst1q_f32(o[1] + j, vcombine_f32(vget_low_f32(x.val[1]), vget_low_f32(y.val[1])));
            vst1q_f32(o[2] + j, vcombine_f32(vget_high_f32(x.val[0]), vget_high_f32(y.val[0])));
            vst1q_f32(o[3] + j, vcombine_f32(vget_high_f32(x.val[1]), vget_high_f32(y.val[1])));
        }
    }
}
/* js x 8 frames: the first `from` of them wait in the object, the others come from in */
static void ds_part(float *s, int *pos, int phase, const float *keep_l, const float *keep_r, int from, const mtl_pair *in, int js, float *out_l, float *out_r)
{
    float bl[8][DS_ROW] __attribute__((aligned(16))), br[8][DS_ROW] __attribute__((aligned(16))), *l[8], *r[8];
    const int p0 = *pos;
    for (int i = 0; i < 8; i++) {
        l[i] = bl[i] + 16; r[i] = br[i] + 16;                    /* l[i][j] is frame 8 j + i */
        for (int j = 1; j < TAPS; j++) { int at = p0 + 8 * j - i; if (at >= MTL_DS_RING) at -= MTL_DS_RING; l[i][-j] = s[MTL_DS_L + at]; r[i][-j] = s[MTL_DS_R + at]; }
    }
    int j = 0;
    if (from > 0) {
        for (int i = 0; i < 8; i++) { l[i][0] = i < from ? keep_l[i] : in[i - from][0]; r[i][0] = i < from ? keep_r[i] : in[i - from][1]; }
        j = 1;
    }
    for (; j + 4 <= js; j += 4) four(&in[8 * j - from][0], l, r, j);
    for (; j < js; j++) for (int i = 0; i < 8; i++) { l[i][j] = in[8 * j + i - from][0]; r[i][j] = in[8 * j + i - from][1]; }
    for (int i = 0; i < 8 && (js & 7); i++) for (int k = js; k & 7; k++) l[i][k] = r[i][k] = 0;      /* thrown away, but a number */

    for (int b = 0; b < js; b += 8) {
        float32x4_t l0 = vdupq_n_f32(0), l1 = l0, r0 = l0, r1 = l0;
        for (int i = 0; i < 8; i++) {
            const float *h = s + MTL_DS_H + ((phase - i) & 7), *pl = l[i] + b, *pr = r[i] + b;
            for (int t = 0; t < TAPS; t++, h += 8, pl--, pr--) {
                const float32x2_t c = vld1_dup_f32(h);
                l0 = MLA_LANE(l0, vld1q_f32(pl), c, 0); r0 = MLA_LANE(r0, vld1q_f32(pr), c, 0);
                l1 = MLA_LANE(l1, vld1q_f32(pl + 4), c, 0); r1 = MLA_LANE(r1, vld1q_f32(pr + 4), c, 0);
            }
        }
        if (b + 8 <= js) { vst1q_f32(out_l + b, l0); vst1q_f32(out_l + b + 4, l1); vst1q_f32(out_r + b, r0); vst1q_f32(out_r + b + 4, r1); }
        else {
            float tl[8], tr[8]; vst1q_f32(tl, l0); vst1q_f32(tl + 4, l1); vst1q_f32(tr, r0); vst1q_f32(tr + 4, r1);
            memcpy(out_l + b, tl, (size_t)(js - b) * 4); memcpy(out_r + b, tr, (size_t)(js - b) * 4);
        }
    }
    /* the ring as it stands after so many frames: backwards from p0, the last 112 count */
    const int n = 8 * js, first = n > MTL_DS_RING ? n - MTL_DS_RING : 0;
    int at = (p0 - first) % MTL_DS_RING; if (at < 0) at += MTL_DS_RING;
    for (int k = first; k < n; k++) { s[MTL_DS_L + at] = l[k & 7][k >> 3]; s[MTL_DS_R + at] = r[k & 7][k >> 3]; if (--at < 0) at = MTL_DS_RING - 1; }
    *pos = at;
}
int mtl_ds(void *self, int n, const mtl_pair *in, unsigned long *count, mtl_pair *out)
{
    float *s = self; int *w = self;
    const int kept = w[MTL_DS_KEPT], phase = w[MTL_DS_PHASE], skip = w[MTL_DS_SKIP]; int pos = w[MTL_DS_POS];
    if (n < 8 || n > MTL_MOST || (unsigned)kept > 7 || (unsigned)pos >= MTL_DS_RING || (unsigned)phase > 7 || (unsigned)skip > MTL_MOST) return 0;
    const int made = (kept + n) >> 3, left = (kept + n) & 7;
    for (int j = 0; j < made; j += DS_J) {
        const int js = made - j < DS_J ? made - j : DS_J;
        ds_part(s, &pos, phase, s + MTL_DS_KEEP_L, s + MTL_DS_KEEP_R, j ? 0 : kept, j ? in + 8 * j - kept : in, js, s + MTL_DS_OUT_L + j, s + MTL_DS_OUT_R + j);
    }
    w[MTL_DS_POS] = pos;                                          /* the phase is where it was: the frames were a multiple of 8 */
    int give = made - skip;
    if (give >= 0) w[MTL_DS_SKIP] = 0; else { w[MTL_DS_SKIP] = -give; give = 0; }
    int k = 0;
    for (; k + 4 <= give; k += 4) { const float32x4x2_t v = { { vld1q_f32(s + MTL_DS_OUT_L + skip + k), vld1q_f32(s + MTL_DS_OUT_R + skip + k) } }; vst2q_f32(&out[k][0], v); }
    for (; k < give; k++) { out[k][0] = s[MTL_DS_OUT_L + skip + k]; out[k][1] = s[MTL_DS_OUT_R + skip + k]; }
    *count = (unsigned long)give;
    for (int i = 0; i < left; i++) { s[MTL_DS_KEEP_L + i] = in[n - left + i][0]; s[MTL_DS_KEEP_R + i] = in[n - left + i][1]; }
    w[MTL_DS_KEPT] = w[MTL_DS_LEFT] = left;
    return 1;
}

/* ---- 2. eight times more frames: 14 taps for each of 8 places between two frames ---- */
enum { UP_M = 64 };
static void up(float *s, int m, const mtl_pair *in)               /* m frames in, 8 m out, left and right apart in the object */
{
    int *w = (int *)s, pos = w[MTL_UP_POS]; const float *h0 = s + MTL_UP_H; float *ol = s + MTL_UP_OUT_L, *or = s + MTL_UP_OUT_R;
    float buf[2 * (TAPS + UP_M)] __attribute__((aligned(16)));
    while (m > 0) {
        const int now = m < UP_M ? m : UP_M; float *x = buf + 2 * (TAPS - 1);                                  /* x[2 k]: frame k, before 0 the past */
        for (int j = 1; j < TAPS; j++) { int at = pos + j; if (at >= TAPS) at -= TAPS; x[-2 * j] = s[MTL_UP_L + at]; x[-2 * j + 1] = s[MTL_UP_R + at]; }
        memcpy(x, in, (size_t)now * 8);
        int k = 0;
        for (; k + 2 <= now; k += 2, ol += 16, or += 16) {
            const float *h = h0, *p = x + 2 * k;
            float32x4_t a0 = vdupq_n_f32(0), a1 = a0, b0 = a0, b1 = a0, c0 = a0, c1 = a0, d0 = a0, d1 = a0;      /* a, b: frame k left, right. c, d: frame k + 1 */
            for (int t = 0; t < TAPS; t++, h += 8, p -= 2) {
                const float32x4_t g0 = vld1q_f32(h), g1 = vld1q_f32(h + 4); const float32x2_t u = vld1_f32(p), v = vld1_f32(p + 2);
                a0 = MLA_LANE(a0, g0, u, 0); b0 = MLA_LANE(b0, g0, u, 1); c0 = MLA_LANE(c0, g0, v, 0); d0 = MLA_LANE(d0, g0, v, 1);
                a1 = MLA_LANE(a1, g1, u, 0); b1 = MLA_LANE(b1, g1, u, 1); c1 = MLA_LANE(c1, g1, v, 0); d1 = MLA_LANE(d1, g1, v, 1);
            }
            vst1q_f32(ol, a0); vst1q_f32(ol + 4, a1); vst1q_f32(ol + 8, c0); vst1q_f32(ol + 12, c1);
            vst1q_f32(or, b0); vst1q_f32(or + 4, b1); vst1q_f32(or + 8, d0); vst1q_f32(or + 12, d1);
        }
        for (; k < now; k++, ol += 8, or += 8) {
            const float *h = h0, *p = x + 2 * k; float32x4_t a0 = vdupq_n_f32(0), a1 = a0, b0 = a0, b1 = a0;
            for (int t = 0; t < TAPS; t++, h += 8, p -= 2) {
                const float32x4_t g0 = vld1q_f32(h), g1 = vld1q_f32(h + 4); const float32x2_t u = vld1_f32(p);
                a0 = MLA_LANE(a0, g0, u, 0); b0 = MLA_LANE(b0, g0, u, 1); a1 = MLA_LANE(a1, g1, u, 0); b1 = MLA_LANE(b1, g1, u, 1);
            }
            vst1q_f32(ol, a0); vst1q_f32(ol + 4, a1); vst1q_f32(or, b0); vst1q_f32(or + 4, b1);
        }
        const int first = now > TAPS ? now - TAPS : 0; int at = (pos - first) % TAPS; if (at < 0) at += TAPS;
        for (k = first; k < now; k++) { s[MTL_UP_L + at] = x[2 * k]; s[MTL_UP_R + at] = x[2 * k + 1]; if (--at < 0) at = TAPS - 1; }
        pos = at; in += now; m -= now;
    }
    w[MTL_UP_POS] = pos;
}
static int up_knows(const int *w, int n) { return n >= 0 && n <= MTL_MOST && !(n & 7) && (unsigned)w[MTL_UP_POS] < TAPS && !w[MTL_UP_PHASE]; }
int mtl_os(void *self, int n, mtl_pair *out)                      /* what comes in stands where out begins: n / 8 frames */
{
    float *s = self;
    if (!up_knows(self, n)) return 0;
    up(s, n >> 3, (const mtl_pair *)out);
    for (int k = 0; k < n; k += 8) {
        const float32x4x2_t a = { { vld1q_f32(s + MTL_UP_OUT_L + k), vld1q_f32(s + MTL_UP_OUT_R + k) } }, b = { { vld1q_f32(s + MTL_UP_OUT_L + k + 4), vld1q_f32(s + MTL_UP_OUT_R + k + 4) } };
        vst2q_f32(&out[k][0], a); vst2q_f32(&out[k + 4][0], b);
    }
    return 1;
}

/* ---- 3. what is above 2.7 kHz: the song, as late as the filters are, less what is below ---- */
int mtl_hi(void *self, int m, const mtl_pair *in, int fresh, mtl_pair *song, int *count)
{
    float *s = self; int *w = self;
    const int n = m * 8, skip = w[MTL_HI_SKIP], wait = w[MTL_HI_WAIT]; int put = w[MTL_HI_PUT], get = w[MTL_HI_GET];
    if (m < 0 || m > MTL_MOST / 8 || !up_knows(self, n) || fresh < 0 || fresh > MTL_HI_RING || (unsigned)skip > MTL_MOST || wait < 0 || wait > MTL_HI_RING
        || (unsigned)put >= MTL_HI_RING || (unsigned)get >= MTL_HI_RING) return 0;
    for (int k = 0; k < fresh; ) {
        int run = MTL_HI_RING - put; if (run > fresh - k) run = fresh - k;
        float *l = s + MTL_HI_L + put, *r = s + MTL_HI_R + put; int i = 0;
        for (; i + 4 <= run; i += 4) { const float32x4x2_t v = vld2q_f32(&song[k + i][0]); vst1q_f32(l + i, v.val[0]); vst1q_f32(r + i, v.val[1]); }
        for (; i < run; i++) { l[i] = song[k + i][0]; r[i] = song[k + i][1]; }
        k += run; put += run; if (put == MTL_HI_RING) put = 0;
    }
    w[MTL_HI_PUT] = put;
    up(s, m, in);
    const int late = n < wait ? n : wait; get += late; if (get >= MTL_HI_RING) get -= MTL_HI_RING;
    w[MTL_HI_WAIT] = wait - late;
    const int give = n - skip;
    if (give <= 0) { w[MTL_HI_GET] = get; w[MTL_HI_SKIP] = -give; *count = 0; return 1; }
    for (int k = 0; k < give; ) {
        int run = MTL_HI_RING - get; if (run > give - k) run = give - k;
        const float *l = s + MTL_HI_L + get, *r = s + MTL_HI_R + get, *a = s + MTL_UP_OUT_L + skip + k, *b = s + MTL_UP_OUT_R + skip + k; int i = 0;
        for (; i + 4 <= run; i += 4) { const float32x4x2_t v = { { vsubq_f32(vld1q_f32(l + i), vld1q_f32(a + i)), vsubq_f32(vld1q_f32(r + i), vld1q_f32(b + i)) } }; vst2q_f32(&song[k + i][0], v); }
        for (; i < run; i++) { song[k + i][0] = l[i] - a[i]; song[k + i][1] = r[i] - b[i]; }
        k += run; get += run; if (get == MTL_HI_RING) get = 0;
    }
    w[MTL_HI_GET] = get; w[MTL_HI_SKIP] = 0; *count = give;
    return 1;
}

/* ---- 4. the transform, 256 points: 120 swaps, then 8 rounds of 128 turns ---- */
enum { Q = MTL_FFT / 4 };
static float g_sin[MTL_FFT] __attribute__((aligned(16))), g_cos[MTL_FFT] __attribute__((aligned(16)));      /* round with `half` turns: from [half] on */
static uint8_t g_swap[MTL_FFT][2]; static int g_swaps;
int mtl_fft_table(const float *table, const int *rev)
{
    int n = 0;
    for (int i = 0; i < MTL_FFT; i++) {
        if (rev[i] < 0 || rev[i] >= MTL_FFT) return -1;
        if (rev[i] > i) { g_swap[n][0] = (uint8_t)i; g_swap[n++][1] = (uint8_t)rev[i]; }
    }
    for (int half = 1; half < MTL_FFT; half *= 2) for (int j = 0; j < half; j++) { const int k = j * (MTL_FFT / 2 / half); g_sin[half + j] = table[k]; g_cos[half + j] = table[k + Q]; }
    g_swaps = n;
    return 0;
}
#define TURN(ra, ia, rb, ib, si, co) do { \
        const float32x4_t tr_ = MLA(vmulq_f32(rb, co), ib, si), ti_ = MLS(vmulq_f32(ib, co), rb, si); \
        rb = vsubq_f32(ra, tr_); ra = vaddq_f32(ra, tr_); ib = vsubq_f32(ia, ti_); ia = vaddq_f32(ia, ti_); } while (0)
INLINE void transform(float *re, float *im, int back)             /* back: the sines the other way */
{
    for (int i = 0; i < g_swaps; i++) {
        const int a = g_swap[i][0], b = g_swap[i][1]; uint32_t x, y;                                 /* moved as they are, not as numbers */
        memcpy(&x, re + a, 4); memcpy(&y, re + b, 4); memcpy(re + a, &y, 4); memcpy(re + b, &x, 4);
        memcpy(&x, im + a, 4); memcpy(&y, im + b, 4); memcpy(im + a, &y, 4); memcpy(im + b, &x, 4);
    }
    const uint32x4_t turn = vdupq_n_u32(back ? 0x80000000u : 0);
#define SIN(v) vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(v), turn))
    const float32x4_t s1 = SIN(vdupq_n_f32(g_sin[1])), c1 = vdupq_n_f32(g_cos[1]);
    const float32x4_t s2 = SIN(vcombine_f32(vld1_f32(g_sin + 2), vld1_f32(g_sin + 2))), c2 = vcombine_f32(vld1_f32(g_cos + 2), vld1_f32(g_cos + 2));
    for (int k = 0; k < MTL_FFT; k += 8) {                        /* rounds 1 and 2: neighbours, then two and two */
        float32x4x2_t r = vuzpq_f32(vld1q_f32(re + k), vld1q_f32(re + k + 4)), i = vuzpq_f32(vld1q_f32(im + k), vld1q_f32(im + k + 4));
        TURN(r.val[0], i.val[0], r.val[1], i.val[1], s1, c1);
        r = vzipq_f32(r.val[0], r.val[1]); i = vzipq_f32(i.val[0], i.val[1]);
        float32x4_t ra = vcombine_f32(vget_low_f32(r.val[0]), vget_low_f32(r.val[1])), rb = vcombine_f32(vget_high_f32(r.val[0]), vget_high_f32(r.val[1]));
        float32x4_t ia = vcombine_f32(vget_low_f32(i.val[0]), vget_low_f32(i.val[1])), ib = vcombine_f32(vget_high_f32(i.val[0]), vget_high_f32(i.val[1]));
        TURN(ra, ia, rb, ib, s2, c2);
        vst1q_f32(re + k, vcombine_f32(vget_low_f32(ra), vget_low_f32(rb))); vst1q_f32(re + k + 4, vcombine_f32(vget_high_f32(ra), vget_high_f32(rb)));
        vst1q_f32(im + k, vcombine_f32(vget_low_f32(ia), vget_low_f32(ib))); vst1q_f32(im + k + 4, vcombine_f32(vget_high_f32(ia), vget_high_f32(ib)));
    }
    for (int half = 4; half < MTL_FFT; half *= 2) for (int k = 0; k < MTL_FFT; k += 2 * half) {
        float *a = re + k, *b = im + k, *c = a + half, *d = b + half; const float *si = g_sin + half, *co = g_cos + half;
        for (int j = 0; j < half; j += 4) {
            float32x4_t ra = vld1q_f32(a + j), ia = vld1q_f32(b + j), rb = vld1q_f32(c + j), ib = vld1q_f32(d + j); const float32x4_t s = SIN(vld1q_f32(si + j)), o = vld1q_f32(co + j);
            TURN(ra, ia, rb, ib, s, o);
            vst1q_f32(a + j, ra); vst1q_f32(b + j, ia); vst1q_f32(c + j, rb); vst1q_f32(d + j, ib);
        }
    }
#undef SIN
}
int mtl_fft(void *self, int n, float *re, float *im)              /* only the way back: the player divides after the other one, which this engine does not use */
{
    if (n != -MTL_FFT || *(int *)self != MTL_FFT || !g_swaps) return 0;
    transform(re, im, 1);
    return 1;
}
INLINE float32x4_t turned(float32x4_t v) { v = vrev64q_f32(v); return vcombine_f32(vget_high_f32(v), vget_low_f32(v)); }
int mtl_fft_lr(void *self, float *re, float *im_l, float *im, float *im_r)      /* two real sounds in one transform, then taken apart: left = re, im_l; right = im, im_r */
{
    if (*(int *)self != MTL_FFT || !g_swaps) return 0;
    transform(re, im, 0);
    const float one = 1.f / MTL_FFT; enum { H = MTL_FFT / 2 };
    re[0] *= one; im[0] *= one; re[H] *= one; im[H] *= one; im_l[0] = im_r[0] = im_l[H] = im_r[H] = 0;
    const float32x4_t half = vdupq_n_f32(.5f / MTL_FFT);          /* powers of two: once by both is the same as one after the other */
    int k = 1;
    for (; k + 4 <= H; k += 4) {
        const float32x4_t a = vld1q_f32(re + k), b = turned(vld1q_f32(re + MTL_FFT - 3 - k)), c = vld1q_f32(im + k), d = turned(vld1q_f32(im + MTL_FFT - 3 - k));
        const float32x4_t p = vmulq_f32(vaddq_f32(a, b), half), q = vmulq_f32(vsubq_f32(c, d), half), u = vmulq_f32(vaddq_f32(c, d), half), v = vmulq_f32(vsubq_f32(b, a), half);
        vst1q_f32(re + k, p); vst1q_f32(re + MTL_FFT - 3 - k, turned(p)); vst1q_f32(im + k, u); vst1q_f32(im + MTL_FFT - 3 - k, turned(u));
        vst1q_f32(im_l + k, q); vst1q_f32(im_l + MTL_FFT - 3 - k, vnegq_f32(turned(q))); vst1q_f32(im_r + k, v); vst1q_f32(im_r + MTL_FFT - 3 - k, vnegq_f32(turned(v)));
    }
    for (; k < H; k++) {
        const float a = re[k], b = re[MTL_FFT - k], c = im[k], d = im[MTL_FFT - k], g = .5f / MTL_FFT;
        re[k] = re[MTL_FFT - k] = (a + b) * g; im[k] = im[MTL_FFT - k] = (c + d) * g;
        im_l[k] = (c - d) * g; im_l[MTL_FFT - k] = -im_l[k]; im_r[k] = (b - a) * g; im_r[MTL_FFT - k] = -im_r[k];
    }
    return 1;
}
#else                                            /* Studio, and a computer without NEON: nothing is known here, mtlight.c stays off */
int mtl_ds(void *self, int n, const mtl_pair *in, unsigned long *count, mtl_pair *out) { (void)self; (void)n; (void)in; (void)count; (void)out; return 0; }
int mtl_hi(void *self, int m, const mtl_pair *in, int fresh, mtl_pair *song, int *count) { (void)self; (void)m; (void)in; (void)fresh; (void)song; (void)count; return 0; }
int mtl_os(void *self, int n, mtl_pair *out) { (void)self; (void)n; (void)out; return 0; }
int mtl_fft_lr(void *self, float *re, float *im_l, float *im, float *im_r) { (void)self; (void)re; (void)im_l; (void)im; (void)im_r; return 0; }
int mtl_fft(void *self, int n, float *re, float *im) { (void)self; (void)n; (void)re; (void)im; return 0; }
int mtl_fft_table(const float *table, const int *rev) { (void)table; (void)rev; return -1; }
#endif
