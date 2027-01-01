/* host_practice_test.c -- ExtendRR host test: beatmatch practice (src/mods/practice/bm_*.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Simulated decks and DJs (practice_sim.h) play rounds: a perfect one, slow, overshooting, half
 * tempo, the wrong beat of the bar, drifting, cheating with SYNC, and nonsense. PRACTICE_SWEEP=1
 * prints how much error in the position readings the lock test stands (else a short version is checked).
 */
#include "../src/mods/practice/bm_core.c"           /* before host.h: the core has no pointers in uint32_t */
#include "../src/mods/practice/bm_grid.c"
#include "../src/mods/practice/bm_text.c"
#include "host.h"
#include "practice_sim.h"

#define ENDS (BM_E_DONE | BM_E_TIMEOUT | BM_E_VOID)
static char m_[200];
#define CHECKF(c, ...) do { snprintf(m_, sizeof m_, __VA_ARGS__); CHECK(c, m_); } while (0)
static int text_is(struct sim *s, const char *t) { char o[9]; return !strcmp(bm_text(&s->g, (unsigned)s->t, o), t); }

/* ---- the numbers in the design note ---- */
static void t_score(void)
{
    struct bm_result r = { .lock_ms = 20000, .tempo_ppm = 200, .worst_us = 4000, .corr = 3, .bar_off = 0 };
    struct bm_score s = bm_score_of(&bm_levels[1], &r);
    CHECKF(s.total == 100, "score: level 2, 20 s, 0.02 %%, 4 ms, 3 corrections, on the one = %d (100)", s.total);
    struct bm_result r2 = { .lock_ms = 95000, .tempo_ppm = -1100, .worst_us = 14000, .corr = 7, .corr_hold = 1, .bar_off = 2 };
    s = bm_score_of(&bm_levels[1], &r2);
    CHECKF(s.time == 13 && s.tempo == 18 && s.hold == 18 && s.corr == 9 && s.one == 0 && s.total == 58,
           "score: level 2, 95 s, 0.11 %%, 14 ms, 7 + 1 corrections, wrong beat = %d+%d+%d+%d+%d = %d (13+18+18+9+0 = 58)", s.time, s.tempo, s.hold, s.corr, s.one, s.total);
    r2.bar_off = -1; s = bm_score_of(&bm_levels[1], &r2);
    CHECKF(s.total == 64, "score: the same with the bar not judged = 58 x 100 / 90 = %d (64)", s.total);
    r.bar_off = -1; s = bm_score_of(&bm_levels[1], &r);
    CHECKF(s.total == 100, "score: a perfect half tempo round is still %d (100)", s.total);
    struct bm_result r3 = { .lock_ms = 999999, .tempo_ppm = INT32_MAX, .worst_us = INT32_MAX, .corr = 4000000000u, .lost = 9, .bar_off = 3 };
    s = bm_score_of(&bm_levels[4], &r3);
    CHECK(s.total == 0, "score: absurd numbers give 0, not a wrapped number");
}

