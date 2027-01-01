/* xrr_bfx.c -- ExtendRR core: one shared hook on the Beat FX execute.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every Beat FX object's execute(in, out, n) is vtable entry 2. The Beat FX
 * manager calls the current type's object for every audio block, also while
 * Beat FX is OFF (BeatEffectManager::operateBeatEffect 0x6b59c; "out" is the
 * manager's own buffer and holds the full sound the effect makes). Two modules
 * want that call: fxeq (EQ on the effect sound) and beatx (extra Beat FX that
 * replace the current type's sound). The core owns the 8 slots, so they are
 * patched once (stock-checked, all-or-nothing) whichever module asks first:
 *
 *   extra active ? run = beatx's execute, mode = whole sound : run = stock
 *   eq set       ? eq(self, in, out, n, run, mode)           : run(...)
 *
 * d13 hardware: the manager mixes   track = music * G + out   (G = its dry
 * gain, mgr+136, ramping by mgr+120 towards mgr+128; done flag mgr+156).
 * While Beat FX is ON, G = 0 and out is the whole sound. When Beat FX goes
 * OFF on a type with a tail (object +76 set: Echo, Delay, Reverb, Spiral) the
 * manager keeps calling that object for its tail only and G goes to 1 -- so
 * out must then hold the tail alone. Types without a tail are not called
 * while OFF at all. We also hook operateBeatEffect (0x6b59c, once per block
 * of the Beat FX channel) to see the manager, count blocks and give beatx
 * the music even while its object is not called.
 *
 * d22 tail counter: d14 saw "Beat FX tail blocks" rise about 690 a
 * second for 26 min after a Beat FX OFF. Our code never sets the dry gain G;
 * only the manager does. So we count what matters for the volume: blocks the
 * object is still called while G is up (Beat FX OFF), whether its tail flag
 * (+76) is set, and whether G settles at 1.0 (full dry, same volume as
 * before). BFX_TAIL lines: every 10 s while a tail runs (every 60 s after the
 * first minute), one line when it ends.
 *
 * Audio thread: no locks, no allocation, no log.
 */
#include "xrr.h"

static const struct { uint32_t slot, orig; uint8_t mode; } BFX[] = {
    { VT_BE_PITCH + 16, FN_BE_PITCH_EXEC, XRR_BFX_DIFF },   /* BeatEffectPitch   */
    { VT_BE_REVERB + 16, FN_BE_REVERB_EXEC, XRR_BFX_DIFF },   /* BeatEffectReverb  */
    { VT_BE_ROLL + 16, FN_BE_ROLL_EXEC, XRR_BFX_DIFF },   /* BeatEffectRoll    */
    { VT_BE_SPIRAL + 16, FN_BE_SPIRAL_EXEC, XRR_BFX_DIFF },   /* BeatEffectSpiral  */
    { VT_BE_TRANS + 16, FN_BE_TRANS_EXEC, XRR_BFX_FULL },   /* BeatEffectTrans: EQ what you hear (d12) */
    { VT_BE_DELAY + 16, FN_BE_DELAY_EXEC, XRR_BFX_DIFF },   /* BeatEffectDelay   */
    { VT_BE_ECHO + 16, FN_BE_ECHO_EXEC, XRR_BFX_DIFF },   /* BeatEffectEcho    */
    { VT_BE_FLANGER + 16, FN_BE_FLANGER_EXEC, XRR_BFX_DIFF },   /* BeatEffectFlanger */
};
#define NB (int)(sizeof BFX / sizeof BFX[0])
static const char *const BFX_NAME[NB] = { "Pitch", "Reverb", "Roll", "Spiral", "Trans", "Delay", "Echo", "Flanger" };

static volatile int g_t_type;
const char *xrr_beatfx_name(void) { int ty = g_t_type; return ty >= 0 && ty < NB ? BFX_NAME[ty] : "none so far"; }       /* the last one that was still called after OFF */

/* tail counter (audio thread writes, poll thread reads; approximate is fine) */
static volatile uint32_t g_t_calls, g_t_flag, g_t_low, g_off_blocks, g_off_low;
static volatile int32_t g_t_gmin = 2000000;          /* lowest settled G while OFF, in millionths */
static volatile int g_t_type = -1;

