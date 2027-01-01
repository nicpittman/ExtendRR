/* host_automixcuts_test.c -- ExtendRR: host test of AUTOMIX: it mixes, it does not cut. Each case is one from an evening on a
 * player (test10), where it changed songs at the end of one, or from one beat to the next, although a mix was possible.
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

static struct ssong SET[8];
static double worst; static int64_t from; static int bars, kind;
static void watch(void)                          /* the beats while both are heard */
{
    int o = S.m.cur, n = !o;
    if (S.m.st != MXS_MIX) return;
    from = S.m.plan.from; bars = S.m.plan.bars; kind = S.m.plan.kind;
    if (level(o) > .05 && level(n) > .05) { double off = fabs((double)(true_beat(n) - mx_beat_of(&S.m.plan, true_beat(o))) * 6e6 / 65536 / S.l.d[n].bpm_x100); if (off > worst) worst = off; }
}
static void two(double a, double b, int style) { make_song(&SET[0], a, 60, 0); make_song(&SET[1], b, 60, 0); make_song(&SET[2], a, 60, 0); make_song(&SET[3], b, 60, 0); sim_new(SET, 4, style); worst = 0; bars = kind = 0; S.each = watch; }
static void left(int d, double secs) { S.d[d].pos = on(d)->s.len_ms - secs * 1000; }
static int until(double most) { unsigned n = S.m.mixes + S.m.changes + S.m.ends; for (; most > 0 && S.m.mixes + S.m.changes + S.m.ends == n && S.m.st; most -= 100) run_ms(100); run_ms(3000); return S.m.mixes + S.m.changes + S.m.ends > n; }
static const char *how(void) { static char t[80]; snprintf(t, sizeof t, "%u mixes, %u clean changes, %u at the end", S.m.mixes, S.m.changes, S.m.ends); return t; }

int main(void)
{
    /* 71:36 on the player */
    two(120, 124, MX_SMOOTH); S.hand_ppm[0] = S.d[0].ppm = -33333; S.d[0].sync = S.d[1].sync = 1; S.reach = 1000000; run_ms(9000); until(400000);
    CHECK(S.m.mixes == 1 && !S.m.changes && worst < 25, "C1 SYNC is on, 120 plays at 116, the next one is 124: a mix, the player brings it to 116 anyway (%s, %.0f ms)", how(), worst);
    /* 81:12 */
    int n = 0; char t[400] = "";
    for (int i = 0; i < 12; i++) { two(120, 121, i % 2); run_ms(9000); left(0, 32); S.l.touch = MXT_FADER; S.l.touched = 1; run_ms(4000); S.l.touch = MXT_CUE; S.l.touched = 1; until(60000); n += S.m.mixes == 1; if (S.m.mixes != 1 && !t[0]) snprintf(t, sizeof t, "%s", how()); }
    CHECK(n == 12, "C2 something is prepared on the waiting deck until 28 s before the end: a mix all the same (%d of 12) %s", n, t);
    /* 64:54, and every jump */
    n = 0; t[0] = 0; int silent = 0;
    for (int i = 0; i < 30; i++) { two(120, 121, i % 2); run_ms(9000); S.silent = 0; left(0, 17 + i); until(80000); n += S.m.mixes == 1; silent += S.silent > 100; if (S.m.mixes != 1 && !t[0]) snprintf(t, sizeof t, "%s with %d s left", how(), 17 + i); }
    CHECK(n == 30 && !silent, "C3 the song jumps past its last place, 17 to 46 s are left: it mixes right away (%d of 30, %d with a hole) %s", n, silent, t);
    n = 0; t[0] = 0;
    for (int i = 0; i < 16; i++) { two(120, 121, MX_SMOOTH); run_ms(9000); S.silent = 0; left(0, 5 + i * .5); until(60000); n += S.m.mixes + S.m.changes == 1 && S.silent < 100; if (S.m.ends && !t[0]) snprintf(t, sizeof t, "%s with %.1f s left", how(), 5 + i * .5); }
    CHECK(n == 16, "C4 5 to 12 s are left: on a beat at least, never the end (%d of 16) %s", n, t);
    two(120, 121, MX_SMOOTH); for (int i = 0; i < 4000 && !(S.m.st == MXS_READY && S.m.planned && S.m.secs < 5); i++) run_ms(100);
    for (int i = 0; i < 5; i++) { S.d[0].pos -= 20000; run_ms(16000 + i * 150); S.d[0].pos += 6000; run_ms(500); }
    until(200000); CHECK(S.m.mixes == 1 && S.m.gave_up == 0, "C5 back and forth around the place, five times: nothing is given up, and then it mixes (%s)", how());
    /* tempo range WIDE: steps of 0.5 % */
    n = 0; double w = 0;
    for (int i = 0; i < 10; i++) { two(120 + i * .13, 122.7 - i * .3, i % 2); S.step_ppm = 5000; S.reach = 1000000; run_ms(9000); until(400000); n += S.m.mixes == 1; if (worst > w) w = worst; }
    CHECK(n == 10 && w < 25, "C6 tempo range WIDE: a mix, the beats stay together with its coarse steps (%d of 10, %.0f ms at worst)", n, w);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
