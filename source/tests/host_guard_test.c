/* host_guard_test.c -- ExtendRR: host test of src/mods/guard, a TEMPO slider that does not follow a bump. First the sums, then
 * the module against a small stand-in player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include <sys/wait.h>
#include "../src/abi/rr108.h"
static long g_ms = 100000;
static long t_now(void) { return g_ms; }
#define xrr_now_ms t_now
static long t_play(void *pe, int ch); static int t_free(void *dj, int ch);
#undef A_PE_ISPLAY
#undef A_DJ_TEMPOFREE
#define A_PE_ISPLAY ((uintptr_t)t_play)
#define A_DJ_TEMPOFREE ((uintptr_t)t_free)
#include "../src/mods/guard/guard.c"

/* ------------------------------ the stand-in ------------------------------ */
static int p_play[2] = { 1, 1 }, p_free[2] = { 1, 1 }, p_keys, p_claims = 1, p_mods = 1; static char p_set[8] = "off", p_ro[16]; static int p_ro_n; static unsigned p_bad;
static xrr_onkey_fn p_key;
static long t_play(void *pe, int ch) { (void)pe; return p_play[ch]; }
static int t_free(void *dj, int ch) { (void)dj; return p_free[ch]; }
int xrr_mods_on(void) { return p_mods; }
int xrr_cfg(const char *k, char *v, size_t n) { if (strcmp(k, "tempo_guard")) return 0; snprintf(v, n, "%s", p_set); return 1; }
int xrr_onkey_install(void) { return p_keys; }
int xrr_onkey_claim(xrr_onkey_fn fn) { if (!p_claims) return -1; p_key = fn; return 0; }
void *xrr_dj(void) { return (void *)0x2a000; }
void xrr_say_deck(int d, const char *t) { p_ro_n++; snprintf(p_ro, sizeof p_ro, "%d %s", d + 1, t); }
int rrp_peek(uint32_t a, void *out, size_t n)
{
    static const uint32_t W[][2] = { GUARD_CODE }; unsigned w = 0x20000;
    if (n != 4) return -1;
    if (a != PE_CELL) { unsigned i = 0; while (i < sizeof W / sizeof *W && W[i][0] != a) i++; if (i == sizeof W / sizeof *W) return -1; w = (unsigned)W[i][1] ^ (a == p_bad); }
    memcpy(out, &w, 4); return 0;
}
static float move(int d, float v)                /* the slider; what the player gets */
{
    uint8_t b[40] = { 0 }; b[8] = 0x09; b[9] = 0x41; b[10] = (uint8_t)(d + 1); b[11] = 5; memcpy(b + 16, &v, 4);
    if (p_key && p_key(0x4109, (unsigned)d + 1, 5, b)) return 99;      /* never kept: the player sees each event */
    memcpy(&v, b + 16, 4); return v;
}
static float slide(int d, float from, float to) { float o = 0; int n = (int)(fabsf(to - from) * 500) + 1; for (int i = 1; i <= n; i++) { g_ms += 5; o = move(d, i == n ? to : from + (to - from) * (float)i / (float)n); } return o; }
static int is(float a, float b) { return fabsf(a - b) < 0.0002f; }
static void park(int d, float v) { p_play[d] = 0; move(d, v); p_play[d] = 1; g_ms += 40000; move(d, v); }      /* locked at v, the player has v */

