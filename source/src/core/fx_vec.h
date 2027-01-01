/* fx_vec.h -- ExtendRR: four (or two) numbers at once, for the inner loops of the FX page's effects.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the player this is the processor's NEON unit; elsewhere (tests, the listening room), and with
 * FX_PLAIN, the compiler does the same sums in the same order. GCC does not use NEON for floats by
 * itself, because NEON rounds numbers below 1e-38 to 0. For sound that is welcome.
 */
#ifndef XRR_FX_VEC_H
#define XRR_FX_VEC_H
#include <string.h>

#if defined(__ARM_NEON__) && !defined(FX_PLAIN)
#include <arm_neon.h>
typedef float32x4_t fx_v4;
typedef float32x2_t fx_v2;
static inline fx_v4 v4_get(const float *p) { return vld1q_f32(p); }
static inline void  v4_put(float *p, fx_v4 a) { vst1q_f32(p, a); }
static inline fx_v4 v4_all(float x) { return vdupq_n_f32(x); }
static inline fx_v4 v4_add(fx_v4 a, fx_v4 b) { return vaddq_f32(a, b); }
static inline fx_v4 v4_sub(fx_v4 a, fx_v4 b) { return vsubq_f32(a, b); }
static inline fx_v4 v4_mul(fx_v4 a, fx_v4 b) { return vmulq_f32(a, b); }
static inline fx_v4 v4_mla(fx_v4 a, fx_v4 b, fx_v4 c) { return vmlaq_f32(a, b, c); }           /* a + b c */
static inline fx_v4 v4_mls(fx_v4 a, fx_v4 b, fx_v4 c) { return vmlsq_f32(a, b, c); }           /* a - b c */
static inline fx_v4 v4_abs(fx_v4 a) { return vabsq_f32(a); }
static inline fx_v4 v4_max(fx_v4 a, fx_v4 b) { return vmaxq_f32(a, b); }
static inline float v4_sum(fx_v4 a) { float32x2_t b = vadd_f32(vget_low_f32(a), vget_high_f32(a)); return vget_lane_f32(vpadd_f32(b, b), 0); }
static inline float v4_top(fx_v4 a) { float32x2_t b = vmax_f32(vget_low_f32(a), vget_high_f32(a)); return vget_lane_f32(vpmax_f32(b, b), 0); }
static inline fx_v4 v4_from(const float *a, const float *b, const float *c, const float *d)
{
    return vld1q_lane_f32(d, vld1q_lane_f32(c, vld1q_lane_f32(b, vld1q_dup_f32(a), 1), 2), 3);
}
static inline void v4_to(fx_v4 v, float *a, float *b, float *c, float *d)
{
    vst1q_lane_f32(a, v, 0); vst1q_lane_f32(b, v, 1); vst1q_lane_f32(c, v, 2); vst1q_lane_f32(d, v, 3);
}
static inline void  v4_turn(fx_v4 *a, fx_v4 *b, fx_v4 *c, fx_v4 *d)       /* rows become columns */
{
    float32x4x2_t p = vtrnq_f32(*a, *b), q = vtrnq_f32(*c, *d);
    *a = vcombine_f32(vget_low_f32(p.val[0]), vget_low_f32(q.val[0]));   *b = vcombine_f32(vget_low_f32(p.val[1]), vget_low_f32(q.val[1]));
    *c = vcombine_f32(vget_high_f32(p.val[0]), vget_high_f32(q.val[0])); *d = vcombine_f32(vget_high_f32(p.val[1]), vget_high_f32(q.val[1]));
}
static inline void  v4_split(const float *lr, fx_v4 *l, fx_v4 *r) { float32x4x2_t v = vld2q_f32(lr); *l = v.val[0]; *r = v.val[1]; }     /* four stereo frames */
static inline void  v4_join(float *lr, fx_v4 l, fx_v4 r) { float32x4x2_t v = { { l, r } }; vst2q_f32(lr, v); }
static inline fx_v2 v2_get(const float *p) { return vld1_f32(p); }
static inline void  v2_put(float *p, fx_v2 a) { vst1_f32(p, a); }
static inline fx_v2 v2_sub(fx_v2 a, fx_v2 b) { return vsub_f32(a, b); }
static inline fx_v2 v2_pair(fx_v2 a, fx_v2 b) { return vpadd_f32(a, b); }                       /* the sum of a, the sum of b */
static inline fx_v2 v2_from(const float *a, const float *b) { return vld1_lane_f32(b, vld1_dup_f32(a), 1); }
static inline void  v2_to(fx_v2 v, float *a, float *b) { vst1_lane_f32(a, v, 0); vst1_lane_f32(b, v, 1); }
static inline fx_v2 v2_all(float x) { return vdup_n_f32(x); }
static inline fx_v2 v2_add(fx_v2 a, fx_v2 b) { return vadd_f32(a, b); }
static inline fx_v2 v2_mul(fx_v2 a, fx_v2 b) { return vmul_f32(a, b); }
static inline fx_v2 v2_mla(fx_v2 a, fx_v2 b, fx_v2 c) { return vmla_f32(a, b, c); }
static inline fx_v2 v2_mls(fx_v2 a, fx_v2 b, fx_v2 c) { return vmls_f32(a, b, c); }
#define V4_MLA_AT(a, b, c, i) vmlaq_lane_f32(a, b, c, i)                 /* a + b times one of the two numbers in c */
#define V2_AT(c, i) ((i) < 2 ? vget_low_f32(c) : vget_high_f32(c))       /* the same with one of the four numbers in c: i = 0 .. 3, a constant */
#define V2_MUL_AT(b, c, i)    vmul_lane_f32(b, V2_AT(c, i), (i) & 1)
#define V2_MLA_AT(a, b, c, i) vmla_lane_f32(a, b, V2_AT(c, i), (i) & 1)
#define V2_MLS_AT(a, b, c, i) vmls_lane_f32(a, b, V2_AT(c, i), (i) & 1)
#else
typedef float fx_v4 __attribute__((vector_size(16)));
typedef float fx_v2 __attribute__((vector_size(8)));
static inline fx_v4 v4_get(const float *p) { fx_v4 v; memcpy(&v, p, 16); return v; }
static inline void  v4_put(float *p, fx_v4 a) { memcpy(p, &a, 16); }
static inline fx_v4 v4_all(float x) { return (fx_v4){ x, x, x, x }; }
static inline fx_v4 v4_add(fx_v4 a, fx_v4 b) { return a + b; }
static inline fx_v4 v4_sub(fx_v4 a, fx_v4 b) { return a - b; }
static inline fx_v4 v4_mul(fx_v4 a, fx_v4 b) { return a * b; }
static inline fx_v4 v4_mla(fx_v4 a, fx_v4 b, fx_v4 c) { return a + b * c; }
static inline fx_v4 v4_mls(fx_v4 a, fx_v4 b, fx_v4 c) { return a - b * c; }
static inline fx_v4 v4_max(fx_v4 a, fx_v4 b) { for (int i = 0; i < 4; i++) if (b[i] > a[i]) a[i] = b[i]; return a; }
static inline fx_v4 v4_abs(fx_v4 a) { return v4_max(a, -a); }
static inline float v4_sum(fx_v4 a) { return (a[0] + a[2]) + (a[1] + a[3]); }
static inline float v4_top(fx_v4 a) { float m = a[0]; for (int i = 1; i < 4; i++) if (a[i] > m) m = a[i]; return m; }
static inline fx_v4 v4_from(const float *a, const float *b, const float *c, const float *d) { return (fx_v4){ *a, *b, *c, *d }; }
static inline void  v4_to(fx_v4 v, float *a, float *b, float *c, float *d) { *a = v[0]; *b = v[1]; *c = v[2]; *d = v[3]; }
static inline void  v4_turn(fx_v4 *a, fx_v4 *b, fx_v4 *c, fx_v4 *d)
{
    fx_v4 p = *a, q = *b, r = *c, s = *d;
    *a = (fx_v4){ p[0], q[0], r[0], s[0] }; *b = (fx_v4){ p[1], q[1], r[1], s[1] }; *c = (fx_v4){ p[2], q[2], r[2], s[2] }; *d = (fx_v4){ p[3], q[3], r[3], s[3] };
}
static inline void  v4_split(const float *p, fx_v4 *l, fx_v4 *r) { *l = (fx_v4){ p[0], p[2], p[4], p[6] }; *r = (fx_v4){ p[1], p[3], p[5], p[7] }; }
static inline void  v4_join(float *p, fx_v4 l, fx_v4 r) { for (int i = 0; i < 4; i++) { p[2 * i] = l[i]; p[2 * i + 1] = r[i]; } }
static inline fx_v2 v2_get(const float *p) { return (fx_v2){ p[0], p[1] }; }
static inline void  v2_put(float *p, fx_v2 a) { p[0] = a[0]; p[1] = a[1]; }
static inline fx_v2 v2_sub(fx_v2 a, fx_v2 b) { return a - b; }
static inline fx_v2 v2_pair(fx_v2 a, fx_v2 b) { return (fx_v2){ a[0] + a[1], b[0] + b[1] }; }
static inline fx_v2 v2_from(const float *a, const float *b) { return (fx_v2){ *a, *b }; }
static inline void  v2_to(fx_v2 v, float *a, float *b) { *a = v[0]; *b = v[1]; }
static inline fx_v2 v2_all(float x) { return (fx_v2){ x, x }; }
static inline fx_v2 v2_add(fx_v2 a, fx_v2 b) { return a + b; }
static inline fx_v2 v2_mul(fx_v2 a, fx_v2 b) { return a * b; }
static inline fx_v2 v2_mla(fx_v2 a, fx_v2 b, fx_v2 c) { return a + b * c; }
static inline fx_v2 v2_mls(fx_v2 a, fx_v2 b, fx_v2 c) { return a - b * c; }
#define V4_MLA_AT(a, b, c, i) v4_mla(a, b, v4_all((c)[i]))
#define V2_MUL_AT(b, c, i)    v2_mul(b, v2_all((c)[i]))
#define V2_MLA_AT(a, b, c, i) v2_mla(a, b, v2_all((c)[i]))
#define V2_MLS_AT(a, b, c, i) v2_mls(a, b, v2_all((c)[i]))
#endif
#endif
