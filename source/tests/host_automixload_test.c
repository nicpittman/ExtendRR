/* host_automixload_test.c -- ExtendRR: host test of AUTOMIX and a LOAD by hand: the song somebody loads on the free deck is the next one, whatever
 * Automix had chosen, was loading or was about to start there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The evening of 26 December 2026: Automix loaded its first song, LOAD came 0.4 s later and was lost. That the press is kept is
 * src/platform/load_hand.h's (host_loadhand_test.c); here is what Automix makes of it.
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

#define HERS 7
static struct ssong SET[8]; static double heard; static int other;
static void watch(void) { if (S.d[1].plays && level(1) > 0) heard++; if (S.d[1].plays && S.d[1].song != HERS && level(1) > 0) other++; }        /* deck 2: heard at all; and with a song that is not the DJ's */
static void party(int cue_off) { for (int i = 0; i < 8; i++) make_song(&SET[i], 120 + i % 3, 60, 0); sim_new(SET, 7, MX_QUICK); S.auto_start = cue_off; S.each = watch; heard = other = 0; }
static void left(int d, double secs) { S.d[d].pos = on(d)->s.len_ms - secs * 1000; }
static int stands(void) { return S.m.st == MXS_READY && S.d[1].there && S.d[1].song == HERS && !S.d[1].plays && S.m.rec[1] == S.d[1].rec && S.d[1].vol.now == 1; }
static void until_loads(void) { for (int i = 0; i < 4000 && !S.d[1].loading; i++) run_ms(5); }

int main(void)
{
    for (int off = 0; off < 2; off++) {
        int bad = 0, n = 0, more = 0; double loud = 0;
        for (int at = 0; at < 4400; at += 40) {
            party(off); until_loads(); run_ms(at); hand_loads(1, HERS); run_ms(16000);
            n++; bad += !stands(); more += S.loads - 1; loud += heard + S.clicks * 1000;
        }
        CHECK(!bad && !more, "AL1 AUTO CUE %s, LOAD 0 to 4.4 s after Automix asked for its own song: the DJ's song stands there, and Automix loads no other (%d of %d not, %d loads more)", off ? "off" : "on", bad, n, more);
        CHECK(loud == 0, "AL2 nothing of it is heard before its time (%.0f)", loud);
    }
    party(0); until_loads(); run_ms(400); hand_loads(1, HERS); run_ms(12000); left(0, 60); run_ms(75000);
    CHECK(S.m.mixes == 1 && S.m.cur == 1 && S.d[1].song == HERS && S.d[1].plays && !other && !S.clicks, "AL3 and it is mixed in like any other (%u mixes)", S.m.mixes);
    int bad = 0, n = 0; for (int i = 0; i < 60; i++) { party(0); run_ms(9000); left(0, 45 + i * .5); run_ms(1000 + 700 * i); if (S.m.st != MXS_READY || S.m.cur) continue; n++; other = 0; hand_loads(1, HERS); run_ms(8000); bad += S.d[1].song != HERS || other || S.d[1].others > 1; }          /* deck 1 may have its next one by then */
    CHECK(!bad && n > 10, "AL4 the next song stands there, up to the last moment before the mix: LOAD puts another one in its place, and that is the one that comes (%d of %d not)", bad, n);
    party(0); run_ms(9000); left(0, 3); hand_loads(1, HERS); run_ms(12000);
    CHECK(S.d[1].song == HERS && S.d[1].plays && S.m.cur == 1 && !other && S.loads <= 2, "AL5 the old song ends while the DJ's loads: it waits for that one (state %d, %d loads)", S.m.st, S.loads);

    party(0); S.d[0].there = S.d[0].plays = S.d[0].armed = 0; run_ms(500); S.l.touch = MXT_PLAY; S.l.touched = 1; until_loads(); run_ms(400); int first = S.d[1].loading; hand_loads(1, HERS); run_ms(12000);
    CHECK(first && S.d[1].song == HERS && S.d[1].plays && S.m.cur == 1 && !other && S.loads == 2 && S.d[0].there, "AL6 as on that evening: PLAY on an empty deck, Automix loads, LOAD 0.4 s later: the DJ's song is the first one (state %d, %d loads)", S.m.st, S.loads);

    party(0); until_loads(); run_ms(200); int mine = S.d[1].next; S.d[1].hand = 1; run_ms(100); S.d[1].hand = 0; run_ms(9000);          /* kept, and taken back with BACK */
    CHECK(S.loads == 1 && S.m.st == MXS_READY && S.d[1].song == mine && S.m.rec[1] == S.d[1].rec, "AL7 a press that is taken back: Automix goes on with its own (state %d, %d loads)", S.m.st, S.loads);
    party(0); run_ms(9000); mine = S.d[1].song; S.d[1].hand = 1; run_ms(300); S.d[1].hand = 0; run_ms(3000); CHECK(S.loads == 1 && S.m.st == MXS_READY && S.d[1].song == mine, "AL8 the same when its own stands there already: not loaded again");
    party(0); SET[HERS].bad = 1; until_loads(); run_ms(400); hand_loads(1, HERS); run_ms(20000); CHECK(S.d[1].there && S.d[1].song != HERS && S.m.st == MXS_READY && S.m.fails <= 1, "AL9 the DJ's song has no file: Automix brings one (state %d)", S.m.st);
    bad = 0; for (int w = MXC_START; w <= MXC_HAND; w++) { party(0); S.l.change = (uint8_t)w; until_loads(); run_ms(400); hand_loads(1, HERS); run_ms(12000); bad += !stands() || S.loads != 1; }
    CHECK(!bad, "AL10 with JUST START and MANUAL, too");
    bad = 0; for (int i = 0; i < 300; i++) {                         /* any number of presses at any moment, MIX, on the free deck */
        party(i & 1); run_ms(rn(0, 6000)); int p = rn(1, 4), last = 0;
        for (int k = 0; k < p; k++) { last = rn(5, 7); hand_loads(1, last); run_ms(rn(0, 2500)); }
        run_ms(12000); bad += S.d[1].song != last || S.m.st != MXS_READY || S.loads > 1 || S.clicks || S.d[1].plays;
    }
    CHECK(!bad, "AL11 300 times one to four presses at any moment: the last one is the next song, and nothing else is loaded (%d not)", bad);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