typedef void (*fn_op)(void *mgr, float *music, int n, int b);
static fn_op g_op_orig;
static void *volatile g_mgr;
static volatile uint32_t g_blocks;
static void (*volatile g_feed)(const float *music, int n);
static void (*g_inject)(float *music, int n);            /* riser: adds to the block before the Beat FX */
static void (*g_play)(void *mgr, float *music, int n, int ch, int next);         /* the FX page: works on the block after it */
static void (*g_song)(const float *music, int n);        /* the FX page's chains: look at the block before it, riser and all */

static void h_op(void *mgr, float *music, int n, int b)
{
    g_mgr = mgr;
    g_blocks++;
    float G = *(volatile float *)((char *)mgr + 136);
    if (G >= 0.5f && G <= 1.01f) {                    /* Beat FX OFF (or ramping off) */
        g_off_blocks++;
        if (U8(mgr, 156) && G < 0.999f) {              /* settled below full dry */
            g_off_low++;
            int32_t gi = (int32_t)(G * 1e6f); if (gi < g_t_gmin) g_t_gmin = gi;
        }
    }
    void (*f)(const float *, int) = g_feed;
    long span = f || __atomic_load_n(&g_inject, __ATOMIC_RELAXED) || __atomic_load_n(&g_song, __ATOMIC_RELAXED) ? xrr_span_in() : 0;       /* ours before and after the player's effect; that one is SP_BFX */
    if (f && music && n > 0 && n <= 4096) f(music, n);
    void (*inj)(float *, int) = __atomic_load_n(&g_inject, __ATOMIC_ACQUIRE);      /* what it needs was written before it */
    if (inj && music && n > 0 && n <= 4096) inj(music, n);
    void (*play)(void *, float *, int, int, int) = __atomic_load_n(&g_play, __ATOMIC_ACQUIRE);
    int ch = I32(mgr, 0), next = I32(mgr, 4);
    void (*song)(const float *, int) = __atomic_load_n(&g_song, __ATOMIC_ACQUIRE);
    if (song && music && n > 0 && n <= 4096) song(music, n);
    xrr_span_out(SP_PAGE, span);
    g_op_orig(mgr, music, n, b);
    if (!play || !music) return;
    span = xrr_span_in();
    play(mgr, music, n, ch, next);
    xrr_span_out(SP_PAGE, span);
}
uint32_t xrr_bfx_block(void) { return g_op_orig ? g_blocks : 0; }
int xrr_bfx_channel(void) { return g_op_orig && g_mgr ? I32(g_mgr, 0) : -1; }
void xrr_bfx_set_feed(void (*fn)(const float *music, int n)) { g_feed = fn; }
void xrr_bfx_set_inject(void (*fn)(float *music, int n)) { __atomic_store_n(&g_inject, fn, __ATOMIC_RELEASE); }
int xrr_bfx_op_hooked(void) { return g_op_orig != NULL; }
void xrr_bfx_set_play(void (*fn)(void *, float *, int, int, int)) { __atomic_store_n(&g_play, fn, __ATOMIC_RELEASE); }
void xrr_bfx_set_song(void (*fn)(const float *, int)) { __atomic_store_n(&g_song, fn, __ATOMIC_RELEASE); }
int xrr_bfx_on(void)
{
    const char *o = g_mgr ? *(const char *const *)((const char *)g_mgr + BEM_OBJ) : NULL;
    return o && I32(g_mgr, BEM_TYPE_NEXT) != 0 && U8(o, 56);
}

/* The dry gain the manager will apply to the music after execute, per frame
 * of this block (left channel; both are equal). -1: manager not seen. */
int xrr_bfx_dry(float *g, int n)
{
    char *m = (char *)g_mgr;
    if (!m || !g_op_orig) return -1;
    float G = *(volatile float *)(m + 136), step = *(volatile float *)(m + 120), tgt = *(volatile float *)(m + 128);
    int done = *(volatile uint8_t *)(m + 156);
    int32_t cnt = *(volatile int32_t *)(m + 144), lim = *(volatile int32_t *)(m + 148);
    if (!(G >= -0.01f && G <= 1.01f)) return -1;
    for (int i = 0; i < n; i++) {
        g[i] = G;
        if (!done) { G += step; if (cnt >= lim) { G = tgt; done = 1; } cnt++; }
    }
    return 0;
}

