/* ctc_sound.c -- ExtendRR: CATCH, sound thread: the last 23 s of both decks, and the loops into the master. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * WHERE IT LISTENS. The mixer asks one table where a deck's sound lies (MIXCH_ROUTE, as decks/xd_out.c): the song as the deck plays it, with
 * its tempo, before TRIM, EQ, Color FX and fader. This runs in the master, after both channels are made, so what lies there is the block that
 * is heard now. It is only read. The player's place of the song is asked in the same moment, one block further on (gro_out.c).
 *
 * WHERE IT PLAYS. At the master, in the sample pad's own place and after its sounds: before the MASTER knob, in the recording as well. The loops
 * are added up, turned down together if they are too much, and give way to the music where the two would not fit (liz_fit): no deck
 * is ever touched. While no loop sounds not one sample of the master is changed.
 *
 * No lock, no memory request, no log on the sound thread. Blocks and words between the threads go by __atomic_; the ring itself needs none:
 * who copies stays 256 blocks away from the place that is written, and looks again afterwards.
 */
#include <stdlib.h>
#include "../../core/xrr.h"
#include "../../core/xrr_span.h"
#include "../../platform/peek.h"
#include "../lizard/lizard_voice.h"
#include "ctc_voice.h"

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_RELEASE)
#define CEIL   0.45f                      /* the sum of the loops, as the sample pad's: a deck at its loudest has 0.25 */
#define RIDE   (CTC_BLOCK / 11025.f)      /* back up in a quarter of a second */
#define PLACES 4
typedef long (*fn_pe_ch)(void *pe, int ch);

static int16_t *g_ring[2]; static int32_t *g_log[2]; static uint32_t g_n;           /* blocks written so far */
static struct ctc_taps *g_taps;
static int g_run, g_idle = 1;
static const struct ctc_loop *g_loop[CTC_PADS], *g_uses[CTC_PADS];                   /* what a pad plays; what the sound thread still has in its hand */
static unsigned g_want[CTC_PADS]; static int g_is[CTC_PADS];
static union { struct ctc_room r; uint32_t w[sizeof(struct ctc_room) / 4]; } g_at[PLACES]; static unsigned g_which;
static struct { unsigned n, us, longest; } g_t;                          /* what it costs: blocks, microseconds */

