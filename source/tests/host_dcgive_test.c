/* host_dcgive_test.c -- ExtendRR, host test: deck C's song goes on on a real deck (src/mods/deckc/dc_give.c), with a player that is
 * as bad as a player can be: loads take seconds, a start is late by another time every time, a place is not exactly the one asked
 * for, the tempo only goes in steps. Every number of the player in here is a guess on the safe side, none is measured.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/deckc/dc_give.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) fails++; printf("%s ", (c) ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); } while (0)
static unsigned seed = 7;
static unsigned rnd(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }
/* the player */
static struct { double c, p; int32_t tc, tp; int plays, song, level, off, c_plays; int64_t us, loaded, starts, stops; int step, wrong, start_us, place_off, no_start, vol, mt, mt_c, mt_stuck; int64_t keyed; } P;
static struct { int loads, places, on, stop, heard_stop, early_stop, mts, heard_mt, loud, quiet; double worst; } N;          /* loud, quiet: the room had more or less than deck 3 was, in thousandths */
static struct gv G;
static void begin(int late_us)
{
    memset(&P, 0, sizeof P); memset(&N, 0, sizeof N); P.us = 5000000000LL; P.c = 60 * 44100; P.tc = 1370; P.c_plays = 1; P.step = 50; P.start_us = late_us; P.vol = 1000; P.loaded = P.starts = P.stops = P.keyed = INT64_MAX;
    gv_begin(&G, P.us);
}
static void run1(void)                           /* 5 ms */
{
    struct gv_see s = { 0 }; struct gv_do o;
    P.us += 5000;
    P.c += P.c_plays ? 220.5 * (1 + P.tc / 1e5) : 0;
    if (P.us >= P.starts && !P.no_start) { P.plays = 1; P.p += (double)(P.us - P.starts) * 0.0441 * (1 + P.tp / 1e5); P.starts = INT64_MAX; } else if (P.plays) P.p += 220.5 * (1 + P.tp / 1e5);
    if (P.us >= P.stops) { P.plays = 0; P.stops = INT64_MAX; }
    if (P.us >= P.loaded) { P.song = 1; P.p = 0; P.loaded = INT64_MAX; }
    s.us = P.us; s.c = (int32_t)(P.c / 64) * 64; s.pos = (int32_t)(P.p / 64) * 64 - (int)rnd(2) * 64; s.tempo = P.tc; s.c_plays = P.c_plays; s.plays = P.plays; s.song = P.song; s.level = P.level; s.off = P.off; s.vol = P.vol; s.mt_c = P.mt_c;
    if (P.us >= P.keyed) { P.mt = !P.mt; P.keyed = INT64_MAX; }
    s.mt = P.mt; gv_step(&G, &s, &o);
    if (o.mt_set) { N.mts++; if (P.level > 1) N.heard_mt++; if (!P.mt_stuck && P.mt != o.mt) P.keyed = P.us + 120000; }
    if (G.st == GV_THERE || G.st == GV_GOES) { int its = P.level * 1000 / 256, all = its + P.vol * G.share / 1000, want = its > P.vol ? its : P.vol; if (all - want > N.loud) N.loud = all - want; if (want - all > N.quiet) N.quiet = want - all; }
    if (o.load) { N.loads++; P.loaded = P.us + 3000000; }
    if (o.tempo_set) P.tp = (int32_t)lround((double)o.tempo / P.step) * P.step;
    if (o.place_set) { N.places++; if (!P.plays) P.p = o.place + P.place_off; }
    if (o.press && o.on) { N.on++; P.starts = P.us + P.start_us; }
    if (o.press && !o.on) { N.stop++; if (P.level > 1) N.heard_stop++; P.stops = P.us + 20000; }
    if (P.level > 1 && G.share < 1000 && fabs(P.p - P.c) > N.worst) N.worst = fabs(P.p - P.c);
}
static int until(int st, int ms) { for (; ms > 0; ms -= 5) { if (G.st == st) return 1; run1(); } return G.st == st; }
static void run(int ms) { for (; ms > 0; ms -= 5) run1(); }
static double off_ms(void) { return (P.p - P.c) / 44.1; }

