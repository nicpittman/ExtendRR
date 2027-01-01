/* xd_join.c -- ExtendRR, extra decks: a channel of their own in the master. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MasterOutChannel::update adds up the finished sound of its channels. Just before that our block is added to the sound of its
 * first channel, and right after it that channel has its own sound back. So Beat FX on MASTER, talkover, the MASTER knob, booth
 * and recording treat an extra deck as they treat a deck, and nobody else ever sees our block in deck 1's channel. While its
 * fader is at zero not one word is written: the master is the player's, bit for bit.
 *
 * As loud as a deck: x STRIP_GAIN, what TRIM in the middle and an open fader make of a song. There is no limiter after the sum
 * in the player. What the outputs hold is 1, in the recording (before the MASTER knob) and behind that knob. Two loud decks can
 * go over it by themselves; that stays theirs. What does not fit any more is taken from the extra deck alone: it is turned down,
 * at most to a quarter, and the last bit is cut off its own samples. With all TRIMs in the middle and the MASTER knob not over
 * x 1.3 (a good way past its middle) three decks always fit, and nothing is taken.
 *
 * The audio thread: no lock, no memory, no log. No hook of its own, the engine's in the master's update calls this.
 */
#include "xd_int.h"
#include <arm_neon.h>

static float g_air[XD_MAX], g_fit[XD_MAX] = { 1.f, 1.f };    /* each one's fader and its reduction as they are now */
static volatile int g_heard;                     /* one bit for each that is not at zero yet */
int xd_join_heard(void) { return __atomic_load_n(&g_heard, __ATOMIC_ACQUIRE); }

static float word_f(uint32_t p, uint32_t at) { union { uint32_t u; float f; } v = { U32(p, at) }; return v.f; }
static float top_of(uint32_t master)             /* the largest sum that is still whole at every output */
{
    uint32_t knob = U32(master, MO_KNOB); float most = 1.f;
    if (!knob) return 1.f;
    for (uint32_t at = 0; at < 8; at += 4) { float a = word_f(knob, KNOB_TO + at), b = word_f(knob, KNOB_NOW + at); if (a > most) most = a; if (b > most) most = b; }
    return most < 100.f ? 1.f / most : 1.f;
}
/* So much of c fits on top of d: 1 = all of it. Samples where d alone is over the top do not count, they are lost anyway */
static float fits(const xd_f2 *c, const xd_f2 *d, float top)
{
    float32x4_t need = vdupq_n_f32(1.f), t = vdupq_n_f32(top), least = vdupq_n_f32(top * 0.02f); const uint32x4_t sign = vdupq_n_u32(0x80000000u);
    for (int i = 0; i < XD_BLOCK; i += 2) {
        float32x4_t x = vld1q_f32(&c[i].l), y = vld1q_f32(&d[i].l), a = vabsq_f32(x);
        float32x4_t along = vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(y), vandq_u32(vreinterpretq_u32_f32(x), sign)));       /* d as seen from c: above 0 = the same way */
        float32x4_t room = vsubq_f32(t, along); uint32x4_t over = vcleq_f32(room, vdupq_n_f32(0));
        room = vmaxq_f32(room, least);
        float32x4_t r = vrecpeq_f32(room); r = vmulq_f32(r, vrecpsq_f32(room, r)); r = vmulq_f32(r, vrecpsq_f32(room, r));
        need = vmaxq_f32(need, vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(a, r)), over)));
    }
    float32x2_t p = vpmax_f32(vget_low_f32(need), vget_high_f32(need)); float n = vget_lane_f32(vpmax_f32(p, p), 0);
    return n > 4.f ? 0.25f : 1.f / n;
}
static void add(xd_f2 *to, const xd_f2 *c, const xd_f2 *d, float top)          /* d: all that is there already */
{
    float32x4_t t = vdupq_n_f32(top), z = vdupq_n_f32(0);
    for (int i = 0; i < XD_BLOCK; i += 2) {
        float32x4_t y = vld1q_f32(&d[i].l), hi = vmaxq_f32(vsubq_f32(t, y), z), lo = vminq_f32(vsubq_f32(vnegq_f32(t), y), z);
        vst1q_f32(&to[i].l, vaddq_f32(vld1q_f32(&to[i].l), vminq_f32(vmaxq_f32(vld1q_f32(&c[i].l), lo), hi)));
    }
}
/* Before the master's update. 1 = something was added: `own` is what deck 1's channel had, for xd_join_back */
int xd_join(void *self, xd_f2 *own)
{
    uint32_t master = (uint32_t)(uintptr_t)self, list, ch[2]; xd_f2 *to[2] = { NULL, NULL }, sum[XD_BLOCK], c[XD_BLOCK]; float top = 1.f; int some = 0;
    for (int x = 0; x < XD_MAX; x++) {
        struct xd_deck *k = &xd_deck[x]; float want = k->where & XD_MIX ? k->fader : 0.f, was = g_air[x], now = was + (want - was) * 0.125f;
        if (want == 0.f && was == 0.f) continue;
        if (now - want < 1e-4f && now - want > -1e-4f) now = want;
        if (!some) {
            if (!(list = U32(master, MO_CHANNELS))) return 0;
            for (int d = 0; d < 2; d++) {
                ch[d] = U32(list, sizeof(uint32_t) * (unsigned)d);
                if (!ch[d] || U32(ch[d], 0) != MIXCH_VPTR || U32(ch[d], IC_NUMBER) != (uint32_t)d || !(to[d] = (xd_f2 *)(uintptr_t)U32(ch[d], IC_SOUND))) return 0;
            }
            xd_round();
            memcpy(own, to[0], sizeof c);
            for (int i = 0; i < XD_BLOCK; i += 2) vst1q_f32(&sum[i].l, vaddq_f32(vld1q_f32(&to[0][i].l), vld1q_f32(&to[1][i].l)));
            top = top_of(master); some = 1;
        } else for (int i = 0; i < XD_BLOCK; i += 2) vst1q_f32(&sum[i].l, vaddq_f32(vld1q_f32(&sum[i].l), vld1q_f32(&c[i].l)));          /* the second one comes on top of the first */
        memcpy(c, k->now, sizeof c);
        float g = was * STRIP_GAIN; xd_gain_run(&g, now * STRIP_GAIN, c);
        float fit = fits(c, sum, top), to_fit = fit < g_fit[x] ? fit : g_fit[x] + (1.f - g_fit[x]) * (1.f / 256.f);        /* down at once, up again in half a second */
        if (to_fit > 0.9999f) to_fit = 1.f;
        xd_gain_run(&g_fit[x], to_fit, c);
        int s = (int)(to_fit * 1000.f); if (s < k->squeezed) k->squeezed = s;
        add(to[0], c, sum, top);
        g_air[x] = now;
        if (now != 0.f) __atomic_fetch_or(&g_heard, 1 << x, __ATOMIC_SEQ_CST); else { __atomic_fetch_and(&g_heard, ~(1 << x), __ATOMIC_SEQ_CST); g_fit[x] = 1.f; }
    }
    return some;
}
void xd_join_back(void *self, const xd_f2 *own)
{
    uint32_t to = U32(U32(U32((uint32_t)(uintptr_t)self, MO_CHANNELS), 0), IC_SOUND);
    memcpy((void *)(uintptr_t)to, own, XD_BLOCK * sizeof *own);
}
