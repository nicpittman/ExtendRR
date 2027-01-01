/* mtlight.c -- ExtendRR: Master Tempo with less work for the processor and the same sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: mtlight = on | off (default). Followed while the player runs.
 * What:     five of the functions that the player's Master Tempo calls for each 512 frames are done by mtl_dsp.c instead, at every tempo. The
 *           sound is the same to the bit, so nothing has to be faded, and it may change over between any two calls.
 * Order:    switched on, it first compares: one round every 250 ms, made-up music, the player's own functions beside ours on objects of
 *           their own that no deck knows. Only after MTL_ROUNDS that were the same in every bit the seven calls are turned to us.
 *           One round more every minute as long as it is on.
 * Threads:  h_*: the Master Tempo workers "FGPR:n", never the sound thread. No lock, no memory request, no log there. All else: poll thread.
 * State:    none of its own in the sound: what is kept from call to call stands in the player's objects, where the player's functions expect it.
 * Failure:  another program than expected, a call that is not the player's own, or one bit of difference: off until power off (g_state -1).
 *           A call of a kind that mtl_dsp.c does not know goes to the player's function, and is counted.
 * Off:      never switched on = nothing in the player is changed. Switched off later = the calls go straight on to the player's functions.
 * Extra decks: 3 and 4 have engines of their own that run through the same code of the player. They are left alone: only a call for an object
 *           that belongs to deck 1 or 2 (look, every poll) is ours, any other goes to the player's function.
 *           The engine makes the transforms' objects anew when it begins at a new place: until the next poll those two are the player's.
 * Evidence: host test; the player's own engine in the emulator. Not yet run on a player.
 */
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/peek.h"
#include "mtl_dsp.h"

#define MTL_ROUNDS 12                            /* 3 s */
#define MTL_AGAIN  240                           /* polls, 1 minute */
#define MTL_FRAMES 704                           /* the longest round here; the player's are 512, and 567 to 631 at a beginning */

typedef void (*fn_ds)(void *, int, const mtl_pair *, unsigned long *, mtl_pair *);
typedef void (*fn_hi)(void *, int, const mtl_pair *, int, mtl_pair *, int *);
typedef void (*fn_os)(void *, int, mtl_pair *);
typedef void (*fn_lr)(void *, float *, float *, float *, float *);
typedef int  (*fn_ft)(void *, int, float *, float *);
typedef void *(*fn_make)(void *);
#ifndef MTL_PLAYER                               /* the host test has functions of its own there */
#define MTL_PLAYER(type, a) ((type)(uintptr_t)(a))
#define MTL_WORD(a)         (*(const volatile uint32_t *)(uintptr_t)(a))
#endif

static int g_go;                                 /* atomic. The workers: 1 = ours, 0 = the player's */
static unsigned g_ours, g_theirs;                /* atomic, only for the log: calls */

enum { O_DS, O_HI, O_OS, O_LR, O_FT, O_N };
static uint32_t g_obj[O_N][2];                   /* atomic. Written by the poll thread: the objects of deck 1 and deck 2; 0 = not known, so not ours */

static int go(int done) { __atomic_add_fetch(done ? &g_ours : &g_theirs, 1, __ATOMIC_RELAXED); return done; }
static int mine(const void *s, int kind)         /* the calls of decks 1 and 2, while it is on */
{
    const uint32_t a = (uint32_t)(uintptr_t)s;
    return __atomic_load_n(&g_go, __ATOMIC_ACQUIRE) && a && (a == __atomic_load_n(&g_obj[kind][0], __ATOMIC_RELAXED) || a == __atomic_load_n(&g_obj[kind][1], __ATOMIC_RELAXED));
}
static void h_ds(void *s, int n, const mtl_pair *in, unsigned long *count, mtl_pair *out)
{
    if (!mine(s, O_DS) || !go(mtl_ds(s, n, in, count, out))) MTL_PLAYER(fn_ds, A_MTL_DS)(s, n, in, count, out);
}
static void h_hi(void *s, int m, const mtl_pair *in, int fresh, mtl_pair *song, int *count)
{
    if (!mine(s, O_HI) || !go(mtl_hi(s, m, in, fresh, song, count))) MTL_PLAYER(fn_hi, A_MTL_HI)(s, m, in, fresh, song, count);
}
static void h_os(void *s, int n, mtl_pair *out) { if (!mine(s, O_OS) || !go(mtl_os(s, n, out))) MTL_PLAYER(fn_os, A_MTL_OS)(s, n, out); }
static void h_lr(void *s, float *re, float *im_l, float *im, float *im_r)
{
    if (!mine(s, O_LR) || !go(mtl_fft_lr(s, re, im_l, im, im_r))) MTL_PLAYER(fn_lr, A_MTL_FFT_LR)(s, re, im_l, im, im_r);
}
static int h_ft(void *s, int n, float *re, float *im) { return mine(s, O_FT) && go(mtl_fft(s, n, re, im)) ? 0 : MTL_PLAYER(fn_ft, A_MTL_FFT)(s, n, re, im); }