static xrr_bfx_eq_fn g_eq;
static xrr_fx_exec g_reverb;                 /* in the place of the player's Reverb: mods/rest, which calls that one itself */
static const xrr_bfx_extra *g_extra;
static int g_state;                                   /* 0 not tried, 1 installed, -1 refused */

/* An extra in the place of the player's effect: that one runs on unheard, so that what it repeats is of now when it is back,
 * and the two are faded over 128 frames when the extra comes or goes. */
static xrr_fx_exec g_own; static int g_own_mode;
static int g_what;                                    /* the extra that is heard, or was last: 3 = it lets the song through */
static float g_share; static int g_share_to;          /* how much of the extra is heard, and where that goes */
static void both(void *self, const float *in, float *out, int n, xrr_fx_exec exec)
{
    static float own[2 * 1024];
    xrr_bfx_eq_fn eq = g_eq;
    memcpy(own, out, (size_t)n * 8);                  /* an effect may leave it as it is */
    /* each with an EQ of its own: one filter that changes from the one signal to the other would click. The song that is let through is no effect: no EQ */
    if (eq) eq(self, in, own, n, g_own, g_own_mode); else g_own(self, in, own, n);
    if (eq && g_what != 3) eq(self, in, out, n, exec, XRR_BFX_EXTRA); else exec(self, in, out, n);
    if (g_share == (float)g_share_to) return;
    for (int i = 0; i < n; i++) {
        g_share += g_share_to ? 1.f / 128.f : -1.f / 128.f;
        if (g_share > 1.f) g_share = 1.f; else if (g_share < 0.f) g_share = 0.f;
        out[2 * i] = own[2 * i] + g_share * (out[2 * i] - own[2 * i]);
        out[2 * i + 1] = own[2 * i + 1] + g_share * (out[2 * i + 1] - own[2 * i + 1]);
    }
}
static void bfx(void *self, const float *in, float *out, int n)
{
    uint32_t vt = *(uint32_t *)self;
    xrr_fx_exec run = NULL; int mode = XRR_BFX_DIFF, type = -1;
    for (int i = 0; i < NB; i++) if (BFX[i].slot - 8 == vt) { run = (xrr_fx_exec)(uintptr_t)BFX[i].orig; mode = BFX[i].mode; type = i; break; }
    if (!run) return;                                 /* cannot happen: only these vtables point here */
    xrr_fx_exec rest = __atomic_load_n(&g_reverb, __ATOMIC_ACQUIRE);
    if (rest && vt == VT_BE_REVERB + 8) run = rest;
    char *m = (char *)g_mgr;
    if (m && g_op_orig) {                             /* d22: called while Beat FX is OFF = a tail */
        float G = *(volatile float *)(m + 136);
        if (G >= 0.5f && G <= 1.01f) {
            g_t_calls++; g_t_type = type;
            if (U8(self, 76)) g_t_flag++;
            if (U8(m, 156) && G < 0.999f) g_t_low++;
        }
    }
    const xrr_bfx_extra *extra = __atomic_load_n(&g_extra, __ATOMIC_ACQUIRE);
    static void *was; static uint32_t blk;
    int what = extra && n <= 1024 ? extra->active(self) : 0;
    if (what) g_what = what;
    g_share_to = what != 0;
    if (!extra || self != was || g_blocks - blk > 1 || n > 1024) g_share = (float)g_share_to;      /* it was not heard just before: nothing to fade */
    was = self; blk = g_blocks;
    if (g_share_to || g_share > 0.f) { g_own = run; g_own_mode = mode; both(self, in, out, n, extra->exec); return; }
    xrr_bfx_eq_fn eq = g_eq;
    if (eq) eq(self, in, out, n, run, mode); else run(self, in, out, n);
}
static void h_bfx(void *self, const float *in, float *out, int n) { long span = xrr_span_in(); bfx(self, in, out, n); xrr_span_out(SP_BFX, span); }      /* with the player's own effect in it */