int main(void)
{
    begin(30000);
    CHECK(until(GV_THERE, 15000) && N.loads == 1 && N.on == 1 && fabs(off_ms()) < 1.6 && G.share == 1000, "V1 loaded, placed, started once, tuned: %.2f ms beside deck 3 after %d ms, the room heard deck 3 all the time", off_ms(), (int)((P.us - 5000000000LL) / 1000));
    run(60000); CHECK(G.st == GV_THERE && fabs(off_ms()) < 4 && P.plays, "V2 nobody pushes the fader for a minute: it stays there (%.2f ms) although its tempo only goes in steps", off_ms());
    P.tc = -2110; run(9000); CHECK(G.st == GV_THERE && fabs(off_ms()) < 3 && abs(P.tp + 2110) <= 525, "V3 the other deck's slider moves, deck 3 follows it, and so does this deck (%.2f ms, tempo %d: at most 0.5 %% beside it for a moment, unheard)", off_ms(), P.tp);
    for (int l = 0; l <= 256; l += 2) { P.level = l; run(20); if (l == 128) CHECK(G.share == 500 && G.st == GV_GOES, "V4 the fader half way: half of deck 3 is left in the room"); }
    run(400); CHECK(G.st == GV_DONE && !G.share && P.plays && !N.stop && N.worst < 160, "V5 the fader is up: deck 3 is out of it, the deck plays on. While both were heard %.2f ms apart at most", N.worst / 44.1);
    run(1000); CHECK(P.plays && !N.stop, "V6 and nothing touches that deck any more");

    begin(30000); until(GV_THERE, 15000); P.level = 90; run(500); P.level = 0; run(500);
    CHECK(G.st == GV_THERE && G.share == 1000, "V7 the fader goes down again: all of deck 3 is back");
    P.off = 1; run(100); CHECK(G.st == GV_FAILED && G.why == GV_W_OFF && !P.plays && N.stop == 1 && G.share == 1000, "V8 called off: the deck nobody hears is stopped, deck 3 plays on");
    begin(30000); until(GV_THERE, 15000); P.level = 200; run(100); P.c_plays = 0; run(100); CHECK(G.st == GV_FAILED && P.plays && !N.stop, "V9 deck 3 ends while the fader is on its way: the deck the room hears is never stopped");
    begin(30000); P.level = 40; run(100); CHECK(G.st == GV_FAILED && G.why == GV_W_SOON && !N.stop && !N.on, "V10 the fader comes up before it is ready: nothing sounds there, deck 3 plays on");
    begin(30000); until(GV_ALIGNS, 15000); run(300); for (int l = 0; l <= 256; l += 4) { P.level = l; run(20); } run(400); CHECK(G.st == GV_DONE && P.plays && !N.stop && N.worst < SOON, "V10 it comes up right after the start, %.1f ms beside: the song goes over all the same", N.worst / 44.1);
    begin(170000); until(GV_ALIGNS, 15000); run(400); P.level = 60; run(200); CHECK(G.st == GV_FAILED && G.why == GV_W_SOON && N.stop == 1 && !P.plays && G.share == 1000, "V10 and 170 ms beside: stopped at once, or the room hears the song twice");
    begin(30000); until(GV_THERE, 15000); P.level = 128; run(500); P.tc = 2370; run(500); int with = abs(P.tp - P.tc) <= P.step / 2; P.level = 256; run(500); CHECK(with && G.st == GV_DONE && P.tp == P.tc / P.step * P.step + (P.tc % P.step > P.step / 2 ? P.step : 0), "V10 the MASTER's slider moves while both are heard: both go along");
    begin(30000); P.no_start = 1; CHECK(until(GV_FAILED, 20000) && G.why == GV_W_START && N.on == 1, "V11 the deck does not start: said so");
    begin(30000); run(100); P.loaded = INT64_MAX; CHECK(until(GV_FAILED, 20000) && G.why == GV_W_LOAD && !N.on, "V12 the song does not come: said so");
    begin(30000); until(GV_THERE, 15000); P.song = -1; run(20); CHECK(G.st == GV_FAILED && G.why == GV_W_TAKEN && !N.stop, "V13 the DJ loads another song there: it is theirs, nothing is pressed");
    begin(30000); until(GV_PLACES, 15000); P.plays = 1; run(700); CHECK(G.st == GV_FAILED && !N.on && !N.stop, "V14 the DJ presses PLAY first: theirs");
    begin(400000); CHECK(until(GV_THERE, 40000) && fabs(off_ms()) < 1.6, "V15 a start that takes 0.4 s: it begins again further on, or is tuned (%d starts, %.2f ms)", N.on, off_ms());
    begin(30000); P.place_off = 1500; CHECK(until(GV_THERE, 20000) && fabs(off_ms()) < 1.6, "V16 the player goes to another place than asked for: it starts from where it is");
    begin(30000); P.place_off = -44100 * 30; CHECK(until(GV_FAILED, 30000) && G.why == GV_W_PLACE && !N.on, "V17 it does not go there at all: given up, nothing was started");

    /* at every tempo a DJ uses, with Master Tempo and without, from a deck that has it the other way round, with a player whose tempo goes in steps of 0.02 and 0.05 % */
    static const int T[] = { 0, 3000, 10000, -10000, 1587 }; int all = 1, mts = 0; double most = 0, apart = 0;
    for (unsigned i = 0; i < 5; i++) for (int k = 0; k < 8; k++) {
        begin(30000); P.tc = T[i]; P.mt_c = k & 1; P.mt = k >> 1 & 1; P.step = k & 4 ? 20 : 50;
        int ok = until(GV_THERE, 20000) && P.mt == P.mt_c && N.on == 1 && fabs(off_ms()) < 1.6 && !N.heard_mt; if (fabs(off_ms()) > most) most = fabs(off_ms());
        for (int l = 0; l <= 256; l += 4) { P.level = l; run(20); } run(400);
        ok &= G.st == GV_DONE && abs(P.tp - P.tc) <= P.step / 2 && P.mt == P.mt_c && N.loud <= 2 && N.quiet <= 20 && !N.stop; if (N.worst / 44.1 > apart) apart = N.worst / 44.1; mts += N.mts;
        if (!ok) { all = 0; printf("    %d, %d: state %d why %d, tempo %d, loud %d quiet %d\n", T[i], k, G.st, G.why, P.tp, N.loud, N.quiet); }
    }
    CHECK(all && mts == 20, "V19 at 0, +3, +10, -10 and +1.587 %%, MASTER TEMPO on and off on both: the same place (%.2f ms, %.2f ms at most while both are heard), tempo, Master Tempo, never louder or softer", most, apart);
    begin(30000); P.vol = 400; until(GV_THERE, 15000); for (int l = 0; l <= 120; l += 2) { P.level = l; run(20); } run(400);
    CHECK(G.st == GV_DONE && N.loud <= 2 && N.quiet <= 2, "V20 in the middle of a mix, the crossfader at 40 %%: the fader at 47 %% is enough, and up to there the room hears no difference (%d thousandths)", N.loud > N.quiet ? N.loud : N.quiet);
    begin(30000); P.vol = 400; until(GV_THERE, 15000); P.level = 60; run(500); P.vol = 900; run(500); CHECK(G.st == GV_GOES && N.loud <= 3 && N.quiet <= 3 && G.share > 0, "V21 the crossfader goes up in the middle of it: what the fader has not is deck 3's");
    begin(30000); P.vol = 0; CHECK(until(GV_DONE, 15000) && G.unheard && P.plays && !P.level && fabs(off_ms()) < 1.6 && !N.stop, "V22 only the headphones had deck 3: the deck has the song without a fader, in time, unheard");
    begin(30000); until(GV_THERE, 15000); P.vol = 0; run(300); P.vol = 700; run(3000); CHECK(G.st == GV_THERE && G.share == 1000, "V23 the crossfader at its silent end for a moment is not that");
    begin(30000); P.mt_c = 1; P.mt_stuck = 1; CHECK(until(GV_FAILED, 20000) && G.why == GV_W_MT && !N.on && N.mts == 5, "V24 its Master Tempo cannot be switched: said so, the deck was never started");
    begin(30000); until(GV_THERE, 15000); P.mt_c = 1; run(3000); CHECK(G.st == GV_THERE && P.mt == 1 && fabs(off_ms()) < 2.6, "V25 Master Tempo of deck 3 goes on by itself meanwhile: here too, and in time again");

    int bad = 0, there = 0, done = 0;
    for (int r = 0; r < 3000 && !bad; r++) {
        seed = (unsigned)r * 77 + 1; begin((int)rnd(120000)); P.step = rnd(2) ? 50 : 20; P.tc = (int)rnd(8000) - 4000; P.place_off = (int)rnd(3000) - 1500; P.mt = (int)rnd(2); P.mt_c = (int)rnd(2); P.vol = (int)rnd(1001); int stopped = 0;
        for (int i = 0; i < 6000 && !bad && G.st < GV_DONE; i++) {
            run1();
            if (G.st == GV_THERE && !there++) { }
            if (rnd(1500) == 0) switch (rnd(6)) { case 0: P.level = (int)rnd(257); break; case 1: P.level = 0; break; case 2: P.tc += (int)rnd(400) - 200; break; case 3: if (rnd(4) == 0) P.off = 1; break; case 4: if (rnd(4) == 0) P.c_plays = 0; break; default: P.level = 256; }
            if (N.heard_stop && !(G.st == GV_FAILED && G.why == GV_W_SOON && P.c_plays && G.share == 1000)) { printf("run %d: a deck the room hears was stopped\n", r); bad++; }
            if (P.level <= 1 && G.share != 1000 && G.st != GV_DONE && stopped++ > 2) { printf("run %d: deck 3 is down without the fader\n", r); bad++; }
            if (P.level > 1 || G.share == 1000) stopped = 0;
            if (G.share < 0 || G.share > 1000 || (G.st == GV_FAILED && G.share != 1000)) { printf("run %d: share %d in state %d\n", r, G.share, G.st); bad++; }
            if (G.st < GV_THERE && G.share != 1000) { printf("run %d: deck 3 down too early\n", r); bad++; }
        }
        done += G.st == GV_DONE;
    }
    CHECK(!bad && there && done > 300, "V18 3000 evenings by chance: the room always has one of the two, no deck it hears is stopped but the one that is not in time yet, with all of deck 3 there (%d went all the way)", done);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
