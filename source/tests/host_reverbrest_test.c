/* host_reverbrest_test.c -- ExtendRR host test: the Beat FX REVERB rests once it has rung out (src/mods/rest/reverb_rest.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real module against a stand-in for the player's Reverb: a hall that gets quieter by a tenth in each block. Whether the real one
 * sounds the same is not for here: that was compared in the emulator, with the player's own code. */
#include "host.h"
/* the same places, with room for this machine's pointers */
#undef RV_BYTES
#undef RV_ON
#undef RV_RAMPS
#undef RV_SAVED
#undef RV_SEND
#undef RV_SEND_STEP
#undef FN_BE_REVERB_EXEC
#define RV_BYTES     sizeof(hall)
#define RV_ON        offsetof(hall, on)
#define RV_RAMPS     offsetof(hall, ramp)
#define RV_SAVED     offsetof(hall, saved)
#define RV_SEND      offsetof(hall, send)
#define RV_SEND_STEP offsetof(hall, step)
#define FN_BE_REVERB_EXEC player_reverb
typedef struct { void *vt; unsigned char on, pad[7]; void *ramp[3]; float *saved[7]; float send, step, level; int percent; } hall;
static int h_calls, h_nan; static float h_energy;      /* the hall's own state is not in the object: it is in the lines */
static void player_reverb(void *self, const float *in, float *out, int n)
{
    hall *h = self; (void)in; h_calls++;
    if (h->on) h_energy = 1;
    for (int i = 0; i < 2 * n; i++) { out[i] = i & 1 ? -h_energy * h->level : h_energy * h->level; for (int l = 0; l < 7; l++) h->saved[l][i] = l == 6 ? h_energy : 0; }
    if (h_nan) out[5] = NAN;
    if (h_energy > 1e-30f) h_energy *= 0.9f;           /* it stays there: never zero, as the player's */
}
static long t_clock(void) { static long t; return t += 90; }      /* each block takes 90 us */
#define xrr_span_clock t_clock
#include "../src/mods/rest/reverb_rest.c"

static int c_on, c_mods = 1, b_refuse, b_installed; static xrr_fx_exec b_fn;
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "reverb_rest") ? c_on : def; }
int xrr_mods_on(void) { return c_mods; }
int xrr_bfx_install(void) { b_installed++; return b_refuse ? -1 : 0; }
void xrr_bfx_set_reverb(xrr_fx_exec fn) { b_fn = fn; }
static uint32_t p_wrong;                               /* this address holds something else */
int rrp_peek(uint32_t at, void *to, size_t n)
{
    unsigned *w = to; if (n != 4) return -1;
    static const uint32_t CODE[][2] = RV_WORDS;
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) if (CODE[i][0] == at) { *w = at == p_wrong ? 1 : CODE[i][1]; return 0; }
    return -1;
}

#define N 64
static unsigned char ramps[3][RV_RAMP_BYTES]; static float saved[7][2 * N], in[2 * N], out[2 * N]; static hall H, H2;
static void block(hall *h) { memset(out, 0x55, sizeof out); (b_fn ? b_fn : player_reverb)(h, in, out, N); }
static int zeros(void) { for (int i = 0; i < 2 * N; i++) if (out[i] != 0) return 0; return 1; }
static int ring_out(hall *h) { for (int i = 1; i <= 5000; i++) { int c = h_calls; block(h); if (h_calls == c) return i; } return 0; }      /* the first block it is left out in */
static void fresh(void) { H.on = 1; H.send = 1; block(&H); H.on = 0; H.send = 0; }
static void make(hall *h) { memset(h, 0, sizeof *h); for (int i = 0; i < 3; i++) h->ramp[i] = ramps[i]; for (int i = 0; i < 7; i++) h->saved[i] = saved[i]; h->level = 0.5f; h->percent = 50; }