/* ---- the comparison: [0] the player's functions, [1] ours ---- */
struct side {
    float ds[MTL_DS_WORDS], hi[MTL_HI_WORDS], os[MTL_OS_WORDS]; mtl_pair low[MTL_FRAMES], high[MTL_FRAMES], up[MTL_FRAMES];
    float f[4][MTL_FFT], b[4][MTL_FFT]; unsigned long lows; int highs;
};
struct test {
    struct side s[2]; float lr[MTL_LR_WORDS]; struct { int n; const int *swaps; const float *sines; } fft;
    mtl_pair song[MTL_FRAMES]; uint32_t seed; double at; unsigned round;
};
static struct test *g_t;                         /* poll thread. 230 KB from the first time it is switched on */
static int g_state, g_rounds, g_wait;            /* poll thread. 0 = off, 1 = comparing, 2 = on, -1 = off until power off; hooked: g_hooked */
static int g_hooked;

static void music(struct test *t, int n)         /* a chord, a kick that dies away, noise, and now and then silence */
{
    for (int i = 0; i < n; i++, t->at += 1) {
        const int beat = (int)t->at % 5000; t->seed = t->seed * 1664525u + 1013904223u;
        const float noise = (float)(int32_t)t->seed * (1.f / 2147483648.f);
        const float saw = (float)((int)(t->at * 7) % 1403 - 701) * 4e-4f, low = (float)((beat * 11) % 4001 - 2000) * 2e-4f;
        const float loud = t->round % 9 == 7 ? 0.f : beat < 2500 ? 1.f - (float)beat * 4e-4f : 0.f;
        t->song[i][0] = loud * (low + 0.2f * noise) + saw; t->song[i][1] = loud * low - 0.6f * saw + 0.1f * noise * loud;
        if (t->round % 9 == 7) t->song[i][0] = t->song[i][1] = 0;
    }
}
static int same(struct test *t)                  /* one round as the player's worker makes it. 1 = no bit is different */
{
    static const short LEN[8] = { 512, 512, 567, 512, 640, 631, 512, 9 };
    const int n = LEN[t->round & 7]; int known = 1;
    music(t, n);
    for (int k = 0; k < 2; k++) {
        struct side *s = &t->s[k];
        memcpy(s->high, t->song, (size_t)n * 8);
        if (!k) MTL_PLAYER(fn_ds, A_MTL_DS)(s->ds, n, t->song, &s->lows, s->low); else known &= mtl_ds(s->ds, n, t->song, &s->lows, s->low);
        if (s->lows > MTL_FRAMES / 8) return 0;
        const int m = (int)s->lows;
        if (!k) MTL_PLAYER(fn_hi, A_MTL_HI)(s->hi, m, s->low, n, s->high, &s->highs); else known &= mtl_hi(s->hi, m, s->low, n, s->high, &s->highs);
        memcpy(s->up, s->low, (size_t)m * 8);
        if (!k) MTL_PLAYER(fn_os, A_MTL_OS)(s->os, m * 8, s->up); else known &= mtl_os(s->os, m * 8, s->up);
        for (int i = 0; i < MTL_FFT; i++) { s->f[0][i] = t->song[i % n][0]; s->f[2][i] = t->song[i % n][1]; }
        if (!k) MTL_PLAYER(fn_lr, A_MTL_FFT_LR)(t->lr, s->f[0], s->f[1], s->f[2], s->f[3]);
        else known &= mtl_fft_lr(t->lr, s->f[0], s->f[1], s->f[2], s->f[3]);
        memcpy(s->b, s->f, sizeof s->b);
        for (int i = 0; i < 4; i += 2)
            if (!k) known &= !MTL_PLAYER(fn_ft, A_MTL_FFT)(&t->fft, -MTL_FFT, s->b[i], s->b[i + 1]);
            else known &= mtl_fft(&t->fft, -MTL_FFT, s->b[i], s->b[i + 1]);
    }
    t->round++;
    return known && !memcmp(&t->s[0], &t->s[1], sizeof t->s[0]);
}
static int never(const char *why)                /* until power off */
{
    __atomic_store_n(&g_go, 0, __ATOMIC_RELEASE); g_state = -1;
    xrr_log("MTLIGHT off until power off: %s. Master Tempo is the player's own", why);
    return -1;
}
static int as_expected(void)
{
    static const struct { uint32_t at, bytes, sum; } CODE[] = { MTL_CODE }; static const struct { uint32_t site, callee; } CALL[] = { MTL_CALLS };
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t h = 0x811c9dc5u;
        for (uint32_t k = 0; k < CODE[i].bytes; k += 4) h = (h ^ MTL_WORD(CODE[i].at + k)) * 0x01000193u;
        if (h != CODE[i].sum) { xrr_log("MTLIGHT 0x%x is not what was expected", CODE[i].at); return 0; }
    }
    for (unsigned i = 0; i < sizeof CALL / sizeof *CALL; i++)
        if (MTL_WORD(CALL[i].site) != (0xeb000000u | (((CALL[i].callee - CALL[i].site - 8) >> 2) & 0xffffffu))) { xrr_log("MTLIGHT the call at 0x%x is not the player's own", CALL[i].site); return 0; }
    return 1;
}
static int begin(void)
{
    if (g_t) return 0;
    if (!as_expected()) return never("another program");
    if (!(g_t = calloc(1, sizeof *g_t))) return never("no memory");
    g_t->seed = 2026;
    MTL_PLAYER(fn_make, A_MTL_LR_CTOR)(g_t->lr);
    g_t->fft.n = MTL_FFT; g_t->fft.swaps = (const int *)(const void *)(g_t->lr + MTL_LR_SWAPS); g_t->fft.sines = g_t->lr + MTL_LR_SINES;
    if (mtl_fft_table(g_t->fft.sines, g_t->fft.swaps)) return never("its transform is another");
    for (int k = 0; k < 2; k++) {
        MTL_PLAYER(fn_make, A_MTL_DS_CTOR)(g_t->s[k].ds); MTL_PLAYER(fn_make, A_MTL_HI_CTOR)(g_t->s[k].hi); MTL_PLAYER(fn_make, A_MTL_OS_CTOR)(g_t->s[k].os);
    }
    return 0;
}
static int hook(void)                            /* a call that is ours already while the next one is refused only goes on to the player's function: g_go is 0 */
{
    static const struct { uint32_t site, callee; } CALL[] = { MTL_CALLS };
    void *const TO[] = { (void *)h_ds, (void *)h_hi, (void *)h_os, (void *)h_lr, (void *)h_lr, (void *)h_ft, (void *)h_ft };
    _Static_assert(sizeof TO / sizeof *TO == sizeof CALL / sizeof *CALL, "one for each call");
    if (g_hooked) return 0;
    if (!as_expected()) return never("the program changed");
    for (unsigned i = 0; i < sizeof CALL / sizeof *CALL; i++) if (xrr_call_hook_plain(CALL[i].site, CALL[i].callee, TO[i])) return never("a call could not be turned");
    g_hooked = 1;
    return 0;
}
static int look(void)                            /* the engines of decks 1 and 2, as they are now. How many there are */
{
    static const uint32_t AT[O_N] = { MTL_FGPR_DS, MTL_FGPR_HI, MTL_FGPR_OS, MTL_IMPL_FFT_LR, MTL_IMPL_FFT }; int n = 0;
    for (unsigned d = 0; d < 2; d++) {
        uint32_t v, player, f, vt, impl, o[O_N] = { 0 };
        int ok = !rrp_peek_word(PE_CELL, &v) && v && !rrp_peek_word(v + PE_PLAYERS, &v) && v && !rrp_peek_word(v + 4u * d, &player) && player
            && !rrp_peek_word(player + PLAYER_TSM + TSM_FGPR, &f) && f && !rrp_peek_word(f, &vt) && vt == FGPR_VPTR && !rrp_peek_word(f + MTL_FGPR_IMPL, &impl) && impl;
        for (int k = 0; ok && k < O_N; k++) ok = !rrp_peek_word((k < O_LR ? f : impl) + AT[k], &o[k]);
        for (int k = 0; k < O_N; k++) __atomic_store_n(&g_obj[k][d], ok ? o[k] : 0, __ATOMIC_RELAXED);
        n += ok;
    }
    return n;
}
static void said(void) { xrr_log("MTLIGHT %u calls ours, %u of a kind it does not know", __atomic_load_n(&g_ours, __ATOMIC_RELAXED), __atomic_load_n(&g_theirs, __ATOMIC_RELAXED)); }
static void stop(void)
{
    if (g_state <= 0) return;
    __atomic_store_n(&g_go, 0, __ATOMIC_RELEASE);
    if (g_state == 2) { xrr_log("MTLIGHT off"); said(); }
    g_state = 0;
}

