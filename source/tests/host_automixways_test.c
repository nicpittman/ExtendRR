/* host_automixways_test.c -- ExtendRR: host test of how a song changes to the next one: MANUAL, JUST START or MIX (auto_change).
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

static struct ssong SET[8]; static double both;
static void watch(void) { if (S.d[0].plays && S.d[1].plays && level(0) > .05 && level(1) > .05) both++; }
static void ways(int change) { for (int i = 0; i < 6; i++) make_song(&SET[i], 120 + i % 3, 60, 0); sim_new(SET, 6, MX_QUICK); S.l.change = (uint8_t)change; S.each = watch; both = 0; run_ms(9000); }
static void left(int d, double secs) { S.d[d].pos = on(d)->s.len_ms - secs * 1000; }
static void hand_plays(int d) { S.d[d].armed = 1; S.d[d].start_at = S.t + 1; S.l.touch = MXT_PLAY; S.l.touched = (uint8_t)d; run_ms(300); }
static unsigned done(void) { return S.m.mixes + S.m.changes + S.m.ends; }

int main(void)
{
    ways(MXC_START); left(0, 60); S.silent = 0; run_ms(50000); int none = !done() && !S.d[1].plays; run_ms(14000);
    CHECK(none && S.m.ends == 1 && !both && S.silent < 200 && S.d[1].plays && S.m.st >= MXS_PICK, "W1 JUST START: nothing before the end, then the next one at once (%.0f ms of silence)", S.silent);
    run_ms(9000); CHECK(S.m.st == MXS_READY && S.d[0].there && !S.d[0].plays && S.d[0].song == 2, "W2 and the one after that stands on the other deck");
    ways(MXC_START); left(0, 100); S.l.soon = 1; run_ms(60000); CHECK(S.m.mixes == 1 && both > 5000, "W3 MIX NOW there: this once it mixes (%u mixes, %.0f ms together)", S.m.mixes, both);
    left(S.m.cur, 30); both = 0; run_ms(35000); CHECK(S.m.mixes == 1 && S.m.ends == 1 && !both, "W4 the next change is JUST START again");

    ways(MXC_HAND); unsigned loads = (unsigned)S.loads; left(0, 30); run_ms(29000); int ready = S.m.st == MXS_READY && S.d[1].there && !S.d[1].plays; run_ms(60000);
    CHECK(loads == 1 && ready && !S.d[1].plays && !done() && S.m.st == MXS_READY && S.loads == 1, "W5 MANUAL: the next song is loaded, and nothing starts, also a minute after the end");
    CHECK(S.d[1].ppm == 0 && S.d[0].ppm == 0 && S.d[1].vol.now == 1 && S.d[1].bass.now == 1 && !S.d[1].sync, "W5b and nothing of that deck is touched: its tempo, its sound (ppm %.0f and %.0f, level %.2f, sync %d)", S.d[0].ppm, S.d[1].ppm, S.d[1].vol.now, S.d[1].sync);
    hand_plays(1); run_ms(15000); CHECK(S.d[1].plays && S.m.cur == 1 && S.m.st == MXS_READY && S.loads == 2 && S.d[0].song == 2, "W6 PLAY on that deck: it runs, and another one is loaded on the free deck (state %d, %d loads)", S.m.st, S.loads);
    hand_plays(0); run_ms(20000); int kept = S.d[0].plays && S.d[1].plays && level(0) == 1 && level(1) == 1; S.d[1].plays = 0; S.d[1].armed = 0; S.l.touch = MXT_PLAY; S.l.touched = 1; run_ms(15000);
    CHECK(kept && S.d[0].plays && S.m.cur == 0 && S.loads == 3 && S.m.st == MXS_READY && S.clicks == 0, "W7 a mix by hand: both play as they are, and when one is out the next one is loaded there (kept %d, state %d, %d loads, %d clicks)", kept, S.m.st, S.loads, S.clicks);
    S.l.soon = 1; both = 0; run_ms(60000); CHECK(S.m.mixes == 1 && both > 5000, "W8 MIX NOW there: this once it mixes");

    ways(MXC_MIX); left(0, 100); S.l.change = MXC_HAND; run_ms(120000); CHECK(!done() && !S.d[1].plays && S.m.st == MXS_READY, "W9 MIX, then MANUAL before the place: it does not mix");
    ways(MXC_HAND); left(0, 100); run_ms(2000); S.l.change = MXC_MIX; run_ms(100000); CHECK(S.m.mixes == 1, "W10 MANUAL, then MIX: it mixes at the next good place");
    int bad = 0; for (int i = 0; i < 60; i++) { ways(MXC_MIX); left(0, 80); run_ms(1000 * i); int st = S.m.st; S.l.change = i & 1 ? MXC_HAND : MXC_START; run_ms(500); if (st == MXS_MIX && S.m.st != MXS_MIX && S.m.st != MXS_OUT && S.m.st != MXS_PICK) bad++; run_ms(1000); if (S.clicks || S.loud_max > 2.1) bad++; }
    CHECK(!bad, "W11 changed at any moment: a mix that runs is finished, no click, nothing louder (%d bad)", bad);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
