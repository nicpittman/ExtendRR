/* reverb_rest.c -- ExtendRR: the player's Beat FX REVERB rests once it has rung out (reverb_rest = on | off, default on).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * After Beat FX OFF the player lets the Reverb ring out, and then goes on calculating it for every block, without end: 10 to 13 % of the
 * processor that makes the sound (*seen* on a unit, test12), for something nobody hears any more. It never becomes exactly zero either:
 * it stays at about -738 dB, the edge of what its numbers can hold. So the silence is judged by level.
 *
 * SILENT is 1e-14, -280 dB. The outputs carry 24 bits, -138 dB. The player adds the effect to the song (song + effect, one float): from
 * -280 dB on that sum IS the song, bit for bit, unless the song itself is under -140 dB at that sample, and then both are 0 at the output.
 * -200 dB would not do: near its zero crossings a song is small enough for that to turn a last bit now and then.
 *
 * It rests only when for a whole second (HOLD, ten times the longest delay line), in every block:
 *   - Beat FX is OFF for it and nothing of the song goes in any more: with that the hall can only get quieter;
 *   - what it gives out and what it puts into each of its seven delay lines is under SILENT. The lines, because LEVEL/DEPTH may be at 0:
 *     then nothing comes out, and all of the hall is still in there;
 *   - not one word of the object has changed: no knob is on its way, no ramp runs.
 * From then on it is not called, and the block handed over is zeros. Nothing of it is changed: no line emptied, no flag set.
 *
 * It is called again from the very block on in which anything is different: ON, another type or channel, the BEAT buttons, TIME, LEVEL/DEPTH,
 * the percentage all write into the object first, and we compare every word of it before each block. It goes on where it was, with
 * its lines under -280 dB: no old tail, and no start of its own that could click.
 *
 * Sound thread: no lock, no memory, no log, no file. Switched off, nothing of this is called. Log: REVERB_REST (poll thread).
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "reverb_rest.h"

#define SILENT  1e-14f
#define HOLD    44100                            /* frames */
#define SAMPLED 64                               /* one block in so many is timed, while it rings out: two readings of the clock */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELAXED)
#define ADD(x, v) __atomic_fetch_add(&(x), (v), __ATOMIC_RELAXED)

typedef struct { uint8_t object[RV_BYTES], ramp[3][RV_RAMP_BYTES]; } look;
static struct {                                  /* the sound thread's alone */
    const void *self; look was;                  /* how it was when the quiet second began */
    unsigned quiet, tail, turn, round;           /* frames: quiet so far; since OFF. round: the g_round this belongs to */
    int rests;
} S;
static unsigned g_round;                         /* counts up with each switching on: what was found before counts no more */
static unsigned g_rests, g_calls, g_left, g_tail, g_us, g_timed;       /* sound thread to poll thread: times it went to rest, was called again; blocks left out; ms from OFF to rest; cost */

static int g_there;                              /* the player's code is the one we know */
static volatile int g_in;                        /* reverb() stands in the Reverb's place */

static const uint8_t *ramp(const void *self, int i) { return ((const uint8_t *const *)((const char *)self + RV_RAMPS))[i]; }
static int zero(const void *self, int at) { unsigned w; memcpy(&w, (const char *)self + at, 4); return !(w << 1); }      /* 0.0, or -0.0 */
static int same(const void *self)
{
    if (memcmp(self, S.was.object, RV_BYTES)) return 0;
    for (int i = 0; i < 3; i++) if (memcmp(ramp(self, i), S.was.ramp[i], RV_RAMP_BYTES)) return 0;
    return 1;
}
static void keep(const void *self)
{
    S.self = self;
    memcpy(S.was.object, self, RV_BYTES);
    for (int i = 0; i < 3; i++) memcpy(S.was.ramp[i], ramp(self, i), RV_RAMP_BYTES);
}
static int loud(const void *frames, int n)       /* by their bits: without the sign the larger number has the larger word, and what is no number the largest */
{
    const union { float f; unsigned u; } at = { SILENT };
    typedef unsigned __attribute__((may_alias)) word;
    const word *w = frames; unsigned most = 0;
    for (int i = 0; i < 2 * n; i++) { const unsigned a = w[i] & 0x7fffffffu; if (a > most) most = a; }
    return most >= at.u;
}
static int silent(const void *self, const float *out, int n)
{
    if (loud(out, n)) return 0;                  /* nearly always the answer: the lines are looked at in the last seconds only */
    for (int i = 0; i < RV_LINES; i++) if (loud(((const void *const *)((const char *)self + RV_SAVED))[i], n)) return 0;
    return 1;
}
static void reverb(void *self, const float *in, float *out, int n)
{
    if (S.round != GET(g_round)) { S.round = GET(g_round); if (S.rests) ADD(g_calls, 1); S.rests = 0; S.quiet = S.tail = 0; }
    if (S.rests) {
        if (self == S.self && same(self)) { memset(out, 0, (size_t)n * 8); ADD(g_left, 1); return; }
        S.rests = 0; S.quiet = S.tail = 0;
        ADD(g_calls, 1);
    }
    const int off = !U8(self, RV_ON) && zero(self, RV_SEND) && zero(self, RV_SEND_STEP);
    const long from = off && ++S.turn % SAMPLED == 0 ? xrr_span_clock() : 0;
    CALL(xrr_fx_exec, FN_BE_REVERB_EXEC)(self, in, out, n);
    if (from) { long us = xrr_span_clock() - from; if (us >= 0 && us < 100000) { ADD(g_us, (unsigned)us); ADD(g_timed, 1); } }
    if (!off) { S.quiet = S.tail = 0; return; }
    S.tail += (unsigned)n;
    if (!silent(self, out, n)) { S.quiet = 0; return; }
    if (!S.quiet || self != S.self || !same(self)) { keep(self); S.quiet = (unsigned)n; return; }
    S.quiet += (unsigned)n;
    if (S.quiet < HOLD) return;
    S.rests = 1;
    SET(g_tail, S.tail / 441 * 10);
    ADD(g_rests, 1);
}

