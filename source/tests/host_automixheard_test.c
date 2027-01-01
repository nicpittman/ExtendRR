/* host_automixheard_test.c -- ExtendRR: host test of AUTOMIX: what counts is what can be heard, not what runs. A deck whose
 * fader is down is out; a short cut is not; the same with TRIM and the crossfader, and in all three ways to change songs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks, fails;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
#include "../src/mods/practice/bm_grid.c"
#include "automix_sim.h"
const char *__asan_default_options(void); const char *__asan_default_options(void) { return "detect_stack_use_after_return=0"; }

static struct ssong SET[5];
static double hole, most; static int cut;                            /* ms in which nobody heard anything, in one piece; a song stopped while it was heard */
static int was[2];
static void each(void)
{
    double all = level(0) + level(1);
    hole = all < .02 ? hole + 1 : 0; if (hole > most) most = hole;
    for (int d = 0; d < 2; d++) { if (was[d] && !S.d[d].plays && S.d[d].pos < on(d)->s.len_ms - 50 && S.d[d].level * S.d[d].vol.now > 3 && !S.d[d].shut) cut++; was[d] = S.d[d].plays; }
}
/* both decks run: c in the first part of its song, the other one at that share of its own; levels 0 .. 256 */
static void two(int c, double other, int lev_c, int lev_o)
{
    for (int i = 0; i < 5; i++) make_song(&SET[i], 124 + i * .4, 96, 0);
    sim_new(SET, 5, MX_QUICK); S.each = each; S.next = 2; hole = most = 0; cut = was[0] = was[1] = 0;
    struct sdeck *a = &S.d[c], *b = &S.d[!c];
    a->song = 0; b->song = 1; a->there = b->there = a->plays = b->plays = a->armed = b->armed = 1; a->rec = 1; b->rec = 2;
    a->pos = SET[0].s.len_ms * .2; b->pos = SET[1].s.len_ms * other; a->level = lev_c; b->level = lev_o;
}
static double until(int st, double ms) { double t = S.t; while (S.m.st != st && S.t - t < ms) run_ms(20); return S.m.st == st ? (S.t - t) / 1000 : -1; }
static void hand(int what, int d) { S.l.touch = (uint8_t)what; S.l.touched = (uint8_t)d; run_ms(60); }
static void fader(int d, int to) { S.d[d].level = to; hand(MXT_FADER, d); }
static double left(int d) { return (on(d)->s.len_ms - S.d[d].pos) / 1000; }
/* one song plays, the next one is loaded and stands there */
static void one(int change) { two(0, 0, 256, 256); S.d[1].plays = S.d[1].armed = S.d[1].there = 0; S.next = 1; S.l.change = (uint8_t)change; until(MXS_READY, 15000); run_ms(500); }
/* and then the hand starts it, its fader down or up */
static void starts(int lev) { S.d[1].level = lev; S.d[1].armed = S.d[1].plays = 1; hand(MXT_PLAY, 1); }

