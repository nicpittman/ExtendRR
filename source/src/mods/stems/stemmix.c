/* stemmix.c -- ExtendRR: the stems mix in getStreamAt (build d30 step 4).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * State per deck: w = the stock share of the output (1 = stock), g[r] = the gain of stem r in
 * the stems share. Targets: all stems at 100 percent → w = 1, g = 1; else w = 0, g[r] = its level (stemmix.h: smx_levels).
 * Both move linearly by 1 / SMX_FADE per frame of each call. The time-stretch reads overlapping
 * stretches (three calls per output block, Master Tempo), so a fade runs over SMX_FADE frames
 * read, a few ms of output either way.
 *   out = w · stock + (1 − w) · Σ g[r] · stem[r] / 32768 / headroom
 * Nothing but stock until smx_confirm (step 5's timing check). See stemmix.h for the rules.
 * Step 10, diff mode (the default): w = 0 normally (it rises to 1 only to fade out a held
 * subtraction at a miss), g[r] as above:
 *   out = stock − (1 − w) · Σ (1 − g[r]) · stem[r] / 32768 / headroom
 * so every stem audible = stock untouched, and only the muted stems are read. Steady calls (no
 * fade) build the stems part T (sum: Σ audible, diff: Σ muted, × scale) and keep it per reader;
 * the next steady call copies the frames it shares with that block and reads only the rest.
 * Audio-thread code: no locks, allocation, system calls or logging.
 */
#include "../../core/xrr.h"
#include "stembank.h"
#include "stemcache.h"
#include "stemmix.h"
#include "stmdeck.h"

/* The settings. Each is one word that is written and read whole, so nobody who writes one waits for anybody: not the sound,
 * and not the player's key thread for our worker, which only runs when nothing else does. Only shift and scale belong
 * together; both are the worker's, and it changes them while live is 0. Then live gets a number no track had before.
 * What the sound thread keeps from call to call (struct mx) it alone writes: it sees a new number or another mode by itself. */
#define GET(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELAXED)
#define ADD(x, n) __atomic_fetch_add(&(x), (n), __ATOMIC_RELAXED)
static struct md {
    int32_t shift;
    float scale;                          /* 1 / 32768 / headroom */
    uint32_t want;                        /* the levels, smx_levels */
    uint32_t live;                        /* 0 = the shift is not confirmed (step 5): stock. Else the number of this track */
} g_md[STM_DECKS] = { { 0, 1.0f / 32768, SMX_FULL, 0 }, { 0, 1.0f / 32768, SMX_FULL, 0 }, { 0, 1.0f / 32768, SMX_FULL, 0 }, { 0, 1.0f / 32768, SMX_FULL, 0 } };
static uint32_t g_tracks;                 /* the worker's: how many were confirmed */

static int g_mode = SMX_SUM;              /* step 11: sum is the mix again; diff = test setting stems_mix = diff */
static int g_reuse = 1;                   /* bench switch */

/* per deck and reading thread (step 8, d30 run 3: two readers of one deck at different places
 * shared one fade and cut each other): the fade state, the held stems sample, the counts.
 * Step 10: the last steady block's stems part (lb: frames lb_f .. lb_f + lb_n, made with lb_want and lb_shift). */
static struct mx {
    float w, g[3];
    float hl, hr;                         /* sum: the stems share of the last frame; diff: the last subtraction */
    int mode;
    uint32_t live;                        /* the track all this is of, 0 = none yet */
    uint32_t lb_f, lb_n, lb_want; int32_t lb_shift;
    uint32_t mixed, notready, frames, waiting, reused;      /* the poll thread reads them, the worker sets them back */
} g_mx[STM_DECKS][SMX_SLOTS];

