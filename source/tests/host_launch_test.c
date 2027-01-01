/* host_launch_test.c -- launch on the bar: when it starts, against a simulated deck whose position moves in audio blocks.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/launch/launch_core.c"
static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL "); printf(__VA_ARGS__); puts(""); } } while (0)
static uint32_t g_seed = 1;
static int rnd(int n) { g_seed = g_seed * 1664525u + 1013904223u; return (int)((g_seed >> 8) % (uint32_t)n); }
struct deck { double beat0; uint32_t bpm; int block_us, playing, ok; };                    /* beat0: at time 0 */
static double true_beat(const struct deck *d, double us) { return d->beat0 + us * d->bpm / 6e9; }
static struct ln_sample look(const struct deck *d, int64_t us)
{
    int64_t t = us / d->block_us * d->block_us; double b = true_beat(d, (double)t);
    int64_t q = (int64_t)(b * 65536); int bar = (int)((((q >> 16) % 4) + 4) % 4) + 1;      /* beat 0 is a "one" */
    return (struct ln_sample){ us, q, (uint32_t)bar, d->bpm, d->ok, d->playing };
}
/* runs until it goes; -> the error against the bar in us, *waited in beats; 1e9 = lost */
static double run(struct deck *d, int lead, int step, int jitter, double *waited)
{
    struct ln_wait w = { 0 }; struct ln_sample s = look(d, 1000); int64_t left, t = 1000; int beats, prev = 99;
    if (ln_aim(&w, &s, lead)) return 1e9;
    for (int i = 0; i < 200000; i++) {
        s = look(d, t); int r = ln_step(&w, &s, &left, &beats);
        if (beats > prev) CHECK(0, "the count goes up: %d after %d", beats, prev); prev = beats;
        if (r == LN_LOST) return 1e9;
        if (r == LN_GO) { double at = true_beat(d, (double)t + lead), bar = (double)((int64_t)(at / 4 + .5)) * 4; *waited = at - true_beat(d, 1000); return (at - bar) * 6e9 / d->bpm; }
        t += (left < step ? left : step) + rnd(jitter + 1);
    }
    return 1e9;
}
int main(void)
{
    double worst = 0, longest = 0, shortest = 99, w = 0; int lost = 0;
    for (int i = 0; i < 20000; i++) {
        struct deck d = { rnd(400000) / 1000.0, 7000 + (uint32_t)rnd(11000), 2900 + rnd(8800), 1, 1 };
        double e = run(&d, rnd(20000), 5000, 300, &w);
        if (e > 1e8) { lost++; continue; }
        if (e < 0) e = -e; if (e > worst) worst = e; if (w > longest) longest = w; if (w < shortest) shortest = w;
    }
    printf("INFO worst %.2f ms from the bar, waits %.2f .. %.2f beats\n", worst / 1000, shortest, longest);
    CHECK(!lost, "L1 a deck that plays is never lost (%d)", lost);
    CHECK(worst < 6000, "L2 the start is within 6 ms of the bar at any tempo and block size (%.2f)", worst / 1000);
    CHECK(longest < 4.5 && shortest > 0, "L3 it waits a bar at most, plus what is too near (%.2f)", longest);
    struct deck d = { 8.5, 12800, 5800, 1, 1 }; struct ln_wait a = { 0 }; int64_t left; int beats; struct ln_sample s = look(&d, 0);
    CHECK(!ln_aim(&a, &s, 5000) && a.target == 12 * 65536, "L4 from beat 8.5 the next bar is beat 12");
    s = look(&d, 6000); CHECK(ln_step(&a, &s, &left, &beats) == LN_WAIT && beats == 4, "L5 the count starts at 4 (%d)", beats);
    d.beat0 = 11.95; memset(&a, 0, sizeof a); s = look(&d, 0); ln_aim(&a, &s, 5000); CHECK(a.target == 16 * 65536, "L6 23 ms before a bar: the one after it");
    d.beat0 = 8.5; memset(&a, 0, sizeof a); s = look(&d, 0); ln_aim(&a, &s, 5000); d.beat0 = 4.6; s = look(&d, 10000);
    CHECK(ln_step(&a, &s, &left, &beats) == LN_WAIT && a.target == 8 * 65536 && a.moved == 1, "L7 the other deck looped back: its next bar from there");
    d.beat0 = 41.2; s = look(&d, 20000); CHECK(ln_step(&a, &s, &left, &beats) == LN_WAIT && a.target == 44 * 65536 && a.moved == 2, "L8 it jumped ahead: the same, no start in the wrong place");
    d.playing = 0; s = look(&d, 30000); CHECK(ln_step(&a, &s, &left, &beats) == LN_LOST, "L9 it stopped: given up");
    memset(&a, 0, sizeof a); s = look(&d, 0); CHECK(ln_aim(&a, &s, 0) == -1, "L10 nothing plays: nothing to wait for");
    d.playing = 1; s = look(&d, 0); s.bar = 0; CHECK(ln_aim(&a, &s, 0) == -1, "L11 no bars in its grid: the same");
    d.beat0 = 8.1; s = look(&d, 0); ln_aim(&a, &s, 0); d.ok = 0; s = look(&d, 200000); CHECK(ln_step(&a, &s, &left, &beats) == LN_WAIT, "L12 a reading missed: it goes on");
    s = look(&d, 500000); CHECK(ln_step(&a, &s, &left, &beats) == LN_LOST, "L13 none for 0.4 s: given up");
    printf("RESULT %s (%d checks, %d failures)\n", failures ? "FAIL" : "ALL_PASS", checks, failures);
    return failures != 0;
}
