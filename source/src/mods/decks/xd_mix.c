/* xd_mix.c -- ExtendRR, extra decks: EQ and volume of one block. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * This runs in the audio thread: no lock, no memory, no log. Both sides at once in NEON. Three filters after each
 * other (R. Bristow-Johnson's audio EQ cookbook): a shelf below 180 Hz, a bell at 1 kHz, a shelf above 4 kHz. A band
 * at 1 is left out, so with the EQ in the middle the sound is the song's own numbers times the volume. The player's
 * curve is another one (unconfirmed, not measured band by band yet); it has to be met before a deck is handed over with
 * the EQ turned.
 * Those filters leave some of the song however far they are turned down (-40 dB, and less between two of them). With the
 * player's EQ curve on ISOLATOR its knobs cut to silence, so then it is three bands here too, split where the player's
 * are (measured, mixer/eq_page.c): 24 dB per octave at 284 Hz and 4.65 kHz. In the middle it is out of the way as well.
 */
#include "xd_int.h"
#include <arm_neon.h>

/* ---- the filters, on the caller's thread ---- */
static const float COS[3] = { 0.999671168f, 0.989867473f, 0.841953084f }, SIN[3] = { 0.025642843f, 0.141994318f, 0.539550743f };      /* of 180, 1000, 4000 Hz */
static float root(float v) { float32x2_t e = vrsqrte_f32(vdup_n_f32(v)), x = vdup_n_f32(v); for (int i = 0; i < 3; i++) e = vmul_f32(e, vrsqrts_f32(vmul_f32(x, e), e)); return v * vget_lane_f32(e, 0); }
void xd_eq_set(struct xd_eq *e, const float gain[3])
{
    __atomic_store_n(&e->set, e->set | 1, __ATOMIC_SEQ_CST);
    for (int b = 0; b < 3; b++) {
        float by = gain[b] - 1.f; __atomic_store(&e->by[b], &by, __ATOMIC_RELAXED);
        volatile float *c = e->want[b]; float g = gain[b] < 0.01f ? 0.01f : gain[b], A = root(g), cw = COS[b], sw = SIN[b], n0, n1, n2, d0, d1, d2;
        if (g == 1.f) { c[0] = 1; c[1] = c[2] = c[3] = c[4] = 0; continue; }
        if (b == 1) {                                        /* bell, Q 0.7 */
            float al = sw / 1.4f;
            n0 = 1 + al * A; n1 = -2 * cw; n2 = 1 - al * A; d0 = 1 + al / A; d1 = -2 * cw; d2 = 1 - al / A;
        } else {                                             /* shelf, slope 1; the high one is the low one mirrored */
            float s = b ? -1.f : 1.f, q = 2 * root(A) * sw * 0.70710678f, p = A + 1, m = A - 1;
            n0 = A * (p - s * m * cw + q); n1 = s * 2 * A * (m - s * p * cw); n2 = A * (p - s * m * cw - q);
            d0 = p + s * m * cw + q; d1 = -s * 2 * (m + s * p * cw); d2 = p + s * m * cw - q;
        }
        c[0] = n0 / d0; c[1] = n1 / d0; c[2] = n2 / d0; c[3] = d1 / d0; c[4] = d2 / d0;
    }
    __atomic_store_n(&e->set, e->set + 1, __ATOMIC_SEQ_CST);
}