/* ---- between the threads ---- */
void ctc_sound_room(const struct ctc_room *r)
{
    unsigned k = (GET(g_which) + 1) % PLACES; uint32_t w[sizeof *r / 4];
    memcpy(w, r, sizeof *r);
    for (unsigned i = 0; i < sizeof *r / 4; i++) __atomic_store_n(&g_at[k].w[i], w[i], __ATOMIC_RELAXED);
    SET(g_which, k);
}
static void room(struct ctc_room *r)
{
    uint32_t w[sizeof *r / 4]; unsigned k = GET(g_which);
    for (unsigned i = 0; i < sizeof *r / 4; i++) w[i] = __atomic_load_n(&g_at[k].w[i], __ATOMIC_RELAXED);
    memcpy(r, w, sizeof *r);
}
const int32_t *ctc_sound_log(int d, uint32_t *n) { *n = GET(g_n); return g_log[d]; }
int ctc_sound_copy(int d, uint32_t n, int32_t back, int16_t *to, int32_t frames)
{
    uint32_t from = n * CTC_BLOCK - (uint32_t)back;
    if (GET(g_n) - n > CTC_LOG || (GET(g_n) - n) * CTC_BLOCK + (uint32_t)back > CTC_RING - 64 * CTC_BLOCK) return -1;
    for (int32_t i = 0; i < frames; ) {
        uint32_t at = (from + (uint32_t)i) % CTC_RING, k = CTC_RING - at; if (k > (uint32_t)(frames - i)) k = (uint32_t)(frames - i);
        memcpy(to + 2 * i, g_ring[d] + 2 * at, k * 4); i += (int32_t)k;
    }
    return (GET(g_n) - n) * CTC_BLOCK + (uint32_t)back > CTC_RING - 8 * CTC_BLOCK ? -1 : 0;
}
void ctc_sound_loop(int p, const struct ctc_loop *l) { if (!l) SET(g_want[p], 0); __atomic_store_n(&g_loop[p], l, __ATOMIC_SEQ_CST); }
int ctc_sound_holds(const struct ctc_loop *l)
{
    for (int p = 0; p < CTC_PADS; p++) if (GET(g_loop[p]) == l || GET(g_uses[p]) == l) return 1;
    return 0;
}
void ctc_sound_want(int p, int on, int now) { SET(g_want[p], (unsigned)(on ? 1 : 0) | (now ? 2u : 0)); if (on) xrr_master_run(XRR_MASTER_SAMPLES, 1); }
int ctc_sound_wants(int p) { return GET(g_want[p]) & 1; }
int ctc_sound_is(int p, int *beat) { int v = GET(g_is[p]); if (beat) *beat = v >> 2; return v & 3; }
int ctc_sound_idle(void) { return GET(g_idle); }
int ctc_sound_cost(unsigned *mean, unsigned *longest)
{
    unsigned n = __atomic_exchange_n(&g_t.n, 0, __ATOMIC_RELAXED), us = __atomic_exchange_n(&g_t.us, 0, __ATOMIC_RELAXED);
    *mean = n ? us * 10 / n : 0; *longest = __atomic_exchange_n(&g_t.longest, 0, __ATOMIC_RELAXED);
    return (int)n;
}
int ctc_sound_start(void)
{
    if (g_ring[0]) return 0;
    int16_t *m = malloc(2 * CTC_RING * 4); int32_t *g = malloc(2 * CTC_LOG * 4); struct ctc_taps *t = malloc(sizeof *t);
    if (!m || !g || !t) { free(m); free(g); free(t); return -1; }
    memset(m, 0, 2 * CTC_RING * 4);       /* every page is there before the sound thread comes to it */
    for (uint32_t i = 0; i < 2 * CTC_LOG; i++) g[i] = CTC_NO;
    ctc_taps_make(t);
    g_log[0] = g; g_log[1] = g + CTC_LOG; g_taps = t; g_ring[1] = m + 2 * CTC_RING; __atomic_store_n(&g_ring[0], m, __ATOMIC_RELEASE);
    return 0;
}
void ctc_sound_run(int on)
{
    /* On already: asked again every time. The sound thread may have read "off" just before the switch, and then says idle and goes out of the mix after it */
    if (on == GET(g_run)) { if (on) { SET(g_idle, 0); xrr_master_run(XRR_MASTER_SAMPLES, 1); } return; }
    if (!on) for (int p = 0; p < CTC_PADS; p++) SET(g_want[p], 2);
    SET(g_run, on); if (on) { SET(g_idle, 0); xrr_master_run(XRR_MASTER_SAMPLES, 1); }
}