static int16_t g_s[STM_DECKS][SMX_SLOTS][3][SMX_MAXN * 2];   /* audio/ahead thread: one call, per reader */
static float g_t[STM_DECKS][SMX_SLOTS][SMX_MAXN * 2];        /* step 10: the stems part of this call */
static float g_lb[STM_DECKS][SMX_SLOTS][SMX_MAXN * 2];       /* step 10: … and of the reader's last steady call */

static void mx_reset(struct mx *m, int mode)
{
    m->w = mode == SMX_DIFF ? 0.0f : 1.0f;            /* stock either way: diff subtracts nothing while g = 1 */
    m->g[0] = m->g[1] = m->g[2] = 1.0f; m->hl = m->hr = 0.0f; m->lb_n = 0;
}
__attribute__((constructor)) static void mx_init(void)
{
    for (int d = 0; d < STM_DECKS; d++) for (int j = 0; j < SMX_SLOTS; j++) { mx_reset(&g_mx[d][j], g_mode); g_mx[d][j].mode = g_mode; }
}

void smx_attach(int d, int32_t shift, float headroom)          /* the worker */
{
    if (d < 0 || d >= STM_DECKS) return;
    if (!(headroom >= 0.05f && headroom <= 1.0f)) headroom = 1.0f;
    float scale = 1.0f / 32768.0f / headroom;
    SET(g_md[d].live, 0);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    SET(g_md[d].shift, shift);
    __atomic_store(&g_md[d].scale, &scale, __ATOMIC_RELAXED);
}

void smx_confirm(int d, int32_t shift)                         /* the worker */
{
    if (d < 0 || d >= STM_DECKS) return;
    SET(g_md[d].shift, shift);
    if (!GET(g_md[d].live)) { if (!++g_tracks) g_tracks = 1; __atomic_store_n(&g_md[d].live, g_tracks, __ATOMIC_RELEASE); }
}
int smx_confirmed(int d) { return d >= 0 && d < STM_DECKS && GET(g_md[d].live) != 0; }

void smx_levels(int d, uint32_t levels)
{
    uint32_t l = 0;
    for (int r = 0; r < 3; r++) { unsigned p = SMX_LEVEL(levels, r); l |= (uint32_t)(p > 100 ? 100 : p) << 8 * r; }
    if (d >= 0 && d < STM_DECKS) SET(g_md[d].want, l);
}
uint32_t smx_get_levels(int d) { return d >= 0 && d < STM_DECKS ? GET(g_md[d].want) : SMX_FULL; }
void smx_audible(int d, unsigned mask) { smx_levels(d, SMX_LEVELS(mask & 1 ? 100 : 0, mask & 2 ? 100 : 0, mask & 4 ? 100 : 0)); }
unsigned smx_get_audible(int d)
{
    uint32_t l = smx_get_levels(d);
    return (SMX_LEVEL(l, 0) != 0) | (SMX_LEVEL(l, 1) != 0) << 1 | (SMX_LEVEL(l, 2) != 0) << 2;
}
static inline float gain(uint32_t levels, int r) { unsigned p = SMX_LEVEL(levels, r); return p >= 100 ? 1.0f : (float)(p * p) * 1e-4f; }

void smx_mode(int mode) { SET(g_mode, mode == SMX_SUM ? SMX_SUM : SMX_DIFF); }
int smx_get_mode(void) { return GET(g_mode); }
unsigned smx_roles_needed(int d)
{
    uint32_t l = smx_get_levels(d); unsigned less = 0;
    if (l == SMX_FULL) return 0;
    if (smx_get_mode() == SMX_SUM) return smx_get_audible(d);
    for (int r = 0; r < 3; r++) less |= (unsigned)(SMX_LEVEL(l, r) < 100) << r;
    return less;
}
void smx_test_reuse(int on) { SET(g_reuse, on); }

int64_t smx_frame(int d, uint32_t pos)
{
    int64_t f = (int64_t)pos - (d >= 0 && d < STM_DECKS ? GET(g_md[d].shift) : 0);
    return f < 0 ? -1 : f;
}

