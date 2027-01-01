/* host_fxtaps_test.c -- ExtendRR: what the pads of the FX page do to the Beat FX that are on (src/mods/beatx/fx_taps.c), and how much of the
 * player's own one is heard (fx_dry.h), on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Eight fingers by hand, then a million presses at random: whatever they do, what is on is a pair that can be, and with no pad down nothing
 * is left that nobody chose.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/beatx/fx_rack.c"
#include "../src/mods/beatx/fx_unit.c"
#include "../src/mods/beatx/fx_list.c"
#include "../src/mods/beatx/fx_ctl.c"
#include "../src/mods/beatx/fx_chain.c"
#include "../src/mods/beatx/fx_taps.c"
#include "../src/mods/beatx/fx_dry.h"

enum { DELAY, ECHO, SPIRAL, REVERB, PITCH, CRUSH, TRANS, GATE, ROLL, REVROLL, FILTER, FLANGER, SPACE, JET = 15 };      /* tiles */
static int done, bad;
static void check(int ok, const char *what) { done++; bad += !ok; printf("%s %s\n", ok ? "PASS" : "FAIL", what); }

static struct fx_taps T; static struct fx_pair P; static struct fx_join J; static long now, at[8]; static int one = 1, two = 1;
static void fresh(int how) { fx_taps_init(&T); P = FX_PAIR_NONE; one = how; two = 1; now += 5000; }
static int down(int pad, int cell) { now += 20; at[pad] = now; return fx_taps_down(&T, pad, cell, one, two, &P, &J, now); }
static int up(int pad, int ms) { now = at[pad] + ms > now ? at[pad] + ms : now + 1; return fx_taps_up(&T, pad, (int)(now - at[pad]), one, two, &P, now); }
static void tap(int pad, int cell) { down(pad, cell); up(pad, 100); }
static int is(int a, int b, int stand) { return P.a == a && P.b == b && P.stand == stand; }

