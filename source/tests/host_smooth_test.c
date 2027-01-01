/* host_smooth_test.c -- ExtendRR: where a deck is to a part of a column (cdjview_smooth.c), host only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * S1 to S36 come from the draft of 28 December, in milliseconds as there; then what a player's steps of sound do to a waveform, and long songs.
 */
#include "host.h"
#include "../src/mods/cdjview/cdjview_smooth.c"

static struct cdjv_smooth e;
static uint32_t gen = 10, snaps;
static uint32_t smp(double ms) { return (uint32_t)(ms * 44.1 + 0.5); }
static void feed(int loaded, int have, int playing, double pos, double now, int reverse) { cdjv_smooth_feed(&e, gen, loaded, have, playing, smp(pos), (uint32_t)(now * 1000), reverse); }
static double ms_at(double now) { return cdjv_smooth_at(&e, (uint32_t)(now * 1000)) / 44.1; }
static int is(double now, double ms) { return fabs(ms_at(now) - ms) < 0.02; }                 /* a sample is 0.023 ms */
static int rate(double x) { return fabs(e.rate * 1000 / 44.1 - x) < 0.001; }                  /* 1 = as recorded */
static void fresh(void) { memset(&e, 0, sizeof e); gen = 10; feed(1, 1, 1, 10000, 1000, 0); snaps = e.snapped; }
static void at(double pos, double now) { feed(1, 1, 1, pos, now, 0); }
static void no_snap(const char *why) { CHECK(e.snapped == snaps, why); snaps = e.snapped; }
static void one_snap(const char *why) { CHECK(e.snapped == snaps + 1, why); snaps = e.snapped; }

/* pictures every 50 ms, up to `late` ms late, of a song at `tempo` whose place goes on in blocks of 64 samples. -> how far the steps from picture to picture are from
 * what the time between them asks for, at most, in ms: raw[0] the player's own, raw[1] the estimate; off: how far that ever is from the true place, less the mean of the blocks */
static void run(double tempo, double step, double late, double raw[2], double *off)          /* step: ms from picture to picture */
{
    double was[2] = { 0, 0 }, then = 0; uint32_t r = 7; raw[0] = raw[1] = *off = 0; memset(&e, 0, sizeof e);
    for (int i = 0; i < 2000; i++) {
        r = r * 1103515245u + 12345; const double now = 5000 + i * step + late * (r >> 16 & 255) / 255, is_smp = (20000 + now * tempo) * 44.1;
        const uint32_t said = (uint32_t)(is_smp / 64) * 64;
        cdjv_smooth_feed(&e, 1, 1, 1, 1, said, (uint32_t)(now * 1000), 0);
        const double p[2] = { said / 44.1, cdjv_smooth_at(&e, (uint32_t)(now * 1000)) / 44.1 };
        for (int k = 0; k < 2 && i > 40; k++) { const double d = fabs(p[k] - was[k] - (now - then) * tempo); if (d > raw[k]) raw[k] = d; }
        const double o = fabs(p[1] - (is_smp - 32) / 44.1); if (i > 40 && o > *off) *off = o;
        was[0] = p[0]; was[1] = p[1]; then = now;
    }
}