void smx_get_slot_stats(int d, int j, struct smx_stats *s)
{
    memset(s, 0, sizeof *s);
    if (d < 0 || d >= STM_DECKS || j < 0 || j >= SMX_SLOTS) return;
    struct mx *m = &g_mx[d][j];
    s->mixed = GET(m->mixed); s->notready = GET(m->notready); s->frames = GET(m->frames); s->waiting = GET(m->waiting); s->reused = GET(m->reused);
}
void smx_get_stats(int d, struct smx_stats *s)
{
    memset(s, 0, sizeof *s);
    for (int j = 0; j < SMX_SLOTS; j++) {
        struct smx_stats t; smx_get_slot_stats(d, j, &t);
        s->mixed += t.mixed; s->notready += t.notready; s->frames += t.frames; s->waiting += t.waiting; s->reused += t.reused;
    }
}
void smx_clear_stats(int d)
{
    if (d < 0 || d >= STM_DECKS) return;
    for (int j = 0; j < SMX_SLOTS; j++) { struct mx *m = &g_mx[d][j]; SET(m->mixed, 0); SET(m->notready, 0); SET(m->frames, 0); SET(m->waiting, 0); SET(m->reused, 0); }
}

static inline float toward(float v, float t, float step)
{
    if (v < t) { v += step; return v > t ? t : v; }
    if (v > t) { v -= step; return v < t ? t : v; }
    return v;
}

/* frames [a, a + len) of the stems part into T (T[0] = frame f): Σ a[r] · stem[r] over the roles
 * with a[r] != 0, summed in role order (the step 9 arithmetic, so the samples are the same).
 * 0 = done, -1 = a page not ready. */
static int part(int d, int j, uint32_t f, uint32_t a, uint32_t len, const float k[3], float *T)
{
    int16_t (*sb)[SMX_MAXN * 2] = g_s[d][j];
    const int16_t *p[3]; float c[3]; int na = 0;
    for (int r = 0; r < 3; r++) {
        if (k[r] == 0.0f) continue;
        if (stc_read(d, r, a, len, sb[r])) return -1;
        p[na] = sb[r]; c[na++] = k[r];
    }
    float *o = T + 2 * (size_t)(a - f);
    uint32_t m2 = 2 * len;
    if (na == 2) { const int16_t *x = p[0], *y = p[1]; float ax = c[0], ay = c[1];
                   for (uint32_t i = 0; i < m2; i++) o[i] = (float)x[i] * ax + (float)y[i] * ay; }
    else if (na == 1) { const int16_t *x = p[0]; float ax = c[0];
                        for (uint32_t i = 0; i < m2; i++) o[i] = (float)x[i] * ax; }
    else if (na == 3) { const int16_t *x = p[0], *y = p[1], *z = p[2]; float ax = c[0], ay = c[1], az = c[2];
                        for (uint32_t i = 0; i < m2; i++) o[i] = (float)x[i] * ax + (float)y[i] * ay + (float)z[i] * az; }
    else for (uint32_t i = 0; i < m2; i++) o[i] = 0.0f;
    return 0;
}

/* step 10: the stems part of a steady call (frames f .. f + n), reusing the reader's last block
 * where they overlap. Returns T (n frames) or NULL (a page not ready; the kept block is dropped). */
static const float *steady_part(int d, int j, struct mx *m, uint32_t want, int32_t shift, uint32_t f, uint32_t n, const float k[3])
{
    float *T = g_t[d][j], *L = g_lb[d][j];
    uint32_t e = f + n, lo = f, hi = f;
    if (GET(g_reuse) && m->lb_n && m->lb_want == want && m->lb_shift == shift) {
        uint32_t lf = m->lb_f, le = lf + m->lb_n;
        if (lf == f && le == e) { ADD(m->reused, n); return L; }      /* the same frames again (a paused deck): the last block */
        lo = f > lf ? f : lf; hi = e < le ? e : le;
        if (hi > lo) memcpy(T + 2 * (size_t)(lo - f), L + 2 * (size_t)(lo - lf), (size_t)(hi - lo) * 8);
        else lo = hi = f;
    }
    if ((lo > f && part(d, j, f, f, lo - f, k, T)) || (e > hi && part(d, j, f, hi, e - hi, k, T))) { m->lb_n = 0; return NULL; }
    ADD(m->reused, hi - lo);
    memcpy(L, T, (size_t)n * 8);
    m->lb_f = f; m->lb_n = n; m->lb_want = want; m->lb_shift = shift;
    return L;
}