static int mtlight_init(void) { return 0; }      /* nothing is looked at or changed before it is switched on */
static void mtlight_poll(void)                   /* it is also called while the mod is switched off (.dynamic), so it asks first */
{
    if (g_state < 0) return;
    if (!xrr_cfg_on("mtlight", 0) || !xrr_mods_on()) { stop(); return; }
    if (!g_state) { if (begin()) return; g_state = 1; g_rounds = 0; return; }
    const int decks = look();
    if (g_state == 2 && ++g_wait < MTL_AGAIN) return;
    g_wait = 0;
    if (!same(g_t)) { never(g_state == 2 ? "a round came out differently, after it was on" : "a round came out differently"); return; }
    if (g_state == 2) { if (g_t->round % 10 == 0) said(); return; }
    if (++g_rounds < MTL_ROUNDS || hook()) return;
    g_state = 2; __atomic_store_n(&g_go, 1, __ATOMIC_RELEASE);
    xrr_log("MTLIGHT on for decks 1 and 2 (%d found): %d rounds were the same to the bit", decks, MTL_ROUNDS);
}
static void mtlight_live(int on) { if (!on) stop(); }      /* on: the next poll begins, and compares again */

const xrr_module xrr_mod_mtlight = { .name = "mtlight", .init = mtlight_init, .poll = mtlight_poll, .dynamic = 1, .live = mtlight_live };