int main(void)
{
    /* ---- the sums: 4000 hands, each 600 events ---- */
    unsigned r = 12345; int ok_step = 1, ok_way = 1, ok_range = 1, ok_end = 1; float worst = 0; long seen_held = 0, locks = 0;
    #define RND(n) ((r = r * 1103515245u + 12345u, r >> 16 & 0x7fff) % (n))
    for (int hand = 0; hand < 4000; hand++) {
        struct guard g; memset(&g, 0, sizeof g); long now = 1000; float v = (float)((int)RND(1001) - 500) / 500; int held;
        gu_slider(&g, v, now, 1, 10000, &held);
        for (int i = 0; i < 600; i++) {
            float goal = v, was = v, o = g.out; int on = g.on;
            if (RND(12) == 0) now += 9000 + (long)RND(3000); else now += 10;
            switch (RND(6)) { case 0: goal += (float)((int)RND(41) - 20) / 1000; break; case 1: goal += (float)((int)RND(5) - 2) / 1000; break; case 2: goal = 0; break; case 3: goal = RND(2) ? 1 : -1; break; default: goal += (float)((int)RND(9) - 4) / 500; }
            if (goal > v + 0.004f) goal = v + 0.004f;
            if (goal < v - 0.004f) goal = v - 0.004f;
            v = goal > 1 ? 1 : goal < -1 ? -1 : goal;
            float n = gu_slider(&g, v, now, 1, 10000, &held), dv = v - was, dn = n - o;
            if (fabsf(dn) > GU_STEEP * fabsf(dv) + 0.00002f) ok_step = 0;
            if (fabsf(dv) > 0.0005f && fabsf(dn) / fabsf(dv) > worst) worst = fabsf(dn) / fabsf(dv);
            if (dn * dv < -1e-9f) ok_way = 0;
            if (n < -1.00001f || n > 1.00001f) ok_range = 0;
            seen_held += held; locks += g.on && !on;
        }
        for (int i = 0; i < 600; i++) { v = v < 1 - 0.004f ? v + 0.004f : 1; gu_slider(&g, v, now += 10, 1, 10000, &held); }      /* to the very end without a rest */
        if (g.out != 1.0f && !(g.on && 1.0f - g.at < GU_BACK)) ok_end = 0;
    }
    CHECK(ok_step, "C1 2.4 million events, rests in between: the player's value never goes more than 3 times as far as the hand, so no jump");
    printf("INFO at most %.2f times as far, %ld locks, %ld events held\n", (double)worst, locks, seen_held);
    CHECK(ok_way, "C2 it never goes the other way than the hand"); CHECK(ok_range, "C3 it never leaves the slider's range");
    CHECK(ok_end && locks > 5000 && seen_held > 5000, "C4 moved to the end, the player has the end");

    /* ---- the module ---- */
    static const uint32_t W[][2] = { GUARD_CODE }; int ok = 1;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { fflush(stdout); pid_t c = fork(); if (!c) { p_bad = (unsigned)W[i][0]; _exit(guard_init() == -1 && log_has("TGUARD_REFUSED") == 1 ? 0 : 1); } int st = 1; waitpid(c, &st, 0); ok &= st == 0; }
    CHECK(ok, "R1 each word of the player, changed alone: refused, one line in the log");
    CHECK(!guard_init(), "R2 all as known: ready"); guard_poll(); CHECK(!p_key, "S1 off: it does not even see the keys");
    snprintf(p_set, sizeof p_set, "10"); guard_poll(); CHECK(p_key && log_has("TGUARD ready") == 1, "S2 switched on while the player runs: it has the keys");

    park(0, 0.3f); float o = slide(0, 0.3f, 0.335f); CHECK(is(o, 0.3f) && !strcmp(p_ro, "1 LOCKED"), "B1 a bump of 1.75 % of the way: the tempo stays, the screen says LOCKED");
    o = slide(0, 0.335f, 0.3f); CHECK(is(o, 0.3f), "B2 put back: nothing is left of it");
    o = slide(0, 0.3f, 0.345f); CHECK(o > 0.3f && o < 0.312f, "B3 moved on, just past it: the tempo begins to move from where it was");
    o = slide(0, 0.345f, 0.43f); CHECK(is(o, 0.43f), "B4 moved clearly: it has caught up with the slider");
    o = slide(0, 0.43f, 0.40f); CHECK(is(o, 0.40f), "B5 and follows it from there, small moves too");
    g_ms += 9000; o = slide(0, 0.40f, 0.41f); CHECK(is(o, 0.41f), "T1 9 s of rest with 10 set: still the slider's");
    g_ms += 10100; o = slide(0, 0.41f, 0.43f); CHECK(is(o, 0.41f), "T2 10 s: locked");
    for (int i = 0; i < 300; i++) { g_ms += 50; move(0, 0.43f + (i & 1 ? 0.002f : -0.002f)); } o = move(0, 0.43f); CHECK(is(o, 0.41f), "T3 it wavers for 15 s where the bump left it: still the old tempo");
    o = slide(0, 0.43f, 0.41f); CHECK(is(o, 0.41f), "T4 and back");
    p_play[0] = 0; move(0, 0.2f); p_play[0] = 1; for (int i = 0; i < 240; i++) { g_ms += 50; move(0, 0.2f + (i & 1 ? 0.002f : -0.002f)); }
    float w = move(0, 0.2f); o = slide(0, 0.2f, 0.23f); CHECK(is(o, w) || fabsf(o - 0.2f) < 0.003f, "T5 a slider that never stands quite still is locked all the same");
    park(0, 0.05f); o = slide(0, 0.05f, 0.0f); CHECK(o == 0.0f, "M1 to the middle from near it: exactly 0, not almost");
    park(0, 0.95f); o = slide(0, 0.95f, 1.0f); CHECK(o == 1.0f, "M2 to the end from near it: exactly the end");
    park(0, 0.0f); o = slide(0, 0.0f, -0.03f); CHECK(o == 0.0f, "M3 locked in the middle, a bump: 0 stays 0");
    park(1, -0.5f); o = slide(1, -0.5f, -0.45f); float half = o; g_ms += 11000; o = slide(1, -0.45f, -0.44f); CHECK(is(o, half), "L1 stopped on the way: locked with the tempo it has now, no jump to the slider");
    o = slide(1, -0.44f, -0.30f); CHECK(is(o, -0.30f), "L2 moved clearly from there: caught up");
    park(0, 0.3f); park(1, -0.5f); move(0, 0.3f); o = slide(0, 0.3f, 0.33f); half = slide(1, -0.5f, -0.53f);
    CHECK(is(o, 0.3f) && is(half, -0.5f) && is(slide(0, 0.33f, 0.31f), 0.3f), "L3 both decks locked, both bumped: each keeps its own tempo");

    park(0, 0.3f); p_play[0] = 0; o = slide(0, 0.3f, 0.31f); CHECK(is(o, 0.31f), "N1 the deck stands: the slider's at once");
    p_play[0] = 1; g_ms += 11000; p_free[0] = 0; o = slide(0, 0.31f, 0.32f); CHECK(is(o, 0.32f), "N2 SYNC has the tempo: the player gets the slider as it is, for its own pick-up"); p_free[0] = 1;
    park(0, 0.3f); slide(0, 0.3f, 0.345f); snprintf(p_set, sizeof p_set, "off"); o = slide(0, 0.345f, 0.35f); CHECK(o < 0.325f, "N3 switched off on the way: no jump, it still catches up");
    o = slide(0, 0.35f, 0.5f); g_ms += 60000; o = slide(0, 0.5f, 0.51f); CHECK(is(o, 0.51f), "N4 and then it never locks again");
    snprintf(p_set, sizeof p_set, "10"); p_mods = 0; g_ms += 60000; o = slide(0, 0.51f, 0.52f); CHECK(is(o, 0.52f), "N5 all mods off: the slider's"); p_mods = 1;
    uint8_t b[40] = { 0 }; float nan = NAN; memcpy(b + 16, &nan, 4); park(0, 0.52f); CHECK(!p_key(0x4109, 1, 5, b) && memcmp(b + 16, &nan, 4) == 0, "N6 a value that is no number: passed on as it came");
    o = slide(0, 0.52f, 0.54f); CHECK(is(o, 0.52f), "N6b and the lock is as it was");
    float v = 0.1f; memcpy(b + 16, &v, 4); p_key(0x4109, 3, 5, b); p_key(0x4109, 1, 0, b); p_key(0x4108, 1, 5, b); CHECK(!memcmp(b + 16, &v, 4), "N7 another deck, another kind of event, another key: not touched");
    park(0, 0.3f); p_ro_n = 0; for (int i = 0; i < 100; i++) { g_ms += 10; move(0, 0.32f + 0.0001f * (float)(i % 7)); } CHECK(p_ro_n >= 1 && p_ro_n <= 4, "N8 a bump that lasts a second: a few readouts, not a hundred");
    int n0 = h_nlog; for (int i = 0; i < 300; i++) { park(0, 0.3f); slide(0, 0.3f, 0.33f); } CHECK(h_nlog - n0 <= 30, "N9 300 bumps: a few lines in the log");
    g_ready = 0; p_key = NULL; p_claims = 0; guard_poll(); guard_poll(); CHECK(!p_key && log_has("TGUARD_REFUSED no place") == 1, "R3 no place left before the others: refused once, one line");
    RESULT();
}
