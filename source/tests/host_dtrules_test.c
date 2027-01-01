/* host_dtrules_test.c -- ExtendRR: can the deck test fail? Its rules (src/mods/decktest/dt_rules.c), its plan (dt_plan.c) and its
 * controls step (dt_controls.c) against made-up faults. Each fault has to be caught by its own rule and by no other.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/platform/input.h"
#include "../src/mods/decktest/dt_controls.h"
#include "../src/mods/decktest/dt_plan.h"
#include "../src/mods/decktest/dt_controls.c"
#include "../src/mods/decktest/dt_plan.c"
#include "../src/mods/decktest/dt_rules.c"

static int checks, fails;
#define CHECK(c, ...) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* what the player had with three decks in test9: a part in which nothing is wrong */
static void good(int32_t v[DT_RULES])
{
    static const int32_t G[DT_RULES] = { [DT_R_GAP] = 1650, [DT_R_CLOSE] = 0, [DT_R_REAL1] = 17100, [DT_R_REAL2] = 17100, [DT_R_TEMPO1] = 1736, [DT_R_TEMPO2] = 1736,
        [DT_R_LATE] = 0, [DT_R_EXTRA3] = 6860, [DT_R_EXTRA4] = 6720, [DT_R_RING] = 83, [DT_R_READY] = 1154, [DT_R_STICK] = 55, [DT_R_TURN] = 0, [DT_R_QUEUE] = 20,
        [DT_R_CPU0] = 0, [DT_R_CPU1] = 0, [DT_R_MEMORY] = 203 };
    memcpy(v, G, sizeof G);
}

/* ---- the wrong answer of test9 ---- */
static void test9(void)
{
    /* seconds before the end of the 4-deck part: what the log had. The song was 181.1 s long */
    struct dt_deck d = { 0 }; struct dt_song s = { 1, 1, 0, 0, 0, 77 };
    int counted = 0; int32_t least = INT32_MAX;
    for (int t = 0; t <= 1810; t++) {            /* tenths of a second: all of the song is decoded 17.1 s ahead, then up to its end */
        s.left_ms = 181100 - t * 100;
        s.ahead_ms = s.left_ms < 17200 ? s.left_ms - 100 : 17100;
        if (t < 30) s.ahead_ms = t * 600;
        if ((dt_counts(&d, &s, DT_FULL_MS, 1000 + t * 100) & DT_C_AHEAD)) { counted++; if (s.ahead_ms < least) least = s.ahead_ms; }
    }
    /* it counts from DT_FULL_MS on, while the rest of the start still fills: that has to be a YES in itself */
    CHECK(counted > 1500 && least >= DT_FULL_MS && dt_word_of(DT_R_REAL1, least) == DT_YES, "test9: the end of the song was counted (%d looks, least %d ms)", counted, (int)least);
    CHECK(dt_word_of(DT_R_REAL1, DT_FULL_MS) == DT_YES && dt_word_of(DT_R_REAL2, DT_FULL_MS) == DT_YES, "a song that fills would be a fault");
    /* the two moments of that log */
    struct dt_deck e;
    d.last = 12000; e = d; s.left_ms = 11500; s.ahead_ms = 11400; CHECK(e.armed && !(dt_counts(&e, &s, DT_FULL_MS, e.seen + 600) & DT_C_AHEAD), "11.4 s decoded with 11.5 s left counted");
    d.last = 3700; e = d; s.left_ms = 3600; s.ahead_ms = 3500; CHECK(!(dt_counts(&e, &s, DT_FULL_MS, e.seen + 200) & DT_C_AHEAD), "3.5 s decoded with 3.6 s left counted");
    /* the same 3.5 s in the middle of a song is a fault, and is caught */
    e = d; s.left_ms = 90000; CHECK(dt_counts(&e, &s, DT_FULL_MS, e.seen + 200) & DT_C_AHEAD, "3.5 s decoded with 90 s left did not count");
    int32_t v[DT_RULES]; good(v); v[DT_R_REAL1] = 3500;
    struct dt_answer a = dt_judge(v, NULL);
    CHECK(a.word == DT_NO && a.rule == DT_R_REAL1, "a deck that runs dry: word %d rule %d", a.word, a.rule);
    /* test9 with four decks, judged fairly: deck 1 was measured before its end only */
    good(v); v[DT_R_GAP] = 1620; v[DT_R_REAL1] = 11400 + 5700; v[DT_R_TURN] = 0;
    a = dt_judge(v, NULL);
    CHECK(a.word == DT_YES && a.rule == DT_RULES, "test9's four decks: word %d rule %d", a.word, a.rule);
}

