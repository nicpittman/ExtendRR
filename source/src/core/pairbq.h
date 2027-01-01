/* pairbq.h -- ExtendRR core: a 2nd-order filter section that runs left and right as one pair (NEON), a block at a time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The same arithmetic, in the same order, as cfx_bq_l / cfx_bq_r (cfx_dsp.h), which take one sample of one side at a time and
 * look for denormals at each: about 9 instructions a frame here, 50 there. NEON has no denormals; a value that is no number
 * is out again at the end of the block. Audio thread safe.
 */
#ifndef XRR_PAIRBQ_H
#define XRR_PAIRBQ_H
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

/* What this and cfx_dsp.h share */
static inline float cfx_den(float x)          /* NaN/Inf/denormal -> 0 */
{
    if (!(x < 1e30f && x > -1e30f)) return 0.0f;
    if (x < 1e-20f && x > -1e-20f) return 0.0f;
    return x;
}
/* One section with its coefficients, stereo state. cfx_dsp.h sets them (cfx_bq_set) and runs it a sample at a time */
typedef struct { float b0, b1, b2, a1, a2, z1l, z2l, z1r, z2r; } cfx_bq;
typedef struct { float b0, b1, b2, a1, a2, z1[2], z2[2]; } xrr_pairbq;

static inline void xrr_pairbq_clear(xrr_pairbq *s) { s->z1[0] = s->z1[1] = s->z2[0] = s->z2[1] = 0.0f; }
static inline void xrr_pairbq_from(xrr_pairbq *s, const cfx_bq *b)
{
    s->b0 = b->b0; s->b1 = b->b1; s->b2 = b->b2; s->a1 = b->a1; s->a2 = b->a2;
    xrr_pairbq_clear(s);
}
/* n frames, L R L R, in place */
static inline void xrr_pairbq_run(xrr_pairbq *s, float *v, int n)
{
#if defined(__ARM_NEON)
    float32x2_t b0 = vdup_n_f32(s->b0), b1 = vdup_n_f32(s->b1), b2 = vdup_n_f32(s->b2), a1 = vdup_n_f32(s->a1), a2 = vdup_n_f32(s->a2);
    float32x2_t z1 = vld1_f32(s->z1), z2 = vld1_f32(s->z2);
    for (int i = 0; i < n; i++) {
        float32x2_t x = vld1_f32(v + 2 * i), y = vadd_f32(vmul_f32(b0, x), z1);
        z1 = vadd_f32(vsub_f32(vmul_f32(b1, x), vmul_f32(a1, y)), z2);
        z2 = vsub_f32(vmul_f32(b2, x), vmul_f32(a2, y));
        vst1_f32(v + 2 * i, y);
    }
    vst1_f32(s->z1, z1); vst1_f32(s->z2, z2);
#else
    for (int i = 0; i < n; i++)
        for (int c = 0; c < 2; c++) {
            float x = v[2 * i + c], y = s->b0 * x + s->z1[c];
            s->z1[c] = s->b1 * x - s->a1 * y + s->z2[c];
            s->z2[c] = s->b2 * x - s->a2 * y;
            v[2 * i + c] = y;
        }
#endif
    for (int c = 0; c < 2; c++) { s->z1[c] = cfx_den(s->z1[c]); s->z2[c] = cfx_den(s->z2[c]); }
}
#endif