/* Extra-deck reads must be transactional: the tempo engine may ask for more
 * than SMX_MAXN at once, and the adapter splits that into bounded calls. If a
 * later cache page is missing, an earlier piece must not already have changed
 * the player's PCM. Preflight all pages this exact fade needs first. This does
 * not alter the stock two-deck miss/fade path below. */
int smx_process_at_status(int d, int j, uint32_t pos, float *out, uint32_t n)
{
    if (d < 0 || d >= STM_DECKS || j < 0 || j >= SMX_SLOTS || !out || !n || n > SMX_MAXN) return -1;
    const struct md *k = &g_md[d];
    const struct mx *m = &g_mx[d][j];
    const int mode = smx_get_mode(), diff = mode == SMX_DIFF;
    const uint32_t want = smx_get_levels(d), live = GET(k->live);
    if (m->live != live || m->mode != mode) return 0;      /* stock reset happens on the real call */
    if (!live) return 0;
    float t[3] = { gain(want, 0), gain(want, 1), gain(want, 2) };
    float tw = diff ? 0.0f : want == SMX_FULL ? 1.0f : 0.0f;
    if (diff ? want == SMX_FULL && m->g[0] >= 1.0f && m->g[1] >= 1.0f && m->g[2] >= 1.0f
             : m->w >= 1.0f && tw >= 1.0f) return 0;
    int64_t f = (int64_t)pos - GET(k->shift);
    if (f < 0 || f + n > 0xffffffffll) return -1;
    const int steady = m->w == tw && m->g[0] == t[0] && m->g[1] == t[1] && m->g[2] == t[2];
    if (steady && GET(g_reuse) && m->lb_n && m->lb_want == want && m->lb_shift == GET(k->shift) && m->lb_f == (uint32_t)f && m->lb_n == n) return 1;
    if (steady) {
        /* Preflight reads only whole pages, without overlap or last-block
         * reuse. A steady call can then use these exact samples once. */
        float c[3], sc;
        __atomic_load(&k->scale, &sc, __ATOMIC_RELAXED);
        for (int r = 0; r < 3; r++) c[r] = (diff ? 1.0f - t[r] : t[r]) * sc;
        for (int r = 0; r < 3; r++) {
            int need = diff ? (m->g[r] < 1.0f || t[r] < 1.0f) : (m->g[r] > 0.0f || t[r] > 0.0f);
            if (need && stc_read(d, r, (uint32_t)f, n, g_s[d][j][r])) return -1;
        }
        float *T = g_t[d][j];
        const int16_t *s0 = g_s[d][j][0], *s1 = g_s[d][j][1], *s2 = g_s[d][j][2];
        for (uint32_t i = 0; i < 2 * n; i++) T[i] = (float)s0[i] * c[0] + (float)s1[i] * c[1] + (float)s2[i] * c[2];
        if (diff) for (uint32_t i = 0; i < 2 * n; i++) out[i] -= T[i];
        else memcpy(out, T, (size_t)n * 8);
        struct mx *w = &g_mx[d][j];
        memcpy(g_lb[d][j], T, (size_t)n * 8);
        w->lb_f = (uint32_t)f; w->lb_n = n; w->lb_want = want; w->lb_shift = GET(k->shift);
        w->hl = T[2 * n - 2]; w->hr = T[2 * n - 1];
        ADD(w->mixed, 1); ADD(w->frames, n);
        return 1;
    }
    for (int r = 0; r < 3; r++) {
        int need = diff ? (m->g[r] < 1.0f || t[r] < 1.0f) : (m->g[r] > 0.0f || t[r] > 0.0f);
        if (need && stc_read(d, r, (uint32_t)f, n, g_s[d][j][r])) return -1;
    }
    return smx_process_at(d, j, pos, out, n) ? 1 : -1;
}
void smx_abort(int d, int j)
{
    if (d < 0 || d >= STM_DECKS || j < 0 || j >= SMX_SLOTS) return;
    struct mx *m = &g_mx[d][j];
    m->w = 1.0f; m->lb_n = 0;
    ADD(m->notready, 1);
}

