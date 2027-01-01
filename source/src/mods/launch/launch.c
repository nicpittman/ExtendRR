/* launch.c -- ExtendRR: launch on the bar. SHIFT + PLAY on a deck that stands still: it starts with the other deck's
 * next bar, from where it stands.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * launch_bar = on. The press is kept from the player; our thread follows the other deck on its beat grid
 * (launch_core.c says when) and makes the call the player's own PLAY key makes. Until then:
 *   PLAY again   starts at once, the player's own way;   CUE   calls it off and does nothing else;   a load   ends the wait.
 * The other deck stands still, or has no bars: the deck starts at once, as with PLAY alone. It stops while we
 * wait: nothing starts, "BAR OFF". With SYNC on the player lines the beats up afterwards, as after any start.
 * LAUNCH in the log says how far from the bar the deck really started.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ui/say.h"
#include "launch_deck.h"

#define IDLE_US   40000
#define STEP_US   4000
#define CHECK_US  8000                           /* after a start: 40 looks at where both decks are */
#define LEAD_US   6000                           /* from our call to the first sound: a guess, the log measures it */
#define LONGEST   12000                          /* ms: more than two bars at 50 BPM */
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);
typedef void  (*fn_play)(void *dj, int ch, int a, int b, int c, int e);
enum { IDLE, ARMED, FIRING };
static struct { volatile int st; uint32_t rec; } g_k[2];              /* rec: the track it was armed with */
static int g_ready, g_refused;

static int wanted(void) { return xrr_mods_on() && xrr_cfg_on("launch_bar", 0); }
static int cas(int d, int from, int to) { return __atomic_compare_exchange_n(&g_k[d].st, &from, to, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); }
static void *engine(void) { uint32_t e = 0; return rrp_peek_word(PE_CELL, &e) ? NULL : (void *)(uintptr_t)e; }
static int plays(void *pe, int d) { return (CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff) != 0; }

/* ------------------------------ the player's keys --------------------------- */
static int launch_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3], own[2], cue[2];
    (void)key;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if ((id != RRP_KEY_PLAY && id != RRP_KEY_CUE) || ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1;
    if (id == RRP_KEY_CUE) {                                         /* on its cue the player would play it out loud, elsewhere set a new cue */
        int off = op == RRP_OP_DOWN && cas(d, ARMED, IDLE);
        if (off) xrr_say_deck(d, "BAR OFF");
        return rrp_press(&cue[d], op, off);
    }
    int take = 0; void *pe;
    if (op == RRP_OP_DOWN && !cas(d, ARMED, IDLE) && (shift[1] || shift[2]) && wanted() && (pe = engine()) && !plays(pe, d) && plays(pe, d ^ 1) && (g_k[d].rec = rrp_deck_song(d)))
        take = cas(d, IDLE, ARMED);
    return rrp_press(&own[d], op, take);
}