int main(void)
{
    double t; int n = 0, ok;
    for (int c = 0; c < 2; c++) {                /* switched on while both run */
        two(c, .7, 256, 0); t = until(MXS_READY, 15000); ok = t >= 3 && S.m.cur == c && S.d[c].plays && !S.d[!c].plays && S.d[!c].song == 2 && !cut;
        S.d[!c].level = 256; t = until(MXS_MIX, 300000); n += ok && t > 0 && S.m.cur == c && !cut && most < 20;
    }
    CHECK(n == 2, "H1 both run and one fader is down: that deck is the free one, on it comes the next song, and it is mixed in");
    two(0, .7, 256, 256); run_ms(20000); CHECK(S.m.st == MXS_SETUP && S.m.problem == MXP_TWO && !S.loads, "H2 both are heard: it waits");
    fader(1, 0); run_ms(1500); fader(1, 256); run_ms(6000); CHECK(S.m.st == MXS_SETUP && !S.loads, "H3 a cut of a second and a half does not count");
    fader(1, 0); t = until(MXS_PICK, 9000); CHECK(t > 2.5 && t < 4 && S.m.cur == 0, "H4 down for good: after three seconds (%.1f)", t);
    two(0, .7, 256, 0); S.d[1].side = 1; t = until(MXS_READY, 15000); CHECK(t > 0 && S.m.cur == 0, "H5 the same with the crossfader");
    two(0, .7, 256, 256); S.d[1].shut = 1; t = until(MXS_READY, 15000); CHECK(t > 0 && S.m.cur == 0 && S.d[1].song == 2, "H6 and with TRIM, its fader up");
    two(0, .1, 256, 0); t = until(MXS_READY, 15000); CHECK(t > 0 && S.d[1].song == 1 && S.d[1].pos == SET[1].cue_ms && S.next == 2, "H7 a song in its first half that nobody heard: it is the next one, from its beginning");
    two(0, .7, 0, 0); run_ms(20000); CHECK(S.m.st == MXS_SETUP && !S.loads && !S.stops_by_us[0] && !S.stops_by_us[1], "H8 both down: nothing is touched");

    n = 0; double at[3] = { 0 };
    for (int way = MXC_MIX; way <= MXC_HAND; way++) {                /* a mix by hand; the old one is brought out and runs on */
        one(way); starts(0); run_ms(3000); for (int v = 0; v <= 256; v += 32) { fader(1, v); run_ms(300); } run_ms(20000);
        ok = S.m.st == MXS_YOURS && !S.m.wait && S.d[0].plays && S.d[1].plays; for (int v = 256; v >= 0; v -= 32) { fader(0, v); run_ms(300); }
        t = S.t; run_ms(4000); ok = ok && S.m.st == MXS_YOURS && S.m.wait; until(MXS_PICK, 20000); at[way] = (S.t - t) / 1000;
        until(MXS_READY, 15000); n += ok && S.m.cur == 1 && S.d[1].plays && !S.d[0].plays && S.d[0].song == 2 && !cut && most < 20;
    }
    CHECK(n == 3 && at[0] > 7 && at[0] < 9 && at[1] < 9 && at[2] < 9, "H9 MIX, JUST START, MANUAL: a mix by hand, the old song runs on with its fader down: %.1f s after the last touch the next one comes there", at[0]);
    one(MXC_MIX); starts(256); run_ms(10000); S.d[0].side = 1; fader(0, 0); run_ms(12000); ok = S.m.st == MXS_YOURS && S.m.wait; until(MXS_PICK, 20000);
    CHECK(ok && S.m.cur == 1, "H10 only the crossfader hides it: a longer rest, it may be a long cut");
    one(MXC_MIX); starts(256); run_ms(10000); fader(0, 0); run_ms(5000); ok = S.m.wait > 0; fader(0, 256); run_ms(20000);
    CHECK(ok && S.m.st == MXS_YOURS && !S.m.wait && S.d[0].plays && S.d[1].plays && S.d[0].vol.now == 1, "H11 the fader is up again while it counts: it stays the hand's, both play on");

    one(MXC_MIX); starts(0); run_ms(40000); ok = S.m.st == MXS_YOURS && S.m.beside == 2 && !S.m.wait && S.d[1].plays;
    CHECK(ok && left(0) > 60, "H12 the next song started for the headphones, its fader down: it is left alone, and it says so");
    while (left(0) > 46) run_ms(200);
    ok = S.d[1].plays && S.d[1].pos > SET[1].s.len_ms / 2; until(MXS_READY, 20000); ok = ok && S.m.cur == 0 && S.d[1].song == 1 && S.d[1].pos == SET[1].cue_ms; fader(1, 256); t = until(MXS_MIX, 60000);
    CHECK(ok && t > 0 && !cut && most < 20, "H13 until the other one has 45 s left: then it is made ready, from its beginning, and mixed");
    one(MXC_MIX); starts(0); run_ms(9000); S.l.push = 1; run_ms(60); until(MXS_READY, 9000); CHECK(S.m.st == MXS_READY && S.d[1].song == 1 && S.d[1].pos == SET[1].cue_ms, "H14 or with PUSH, at once");

    one(MXC_MIX); S.d[1].level = 0; S.l.problem = MXP_FADER2; until(MXS_START, 400000 > left(0) * 1000 ? left(0) * 1000 - 9000 : 1000);
    CHECK(S.m.st == MXS_READY && S.m.problem == MXP_FADER2 && !S.m.wait && S.d[0].plays && !S.plays_by_us[1], "H15 the loaded deck's fader is down: no mix, and it says which one to push up");
    S.d[1].level = 256; S.l.problem = 0; t = until(MXS_START, 12000); CHECK(t >= 0, "H16 pushed up: it comes");

    n = 0;
    for (int way = MXC_MIX; way <= MXC_HAND; way++) {                /* the only song that is heard goes: nothing starts by itself, not even when it has ended */
        one(way); int plays = S.plays_by_us[1]; fader(0, 0); run_ms(1500); ok = !S.m.dark; run_ms(2500); ok = ok && S.m.dark; while (left(0) > 1) run_ms(500);
        run_ms(30000); ok = ok && S.m.st == MXS_READY && S.m.dark && !S.d[0].plays && S.plays_by_us[1] == plays && S.loads == 1;
        S.l.soon = 1; run_ms(60); t = until(MXS_READY, 15000); n += ok && S.plays_by_us[1] == plays + 1 && S.m.cur == 1 && S.d[1].plays && S.d[0].song == 2 && !S.d[0].plays;
    }
    CHECK(n == 3, "H17 the only song goes down: nothing starts by itself, not at its place and not after its end, in all three ways; PUSH starts the next one");
    one(MXC_MIX); fader(0, 0); run_ms(5000); S.l.soon = 1; run_ms(400); until(MXS_READY, 15000); CHECK(S.m.cur == 1 && S.d[1].plays && S.d[0].song == 2 && !S.d[0].plays && !cut, "H18 PUSH while it still runs unheard: the next one at once, and the silent one is taken off");
    one(MXC_MIX); int64_t from = S.m.plan.from; fader(0, 0); run_ms(5000); ok = S.m.dark && !S.m.planned; fader(0, 256); run_ms(12000);
    CHECK(ok && S.m.st == MXS_READY && !S.m.dark && S.m.planned && S.m.plan.from == from && !S.plays_by_us[1], "H19 up again: back to the same plan");
    one(MXC_MIX); S.d[1].level = 0; fader(0, 0); S.l.problem = MXP_FADERS; run_ms(30000); CHECK(S.m.st == MXS_READY && !S.m.dark && !S.plays_by_us[1], "H20 both down: nothing starts, and what is wrong is said");
    one(MXC_MIX); fader(0, 0); run_ms(5000); while (left(0) > 1) run_ms(500); run_ms(9000); ok = S.m.dark; fader(0, 256); t = until(MXS_PICK, 5000); CHECK(ok && t >= 0 && S.d[1].plays, "H21 its fader up after its end: the song is out as always, and the next one starts");
    n = 0;
    for (int way = MXC_MIX; way <= MXC_HAND; way++) { one(way); fader(0, 0); run_ms(5000); ok = S.m.dark; starts(256); t = until(MXS_READY, 30000); n += ok && t >= 0 && S.m.cur == 1 && S.d[1].plays && !S.d[0].plays && S.d[0].song == 2; }
    CHECK(n == 3, "H22 while it waits the hand presses PLAY on the next one: it goes on from there, and loads the next song on the silent deck (%d)", n);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