/* ---- each fault, its own rule, no other ---- */
static void faults(void)
{
    static const struct { const char *what; int rule; int32_t just, no; } F[] = {
        { "a block 2.6 ms / 3.4 ms after the last", DT_R_GAP, 2600, 3400 },
        { "1 / 5 blocks close to a gap", DT_R_CLOSE, 1, 5 },
        { "deck 1 with 6 s / 2 s decoded", DT_R_REAL1, 6000, 2000 },
        { "deck 2 with 6 s / 2 s decoded", DT_R_REAL2, 6000, 2000 },
        { "Master Tempo 1 with 300 / 60 frames", DT_R_TEMPO1, 300, 60 },
        { "Master Tempo 2 with 300 / 60 frames", DT_R_TEMPO2, 300, 60 },
        { "3 / 60 blocks of an extra deck too late", DT_R_LATE, 3, 60 },
        { "deck 3 with 2 s / 0.5 s decoded", DT_R_EXTRA3, 2000, 500 },
        { "deck 4 with 2 s / 0.5 s decoded", DT_R_EXTRA4, 2000, 500 },
        { "10 blocks ready", DT_R_RING, 10, DT_NA },
        { "ready after 12 s / 40 s", DT_R_READY, 12000, 40000 },
        { "64 KB in 1.2 s / 4 s", DT_R_STICK, 1200, 4000 },
        { "waited half of the time for the stick", DT_R_TURN, 500, DT_NA },
        { "waited half of the time for the processor", DT_R_QUEUE, 500, DT_NA },
        { "core 1 full for 30 % / 80 % of the seconds", DT_R_CPU0, 30, 80 },
        { "core 2 full for 30 % / 80 % of the seconds", DT_R_CPU1, 30, 80 },
        { "60 MB / 20 MB free", DT_R_MEMORY, 60, 20 },
    };
    int32_t v[DT_RULES], g[DT_RULES]; struct dt_answer a; int seen = 0;
    good(g); a = dt_judge(g, NULL); CHECK(a.word == DT_YES && a.rule == DT_RULES, "nothing wrong: word %d rule %d", a.word, a.rule);
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) for (int hard = 0; hard < 2; hard++) {
        int32_t x = hard ? F[i].no : F[i].just;
        if (x == DT_NA) continue;
        good(v); v[F[i].rule] = x; seen |= 1 << F[i].rule;
        a = dt_judge(v, NULL);
        CHECK(a.word == (hard ? DT_NO : DT_JUST) && a.rule == F[i].rule, "%s: word %d, rule %d instead of %d", F[i].what, a.word, a.rule, F[i].rule);
        for (int r = 0; r < DT_RULES; r++) if (r != F[i].rule) CHECK(dt_word_of(r, v[r]) == DT_YES, "%s: rule %d fired too", F[i].what, r);
        /* the same with two decks alone: not the extra deck's fault */
        a = dt_judge(v, v);
        int b = DT_LIMIT[F[i].rule].base;
        CHECK(b == 1 ? a.word == DT_OPEN && a.base && a.rule == F[i].rule : b == 2 ? a.word == DT_YES : a.word == (hard ? DT_NO : DT_JUST), "%s, with two decks too: word %d", F[i].what, a.word);
        a = dt_judge(v, g);
        CHECK(a.word == (hard ? DT_NO : DT_JUST) && a.rule == F[i].rule, "%s, two decks alone were good: word %d", F[i].what, a.word);
        CHECK(dt_wants_alone(v) == (b != 0), "%s: wants two decks alone %d", F[i].what, dt_wants_alone(v));
    }
    CHECK(seen == (1 << DT_RULES) - 1, "a rule without a fault: %x", seen);
    /* worse with the extra deck than alone is still its fault */
    int32_t alone[DT_RULES]; good(alone); alone[DT_R_GAP] = 2500; good(v); v[DT_R_GAP] = 3000;
    a = dt_judge(v, alone); CHECK(a.word == DT_NO && a.rule == DT_R_GAP, "a gap, two decks only close to it: word %d", a.word);
    /* the limits themselves, on both sides */
    for (int r = 0; r < DT_RULES; r++) {
        const struct dt_limit *l = &DT_LIMIT[r]; int step = l->less ? -1 : 1;
        CHECK(dt_word_of(r, l->yes) == DT_YES && dt_word_of(r, l->yes + step) == DT_JUST, "rule %d: its first limit", r);
        if (l->no != DT_NEVER_UP && l->no != DT_NEVER_DOWN) CHECK(dt_word_of(r, l->no) == DT_NO && dt_word_of(r, l->no - step) == DT_JUST, "rule %d: its second limit", r);
        CHECK(l->name && l->bad && l->unit && strlen(l->bad) < 46, "rule %d: its words", r);
    }
    /* not measured is never a YES */
    for (int r = 0; r < DT_RULES; r++) {
        good(v); v[r] = DT_NA; a = dt_judge(v, NULL);
        CHECK(DT_LIMIT[r].need ? a.word == DT_OPEN && a.rule == r : a.word == DT_YES, "rule %d not measured: word %d", r, a.word);
    }
    dt_none(v); a = dt_judge(v, NULL); CHECK(a.word == DT_OPEN, "nothing measured at all: word %d", a.word);
    good(v); v[DT_R_REAL1] = DT_NA; v[DT_R_LATE] = 500; a = dt_judge(v, NULL); CHECK(a.word == DT_NO && a.rule == DT_R_LATE, "harm that was seen counts, whatever else is not known: word %d", a.word);
    /* a long run is made of minutes */
    good(v); int32_t m[DT_RULES]; dt_none(m); dt_worse(v, m); CHECK(!memcmp(v, g, sizeof v), "a minute without numbers changed them");
    good(m); m[DT_R_REAL2] = 7000; m[DT_R_GAP] = 2000; m[DT_R_MEMORY] = 220; dt_worse(v, m);
    CHECK(v[DT_R_REAL2] == 7000 && v[DT_R_GAP] == 2000 && v[DT_R_MEMORY] == 203, "the worse of two minutes");
    dt_none(v); dt_worse(v, m); CHECK(!memcmp(v, m, sizeof v), "the first minute");
}