/* ---- DJs ---- */
static void t_perfect(void)
{
    for (int l = 0; l < BM_LEVELS; l++)
        for (int noise = 0; noise < 2; noise++) {
            struct sim s; sim_new(&s, l, 128, 125, 1 + l); s.noise = noise;
            unsigned e = sim_start(&s, 0);
            sim_until(&s, ENDS, 2000); match_tempo(&s, 0); s.bend_ms = -true_off(&s);
            CHECKF(e == BM_E_START && s.g.state == BM_MATCH, "perfect DJ, level %d%s: the round starts with the DJ's deck", l + 1, noise ? ", unit noise" : "");
            sim_until(&s, ENDS, 60000);
            const struct bm_result *r = &s.g.res;
            CHECKF(s.g.state == BM_DONE && s.g.score.total == 100 && r->bar_off == 0 && !r->corr_hold && !r->lost && r->lock_ms < 5000,
                   "perfect DJ, level %d%s: %d points, locked at %.1f s, tempo %+.3f %%, worst %.1f ms, corrections %u + %u", l + 1, noise ? ", unit noise" : "",
                   s.g.score.total, r->lock_ms / 1000.0, r->tempo_ppm / 1e4, r->worst_us / 1e3, (unsigned)r->corr, (unsigned)r->corr_hold);
        }
}
static void t_slow(void)
{
    struct sim s; sim_new(&s, 1, 128, 125, 5); s.noise = NOISE_UNIT;
    sim_start(&s, 60);
    sim_until(&s, ENDS, 93000); match_tempo(&s, 0); s.bend_ms = -true_off(&s);
    sim_until(&s, ENDS, 60000);
    CHECKF(s.g.state == BM_DONE && s.g.res.lock_ms > 92500 && s.g.res.lock_ms < 95000 && s.g.score.time >= 12 && s.g.score.time <= 13 && s.g.score.tempo == 25,
           "slow DJ: locked after %.1f s, %d of 25 for the time, %d in all", s.g.res.lock_ms / 1000.0, s.g.score.time, s.g.score.total);
    sim_new(&s, 1, 128, 125, 5); sim_start(&s, 60); unsigned e = sim_until(&s, ENDS, 200000);
    CHECKF(e & BM_E_TIMEOUT && s.g.state == BM_TIMEOUT && !s.g.points && !s.n[2], "a DJ who does nothing: time up after %.0f s, no lock, no points", (s.g.t_end - s.g.t_start) / 1000.0);
}
static void t_overshoot(void)
{
    int good = 0, bad = 0, close = 0, n = 200; double corr = 0, mv = 0, so = 0, sg = 0;
    for (int i = 0; i < 2 * n; i++) {
        struct sim s; int moves = 0;
        sim_new(&s, 0, 126, 122 + i % 8, 100 + i); s.noise = NOISE_UNIT;
        if (s.bpm[1] == 126) s.bpm[1] = 130;
        sim_start(&s, pm(&s, 80));
        struct dj careful = { 3000, 8, 6, 1.0, 9 }, wild = { 3000, 8, 6, 1.7, 9 };
        sim_dj(&s, i & 1 ? wild : careful, &moves);
        int ok = s.g.state == BM_DONE, c = (int)(s.g.res.corr + s.g.res.corr_hold);
        if (i & 1) { bad += ok; so += ok ? s.g.score.total : 0; } else { good += ok; sg += ok ? s.g.score.total : 0; }
        corr += c; mv += moves; close += c >= moves - 2 && c <= moves + 2;
    }
    CHECKF(good >= n * 95 / 100, "careful DJ (hears +-6 ms): %d of %d rounds done, %.0f points on average", good, n, sg / (good ? good : 1));
    CHECKF(bad >= n / 2 && so / (bad ? bad : 1) < sg / (good ? good : 1), "overshooting DJ (70 %% too much each time): %d of %d done, %.0f points on average, fewer than the careful one", bad, n, so / (bad ? bad : 1));
    CHECKF(close >= 2 * n * 9 / 10, "corrections counted against the DJs' own count: %.1f and %.1f per round, within 2 in %d of %d rounds", corr / (2 * n), mv / (2 * n), close, 2 * n);
}
static void t_half(void)
{
    static const double P[4][2] = { { 174, 86 }, { 86, 174 }, { 170, 88 }, { 140, 71 } };
    for (int i = 0; i < 4; i++) {
        struct sim s; sim_new(&s, 2, P[i][0], P[i][1], 40 + i); s.noise = NOISE_UNIT;
        sim_start(&s, 20); sim_until(&s, ENDS, 3000); match_tempo(&s, 0); s.bend_ms = -true_off(&s);
        sim_until(&s, ENDS, 60000);
        CHECKF(s.g.state == BM_DONE && s.g.res.bar_off == -1 && s.g.score.total >= 98 && abs(s.g.res.tempo_ppm) < 150,
               "half tempo %g against %g: done, %d points, tempo %+.3f %%, bar not judged", P[i][0], P[i][1], s.g.score.total, s.g.res.tempo_ppm / 1e4);
    }
    struct sim s; sim_new(&s, 0, 128, 90, 3); sim_until(&s, BM_E_READY, 3000);
    CHECK(s.g.state == BM_WAIT && s.g.why == BM_W_TOO_FAR && text_is(&s, "TOO FAR"), "90 against 128 (41 % apart): no round, TOO FAR");
}
static void t_bar(void)
{
    for (int k = 0; k < 4; k++) {
        struct sim s; sim_new(&s, 1, 128, 126, 60 + k); s.noise = NOISE_UNIT; s.bar0[1] = k;
        sim_start(&s, 5); sim_until(&s, ENDS, 2000); match_tempo(&s, 0); s.bend_ms = -true_off(&s);
        sim_until(&s, ENDS, 60000);
        CHECKF(s.g.state == BM_DONE && s.g.res.bar_off == k && s.g.score.one == (k ? 0 : 10) && s.g.score.total == (k ? 90 : 100),
               "beat %d of the bar on the one: bar_off %d, %d points", k + 1, s.g.res.bar_off, s.g.score.total);
    }
}
static void t_drift(void)
{
    static const double D[] = { 0.02, 0.01, 0.0075, 0.005 };
    for (int l = 0; l < BM_LEVELS; l++) {                   /* runs through the right place again and again */
        int locks = 0, rounds = 0;
        for (unsigned i = 0; i < 4; i++) for (int k = 0; k < 8; k++) {
            struct sim s; sim_new(&s, l, 128, 124, 200 + k); s.noise = NOISE_UNIT;
            sim_start(&s, pm(&s, 230)); match_tempo(&s, k & 1 ? D[i] : -D[i]);
            sim_until(&s, ENDS, 200000); rounds++; locks += s.n[2];
        }
        CHECKF(locks == 0, "drifting 0.5 to 2 %% at level %d: %d locks in %d whole rounds", l + 1, locks, rounds);
    }
    struct sim s; sim_new(&s, 0, 128, 125, 9); s.noise = NOISE_UNIT;
    sim_start(&s, 0); match_tempo(&s, 0.0025); s.beat[1] -= 0.04;
    sim_until(&s, BM_E_DONE | BM_E_LOST, 60000);
    CHECKF(s.g.state == BM_DONE && s.g.score.tempo < 15 && s.g.res.drift_us > 12000, "0.25 %% too fast at level 1: counts, %d points, drift %+.1f ms, tempo %d of 25", s.g.score.total, s.g.res.drift_us / 1e3, s.g.score.tempo);
    sim_new(&s, 3, 128, 125, 9); s.noise = NOISE_UNIT; sim_start(&s, 0); match_tempo(&s, 0.0008); s.beat[1] += 0.01;
    unsigned e = sim_until(&s, BM_E_LOCKED, 60000); match_tempo(&s, 0.003); e |= sim_until(&s, BM_E_LOST | BM_E_DONE, 60000);
    CHECK(e == (BM_E_LOCKED | BM_E_LOST) && s.g.state == BM_MATCH && s.g.res.lost == 1, "tempo moved away after the lock: the lock is lost, the round goes on");
    match_tempo(&s, 0); s.bend_ms = -true_off(&s); sim_until(&s, ENDS, 60000);
    CHECKF(s.g.state == BM_DONE && s.g.res.lost == 1 && s.g.score.corr <= 10, "and can still be won: %d points, %d of 15 for the corrections", s.g.score.total, s.g.score.corr);
}
static void t_sync(void)
{
    for (int d = 0; d < 2; d++) for (int hold = 0; hold < 2; hold++) {
        struct sim s; sim_new(&s, 1, 128, 125, 20); sim_start(&s, 0); match_tempo(&s, 0);
        if (hold) sim_until(&s, BM_E_LOCKED, 9000); else sim_until(&s, 0, 1000);
        int hid = bm_hides(&s.g);
        s.sync[d] = 1; unsigned e = sim_step(&s);
        CHECKF(hid && e == BM_E_VOID && s.g.state == BM_VOID && s.g.why == BM_V_SYNC && !bm_hides(&s.g) && !s.g.points,
               "SYNC on deck %d %s: void at the next reading, the numbers come back", d + 1, hold ? "during the hold" : "while matching");
        sim_until(&s, BM_E_START | BM_E_READY, 20000);
        CHECK(s.g.state == BM_VOID, "both decks still play: no new round by itself");
        s.play[1] = 0; sim_until(&s, 0, 200);
        CHECK(s.g.state == BM_WAIT && s.g.why == BM_W_SYNC && text_is(&s, "SYNC OFF"), "deck stopped, SYNC still on: asks for SYNC off");
        s.sync[d] = 0; sim_until(&s, 0, 200);
        CHECK(s.g.state == BM_WAIT && s.g.why == BM_W_SHUFFLE && bm_hides(&s.g), "SYNC off with the tempo it left behind: no round before a slider moved");
        s.tempo[1] *= 1.02; unsigned r = sim_until(&s, BM_E_READY, 200);
        CHECK(r == BM_E_READY, "slider moved by 2 %: ready");
        s.sync[d] = 1; s.play[1] = 1; sim_step(&s);
        CHECK(s.g.state == BM_WAIT && s.g.why == BM_W_SYNC, "SYNC together with PLAY: no round");
    }
}
static void t_deck_events(void)
{
    struct sim s; sim_new(&s, 1, 128, 125, 30); s.noise = NOISE_UNIT; sim_start(&s, 0); match_tempo(&s, 0); sim_until(&s, BM_E_LOCKED, 9000);
    s.beat[1] += 16; s.beat[0] -= 4; s.flags[0] |= BM_LOOP; sim_until(&s, 0, 2000);
    CHECK(s.g.state == BM_HOLD && !s.g.res.corr_hold && !s.g.res.lost, "jumps and loops of whole beats during the hold: nothing happens");
    s.beat[1] += 0.5; sim_until(&s, BM_E_LOST, 3000);
    CHECK(s.g.state == BM_MATCH && s.g.res.lost == 1, "a jump of half a beat breaks the lock");
    s.beat[1] += 0.5; s.play[1] = 0; sim_until(&s, 0, 5000);
    CHECK(s.g.state == BM_MATCH, "DJ's deck paused for 5 s: the round goes on");
    unsigned e = sim_until(&s, ENDS, 30000);
    CHECK(e == BM_E_VOID && s.g.why == BM_V_LEFT, "paused for 20 s: void");
    sim_new(&s, 1, 128, 125, 31); sim_start(&s, 0); match_tempo(&s, 0); sim_until(&s, BM_E_LOCKED, 9000);
    s.play[0] = 0; e = sim_until(&s, ENDS, 5000);
    CHECK(e == BM_E_VOID && s.g.why == BM_V_REF_STOP, "the reference stops (end of track): void after 2 s");
    s.tempo[0] = 1.03; e = sim_until(&s, BM_E_READY, 8000);
    CHECK(e == BM_E_READY && s.g.ref == 1, "then the deck that still plays is the reference and the other one starts");
    sim_new(&s, 1, 128, 125, 32); sim_start(&s, 0); s.track[1] = 9; e = sim_step(&s);
    CHECK(e == BM_E_VOID && s.g.why == BM_V_LOADED, "another track loaded during the round: void");
    sim_new(&s, 1, 128, 125, 33); s.flags[1] = BM_LOADED; sim_until(&s, 0, 200);
    CHECK(s.g.why == BM_W_NOGRID && s.g.who == 2 && text_is(&s, "NOGRID 2") && !bm_hides(&s.g), "track without a beat grid: says so, hides nothing");
    s.flags[1] = 0; sim_until(&s, 0, 200); CHECK(text_is(&s, "LOAD D2"), "empty deck: LOAD D2");
    sim_new(&s, 1, 128, 125, 34); s.play[1] = 1; sim_until(&s, 0, 200); CHECK(text_is(&s, "STOP ONE"), "both play when it is switched on: STOP ONE, no round in the middle of a mix");
    s.play[0] = s.play[1] = 0; sim_until(&s, 0, 200); CHECK(text_is(&s, "PLAY ONE"), "none plays: PLAY ONE");
    sim_new(&s, 0, 128, 128, 35); sim_until(&s, 0, 200); CHECK(text_is(&s, "SHUFFLE"), "same tempo already: SHUFFLE");
    /* the reference loops one beat, half a beat: beats still end, half-beat loops are no lock on the wrong place */
    for (int half = 0; half < 2; half++) {
        sim_new(&s, 1, 128, 125, 36); sim_start(&s, 0); match_tempo(&s, 0); double b0 = floor(s.beat[0]), len = half ? 0.5 : 1; e = 0;
        for (double end = s.t + 30000; !e && s.t < end;) { while (s.beat[0] >= b0 + len) s.beat[0] -= len; e = sim_step(&s) & ENDS; }
        CHECKF(half ? s.g.state == BM_MATCH : s.g.state == BM_DONE, "the reference loops %s: %s", half ? "half a beat" : "one beat", half ? "no lock" : "counts as usual");
    }
}
static void t_gaps(void)
{
    struct sim s; unsigned e;
    sim_new(&s, 1, 128, 125, 50); s.noise = NOISE_UNIT; sim_start(&s, 0); match_tempo(&s, 0); sim_until(&s, BM_E_LOCKED, 9000);
    for (int i = 0; i < 3; i++) { s.t += 900; s.beat[0] += 900 / beat_ms(&s, 0); s.beat[1] += 900 / beat_ms(&s, 1); sim_until(&s, 0, 700); }
    CHECK(s.g.state == BM_HOLD && !s.g.res.lost && !s.g.res.corr_hold, "three gaps of 0.9 s in the readings: the hold goes on");
    s.t += 3500; e = sim_step(&s); CHECK(e == BM_E_VOID && s.g.why == BM_V_NO_DATA, "3.5 s without a reading: void");
    sim_new(&s, 1, 128, 125, 51); sim_start(&s, 0); match_tempo(&s, 0); s.flags[1] &= ~BM_POS; e = sim_until(&s, ENDS, 14000);
    CHECK(!e, "DJ's track before its first beat for 14 s: the round waits"); s.flags[1] |= BM_POS; e = sim_until(&s, BM_E_LOCKED, 9000); CHECK(e == BM_E_LOCKED, "and locks when the beats come");
    sim_new(&s, 1, 128, 125, 52); s.t = 4294967296.0 - 5000; sim_start(&s, 0); sim_until(&s, 0, 1000); match_tempo(&s, 0); s.bend_ms = -true_off(&s); sim_until(&s, ENDS, 40000);
    CHECKF(s.g.state == BM_DONE && s.g.score.total == 100, "the clock wraps during the round: %d points", s.g.score.total);
    sim_new(&s, 1, 128, 125, 53); sim_start(&s, 0); match_tempo(&s, 0); s.step = 100; sim_until(&s, ENDS, 40000);
    CHECKF(s.g.state == BM_DONE, "only 10 readings a second: still done, %d points", s.g.score.total);
}
static void t_ladder(void)
{
    struct sim s; int up = 0, down = 0; sim_new(&s, 0, 128, 125, 70);
    for (int i = 0; i < 4; i++) {
        s.play[1] = 0; s.tempo[1] = 1; sim_start(&s, 0); match_tempo(&s, 0); s.bend_ms = -true_off(&s);
        sim_until(&s, ENDS, 60000);
        if (i == 1) up = s.g.level;
    }
    CHECKF(up == 1 && s.g.level == 2 && s.g.rounds == 4 && s.g.points == 100 + 100 + 200 + 200 && s.g.best == 100, "two rounds of 80 or more: a level up, twice; %u points in all", (unsigned)s.g.points);
    for (int i = 0; i < 2; i++) { s.play[1] = 0; s.tempo[1] = 1; sim_start(&s, 90); sim_until(&s, ENDS, 200000); }
    down = s.g.level; CHECK(down == 1 && s.n[9] == 1 && s.g.points == 600, "two rounds out of time: a level down, no points lost");
}
static void t_garbage(void)
{
    struct bm_game g; bm_init(&g, 9); CHECK(g.level == 4, "level out of range: the nearest one"); bm_init(&g, 0);
    unsigned long long x = 99; int bad = 0; char o[9]; long starts = 0;
    for (long i = 0; i < 1000000; i++) {
        struct bm_sample q; unsigned char *b = (unsigned char *)&q; static struct bm_sample last;
        if (i % 1000 == 0) { bm_init(&g, (int)(i / 1000 % 5)); memset(&last, 0, sizeof last); }
        for (unsigned k = 0; k < sizeof q; k++) { x = x * 6364136223846793005ULL + 1442695040888963407ULL; b[k] = (unsigned char)(x >> 40); }
        long k = i % 1000;
        if (k > 200) {                                      /* mostly sane, so that rounds start, with one wild field */
            unsigned r = (unsigned)(x >> 33), d = r >> 8 & 1;
            struct bm_sample w = q;
            q = last;
            q.t_ms += 20;
            for (int n = 0; n < 2; n++) {
                struct bm_deck v = { BM_LOADED | BM_GRID | BM_POS | (n == 0 || k > 210 ? BM_PLAYING : 0), 1, n ? 12500 : 12800, 1, q.d[n].beat_q16 + 2796 };
                q.d[n] = v;
            }
            last = q;
            if (k > 215 && r % 50 == 0) switch (r >> 9 & 3) {
                case 0: q.t_ms = w.t_ms; break;
                case 1: q.d[d].bpm_x100 = w.d[d].bpm_x100; break;
                case 2: q.d[d].beat_q16 = w.d[d].beat_q16; break;
                default: q.d[d].bar = w.d[d].bar;
            }
        }
        unsigned e = bm_feed(&g, &q); starts += e & BM_E_START ? 1 : 0;
        if (g.state > BM_VOID || g.why > BM_V_NO_DATA || g.level >= BM_LEVELS || g.score.total > 100 || g.ref > 1 || g.bin_n > BM_BIN ||
            g.hint > BM_H_BACK || strlen(bm_text(&g, q.t_ms, o)) > 8) bad++;
        if (e & BM_E_VOID && bm_hides(&g)) bad++;
    }
    CHECKF(!bad && starts > 500, "a million samples of nonsense, %ld rounds started: state, score and text stay in range", starts);
    struct sim s; sim_new(&s, 1, 128, 125, 80); sim_start(&s, 0); match_tempo(&s, 0); sim_until(&s, 0, 2000);
    struct bm_sample q = sim_sample(&s); q.t_ms -= 5000; unsigned e = bm_feed(&s.g, &q); q.t_ms += 5000; q.d[0].bpm_x100 = 0; s.t += 1; q.t_ms += 1; e |= bm_feed(&s.g, &q);
    q.d[0].bpm_x100 = 12800; q.d[1].beat_q16 = INT64_MIN; q.t_ms++; e |= bm_feed(&s.g, &q); q.d[1].beat_q16 = INT64_MAX; q.t_ms++; e |= bm_feed(&s.g, &q);
    s.t += 5; sim_until(&s, ENDS, 40000);
    CHECKF(!e && s.g.state == BM_DONE && s.g.score.total >= 95, "a backwards clock, no BPM and impossible beats in single readings: ignored, %d points", s.g.score.total);
}