/* -------------------------------- the other deck ---------------------------- */
static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(((struct ref *)ctx)->beats + 8 * i, out, 8); }
static int ref_open(struct ref *r, int d)
{
    uint32_t e = 0, b = 0, pl = 0, vt = 0, bp, w[6];
    memset(r, 0, sizeof *r);
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek_word(e + PE_PLAYERS, &b) || !b || rrp_peek_word(b + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return -1;
    bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl);
    if (!bp || rrp_peek(bp, w, sizeof w) || !w[0]) return -1;
    uint32_t a = w[BP_BEATS / 4], z = w[BP_BEATS / 4 + 1];
    if (!a || z <= a || (z - a) % 8) return -1;
    r->beats = a;
    r->g = (struct bm_grid){ .read = beat_read, .ctx = r, .n = (z - a) / 8, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    return 0;
}
static int64_t now_us(void) { int32_t t[2] = { 0, 0 }; syscall(263, 1, t); return (int64_t)t[0] * 1000000 + t[1] / 1000; }      /* clock_gettime(CLOCK_MONOTONIC), as in xrr_core.c: the player's C library has no 64-bit time */
static uint32_t bpm_of(int d, float (*read)(int, unsigned *, int *)) { unsigned raw = 0; int unit = 0; return read(d, &raw, &unit) > 0 ? raw * (unit == 10 ? 10u : 1u) : 0; }      /* x 100 */
static struct ln_sample look(struct ref *r, void *pe, int d)
{
    struct ln_sample s = { .now_us = now_us() };
    int32_t pos = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
    s.playing = plays(pe, d); s.bpm_x100 = bpm_of(d, rrp_deck_bpm);
    if (now_us() - s.now_us > 2000) return s;                        /* held up in between: this reading does not count */
    s.ok = 1;
    if (bm_grid_at(&r->g, pos, &s.beat_q16, &s.bar)) s.bar = 0;
    return s;
}

/* ---- the same for other modules (launch_deck.h) ---- */
int xrr_launch_ref(struct ref *r, int d) { return ref_open(r, d); }
int xrr_launch_look(struct ref *r, int d, struct ln_sample *s) { void *pe = engine(); if (pe) *s = look(r, pe, d); return pe ? 0 : -1; }
int32_t xrr_launch_pos(int d) { void *pe = engine(); return pe ? (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, d) : -1; }
int64_t xrr_launch_now(void) { return now_us(); }

/* ---------------------------------- a start --------------------------------- */
static int start(int d)
{
    uint32_t pl, inn, dj = 0; uint8_t f = 0;
    void *own = xrr_dj();
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_DJ, &dj) || rrp_peek(inn + PI_PLAY_FLAG, &f, 1) || !dj || (void *)(uintptr_t)dj != own) { xrr_log("LAUNCH deck %d: the player's engine is not where it should be, nothing started", d + 1); return -1; }
    CALL(fn_play, A_DJ_PLAY)(own, d, 0, 1, 0, f ^ 1);
    return 0;
}
static struct { int d, phase, n, looks, said; struct ref r; struct ln_wait w; int32_t from; long t0, waited; int64_t late; } g_j;       /* one at a time: the other deck has to play */
static unsigned end(int phase) { g_j.phase = phase; g_j.n = g_j.looks = 0; g_j.late = 0; return CHECK_US; }
static unsigned give_up(const char *why)
{
    if (cas(g_j.d, ARMED, IDLE)) { xrr_say_deck(g_j.d, "BAR OFF"); xrr_log("LAUNCH deck %d: given up, nothing started (%s)", g_j.d + 1, why); }
    return end(0);
}
static unsigned begin(void *pe, int d)
{
    struct ln_sample s = { 0 };
    memset(&g_j, 0, sizeof g_j); g_j.d = d; g_j.t0 = xrr_now_ms();
    if (!ref_open(&g_j.r, d ^ 1)) for (int i = 0; i < 5 && !s.ok; i++) s = look(&g_j.r, pe, d ^ 1);
    if (ln_aim(&g_j.w, &s, LEAD_US)) {                              /* no bars to wait for: PLAY as always */
        if (cas(d, ARMED, FIRING)) {
            int ok = !start(d); g_k[d].st = IDLE; xrr_say_deck(d, ok ? "NO BARS" : "BAR OFF"); if (ok) xrr_log("LAUNCH deck %d: deck %d has no bars, started at once", d + 1, 2 - d);
        }
        return end(0);
    }
    g_j.from = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
    g_j.phase = 1;
    return STEP_US;
}
static unsigned wait_bar(void *pe)
{
    int d = g_j.d, beats = 0; int64_t left = 0; char t[12];
    if (g_k[d].st != ARMED) return end(0);                           /* PLAY or CUE came */
    if (rrp_deck_song(d) != g_k[d].rec) return give_up("another track");
    if (plays(pe, d) || xrr_now_ms() - g_j.t0 > LONGEST) return give_up("it plays already, or too long");
    struct ln_sample s = look(&g_j.r, pe, d ^ 1);
    int rc = ln_step(&g_j.w, &s, &left, &beats);
    if (rc == LN_LOST) return give_up("the other deck stopped");
    if (rc == LN_WAIT) {
        if (beats != g_j.said) { g_j.said = beats; snprintf(t, sizeof t, "BAR IN %c", beats > 4 ? '4' : '0' + beats); xrr_say_deck(d, t); }
        return left < STEP_US ? left < 200 ? 200 : (unsigned)left : STEP_US;
    }
    if (!cas(d, ARMED, FIRING)) return end(0);
    int ok = !start(d);
    g_k[d].st = IDLE; g_j.waited = xrr_now_ms() - g_j.t0;
    xrr_say_deck(d, ok ? "ON BAR" : "BAR OFF");
    return end(ok ? 2 : 0);
}
/* how far from the bar it began: its own way since then against the other deck's */
static unsigned measure(void *pe)
{
    int d = g_j.d, on = plays(pe, d); int32_t p = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, d); struct ln_sample s = look(&g_j.r, pe, d ^ 1);
    uint32_t own = bpm_of(d, rrp_deck_bpm_grid), now = bpm_of(d, rrp_deck_bpm);      /* the slider or SYNC */
    if (++g_j.looks > 10 && on && s.ok && s.bar && s.bpm_x100 && p > g_j.from && own && now) {
        g_j.late += (s.beat_q16 - g_j.w.target) * (6000000000LL / s.bpm_x100) / 65536 - (int64_t)(p - g_j.from) * 10000 / 441 * own / now; g_j.n++;
    }
    if (g_j.looks < 40 && (on || g_j.looks < 10) && g_k[d ^ 1].st != ARMED) return CHECK_US;
    if (g_j.n) xrr_log("LAUNCH deck %d started %+ld us from the bar of deck %d (%d readings; waited %ld ms%s)", d + 1, (long)(g_j.late / g_j.n), 2 - d, g_j.n, g_j.waited, g_j.w.moved ? ", the other deck jumped meanwhile" : "");
    else xrr_log("LAUNCH deck %d: no reading after the start (waited %ld ms)", d + 1, g_j.waited);
    return end(0);
}
static unsigned launch_step(void)
{
    void *pe = engine();
    if (!pe) return IDLE_US;
    if (g_j.phase == 1) return wait_bar(pe);
    if (g_j.phase == 2) return measure(pe);
    for (int d = 0; d < 2; d++) if (g_k[d].st == ARMED) return begin(pe, d);
    return IDLE_US;
}
static void *launch_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("LAUNCH", "xrr-launch");
    for (;;) {
        unsigned us = launch_step();
        usleep(us);
    }
    return NULL;
}

/* ---------------------------------- the module ------------------------------ */
static int launch_init(void)
{
    static const uint32_t W[][2] = LAUNCH_WORDS;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("LAUNCH_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); return -1; }
    }
    return 0;
}
static void launch_poll(void)                    /* the keys and the thread come with the first ON */
{
    pthread_t th; pthread_attr_t at;
    if (g_ready || g_refused || !wanted()) return;
    g_refused = 1;
    if (xrr_onkey_install()) { xrr_log("LAUNCH_REFUSED no keys"); return; }
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (!pthread_create(&th, &at, launch_thread, NULL)) { g_ready = 1; g_refused = 0; xrr_onkey_subscribe(launch_key); xrr_log("LAUNCH ready: SHIFT + PLAY starts a deck with the other one's next bar"); }
    else xrr_log("LAUNCH_REFUSED no thread");
    pthread_attr_destroy(&at);
}
static void launch_live(int on) { if (on) launch_poll(); else for (int d = 0; d < 2; d++) cas(d, ARMED, IDLE); }
const xrr_module xrr_mod_launch = { .name = "launch_bar", .init = launch_init, .poll = launch_poll, .dynamic = 1, .live = launch_live };