int xrr_bfx_install(void)
{
    if (g_state) return g_state > 0 ? 0 : -1;
    xrr_patch p[NB];
    for (int i = 0; i < NB; i++) p[i] = (xrr_patch){ BFX[i].slot, BFX[i].orig, (void *)h_bfx, "Beat FX execute" };
    g_state = xrr_patch_all(p, NB) == 0 ? 1 : -1;
    if (g_state < 0) { xrr_log("BFX_REFUSED Beat FX execute slots not stock -- no FX EQ on Beat FX, no extra Beat FX"); return -1; }
    if (xrr_inline_hook(OP_ADDR, OP_W0, OP_W1, (void *)h_op, (void **)&g_op_orig) != 0) {
        g_op_orig = NULL;
        xrr_log("BFX operateBeatEffect not hooked -- dry gain guessed from the effect's flags");
    }
    return g_state > 0 ? 0 : -1;
}
void xrr_bfx_set_eq(xrr_bfx_eq_fn fn) { g_eq = fn; }
void xrr_bfx_set_reverb(xrr_fx_exec fn) { __atomic_store_n(&g_reverb, fn, __ATOMIC_RELEASE); }

/* poll thread: BFX_TAIL lines (light: only while a tail runs) */
static long g_tw_ms, g_trun_ms, g_tlast_ms;
static uint32_t g_tp_calls, g_tp_flag, g_tp_low, g_tp_off, g_tp_offlow, g_trun_calls;
void xrr_bfx_poll(void)
{
    if (g_state <= 0 || !g_op_orig) return;
    long now = xrr_now_ms();
    if (!g_tw_ms) { g_tw_ms = now; return; }
    long base = 10000; char v[16];                    /* bfx_tail_ms: bench only */
    if (xrr_cfg("bfx_tail_ms", v, sizeof v)) { long x = 0; for (const char *p = v; *p >= '0' && *p <= '9'; p++) x = x * 10 + (*p - '0'); if (x >= 100 && x <= 60000) base = x; }
    long iv = g_trun_ms && now - g_trun_ms > 6 * base ? 6 * base : base;
    if (now - g_tw_ms < iv) return;
    uint32_t c = g_t_calls - g_tp_calls, f = g_t_flag - g_tp_flag, l = g_t_low - g_tp_low;
    uint32_t ob = g_off_blocks - g_tp_off, ol = g_off_low - g_tp_offlow;
    g_tp_calls = g_t_calls; g_tp_flag = g_t_flag; g_tp_low = g_t_low; g_tp_off = g_off_blocks; g_tp_offlow = g_off_low;
    long dt = now - g_tw_ms; g_tw_ms = now;
    int ty = g_t_type; const char *name = ty >= 0 && ty < NB ? BFX_NAME[ty] : "?";
    int32_t gmin = g_t_gmin; g_t_gmin = 2000000;
    char dry[96];
    if (ol) snprintf(dry, sizeof dry, "dry gain below full in %u of %u OFF blocks (lowest %.4f)", ol, ob, gmin / 1e6);
    else snprintf(dry, sizeof dry, "dry gain 1.0 in all %u OFF blocks", ob);
    if (c) {
        if (!g_trun_ms) { g_trun_ms = now - dt; g_trun_calls = 0; }
        g_trun_calls += c; g_tlast_ms = now;
        xrr_log("BFX_TAIL %s called after OFF: %u blocks in %ld ms (%ld/s), tail flag set in %u, below full dry in %u; %ld s so far; %s",
                name, c, dt, (long)c * 1000 / dt, f, l, (now - g_trun_ms) / 1000, dry);
    } else if (g_trun_ms) {
        xrr_log("BFX_TAIL ended: %s called for about %ld s after OFF, %u blocks in all; %s", name, (g_tlast_ms - g_trun_ms) / 1000, g_trun_calls, dry);
        g_trun_ms = 0;
    } else if (ol) xrr_log("BFX_DRY Beat FX OFF without a tail: %s", dry);
}
void xrr_bfx_set_extra(const xrr_bfx_extra *extra)
{
    __atomic_store_n(&g_extra, extra, __ATOMIC_RELEASE);
}