int main(void)
{
    fresh();
    CHECK(is(1000, 10000) && e.snapped == 1, "S1 first position is authoritative, with no invented velocity");
    at(10050, 1050);
    CHECK(rate(1) && is(1050, 10050), "S2 constant playback measures one millisecond per millisecond");
    CHECK(is(1075, 10075) && is(1100, 10100) && is(1200, 10150), "S3 extrapolation is fine-grained and capped at 100 ms");
    no_snap("S4 ordinary feeds do not snap");
    at(10100, 1100);
    CHECK(is(1100, 10100), "S5 a normal source correction remains authoritative");
    no_snap("S6 normal source corrections are not seeks");
    at(10200, 1200);
    CHECK(rate(1) && is(1225, 10225), "S7 velocity comes from measured positions, including tempo change");
    no_snap("S8 a tempo update is not a seek");
    at(10250, 1225);
    CHECK(rate(2) && is(1225, 10250), "S9 a subsequent interval measures the new rate");
    no_snap("S10 no tempo discontinuity is invented");

    feed(1, 1, 0, 10250, 1300, 0);
    CHECK(is(1300, 10250) && is(1400, 10250), "S11 pause stops at once");
    one_snap("S12 pause snaps exactly once");
    feed(1, 1, 1, 10250, 1350, 0);
    CHECK(is(1350, 10250), "S13 resume snaps to the authoritative playhead, no catch-up");
    one_snap("S14 resume snaps exactly once");
    at(10300, 1400);
    CHECK(is(1425, 10325), "S15 resume can measure a new rate normally");
    no_snap("S16 ordinary resume updates do not snap");

    at(30000, 1450);
    CHECK(is(1500, 30000), "S17 hot cue / beat jump snaps immediately, never rubber-bands");
    one_snap("S18 a seek snaps exactly once");
    at(5000, 1500);
    CHECK(is(1500, 5000), "S19 loop wrap snaps, never interpolates through the loop end");
    one_snap("S20 loop wrap snaps exactly once");
    at(5050, 1550); gen++; at(2000, 1600);
    CHECK(is(1600, 2000), "S21 a load always snaps, also at a nearby position");
    one_snap("S22 load snaps exactly once");
    feed(0, 0, 0, 0, 1650, 0);
    CHECK(is(1650, 0), "S23 unload clears the estimate");
    one_snap("S24 unload snaps exactly once");

    fresh(); at(10050, 1050);
    CHECK(is(1350, 10150) && is(1351, 10150) && is(5000, 10150), "S25 at 300 ms the 100 ms cap holds; stale evidence holds it without a backwards jump");
    at(10060, 1060);
    CHECK(is(1060, 10060), "S26 a short interval is measured normally");
    at(10060, 1060);
    CHECK(is(1080, 10060), "S27 repeated timestamps stop, without manufacturing speed");
    no_snap("S28 repeated timestamps are not seeks");

    fresh(); at(10050, 1050); feed(1, 1, 1, 10050, 1050, 1);
    CHECK(is(1075, 10050), "S29 reverse transport snaps instead of using forward history");
    one_snap("S30 reverse snaps exactly once");

    fresh();
    for (int i = 0; i < 20; i++) at(10000 + i * 3, 1000 + i * 16);
    CHECK(is(1310, 10057), "S31 irregular source timestamps never extrapolate beyond the 100 ms bound");
    no_snap("S32 small timestamp jitter does not turn into repeated seek redraws");

    fresh(); cdjv_smooth_feed(&e, gen, 1, 1, 1, 0xffffffffu - 5, 1050000, 0);
    CHECK(cdjv_smooth_at(&e, 1200000) == 0xffffffffu - 5, "S33 extreme positions cannot wrap the estimate");
    fresh(); at(10050, 1050);
    CHECK(is(1400, 10150), "S34 stale evidence holds its bounded position");
    at(10050, 1401);
    CHECK(is(1401, 10050) && !e.rate, "S35 a late source sample snaps to the authoritative position, with no catch-up");
    one_snap("S36 a late source sample is a discontinuity");

    /* what was wrong in the draft */
    { double raw[2], off; int ok = 1; static const double T[] = { 0.5, 0.84, 1, 1.0371, 1.16, 2 };
      for (int t = 0; t < 6; t++) for (int l = 0; l < 2; l++) {
          run(T[t], 50, l * 12, raw, &off); printf("INFO tempo %.4f, pictures up to %d ms late: a step is off by %.2f ms as the player says it, by %.2f ms here; at most %.2f ms from the true place\n", T[t], l * 12, raw[0], raw[1], off);
          ok &= (l == 0 || raw[0] > 1.35) && raw[1] < raw[0] / 2 && raw[1] < 0.4 && off < 0.8;
      }
      CHECK(ok, "S37 the player's blocks of 1.45 ms: from picture to picture less than half as uneven as they are, at every tempo, and never more than 0.8 ms from the true place"); }
    { double raw[2], off; int ok = 1; static const double T[] = { 0.84, 1.0371, 1.16 };         /* 30 and 40 frames a second */
      for (int t = 0; t < 3; t++) for (int step = 25; step <= 33; step += 8) for (int late = 0; late <= 4; late += 2) {
          run(T[t], step, late, raw, &off); ok &= raw[1] < raw[0] / 2 && off < 0.9;
          if (raw[1] >= raw[0] / 2 || off >= 0.9) printf("     tempo %.4f, %d ms, up to %d ms late: off by %.2f as the player says it, by %.2f here, %.2f from the true place\n", T[t], step, late, raw[0], raw[1], off);
      }
      CHECK(ok, "S41 the same at 30 and 40 frames a second, with pictures up to 4 ms late"); }
    CHECK(cdjv_step_ms(50, 0) == 50 && cdjv_step_ms(25, 0) == 25 && cdjv_step_ms(200, 0) == 200, "S42 nobody else needs the processor: as many pictures as asked for");
    CHECK(cdjv_step_ms(50, 1) == 100 && cdjv_step_ms(33, 1) == 100 && cdjv_step_ms(25, 1) == 100 && cdjv_step_ms(200, 1) == 400, "S42 stems or extra decks need it: 10 a second at most, also with 30 or 40, and half of what is less");
    memset(&e, 0, sizeof e); { int ok = 1; for (int i = 0; i < 100; i++) { cdjv_smooth_feed(&e, 1, 1, 1, 1, smp(80 * 60000.0 + i * 50), 0xffffffffu - 2000000u + (uint32_t)i * 50000u, 0); ok &= fabs(cdjv_smooth_at(&e, e.at_us) - smp(80 * 60000.0 + i * 50)) < 1; }
      CHECK(ok && e.snapped == 1, "S38 80 minutes into a mix, and while the clock starts anew: nothing stands still, nothing jumps"); }
    fresh(); for (int i = 1; i < 9; i++) at(10000 + i * 50, 1000 + i * 50);
    { int ok = 1; for (int by = -90; by <= 90; by += 9) { if (by > -4 && by < 4) continue; struct cdjv_smooth keep = e; at(10450 + by, 1450); ok &= is(1450, 10450 + by); e = keep; }
      CHECK(ok, "S39 a small jump, 4 to 90 ms either way: at once at the player's place, nothing glides"); }
    { int ok = 1; double p = 10400; for (int i = 1; i < 60; i++) { p += 50 * sin(i * 0.7) * 3; if (p < 0) p = 0; at(p, 1400 + i * 50); ok &= fabs(ms_at(1400 + i * 50) - p) <= 3.0; }
      CHECK(ok, "S40 a scratch: never more than 3 ms from where the player is"); }
    RESULT();
}