/* ---- the sound thread ---- */
static void keep(int16_t *to, const float *s)                /* one block, -1..1 to 16 bits */
{
#ifdef __ARM_NEON
    for (int i = 0; i < 2 * CTC_BLOCK; i += 8) {
        int32x4_t a = vcvtq_n_s32_f32(vld1q_f32(s + i), 15), b = vcvtq_n_s32_f32(vld1q_f32(s + i + 4), 15);
        vst1q_s16(to + i, vcombine_s16(vqmovn_s32(a), vqmovn_s32(b)));
    }
#else
    for (int i = 0; i < 2 * CTC_BLOCK; i++) { float v = s[i] * 32768; to[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
#endif
}
/* The block of deck d that is heard now, and where its song is in it: *is, in beats. 1 = the song plays and has beats */
static int listen(const struct ctc_line *l, int d, uint32_t n, int first, double *is)
{
    uint32_t entry = U32(MIXCH_ROUTE + sizeof(uint32_t) * (unsigned)d, 0), s = entry ? U32(entry, ROUTE_SOUND) : 0; int plays = 0;
    int16_t *to = g_ring[d] + (size_t)(n % CTC_LOG) * 2 * CTC_BLOCK; int32_t at = CTC_NO;
    if (s) keep(to, (const float *)(uintptr_t)s); else memset(to, 0, 4 * CTC_BLOCK);
    if (l->engine && l->ok) {             /* two plain getters of the player's (CODE) */
        void *e = (void *)(uintptr_t)l->engine;
        plays = (CALL(fn_pe_ch, A_PE_ISPLAY)(e, d) & 0xff) != 0;
        *is = l->beat + ((double)(int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(e, d) - CTC_BLOCK * l->speed - l->late - l->pos) * l->each;
        if (plays && s && !first && *is > -16000 && *is < 32000) at = (int32_t)(*is * CTC_ONE);
    }
    __atomic_store_n(&g_log[d][n % CTC_LOG], at, __ATOMIC_RELAXED);
    return plays;
}
static void add(float *lr, const float *s, int n, float vol)
{
    static float ride = 1, was = -1; float top = 0, to, from;
    for (int i = 0; i < 2 * n; i++) { float a = s[i] < 0 ? -s[i] : s[i]; if (a > top) top = a; }
    to = ride + RIDE; if (to > 1) to = 1;
    if (top * vol * to > CEIL) to = CEIL / (top * vol);
    from = was < 0 ? to * vol : was; ride = to; to *= vol; was = to;
    for (int i = 0; i < n; i++) {
        float g = from + (to - from) * (float)(i + 1) / (float)n;
        lr[2 * i] += liz_fit(lr[2 * i], g * s[2 * i]); lr[2 * i + 1] += liz_fit(lr[2 * i + 1], g * s[2 * i + 1]);
    }
}
void ctc_sound_mix(float *lr, int n, float vol)
{
    static struct ctc_clock clk; static struct ctc_voice v[CTC_PADS]; static struct ctc_lows lows; static int ran, sounds;
    int run = GET(g_run), some = 0; struct ctc_room r; double is[2] = { 0, 0 }, dq = 0, q; int plays[2] = { 0, 0 };
    if (!__atomic_load_n(&g_ring[0], __ATOMIC_ACQUIRE) || n != CTC_BLOCK || (!run && !ran && !sounds)) { SET(g_idle, !run); return; }
    long since = xrr_span_clock();
    room(&r);
    if (run) {
        uint32_t k = g_n;
        for (int d = 0; d < 2; d++) plays[d] = listen(&r.l[d], d, k, !ran, &is[d]);
        SET(g_n, k + 1);
    }
    ran = run;
    int ref = run && r.ref >= 0 && plays[r.ref & 1] ? r.ref & 1 : -1;
    if (ref < 0 && !sounds) {                                /* nobody to follow: the first loop that comes begins where it begins, at its own tempo */
        for (int p = 0; p < CTC_PADS; p++) { const struct ctc_loop *l = GET(g_loop[p]); if (l && GET(g_want[p]) & 1) { clk = (struct ctc_clock){ .each = 1 / l->beat, .set = 1 }; break; } }
    }
    q = ctc_clock_run(&clk, n, ref < 0 ? 0 : is[ref], ref < 0 ? 0 : r.l[ref].rate, !sounds, &dq);
    float s[2 * CTC_BLOCK]; int busy = 0;
    memset(s, 0, sizeof s);
    for (int p = 0; p < CTC_PADS; p++) {
        const struct ctc_loop *l = __atomic_load_n(&g_loop[p], __ATOMIC_SEQ_CST); struct ctc_voice *o = &v[p];
        __atomic_store_n(&g_uses[p], o->l ? o->l : l, __ATOMIC_SEQ_CST);                /* said first, then looked at again: so it can not go in between */
        if (!o->l && l != __atomic_load_n(&g_loop[p], __ATOMIC_SEQ_CST)) l = NULL;
        int st = clk.set ? ctc_voice_run(o, g_taps, l, GET(g_want[p]), q, dq, n, s) : CTC_SILENT, had = o->l != NULL;
        int say = st | (had ? (int)o->next : 0) << 2;
        if (!had) __atomic_store_n(&g_uses[p], NULL, __ATOMIC_SEQ_CST);
        if (say != g_is[p]) SET(g_is[p], say);
        some |= had; busy |= st != CTC_SILENT;
    }
    if (some || sounds) { ctc_lows_run(&lows, s, n, !r.lows); add(lr, s, n, vol); }
    else lows.cut = r.lows ? 0 : 1;                          /* the first one that comes begins right */
    sounds = some;
    if (!run && !some && !busy) SET(g_idle, 1);
    long us = xrr_span_clock() - since; if (us < 0) us += 1000000000l;
    __atomic_fetch_add(&g_t.n, 1, __ATOMIC_RELAXED); __atomic_fetch_add(&g_t.us, (unsigned)us, __ATOMIC_RELAXED);
    if ((unsigned)us > GET(g_t.longest)) SET(g_t.longest, (unsigned)us);
}
int ctc_sound_known(void)
{
    static const uint32_t W[][2] = { MIXCH_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("CATCH is not for this player: 0x%x is not the known code. The sample pad is as it was without it", (unsigned)W[i][0]); return 0; }
    }
    return 1;
}