int xrr_reverb_rest(unsigned *times, unsigned *blocks) { if (times) *times = GET(g_rests); if (blocks) *blocks = GET(g_left); return g_in && GET(g_rests) != GET(g_calls); }

/* ---- poll thread ---- */
static void say(void)                            /* only when it goes to rest or is used again, and once in 10 minutes of rest */
{
    static unsigned rests, calls, lines; static long told;
    const unsigned r = GET(g_rests), c = GET(g_calls), left = GET(g_left), timed = GET(g_timed), us = timed ? GET(g_us) / timed : 0;
    const long now = xrr_now_ms();
    const unsigned pct10 = us * 1000 / 1451, s = left / 689, saved = (unsigned)((unsigned long long)left * us / 1000000);      /* a block is 1451 us, 689 of them a second */
    if (r != rests) {
        if (++lines <= 200) xrr_log("REVERB_REST %u: silent %u.%u s after OFF, the player leaves it out from here on. A block of it took %u us, %u.%u %% of processor 2", r, GET(g_tail) / 1000, GET(g_tail) / 100 % 10, us, pct10 / 10, pct10 % 10);
        rests = r; told = now;
    }
    if (c != calls) { if (++lines <= 200) xrr_log("REVERB_REST %u: called again. So far %u s left out, %u s of processor 2 saved", c, s, saved); calls = c; told = now; }
    if (g_in && r != c && now - told > 600000) { xrr_log("REVERB_REST %u: still at rest. So far %u s left out, %u s of processor 2 saved", r, s, saved); told = now; }
}
static int rest_init(void)
{
    static const uint32_t CODE[][2] = RV_WORDS;
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(CODE[i][0], &w) == 0 && w == CODE[i][1]) continue;
        xrr_log("REVERB_REST_REFUSED 0x%x holds %08x, expected %08x: the Reverb stays as it is", (unsigned)CODE[i][0], (unsigned)w, (unsigned)CODE[i][1]);
        return -1;
    }
    g_there = 1;
    return 0;
}
static void rest_poll(void)
{
    const int on = g_there && xrr_mods_on() && xrr_cfg_on("reverb_rest", 1);
    say();                                       /* first what was, then what changes */
    if (on != g_in) {
        if (on && xrr_bfx_install()) { g_there = 0; xrr_log("REVERB_REST_REFUSED the Beat FX are not the player's known ones"); return; }
        if (on) ADD(g_round, 1);
        xrr_bfx_set_reverb(on ? reverb : NULL);
        g_in = on;
        xrr_log("REVERB_REST %s", on ? "on: the Beat FX REVERB rests once it has rung out" : "off: the player calculates it for ever, as always");
    }
}
static void rest_live(int on) { (void)on; }      /* that there is one lets the menu switch it (xrr_module_switch); rest_poll does it, right after this on the same thread */
/* def_on as rest_poll reads it, else the menu says OFF for what runs. Dynamic: always started, follows its setting itself; while that is off, no hook of it is in */
const xrr_module xrr_mod_reverb_rest = { "reverb_rest", 1, rest_init, rest_poll, 1, rest_live, NULL };