int main(void)
{
    char say[120]; const xrr_module *m = &xrr_mod_reverb_rest;
    make(&H); make(&H2);
    p_wrong = 0x6ee38u; CHECK(m->init() == -1 && log_has("REVERB_REST_REFUSED 0x"), "RV1 one word of the player's code is another: refused, with its place");
    c_on = 1; m->poll(); CHECK(!b_fn && !b_installed, "RV2 and then nothing is put in, also when it is switched on");
    c_on = 0; p_wrong = 0; CHECK(m->init() == 0, "RV3 the player's code as we know it");
    m->poll(); fresh(); for (int i = 0; i < 4000; i++) block(&H);
    CHECK(!b_fn && !b_installed && h_calls == 4001 && m->def_on, "RV4 on as it comes; switched OFF: nothing is put in, every block is the player's");

    c_on = 1; m->poll(); CHECK(b_fn && b_installed == 1 && log_has("REVERB_REST on"), "RV5 ON: it stands in the Reverb's place");
    h_calls = 0; fresh(); int at = ring_out(&H);
    snprintf(say, sizeof say, "RV6 after OFF it is called until a whole second was silent: %d blocks", at);
    CHECK(at == 305 + 690 + 1, say);                  /* loud for 305 (0.9^306 < 1e-14), 690 make the second, and the next is left out */
    CHECK(zeros() && xrr_reverb_rest(NULL, NULL), "RV7 left out: the block is zeros, and it says that it rests");
    int c = h_calls; for (int i = 0; i < 10000; i++) block(&H);
    CHECK(h_calls == c && zeros(), "RV8 and stays out");
    m->poll(); CHECK(log_has("REVERB_REST 1: silent") && log_has("A block of it took 90 us, 6.2 % of processor 2"), "RV9 the log says when, and what a block of it took");

    int woke = 0, all = 0;                             /* every byte of it, one at a time, put back at once */
    for (unsigned i = 0; i < sizeof H; i++) {
        if (i >= RV_RAMPS && i < RV_SEND) continue;    /* the pointers: next */
        c = h_calls; ((unsigned char *)&H)[i] ^= 4; xrr_fx_exec f = b_fn; f(&H, in, out, N); ((unsigned char *)&H)[i] ^= 4; all++; woke += h_calls == c + 1;
        h_energy = 1e-30f; H.on = 0; if (!ring_out(&H)) break;
    }
    snprintf(say, sizeof say, "RV10 any byte of it changed: called in that very block (%d of %d)", woke, all); CHECK(woke == all && all == sizeof H - 10 * sizeof(void *), say);
    woke = 0; for (int r = 0; r < 3; r++) for (int i = 0; i < RV_RAMP_BYTES; i++) { c = h_calls; ramps[r][i] ^= 1; block(&H); woke += h_calls == c + 1; ring_out(&H); }
    CHECK(woke == 3 * RV_RAMP_BYTES, "RV11 and any byte of its three ramps");
    c = h_calls; H.on = 1; H.send = 1; block(&H); CHECK(h_calls == c + 1 && out[0] == 0.5f, "RV12 ON again: it sounds in that very block");
    for (int i = 0; i < 3000; i++) block(&H);
    CHECK(h_calls == c + 3001, "RV13 while it is ON it is never left out");
    h_energy = 0; H.on = 0; H.send = 0.5f; for (int i = 0; i < 3000; i++) block(&H);
    CHECK(h_calls == c + 6001, "RV14 nor while something still goes in");

    fresh(); H.level = 0; c = h_calls; for (int i = 0; i < 250; i++) block(&H);
    CHECK(zeros() && h_calls == c + 250, "RV15 LEVEL/DEPTH at 0: nothing comes out, but the hall is full: called"); at = ring_out(&H);
    CHECK(at + 250 == 305 + 690 + 1, "RV16 and left out only when the lines are silent too"); H.level = 0.5f;
    h_nan = 1; ring_out(&H); c = h_calls; for (int i = 0; i < 3000; i++) block(&H); CHECK(h_calls == c + 3000, "RV17 what is no number is not silence"); h_nan = 0;
    ring_out(&H); c = h_calls; block(&H2); CHECK(h_calls == c + 1, "RV18 another object: called");
    ring_out(&H2); c_mods = 0; m->poll(); c = h_calls; for (int i = 0; i < 100; i++) block(&H2);
    CHECK(!b_fn && h_calls == c + 100 && !xrr_reverb_rest(NULL, NULL) && log_has("REVERB_REST off"), "RV19 all mods off: the player calculates it again");
    c_mods = 1; m->poll(); at = ring_out(&H2); snprintf(say, sizeof say, "RV20 on again: a whole second first, %d blocks", at); CHECK(at >= 689 && at < 700, say);
    m->poll(); CHECK(log_has("called again. So far"), "RV21 the log says how much was left out");
    c_on = 0; m->poll(); b_refuse = 1; c_on = 1; m->poll(); m->poll();
    CHECK(!b_fn && log_has("REVERB_REST_REFUSED the Beat FX") == 1, "RV22 the Beat FX are not the known ones: refused, once");
    RESULT();
}