/* ---- songs ---- */
static int look(struct dt_deck *d, struct dt_song *s, int32_t to, long *now)         /* the decoded sound goes to `to`, falling no faster than it plays; -> the last answer */
{
    int r;
    do {
        *now += 250;
        s->ahead_ms = s->ahead_ms - 250 > to ? s->ahead_ms - 250 : to;
        r = dt_counts(d, s, DT_FULL_MS, *now);
    } while (s->ahead_ms != to);
    return r;
}
static void songs(void)
{
    struct dt_deck d = { 0 }; struct dt_song s = { 1, 1, 0, 500, 200000, 1 }; long now = 1000;
    CHECK(!look(&d, &s, 500, &now) && look(&d, &s, 600, &now) == 0, "a song that was just loaded counted");
    now += 3000; CHECK(look(&d, &s, 700, &now) == DT_C_TEMPO, "3 s after PLAY Master Tempo counts, the decoded sound not yet");
    CHECK(look(&d, &s, 12000, &now) == (DT_C_AHEAD | DT_C_TEMPO), "12 s decoded: from here on it counts");
    CHECK(look(&d, &s, 900, &now) & DT_C_AHEAD, "it ran dry down to 0.9 s and did not count");
    look(&d, &s, 12000, &now); now += 250; s.ahead_ms = 300;
    CHECK(dt_counts(&d, &s, DT_FULL_MS, now) == 0, "SEARCH: 11.7 s gone at once is a jump, not a stick that is slow");
    CHECK(!(look(&d, &s, 310, &now) & DT_C_AHEAD) && look(&d, &s, 11000, &now) & DT_C_AHEAD, "after the jump it has to fill first");
    s.song = 2; now += 250; s.ahead_ms = 300; CHECK(!dt_counts(&d, &s, DT_FULL_MS, now), "the next song counted at once");
    long t = now;
    while (now < t + DT_ARM_MS - 250) CHECK(!(look(&d, &s, 300, &now) & DT_C_AHEAD), "too early");
    CHECK(look(&d, &s, 300, &now) & DT_C_AHEAD, "a stick that never fills it must count after a while");
    s.left_ms = 3200; CHECK(!(look(&d, &s, 300, &now) & (DT_C_AHEAD | DT_C_TEMPO)), "the last 3 s counted");
    s.left_ms = -1; CHECK(look(&d, &s, 300, &now) & DT_C_AHEAD, "no remaining time: only at_end can say it");
    s.at_end = 1; CHECK(!(look(&d, &s, 300, &now) & DT_C_AHEAD), "at_end counted");
    s.at_end = 0; s.playing = 0; CHECK(!look(&d, &s, 300, &now), "a stopped deck counted");
    s.playing = 1; CHECK(!(look(&d, &s, 300, &now) & DT_C_TEMPO), "just started: Master Tempo has nothing yet");
    s.ahead_ms = -1; now += 250; CHECK(!dt_counts(&d, &s, DT_FULL_MS, now), "cannot tell, and it counted");
    s.ahead_ms = 200; s.left_ms = 100000; CHECK(!(look(&d, &s, 200, &now) & DT_C_AHEAD), "after it could not tell, it has to fill first");
    s.loaded = 0; CHECK(!look(&d, &s, 200, &now), "no song");
    /* an extra deck keeps less */
    d = (struct dt_deck){ 0 }; s = (struct dt_song){ 1, 1, 0, 6800, 150000, 5 }; CHECK(dt_counts(&d, &s, DT_FULL_X, 1000) & DT_C_AHEAD, "an extra deck with 6.8 s");
}