/* ---- the beat grid ---- */
static struct bm_beat gb[600]; static long g_reads; static int g_fail;
static int gread(void *c, unsigned i, struct bm_beat *o) { (void)c; g_reads++; if (g_fail) return -1; *o = gb[i]; return 0; }
static void t_grid(void)
{
    struct sim s; memset(&s, 0, sizeof s); s.rng = 4;
    double ms = 310;
    for (int i = 0; i < 600; i++) { gb[i].bar = (unsigned short)((i + 2) % 4 + 1); gb[i].bpm_x100 = 12800; gb[i].ms = (unsigned)(ms + 0.5); ms += 60000.0 / 128 + (i > 300 ? pm(&s, 9) : 0); }
    struct bm_grid g = { gread, NULL, 600, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0 };
    long long q; unsigned bar = 0; int bad = 0; double worst = 0;
    bm_grid_at(&g, 20000, (void *)&q, (void *)&bar); g_reads = 0;
    for (long pos = 20000; pos < 598 * 469 * 44L; pos += 882) {
        if (bm_grid_at(&g, (int)pos, (void *)&q, (void *)&bar)) { bad++; continue; }
        double t = pos / 44.1; int i = 0; while (i < 598 && gb[i + 1].ms <= t) i++;
        double want = i + (t - gb[i].ms) / (gb[i + 1].ms - gb[i].ms); double e = fabs(want - q / 65536.0);
        if (e > worst) worst = e;
        if (bar != (unsigned)gb[i].bar) bad++;
    }
    CHECKF(!bad && worst < 2.0 / 65536, "grid: every 20 ms through a track with a live drummer: right within %.1f of 1/65536 beat, right beat of the bar", worst * 65536);
    CHECKF(g_reads <= 600, "grid: %ld beats read for 598 beats played, one each", g_reads);
    for (int i = 0; i < 20000; i++) {
        long pos = (long)(rnd(&s) * 598 * 469 * 44.1); if (bm_grid_at(&g, (int)pos, (void *)&q, (void *)&bar)) { bad += pos / 44.1 > 310 - 4 * 468; continue; }
        double t = pos / 44.1; int k = (int)(q >> 16); if (k < 0) continue; if (k > 598) k = 598; if (gb[k].ms > t + 0.05 || (k < 598 && gb[k + 1].ms < t - 0.05)) bad++;
    }
    CHECK(!bad, "grid: 20000 random jumps: the right beat");
    int r = bm_grid_at(&g, 0, (void *)&q, (void *)&bar); CHECK(!r && q < 0 && q > -65536 && bar == 2, "grid: before the first beat it is carried on backwards");
    g.offset_ms = 20; int r2 = bm_grid_at(&g, (int)(330 * 44.1 + 1), (void *)&q, (void *)&bar); CHECK(!r2 && q >= 0 && q < 100, "grid: the player's offset moves every beat"); g.offset_ms = 0;
    CHECK(bm_grid_at(&g, 700 * 469 * 44, (void *)&q, (void *)&bar) && bm_grid_at(&g, INT32_MAX, (void *)&q, (void *)&bar) && bm_grid_at(&g, INT32_MIN, (void *)&q, (void *)&bar), "grid: far outside: no answer");
    g_fail = 1; g.have = 0; int f = bm_grid_at(&g, 400000, (void *)&q, (void *)&bar); g_fail = 0; int f2 = bm_grid_at(&g, 400000, (void *)&q, (void *)&bar); CHECK(f && !f2, "grid: a failed read gives no answer, the next one works");
    for (int i = 0; i < 600; i++) gb[i].ms = 5;
    g.have = 0; int z = bm_grid_at(&g, 400000, (void *)&q, (void *)&bar); g.n = 1; int z2 = bm_grid_at(&g, 400000, (void *)&q, (void *)&bar);
    CHECK(z && z2, "grid: all beats at one time, or a single beat: no answer");
}
static void t_text(void)
{
    struct sim s; sim_new(&s, 0, 128, 122, 90); sim_until(&s, 0, 300); char o[9];
    CHECK(!strcmp(bm_text(&s.g, 0, o), "LEVEL 1") && !strcmp(bm_text(&s.g, 1500, o), "START D2"), "ready: LEVEL 1 and START D2 in turn");
    sim_start(&s, 0); sim_until(&s, 0, 1500); CHECK(text_is(&s, "FASTER"), "level 1, 4.7 % too slow: FASTER");
    match_tempo(&s, 0); s.beat[1] += 0.1 - true_off(&s) / beat_ms(&s, 1); sim_until(&s, 0, 1200); CHECK(text_is(&s, "NUDGE <"), "47 ms ahead: NUDGE <");
    s.beat[1] -= 0.2; sim_until(&s, 0, 1200); CHECK(text_is(&s, "NUDGE >"), "47 ms behind: NUDGE >");
    s.bend_ms = -true_off(&s); sim_until(&s, BM_E_LOCKED, 9000); CHECK(text_is(&s, "HOLD 16"), "locked: HOLD 16"); sim_until(&s, ENDS, 20000);
    int n = (int)strlen(bm_text(&s.g, s.g.t_end, o)); CHECK(!strncmp(o, "SCORE ", 6) && n <= 8, "done: the score first");
    s.g.res.tempo_ppm = -480; bm_text(&s.g, s.g.t_end + 3000, o); CHECK(!strcmp(o, "-0.05%"), "tempo page: -0.05%");
    sim_new(&s, 2, 128, 122, 90); sim_start(&s, 0); sim_until(&s, 0, 1500); CHECK(text_is(&s, "LISTEN"), "level 3: no help, LISTEN");
}
#include "practice_sweep.h"

int main(void)
{
    if (getenv("PRACTICE_SWEEP")) { sweep_print(); return 0; }
    t_score(); t_perfect(); t_slow(); t_overshoot(); t_half(); t_bar(); t_drift(); t_sync(); t_deck_events(); t_gaps(); t_ladder(); t_garbage(); t_grid(); t_text(); t_sweep();
    RESULT();
}