/* ---- the audio thread ---- */
static void filters(struct xd_eq *e, xd_f2 *x)
{
    unsigned set = __atomic_load_n(&e->set, __ATOMIC_SEQ_CST);
    if (set != e->seen && !(set & 1)) {                      /* new ones: taken only if they stayed the same meanwhile */
        float t[3][5];
        for (int i = 0; i < 15; i++) t[i / 5][i % 5] = e->want[i / 5][i % 5];
        if (__atomic_load_n(&e->set, __ATOMIC_SEQ_CST) == set) { memcpy(e->to, t, sizeof t); e->seen = set; }
    }
    for (int b = 0; e->seen && b < 3; b++) {
        const float *w = e->to[b]; float *c = e->c[b], away = 0;
        int flat = w[0] == 1.f && w[1] == 0 && w[3] == 0;
        if (!e->on[b]) { if (flat) continue; c[0] = 1; c[1] = c[2] = c[3] = c[4] = 0; memset(e->z[b], 0, sizeof e->z[b]); e->on[b] = 1; }
        for (int i = 0; i < 5; i++) {                        /* an eighth of the way in every block: no step is heard */
            float d = w[i] - c[i];
            away += d < 0 ? -d : d; c[i] += d * 0.125f;
        }
        if (away < 1e-5f) { memcpy(c, w, 5 * sizeof *c); if (flat) { e->on[b] = 0; continue; } }
        float32x2_t b0 = vdup_n_f32(c[0]), b1 = vdup_n_f32(c[1]), b2 = vdup_n_f32(c[2]), a1 = vdup_n_f32(c[3]), a2 = vdup_n_f32(c[4]);
        float32x2_t z1 = vld1_f32(e->z[b]), z2 = vld1_f32(e->z[b] + 2);
        for (int i = 0; i < XD_BLOCK; i++) {
            float32x2_t v = vld1_f32(&x[i].l), y = vmla_f32(z1, b0, v);
            z1 = vmls_f32(vmla_f32(z2, b1, v), a1, y); z2 = vmls_f32(vmul_f32(b2, v), a2, y);
            vst1_f32(&x[i].l, y);
        }
        vst1_f32(e->z[b], z1); vst1_f32(e->z[b] + 2, z2);
    }
}
/* the splits: Butterworth sections of 2nd order, two of a kind are one side of a split (Linkwitz-Riley). b0 b1 b2 a1 a2 at 44.1 kHz */
#define LOW_LO  { 0.000397879717f, 0.000795759435f, 0.000397879717f, -1.94279144f, 0.944382955f, { 0 }, { 0 } }
#define HIGH_LO { 0.971793598f, -1.9435872f, 0.971793598f, -1.94279144f, 0.944382955f, { 0 }, { 0 } }
#define LOW_HI  { 0.0737141145f, 0.147428229f, 0.0737141145f, -1.09892873f, 0.393785188f, { 0 }, { 0 } }
#define HIGH_HI { 0.62317848f, -1.24635696f, 0.62317848f, -1.09892873f, 0.393785188f, { 0 }, { 0 } }
#define TURN_HI { 0.393785188f, -1.09892873f, 1.f, -1.09892873f, 0.393785188f, { 0 }, { 0 } }      /* the bass gets the phase that the second split gives the others */
static const xrr_pairbq SPLIT[9] = { LOW_LO, LOW_LO, TURN_HI, HIGH_LO, HIGH_LO, LOW_HI, LOW_HI, HIGH_HI, HIGH_HI };
#define ISO_IN (1.f / 16)                        /* in and out in 16 blocks, 23 ms */
static void isolator(struct xd_eq *e, const float by[3], xd_f2 *x)
{
    xd_f2 v[3][XD_BLOCK]; float g[3], d[3];
    memcpy(v[0], x, sizeof v[0]); memcpy(v[1], x, sizeof v[1]);
    for (int i = 0; i < 3; i++) xrr_pairbq_run(&e->s[i], &v[0][0].l, XD_BLOCK);
    for (int i = 3; i < 5; i++) xrr_pairbq_run(&e->s[i], &v[1][0].l, XD_BLOCK);
    memcpy(v[2], v[1], sizeof v[2]);
    for (int i = 5; i < 7; i++) xrr_pairbq_run(&e->s[i], &v[1][0].l, XD_BLOCK);
    for (int i = 7; i < 9; i++) xrr_pairbq_run(&e->s[i], &v[2][0].l, XD_BLOCK);
    for (int b = 0; b < 3; b++) { g[b] = 1.f + e->now[b]; d[b] = (by[b] - e->now[b]) / XD_BLOCK; e->now[b] = by[b]; }
    for (int i = 0; i < XD_BLOCK; i++) {
        float32x2_t y = vmul_n_f32(vld1_f32(&v[0][i].l), g[0] + d[0] * (float)i);
        y = vmla_n_f32(y, vld1_f32(&v[1][i].l), g[1] + d[1] * (float)i);
        vst1_f32(&x[i].l, vmla_n_f32(y, vld1_f32(&v[2][i].l), g[2] + d[2] * (float)i));
    }
}
void xd_eq_run(struct xd_eq *e, xd_f2 *x)
{
    float by[3], from = e->mix, to;
    for (int b = 0; b < 3; b++) __atomic_load(&e->by[b], &by[b], __ATOMIC_RELAXED);
    const int want = __atomic_load_n(&e->iso, __ATOMIC_RELAXED) && (by[0] != 0 || by[1] != 0 || by[2] != 0);
    if (!want && from == 0) { filters(e, x); return; }
    if (from == 0) { memcpy(e->s, SPLIT, sizeof e->s); memcpy(e->now, by, sizeof by); }
    to = want ? from + ISO_IN : from - ISO_IN; to = to > 1 ? 1 : to < 0 ? 0 : to;
    e->mix = to;
    if (from == 1 && to == 1) { isolator(e, by, x); e->on[0] = e->on[1] = e->on[2] = 0; return; }      /* the filters begin anew when they are wanted again */
    xd_f2 y[XD_BLOCK]; memcpy(y, x, sizeof y);
    isolator(e, by, y);
    if (!want || e->on[0] || e->on[1] || e->on[2]) filters(e, x);          /* from the middle it goes straight to the three bands */
    for (int i = 0; i < XD_BLOCK; i++) {
        float m = from + (to - from) * (float)i / XD_BLOCK;
        float32x2_t a = vld1_f32(&x[i].l); vst1_f32(&x[i].l, vmla_n_f32(a, vsub_f32(vld1_f32(&y[i].l), a), m));
    }
}
void xd_gain_run(float *now, float want, xd_f2 *x)
{
    float from = *now, step = (want - from) / XD_BLOCK;
    if (from == 1.f && want == 1.f) return;
    float32x4_t g = { from, from, from + step, from + step }, s = vdupq_n_f32(2 * step);
    for (int i = 0; i < XD_BLOCK; i += 2) { vst1q_f32(&x[i].l, vmulq_f32(vld1q_f32(&x[i].l), g)); g = vaddq_f32(g, s); }
    *now = want;
}
void xd_bound(xd_f2 *x)
{
    const float32x4_t top = vdupq_n_f32(2.f), low = vdupq_n_f32(-2.f);
    for (int i = 0; i < XD_BLOCK; i += 2) vst1q_f32(&x[i].l, vminq_f32(vmaxq_f32(vld1q_f32(&x[i].l), low), top));
}
float xd_peak(const xd_f2 *x)
{
    float32x4_t m = vdupq_n_f32(0);
    for (int i = 0; i < XD_BLOCK; i += 2) m = vmaxq_f32(m, vabsq_f32(vld1q_f32(&x[i].l)));
    float32x2_t p = vpmax_f32(vget_low_f32(m), vget_high_f32(m));
    return vget_lane_f32(vpmax_f32(p, p), 0);
}