int smx_process(int d, uint32_t pos, float *out, uint32_t n) { return smx_process_at(d, 0, pos, out, n); }

int smx_process_at(int d, int j, uint32_t pos, float *out, uint32_t n)
{
    if (d < 0 || d >= STM_DECKS || j < 0 || j >= SMX_SLOTS || !out || !n) return 0;
    struct md *k = &g_md[d];
    struct mx *m = &g_mx[d][j];
    const int mode = smx_get_mode(), diff = mode == SMX_DIFF;
    const uint32_t want = smx_get_levels(d);
    float sc;
    uint32_t live = __atomic_load_n(&k->live, __ATOMIC_ACQUIRE);
    int32_t shift = GET(k->shift);
    __atomic_load(&k->scale, &sc, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (GET(k->live) != live) live = 0;                    /* a new track comes in just now: its own next call has it whole */
    if (m->mode != mode) { mx_reset(m, mode); m->mode = mode; }                       /* step 10: a mode change: stock */
    if (m->live != live) { if (m->live) mx_reset(m, mode); m->live = live; }          /* step 8: a new track starts every reader at stock */
    float t[3] = { gain(want, 0), gain(want, 1), gain(want, 2) };
    float tw = diff ? 0.0f : want == SMX_FULL ? 1.0f : 0.0f;
    if (diff ? want == SMX_FULL && m->g[0] >= 1.0f && m->g[1] >= 1.0f && m->g[2] >= 1.0f
             : m->w >= 1.0f && tw >= 1.0f) {               /* stock: untouched, nothing read */
        m->g[0] = m->g[1] = m->g[2] = 1.0f;
        return 0;
    }
    if (!live) {                                      /* timing not confirmed yet: stock (and fade in from stock later) */
        m->w = 1.0f; m->g[0] = t[0]; m->g[1] = t[1]; m->g[2] = t[2];
        ADD(m->waiting, 1);
        return 0;
    }
    const float step = 1.0f / (float)SMX_FADE;
    int64_t f = (int64_t)pos - shift;
    int ok = f >= 0 && n <= SMX_MAXN && f + n <= 0xffffffffll;
    float w = m->w, g0 = m->g[0], g1 = m->g[1], g2 = m->g[2];
    int steady = w == tw && g0 == t[0] && g1 == t[1] && g2 == t[2];
    if (ok && steady) {                               /* no fade: the stems part, kept and reused (step 10) */
        float c[3];
        for (int r = 0; r < 3; r++) c[r] = (diff ? 1.0f - t[r] : t[r]) * sc;      /* 1 x sc and 0 x sc are exact: with every part at 0 or 100 the same samples as before there were levels */
        const float *T = steady_part(d, j, m, want, shift, (uint32_t)f, n, c);
        if (T) {
            if (diff) for (uint32_t i = 0; i < 2 * n; i++) out[i] = out[i] - T[i];
            else memcpy(out, T, (size_t)n * 8);
            m->hl = T[2 * n - 2]; m->hr = T[2 * n - 1];
            ADD(m->mixed, 1); ADD(m->frames, n);
            return 1;
        }
        ok = 0;
    }
    m->lb_n = 0;                                      /* a fade or a miss: the next steady call starts afresh */
    int need[3];
    int16_t (*sb)[SMX_MAXN * 2] = g_s[d][j];
    for (int r = 0; r < 3; r++) {
        need[r] = diff ? (m->g[r] < 1.0f || t[r] < 1.0f) : (m->g[r] > 0.0f || t[r] > 0.0f);
        if (ok && need[r] && stc_read(d, r, (uint32_t)f, n, sb[r])) ok = 0;
    }
    if (!ok) {                                        /* stock this time; fade in again later */
        ADD(m->notready, 1);
        int heard = diff ? w < 1.0f && (g0 < 1.0f || g1 < 1.0f || g2 < 1.0f) : w < 1.0f;
        if (heard) {                                  /* step 8: stems were heard: fade to stock from the held sample, no cut */
            float hl = m->hl, hr = m->hr;
            for (uint32_t i = 0; i < n; i++) {
                w = toward(w, 1.0f, step);
                if (diff) { out[2 * i] -= (1.0f - w) * hl; out[2 * i + 1] -= (1.0f - w) * hr; }
                else { out[2 * i] = w * out[2 * i] + (1.0f - w) * hl; out[2 * i + 1] = w * out[2 * i + 1] + (1.0f - w) * hr; }
            }
            m->w = w;
            if (w >= 1.0f) { m->g[0] = t[0]; m->g[1] = t[1]; m->g[2] = t[2]; }
            ADD(m->frames, n);
            return 1;
        }
        m->w = 1.0f; m->g[0] = t[0]; m->g[1] = t[1]; m->g[2] = t[2];
        return 0;
    }
    const int16_t *s0 = sb[0], *s1 = sb[1], *s2 = sb[2];
    float l = 0.0f, rr = 0.0f;
    if (diff) {                                       /* a fade: out = stock − (1 − w) · Σ (1 − g) · stem */
        for (uint32_t i = 0; i < n; i++) {
            w = toward(w, tw, step); g0 = toward(g0, t[0], step); g1 = toward(g1, t[1], step); g2 = toward(g2, t[2], step);
            float a0 = need[0] ? 1.0f - g0 : 0.0f, a1 = need[1] ? 1.0f - g1 : 0.0f, a2 = need[2] ? 1.0f - g2 : 0.0f;
            l = ((float)s0[2 * i] * a0 + (float)s1[2 * i] * a1 + (float)s2[2 * i] * a2) * sc;
            rr = ((float)s0[2 * i + 1] * a0 + (float)s1[2 * i + 1] * a1 + (float)s2[2 * i + 1] * a2) * sc;
            out[2 * i] -= (1.0f - w) * l;
            out[2 * i + 1] -= (1.0f - w) * rr;
        }
    } else {
        for (uint32_t i = 0; i < n; i++) {
            w = toward(w, tw, step); g0 = toward(g0, t[0], step); g1 = toward(g1, t[1], step); g2 = toward(g2, t[2], step);
            float a0 = need[0] ? g0 : 0.0f, a1 = need[1] ? g1 : 0.0f, a2 = need[2] ? g2 : 0.0f;
            l = ((float)s0[2 * i] * a0 + (float)s1[2 * i] * a1 + (float)s2[2 * i] * a2) * sc;
            rr = ((float)s0[2 * i + 1] * a0 + (float)s1[2 * i + 1] * a1 + (float)s2[2 * i + 1] * a2) * sc;
            out[2 * i] = w * out[2 * i] + (1.0f - w) * l;
            out[2 * i + 1] = w * out[2 * i + 1] + (1.0f - w) * rr;
        }
    }
    m->hl = l; m->hr = rr;
    m->w = w; m->g[0] = g0; m->g[1] = g1; m->g[2] = g2;
    ADD(m->mixed, 1); ADD(m->frames, n);
    return 1;
}