/* ---- the plan ---- */
static int run(struct dt_plan *q, int decks, int what, int rule, int32_t x, int alone_too, const char *why)          /* a whole run with one fault; -> parts run */
{
    int n = 0;
    do {
        struct dt_part *p = &q->p[q->at]; int32_t v[DT_RULES]; good(v);
        int hit = p->what == what && (p->decks == decks || (alone_too && p->decks == 2));
        if (p->decks < 3) v[DT_R_LATE] = v[DT_R_EXTRA3] = v[DT_R_EXTRA4] = v[DT_R_RING] = v[DT_R_READY] = v[DT_R_STICK] = v[DT_R_TURN] = v[DT_R_QUEUE] = DT_NA;
        if (hit && !why) v[rule] = x;
        n++;
        if (!dt_next(q, v, hit ? why : NULL)) break;
    } while (n < 100);
    return n;
}
static void plan(void)
{
    struct dt_plan q; const struct dt_part *by; char t[96];
    dt_quick(&q, 1, 1);
    CHECK(q.n == 12 && q.p[0].decks == 2 && q.p[2].decks == 3 && q.p[11].decks == 4 && q.p[9].what == DT_VJ && q.p[9].decks == 4, "QUICK has %d parts", q.n);
    int32_t ms = dt_left_ms(&q, 0); CHECK(ms > 240000 && ms < 360000, "QUICK takes %d s", (int)(ms / 1000));
    CHECK(dt_left_ms(&q, 5000) == ms - 5000 && dt_left_ms(&q, INT32_MAX) == 0, "time left");
    CHECK(dt_result(&q, 3, &by) == DT_OPEN && !by->done, "before it ran it is not known");
    dt_why(t, sizeof t, by); CHECK(!strcmp(t, "not tested"), "%s", t);
    CHECK(run(&q, 0, 0, 0, 0, 0, NULL) == 12, "nothing wrong: 12 parts");
    CHECK(dt_result(&q, 2, NULL) == DT_YES && dt_result(&q, 3, &by) == DT_YES && dt_result(&q, 4, NULL) == DT_YES, "nothing wrong: YES three times");
    dt_why(t, sizeof t, by); CHECK(!strcmp(t, "all limits kept"), "%s", t);
    CHECK(dt_next(&q, NULL, NULL) == 0, "a step after the end");

    /* a gap with four decks and the effects: a NO for four decks only, and the picture is run once with two decks alone */
    dt_quick(&q, 1, 1); CHECK(run(&q, 4, DT_FX, DT_R_GAP, 3300, 0, NULL) == 13, "the part with two decks alone was added");
    CHECK(dt_result(&q, 3, NULL) == DT_YES && dt_result(&q, 4, &by) == DT_NO && by->what == DT_FX, "a gap with 4 decks");
    dt_why(t, sizeof t, by); CHECK(!strcmp(t, "a gap in the sound"), "%s", t);
    /* the same gap with two decks alone: nobody knows */
    dt_quick(&q, 1, 1); CHECK(run(&q, 4, DT_FX, DT_R_GAP, 3300, 1, NULL) == 13, "13 parts");
    CHECK(dt_result(&q, 4, &by) == DT_OPEN && dt_result(&q, 3, NULL) == DT_YES && dt_result(&q, 2, NULL) == DT_NO, "a gap with 2 decks too");
    dt_why(t, sizeof t, by); CHECK(!strcmp(t, "a gap in the sound, with 2 decks too"), "%s", t);
    /* a NO of one part does not end the run, and a part whose condition broke is not known */
    dt_quick(&q, 1, 1); CHECK(run(&q, 3, DT_DRAW, DT_R_LATE, 900, 0, NULL) == 12 && dt_result(&q, 3, NULL) == DT_NO && dt_result(&q, 4, NULL) == DT_YES, "3 decks NO, 4 decks go on");
    dt_quick(&q, 1, 1); run(&q, 3, DT_LIST, 0, 0, 0, "deck 2 was stopped");
    CHECK(dt_result(&q, 3, &by) == DT_OPEN, "a stopped deck is not a fault");
    dt_why(t, sizeof t, by); CHECK(!strcmp(t, "deck 2 was stopped"), "%s", t);
    /* two decks full, too: does not count */
    dt_quick(&q, 1, 1); run(&q, 3, DT_VJ, DT_R_CPU0, 100, 1, NULL); CHECK(dt_result(&q, 3, NULL) == DT_YES, "processor 1 is full with two decks too");
    /* every fault in every part: the plan never runs over its room and always ends */
    for (int r = 0; r < DT_RULES; r++) for (int c = 0; c < DT_CASES; c++) for (int d = 2; d <= 4; d++) {
        dt_quick(&q, 1, 1); int n = run(&q, d, c, r, DT_LIMIT[r].less ? 0 : 1000000, 1, NULL);
        CHECK(n >= 12 && n <= 15 && q.n <= DT_PARTS && q.at == q.n, "rule %d case %d decks %d: %d parts", r, c, d, n);
    }
    dt_quick(&q, 1, 0); CHECK(q.n == 9 && !dt_find(&q, 2, DT_REST), "a build that cannot rest the stock screen: %d parts", q.n);
    dt_quick(&q, 0, 1); CHECK(q.n == 8 && run(&q, 0, 0, 0, 0, 0, NULL) == 8, "without the DJ: 8 parts");
    dt_long(&q, 4); CHECK(q.n == 1 && dt_left_ms(&q, 0) > 1100000, "LONG");
    CHECK(run(&q, 4, DT_LONG, DT_R_GAP, 2500, 0, NULL) == 1 && dt_result(&q, 4, NULL) == DT_JUST && dt_result(&q, 3, NULL) == DT_NONE, "LONG with 4 decks");
}