static void fingers(void)
{
    fresh(1); tap(1, ECHO); check(is(ECHO, -1, -1), "a tap: that one is on"); tap(2, SPIRAL); check(is(SPIRAL, -1, -1), "another one tapped: just that one");
    tap(3, GATE); check(is(GATE, -1, -1), "   also where the two could play together"); tap(3, GATE); check(is(-1, -1, -1), "the same again: off");
    tap(1, ECHO); down(3, GATE); int with = is(GATE, -1, -1); up(3, 700); check(with && is(ECHO, -1, -1), "ECHO is on, TRANS GATE held: just that one, from the press on, and ECHO as before when let go");
    down(5, ROLL); with = is(ROLL, -1, -1); up(5, 700); check(with && is(ECHO, -1, -1), "ROLL held, which can not play beside it: in its place, and ECHO is back when let go");
    fresh(1); down(1, ECHO); down(3, REVERB); up(1, 90); up(3, 130); check(is(ECHO, SPACE, REVERB), "ECHO and REVERB pressed together: both stay on, ours plays the REVERB");
    check(fx_pair_has(&P, REVERB) && fx_pair_shown(&P, 1) == REVERB, "   and it is called REVERB"); tap(1, ECHO); check(is(REVERB, -1, -1), "   ECHO tapped: off, and REVERB is the player's own again");
    fresh(1); down(1, ECHO); down(3, REVERB); up(3, 90); up(1, 190); check(is(ECHO, SPACE, REVERB), "   whichever finger goes first");
    fresh(1); down(1, ECHO); now += 900; down(3, GATE); up(3, 90); check(is(ECHO, GATE, -1), "ECHO held, TRANS GATE tapped: both"); up(1, 1500); check(is(ECHO, GATE, -1), "   both stay when ECHO is let go");
    down(1, ECHO); now += 900; tap(3, GATE); up(1, 1300); check(is(ECHO, -1, -1), "ECHO held, TRANS GATE tapped again: that one goes, ECHO stays");
    down(1, ECHO); now += 900; tap(5, CRUSH); check(is(ECHO, CRUSH, -1), "   and CRUSH instead"); tap(6, FILTER); check(is(ECHO, FILTER, -1), "   and FILTER in its place: two at a time"); up(1, 2500);
    down(1, ECHO); down(6, FILTER); up(6, 90); up(1, 120); check(is(-1, -1, -1), "both that are on pressed together: both off");
    fresh(1); down(0, GATE); now += 100; down(3, CRUSH); now += 500; up(0, 0); int left = is(CRUSH, -1, -1); up(3, 0); check(left && is(-1, -1, -1), "two held, both long: each goes with its pad");
    fresh(1); down(0, ECHO); now += 250; down(3, GATE); up(0, 340); up(3, 200); check(is(ECHO, GATE, -1), "two together, a little slowly: both stay");
    fresh(1); tap(1, ECHO); down(1, ECHO); check(fx_taps_held(&T, &P) == ECHO, "ECHO is on and its pad is held: the knob is for ECHO"); fx_taps_set(&T, ECHO, two, &P); up(1, 900);
    check(is(ECHO, -1, -1) && fx_taps_held(&T, &P) < 0, "   set while it was held: it stays on when let go"); down(2, FILTER); fx_taps_set(&T, FILTER, two, &P); up(2, 900); check(is(FILTER, -1, -1), "   one that was held and set stays too");
    tap(2, FILTER); check(is(-1, -1, -1), "   a tap on it is off as ever");
    fresh(1); tap(1, ECHO); down(1, ECHO); check(is(-1, -1, -1), "ECHO is on, its pad goes down: off at once, not when it is let go"); up(1, 900); check(is(-1, -1, -1), "   and off it stays, held for long too");
    fresh(1); down(1, ECHO); down(3, REVERB); up(1, 90); up(3, 130); down(3, REVERB); with = is(ECHO, -1, -1); int set = fx_taps_set(&T, REVERB, two, &P); check(with && set && is(ECHO, SPACE, REVERB) && !fx_taps_set(&T, REVERB, two, &P), "ECHO and REVERB on, REVERB pressed: ECHO alone; the knob turned: both as they were, once"); up(3, 900); check(is(ECHO, SPACE, REVERB), "   and so it stays");
    fresh(1); tap(1, ECHO); down(1, ECHO); now += 60; down(3, GATE); check(is(ECHO, GATE, -1), "ECHO is on, its pad and TRANS GATE go down together: both"); up(1, 120); up(3, 130); check(is(ECHO, GATE, -1), "   and both stay");
    fresh(1); tap(1, ECHO); down(1, ECHO); P = FX_PAIR_NONE; P.a = CRUSH; fx_taps_set(&T, ECHO, two, &P); check(fx_pair_has(&P, ECHO) && fx_pair_has(&P, CRUSH), "another one is on by then: it comes back beside that"); up(1, 900);
    fresh(1); down(1, ECHO); down(3, REVERB); up(1, 90); up(3, 130); down(5, ROLL); with = is(ROLL, -1, -1); up(5, 700); check(with && is(ECHO, SPACE, REVERB), "ECHO and REVERB are on, ROLL held: just ROLL, and both are back when let go");
    fresh(1); down(1, ECHO); now += 120; down(3, GATE); up(1, 170); int fast = is(GATE, -1, -1); up(3, 100); check(fast && is(GATE, -1, -1), "one after the other, the first still down for a moment: just the second one");
    fresh(1); down(1, ECHO); now += 120; down(3, GATE); up(1, 170); up(3, 700); check(is(ECHO, -1, -1), "   and the second one held: the first is back when it is let go");
    fresh(1); down(1, ECHO); now += 120; down(3, GATE); up(3, 60); up(1, 260); check(is(ECHO, GATE, -1), "   the second one let go first: it was tapped beside a held one, both stay");
    fresh(1); down(1, ECHO); P = FX_PAIR_NONE; up(1, 90); check(is(-1, -1, -1), "FX ON/OFF pressed meanwhile: letting go brings nothing back");
    fresh(0); tap(1, ECHO); tap(3, GATE); check(is(ECHO, GATE, -1), "fx_tap = stack: a tap adds"); tap(5, CRUSH); check(is(ECHO, CRUSH, -1) && J.gone == GATE, "   the third takes the place of the second"); tap(1, ECHO); check(is(CRUSH, -1, -1), "   a tap on one that is on: that one off");
    fresh(0); tap(3, REVERB); tap(1, ECHO); check(is(ECHO, SPACE, REVERB), "   REVERB, then ECHO: the same two as the other way round");
    fresh(0); two = 0; tap(1, ECHO); tap(3, GATE); check(is(GATE, -1, -1) && J.why == FXJ_MEMORY, "no memory for two: the last one tapped"); down(1, ECHO); up(1, 900); check(is(GATE, -1, -1), "   held: as before when let go");
}
/* two stock effects at once */
static void stand_ins(void)
{
    static const int8_t OF[3][2] = { { TRANS, GATE }, { FLANGER, JET }, { REVERB, SPACE } }; int same = 1, right = 1, can = 0, all = 0; char t[96]; int fit = 1;
    for (int a = 0; a < FXT_N; a++) for (int x = 0; x < FXT_N; x++) {
        if (a == x || FX_TILE[a].ours >= 0 || FX_TILE[x].ours >= 0) continue;
        struct fx_join j = fx_join(a, -1, x, 2), k = fx_join(x, -1, a, 2); all++; can += j.stand >= 0;
        if (j.stand < 0) { right &= j.gone == a && j.why == FXJ_STOCK && j.a == x && j.b < 0; continue; }
        same &= j.a == k.a && j.b == k.b && j.stand == k.stand; int ok = 0; for (int i = 0; i < 3; i++) ok |= j.stand == OF[i][0] && j.b == OF[i][1];
        right &= ok && j.gone < 0 && fx_chain_can(j.a, j.b) && (j.stand == a || j.stand == x) && j.a != j.stand && (j.a == a || j.a == x);
        fx_join_says(t, sizeof t, &j, x); fit &= strstr(t, FX_TILE[(int)j.stand].name) && strlen(t) < sizeof t - 1;
    }
    printf("     %d of %d pairs of the player's own go together\n", can, all);
    check(right && can, "two stock effects: ours plays TRANS, FLANGER or REVERB beside the other one, or the first goes"); check(same, "   the same two whichever was first"); check(fit, "   and the line says so, in full");
}
static void many(void)
{
    unsigned r = 4711; int ok = 1, know = 1, clean = 1, quick = 1, back = 1; int pads = 0; uint8_t cell[8] = { 0 };
    #define R(n) (r = r * 1103515245u + 12345u, (int)(r >> 16 & 0x7fff) % (n))
    fresh(1);
    for (int i = 0; i < 1000000; i++) {
        int p = R(8); now += R(400);
        if (!(pads >> p & 1)) { cell[p] = (uint8_t)R(FXT_N); at[p] = now; int lit = fx_pair_has(&P, cell[p]); fx_taps_down(&T, p, cell[p], one, two, &P, &J, now); pads |= 1 << p; if (lit) quick &= !fx_pair_has(&P, cell[p]); else ok &= fx_pair_has(&P, cell[p]); }
        else { fx_taps_up(&T, p, (int)(now - at[p]), one, two, &P, now); pads &= ~(1 << p); }
        ok &= P.a >= -1 && (P.b < 0 || fx_chain_can(P.a, P.b)) && (P.stand < 0 || (P.b >= 0 && FX_TILE[(int)P.a].ours < 0 && FX_TILE[(int)P.stand].ours < 0));
        int h = fx_taps_held(&T, &P); know &= h < 0 || fx_pair_has(&P, h) || fx_taps_off(&T, h) != NULL;
        if (!R(50)) { int s = fx_taps_held(&T, &P); if (s >= 0) { fx_taps_set(&T, s, two, &P); back &= fx_pair_has(&P, s) && !fx_taps_off(&T, s); } }
        if (!R(300)) P = FX_PAIR_NONE;
        if (!pads) { clean &= fx_taps_held(&T, &P) < 0; if (!R(20)) { one = R(2); two = R(5) > 0; if (!two) P = FX_PAIR_NONE; } }
    }
    check(ok, "a million presses at random: what is on can be on, and a pressed one is"); check(quick, "   one that is on is off with its press"); check(back, "   and back when the hand on it sets it"); check(know, "   the held one is one that is on, or was until its press"); check(clean, "   no pad down, none held");
}
static void amount(void)
{
    static struct fx_dry d; static float a[2 * 64], b[2 * 64]; float step = 0, last = 0; int same = 1; d.mix = 1.f;
    #define BLOCK(part) do { for (int i = 0; i < 128; i++) a[i] = .1f; fx_dry_keep(&d, a, 64, part); for (int i = 0; i < 128; i++) a[i] = .9f; memcpy(b, a, sizeof a); fx_dry_mix(&d, a, 64, part, 44100.f); \
        for (int i = 0; i < 64; i++) { if (last > 0) step = fmaxf(step, fabsf(a[2 * i] - last)); last = a[2 * i]; } } while (0)
    for (int i = 0; i < 100; i++) { BLOCK(100); same &= !memcmp(a, b, sizeof a); } check(same, "the player's own effect at 100 %: not one bit is changed");
    for (int i = 0; i < 100; i++) BLOCK(50); check(fabsf(a[127] - .5f) < 1e-5f, "at 50 %: half of what it does");
    for (int i = 0; i < 100; i++) BLOCK(0); check(a[127] == .1f, "at 0 %: the song, bit for bit");
    for (int i = 0; i < 100; i++) BLOCK(100); check(!memcmp(a, b, sizeof a), "and back to 100 %: bit for bit again"); check(step < .001f, "on the way no step that clicks");
    BLOCK(30); float big[4]; memset(big, 0, sizeof big); fx_dry_mix(&d, big, 2, 30, 44100.f); check(big[0] == 0.f, "a block that was not kept is left alone");
}
/* how much of ours: percent of LEVEL/DEPTH, for the one alone */
static void of_ours(void)
{
    static struct fx_ctl C; float *mem = calloc(2, FX_MEM * sizeof *mem); fx_ctl_init(&C, mem);
    int whole = 1; for (int i = 0; i < FXL_N; i++) whole &= C.part[i] == 100; check(whole, "ours begin whole");
    fx_ctl_own(&C, GATE, SPACE); fx_ctl_take(&C, FXT_N + FX_OWN); struct fx_look k = { .on = 1, .trans = 1, .type = 2, .ch = FXC_DECK1, .level = .8f, .beats = 1.f, .at = { 0., 126.f, 1, 0 } };
    static float s[128]; C.part[FXL_SPACE] = 25; for (int i = 0; i < 50; i++) { for (int j = 0; j < 128; j++) s[j] = .2f; fx_ctl_run(&C, &k, 44100.f, s, 64); }
    check(fabsf(C.rack.p[0].want.level - .4f) < 1e-6f && fabsf(C.rack.p[1].want.level - .2f) < 1e-6f, "TRANS GATE and SPACE at 25 %: only SPACE gets less");
    int g = C.pick[FXL_TRANS_GATE], q = C.pick[FXL_SPACE], c = fx_ctl_choice(&C); fx_ctl_step(&C, FXL_SPACE, q ? -1 : 1);
    check(C.pick[FXL_SPACE] != q && C.pick[FXL_TRANS_GATE] == g && fx_ctl_choice(&C) == c, "BEAT with SPACE held: its room, and TRANS GATE keeps its pattern");
    int n = 0; for (int i = 0; i < 20; i++) fx_ctl_step(&C, FXL_TRANS_GATE, 1); n = fx_ctl_choice(&C); check(n == FX_LIST[FXL_TRANS_GATE].picks - 1, "BEAT with TRANS GATE held: its pattern, and it stops at the last one");
    check(!fx_ctl_step(&C, FXL_SWEEP, 1) && !fx_ctl_step(&C, -1, 1), "FILTER, or a stock effect: BEAT is a length, the player's"); free(mem);
}
int main(void)
{
    fingers(); stand_ins(); many(); amount(); of_ours();
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", done, bad);
    return bad != 0;
}