/* ---- words ---- */
static void words(void)
{
    char t[40];
    dt_number(t, sizeof t, DT_R_GAP, 1654); CHECK(!strcmp(t, "1.65 ms"), "%s", t);
    dt_number(t, sizeof t, DT_R_REAL1, 17150); CHECK(!strcmp(t, "17.1 s"), "%s", t);
    dt_number(t, sizeof t, DT_R_RING, 83); CHECK(!strcmp(t, "83 of 96"), "%s", t);
    dt_number(t, sizeof t, DT_R_TURN, 123); CHECK(!strcmp(t, "12.3 %"), "%s", t);
    dt_number(t, sizeof t, DT_R_LATE, 0); CHECK(!strcmp(t, "0"), "%s", t);
    dt_number(t, sizeof t, DT_R_MEMORY, 203); CHECK(!strcmp(t, "203 MB"), "%s", t);
    dt_number(t, sizeof t, DT_R_STICK, DT_NA); CHECK(!strcmp(t, "?"), "%s", t);
}

/* ---- the controls ---- */
static long sweep(struct dt_controls *c, unsigned id, long now, int step)            /* one hand: left end, right end */
{
    for (int v = 500; v > 0; v -= step) dt_controls_key(c, id, v, now += 5);
    dt_controls_key(c, id, 0, now += 5);
    for (int v = 0; v < 1023; v += step) dt_controls_key(c, id, v, now += 5);
    dt_controls_key(c, id, 1023, now += 5);
    return now;
}
static long quiet(struct dt_controls *c, long now, long ms) { for (long e = now + ms; now < e; now += 50) dt_controls_tick(c, -1, -1, now); return now; }
static void controls(void)
{
    struct dt_controls c; char t[64]; long now = 1000;
    dt_controls_begin(&c, now);
    dt_controls_key(&c, RRP_KEY_CROSSFADER, 300, now); CHECK(c.at == DT_K_THRU && !c.m[DT_K_CROSS].events, "a control that was not asked for counted");
    CHECK(dt_controls_tick(&c, 0, -1, now) == 0 && c.at == DT_K_THRU, "the switch does not stand at THRU yet");
    CHECK(dt_controls_tick(&c, 1, -1, now += 300) == 1 && c.at == DT_K_CROSS, "THRU was not seen");
    now = sweep(&c, RRP_KEY_CROSSFADER, now, 40); CHECK(c.m[DT_K_CROSS].state == DT_KS_MOVES, "it moves");
    now = quiet(&c, now, 600); CHECK(c.m[DT_K_CROSS].state == DT_KS_STILL, "the hand is off: state %d", c.m[DT_K_CROSS].state);
    dt_controls_key(&c, RRP_KEY_CROSSFADER, 1021, now); dt_controls_key(&c, RRP_KEY_CROSSFADER, 1022, now + 20);
    dt_controls_tick(&c, -1, 990, now);
    now = quiet(&c, now, 2200); CHECK(c.at == DT_K_MIC && c.m[DT_K_CROSS].state == DT_KS_DONE && dt_jitter(&c.m[DT_K_CROSS]) == 2, "varies by %d", (int)dt_jitter(&c.m[DT_K_CROSS]));
    CHECK(c.m[DT_K_CROSS].least == 0 && c.m[DT_K_CROSS].most == 1023 && c.m[DT_K_CROSS].engine_most == 990, "its range");
    dt_control_says(t, sizeof t, &c, DT_K_CROSS); CHECK(!strcmp(t, "0 to 1023, varies by 2"), "%s", t);
    dt_controls_skip(&c, 1, now); CHECK(c.at == DT_K_MICLOW && c.m[DT_K_MIC].state == DT_KS_DONE, "PUSH: the switch stands there");
    now = quiet(&c, now, DT_K_WAIT_MS + 100); CHECK(c.at == DT_K_MICHI && c.m[DT_K_MICLOW].state == DT_KS_SILENT, "a knob that never arrives");
    dt_control_says(t, sizeof t, &c, DT_K_MICLOW); CHECK(!strcmp(t, "NO SIGNAL"), "%s", t);
    dt_controls_key(&c, RRP_KEY_MICHI, 70000, now); CHECK(c.m[DT_K_MICHI].odd == 1 && c.m[DT_K_MICHI].now == -1, "not a number between 0 and 1023");
    dt_controls_key(&c, RRP_KEY_MICHI, 200, now += 10); dt_controls_key(&c, RRP_KEY_MICHI, 400, now += 10);
    now = quiet(&c, now, DT_K_WAIT_MS); CHECK(c.at == DT_K_AUXOFF && c.m[DT_K_MICHI].state == DT_KS_DONE, "never at its ends");
    dt_control_says(t, sizeof t, &c, DT_K_MICHI); CHECK(!strcmp(t, "200 to 400 only"), "%s", t);
    dt_controls_skip(&c, 0, now); dt_control_says(t, sizeof t, &c, DT_K_AUXOFF); CHECK(!strcmp(t, "skipped"), "%s", t);
    now = sweep(&c, RRP_KEY_AUXLV, now, 40); now = quiet(&c, now, 600);
    dt_controls_key(&c, RRP_KEY_AUXLV, 700, now); CHECK(c.m[DT_K_AUX].state == DT_KS_MOVES, "the hand again, not jitter");
    now = quiet(&c, now, 600); CHECK(c.m[DT_K_AUX].state == DT_KS_STILL && c.m[DT_K_AUX].still_least == 700, "still at 700");
    now = quiet(&c, now, 2100); CHECK(c.at == DT_CONTROLS && dt_jitter(&c.m[DT_K_AUX]) == 0, "all done");
    dt_controls_key(&c, RRP_KEY_AUXLV, 1, now); dt_controls_skip(&c, 0, now); CHECK(!dt_controls_tick(&c, 1, 1, now) && c.at == DT_CONTROLS, "calls after the end");
    /* a slow hand is a hand: steps of 3, 8 a second are not taken for a control at rest */
    dt_controls_begin(&c, now); dt_controls_skip(&c, 1, now);
    dt_controls_key(&c, RRP_KEY_CROSSFADER, 0, now); dt_controls_key(&c, RRP_KEY_CROSSFADER, 1023, now);
    for (int v = 1020; v > 900; v -= 3) { dt_controls_key(&c, RRP_KEY_CROSSFADER, v, now); now = quiet(&c, now, 100); }
    CHECK(c.m[DT_K_CROSS].state == DT_KS_MOVES, "a slow hand: state %d", c.m[DT_K_CROSS].state);
}

int main(void)
{
    test9(); faults(); songs(); plan(); words(); controls();
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAILED" : "ALL_PASS", checks, fails);
    return fails != 0;
}
