/* host_fx_test.c -- ExtendRR: the effects of the FX page on the build machine (run by tools/test_host.sh).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real fx_rack.c, fx_unit.c and fx_list.c. Checked is what must hold for every effect: not one
 * bit changed when nothing runs, no bad numbers, never more than 1 dB over the song nor over full scale, no step at ON,
 * OFF, LEVEL, BEAT and a change of effect, and nothing of one song on the other after the CHANNEL
 * switch moved. How it sounds is measured elsewhere.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/mods/beatx/fx_rack.c"
#include "../src/mods/beatx/fx_unit.c"
#include "../src/mods/beatx/fx_list.c"

#define N 64
#define SR 44100.f
static struct fx_rack *R;
static float *mem;
static int done, bad;
static struct fx_beat at;
enum { SPACE, NOISE, SWEEP, PHONE, GATE, TREM, JET, CRUSH, VOWEL, RISER };                                /* as in FX_LIST */

static void check(int ok, const char *what, const char *who)
{
    done++; bad += !ok;
    printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what, who ? ": " : "", who ? who : "");
}
static void fresh(void) { fx_rack_init(R, mem, FXP_N); at = (struct fx_beat){ 0, 126.f, 1, 1 }; }
static struct fx_want want(int fx, int on, float level, float beats)
{
    return (struct fx_want){ fx < 0 ? NULL : &FX_LIST[fx], on, level, beats, fx < 0 ? 0 : FX_LIST[fx].first, FX_SPEED_FIRST };
}
static void next(void) { at.beats += 126.0 / 60 / SR * N; }
static unsigned seed = 1;
static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.f; }
/* a song without sharp edges: a step in the output is then the effect's */
static void tone(float *b, long t, float hz) { for (int i = 0; i < N; i++) { double a = 2 * M_PI * hz * (double)(t * N + i) / SR; b[2 * i] = 0.5f * (float)sin(a); b[2 * i + 1] = 0.5f * (float)cos(a); } }
/* the largest second difference: a step or a corner shows, a low tone does not */
static float corner(float *z, const float *b)
{
    float m = 0;
    for (int i = 0; i < N; i++) { float d = fabsf(b[2 * i] - 2 * z[1] + z[0]); if (d > m) m = d; z[0] = z[1]; z[1] = b[2 * i]; }
    return m;
}

/* NOISE UP and NOISE RISER without their noise: what is left must be as smooth as the song. Both places, any slot. */
static void hush(void)
{
    for (int p = 0; p < FXP_N; p++) for (int i = 0; i < 2; i++) {
        struct fx_slot *s = &R->p[p].u.s[i];
        if (s->fx && s->fx->run == fx_riser_run) { riser_t *q = &((struct fx_st_riser *)s->st)->r; q->sl = q->sr = 0; }
        if (s->fx && s->fx->run == fx_noise_run) memset(((struct fx_st_noise *)s->st)->rnd, 0, sizeof ((struct fx_st_noise *)s->st)->rnd);
    }
}

static void stock(void)
{
    float b[2 * N], c[2 * N]; int same = 1;
    fresh();
    for (int k = 0; k < 4000; k++) {
        struct fx_want w = want(k / 500 % FX_LIST_N, k & 256 ? 1 : 0, k & 256 ? 0.f : 0.7f, 1.f);        /* OFF, or ON at LEVEL 0 */
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        for (int i = 0; i < 2 * N; i++) b[i] = c[i] = k % 50 ? 2.f * rnd() - 1.f : -0.f;
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        same &= !memcmp(b, c, sizeof b);
    }
    check(same, "OFF, and ON at LEVEL 0: not one bit changed", NULL);
}
/* what the effect does by itself at these settings, nobody moving anything: the sharpest corner. pick < 0: the first choice */
static float alone(int f, float lv, float len, int pick)
{
    float b[2 * N], z[2] = { 0, 0 }, m = 0;
    fresh();
    for (long t = 0; t < 1400; t++) {
        struct fx_want w = want(f, 1, lv, len); if (pick >= 0) w.pick = pick;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        tone(b, t, 220.f); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); hush(); next();
        float c = corner(z, b); if (t > 300 && c > m) m = c;
    }
    return m;
}
static void each(int f)
{
    const char *name = FX_LIST[f].name;
    float b[2 * N], z[2] = { 0, 0 }, base = 0, worst = 0, top = 0; int finite = 1;
    long t = 0;
    float own = 0; static const float SET[6][2] = { { .3f, .75f }, { 1.f, .75f }, { .1f, .75f }, { .1f, .25f }, { .8f, 1.f }, { 1.f, .5f } };
    for (int i = 0; i < 6; i++) { float c = alone(f, SET[i][0], SET[i][1], -1); if (c > own) own = c; }
    fresh();
    /* ON, LEVEL jumps, BEAT jumps, OFF, ON at full */
    for (; t < 9000; t++) {
        float lv = t < 1000 ? .3f : t < 1800 ? 1.f : t < 2600 ? .1f : t < 3400 ? .8f : 1.f, len = t < 2000 ? .75f : t < 3000 ? .25f : t < 4000 ? 1.f : .5f;
        struct fx_want w = want(f, (t > 200 && t < 5000) || t > 6500, lv, len);
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        tone(b, t, 220.f);
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); hush(); next();
        float m = corner(z, b);
        if (t > 2 && t < 200 && m > base) base = m;
        if (t > 200 && m > worst) worst = m;
        for (int i = 0; i < 2 * N; i++) { finite &= isfinite(b[i]) != 0; if (fabsf(b[i]) > top) top = fabsf(b[i]); }
    }
    printf("     %s: corner %.5f, the tone itself %.5f, the effect left alone %.5f; peak %.3f of 0.5\n", name, worst, base, own, top);
    /* a corner of the gate's: the player's own TRANS has straight edges of 3.3 ms, that is .0034 of this tone at each of them, so two on top of each other .0068 */
    check(worst < 4.f * base || worst < 1.5f * own || (f == GATE && worst < .005f), "no step at ON, OFF, LEVEL, BEAT", name);
    check(finite && top <= 1.f, "never over full scale", name);

    /* bad numbers and what is far too loud */
    fresh(); finite = 1;
    for (t = 0; t < 6000; t++) {
        struct fx_want w = want(f, 1, 1.f, .25f);
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        for (int i = 0; i < 2 * N; i++) b[i] = t < 3000 ? .8f * (2.f * rnd() - 1.f) : 0.f;
        if (t % 97 == 5 && t < 3000) { b[7] = NAN; b[20] = INFINITY; b[33] = -1e30f; }
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        for (int i = 0; i < 2 * N; i++) finite &= isfinite(b[i]) && fabsf(b[i]) < 1.f;
    }
    check(finite, "bad numbers in the song: none come out", name);

    /* OFF: a tail may ring, then the place is free and the song untouched again */
    long quiet = -1;
    for (t = 0; t < 14 * 689; t++) {
        struct fx_want w = want(f, 0, 1.f, .25f);
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        memset(b, 0, sizeof b);
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        if (!fx_unit_busy(&R->p[0].u) && quiet < 0) quiet = t;
    }
    printf("     %s: over %.1f s after OFF\n", name, quiet * N / SR);
    check(quiet >= 0, "after OFF it comes to an end", name);
}
/* BEAT as a choice: every one after every other while it is ON, and numbers no list has */
static void choices(int f)
{
    float b[2 * N], z[2] = { 0, 0 }, step = 0, top = 0, own = 0; int k = FX_LIST[f].picks, same = 1;
    for (int p = 0; p < k; p++) { float c = alone(f, .9f, 1.f, p); if (c > own) own = c; }
    static float a[600][2 * N];
    fresh();
    for (long t = 0; t < 300 * k * k + 300; t++) {
        struct fx_want w = want(f, 1, .9f, 1.f); w.pick = (int)(t / 300 % 2 ? t / 600 / k : t / 600 % k) % k;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        tone(b, t, 220.f); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); hush(); next();
        float m = corner(z, b); if (t > 2 && m > step) step = m;
        for (int i = 0; i < 2 * N; i++) if (!(fabsf(b[i]) <= top)) top = fabsf(b[i]);
    }
    for (int wild = 0; wild < 2; wild++) {
        fresh();
        for (long t = 0; t < 600; t++) {
            struct fx_want w = want(f, 1, .9f, 1.f); w.pick = wild ? (t & 1 ? -7 : 1000) : 0;
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
            tone(b, t, 220.f); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
            if (!wild) memcpy(a[t], b, sizeof b); else same &= !memcmp(a[t], b, sizeof b);
        }
    }
    check((step < .002f || step < 1.5f * own) && top <= 1.f && same, "BEAT as a choice: no step, not too loud, a wrong one is the first", FX_LIST[f].name);
}
/* the CHANNEL switch: deck 1 plays, deck 2 is silent. Whatever is heard on deck 2 is deck 1's. */
static void moved(int f, int when, int gone)
{
    static float kept[3000 * 2 * N]; const int makes = f == RISER;      /* it makes sound itself, on a silent deck too: then the new deck must not know what the old one played */
    for (int pass = 0; pass <= makes; pass++) {
    const float own = alone(f, 1.f, .75f, -1);
    float a[2 * N], b[2 * N], c[2 * N], other = 0, z[2] = { 0, 0 }, step = 0; int same = 1;
    fresh();
    for (long t = 0; t < 6000; t++) {
        int ch = t < 3000 ? FXC_DECK1 : FXC_DECK2, on = when == 0 ? t > 500 : when == 1 ? t >= 3001 : t > 500 && (t < 2999 || t > 3000);
        struct fx_want w = want(f, on, 1.f, .75f);
        fx_rack_set(R, FXP_KEYS, ch, &w);
        if (when == 2) fx_rack_way(R, t > 2990, t > 2990 && t < 3200, 0);
        tone(a, t, pass ? 330.f : 220.f); memcpy(c, a, sizeof c); memset(b, 0, sizeof b);
        if (!gone || t < 3000) fx_rack_run(R, FXC_DECK1, &at, SR, a, N);
        fx_rack_run(R, FXC_DECK2, &at, SR, b, N); hush(); next();
        if (makes && t >= 3000 && !pass) memcpy(kept + (t - 3000) * 2 * N, b, sizeof b);
        if (makes && t >= 3000 && pass) for (int i = 0; i < 2 * N; i++) b[i] -= kept[(t - 3000) * 2 * N + i];
        if (!makes || t < 3000 || pass) for (int i = 0; i < 2 * N; i++) if (fabsf(b[i]) > other) other = fabsf(b[i]);
        float m = corner(z, a);
        if (t > 2985 && !gone && m > step) step = m;
        if (t > 3010 && !gone) same &= !memcmp(a, c, sizeof a);
    }
    static const char *const W[] = { "switch moved while ON", "switch moved just before ON", "switch moved during the way out" };
    check(other < 1e-12f, gone ? "old deck gone, then moved: nothing of it on the new one" : W[when], FX_LIST[f].name);
    if (!gone) check(same && (step < 0.002f || step < 1.5f * own), "   and the old deck is its plain song again, without a step", FX_LIST[f].name);
    }
}
/* TRIM lower: the same sound, only quieter. Both under full scale with the effect on top: over it the limiter has work */
static void same_when_quiet(int f)
{
    static float loud[2000][2 * N]; double off = 0, all = 0;
    for (int half = 0; half < 2; half++) {
        fresh(); seed = 5;
        for (int t = 0; t < 2000; t++) {
            float b[2 * N], hit = t % 170 < 12 ? 1.f : .2f;
            struct fx_want w = want(f, 1, .9f, .5f);
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
            for (int i = 0; i < 2 * N; i++) b[i] = (half ? .0625f : .25f) * .9f * hit * (2.f * rnd() - 1.f);
            fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
            if (!half) memcpy(loud[t], b, sizeof b);
            else for (int i = 0; i < 2 * N; i++) { double d = 4. * b[i] - loud[t][i]; off += d * d; all += (double)loud[t][i] * loud[t][i]; }
        }
    }
    printf("     %s: 12 dB lower, difference %.0f dB\n", FX_LIST[f].name, 10 * log10(off / all + 1e-30));
    check(off < 1e-4 * all, "TRIM 12 dB lower: the same sound", FX_LIST[f].name);
}
static void there_and_back(void)
{
    float a[2 * N], b[2 * N], z[2] = { 0, 0 }, step = 0, other = 0;
    fresh();
    for (long t = 0; t < 4000; t++) {                                    /* the switch goes to and fro, sometimes for one block only */
        struct fx_want w = want(SPACE, 1, .8f, .5f);
        fx_rack_set(R, FXP_KEYS, t > 500 && t % 400 < 1 + t / 1000 ? FXC_DECK2 : FXC_DECK1, &w);
        tone(a, t, 220.f); memset(b, 0, sizeof b);
        fx_rack_run(R, FXC_DECK1, &at, SR, a, N); fx_rack_run(R, FXC_DECK2, &at, SR, b, N); next();
        float m = corner(z, a); if (t > 2 && m > step) step = m;
        for (int i = 0; i < 2 * N; i++) if (fabsf(b[i]) > other) other = fabsf(b[i]);
    }
    printf("     to and fro: corner %.5f\n", step);
    check(other < 1e-12f && step < 0.004f, "switch to and fro: no step, nothing on the other deck", NULL);
}
static void way_out(int f)
{
    float own = alone(f, .8f, .5f, -1);
    float b[2 * N], c[2 * N], z[2] = { 0, 0 }, step = 0, held = 0; int same = 1;
    fresh();
    for (long t = 0; t < 20000; t++) {
        struct fx_want w = want(f, t > 200 && t < 1500, .8f, .5f);
        if (t >= 9500 && t < 10002) w.on = 1;                            /* a second time, let go at once */
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        fx_rack_way(R, (t >= 1000) + (t >= 10000), (t >= 1000 && t < 2400) || (t >= 10000 && t < 10010), 0);
        tone(b, t, 220.f); memcpy(c, b, sizeof c);
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); hush(); next();
        float m = corner(z, b); if (t > 2 && m > step) step = m;
        if (t > 2300 && t < 2400) for (int i = 0; i < 2 * N; i++) if (fabsf(b[i]) > held) held = fabsf(b[i]);
        if ((t > 9400 && t < 9500) || t > 19900) same &= !memcmp(b, c, sizeof b);
    }
    printf("     %s: corner %.5f, held to the end %.3f\n", FX_LIST[f].name, step, held);
    check(step < 0.004f || step < 1.5f * own, "way out: no step", FX_LIST[f].name);
    check(held < 0.25f, "way out held: the song is away, the echo fades", FX_LIST[f].name);
    check(same, "way out: then the plain song, bit for bit, twice", FX_LIST[f].name);
}
/* the echo of the way out: 3/4 beat, below 61 BPM 3/8. A click just before the press, and the time to its first repeat */
static void in_time(void)
{
    static const float BPM[] = { 45, 60, 62, 81, 126, 200 };
    double worst = 0;
    for (int k = 0; k < 6; k++) {
        float b[2 * N], top = 0; long at_top = 0, len = (long)((BPM[k] < 61 ? .375 : .75) * 60 / BPM[k] * SR + .5), click = 201 * N;
        fresh(); at.bpm = BPM[k];
        for (long t = 0; t < 201 + len * 3 / 2 / N; t++) {
            struct fx_want w = want(SWEEP, 1, .02f, 8.f);
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fx_rack_way(R, t >= 190, t >= 190, 0);
            memset(b, 0, sizeof b); if (t == 201) b[0] = b[1] = .8f;
            fx_rack_run(R, FXC_DECK1, &at, SR, b, N); at.beats += BPM[k] / 60. / SR * N;
            for (int j = 0; j < N; j++) if (t * N + j > click + len / 2 && fabsf(b[2 * j]) > top) { top = fabsf(b[2 * j]); at_top = t * N + j; }
        }
        double off = fabs((double)(at_top - click - len)) * 1000 / SR;
        if (off > worst || top < .01f) worst = top < .01f ? 1e9 : off;
    }
    printf("     repeats are off by at most %.2f ms\n", worst);
    check(worst < .2, "way out: its echo is in time from 45 to 200 BPM", NULL);
}
/* NOISE UP: one rise. It is at the top on a beat, stays there, runs on at LEVEL 0, and starts from the bottom at the next ON */
static void rise(void)
{
    static const float LEN[] = { 4, 8, 16, 32 }, BPM[] = { 60, 126, 200 };
    double worst = 0, late = 0; int up = 1, again = 1, same = 1, plain = 1;
    for (int p = 0; p < 4; p++) for (int k = 0; k < 3; k++) {
        float b[2 * N], c[2 * N], far = 0; double on = 0, top = 0;
        fresh(); at.bpm = BPM[k]; at.beats = 3 + 7 * rnd() - (p == 1 ? 40 : 0);
        long blocks = (long)((LEN[p] + 6) * 60 / BPM[k] * SR / N), t = 0;
        for (; t < blocks + 200; t++) {
            struct fx_want w = want(NOISE, t >= 100 && t < blocks, 1.f, 1.f); w.pick = p;
            if (t > blocks / 3 && t < blocks / 2) w.level = 0.f;
            if (t == 100) on = at.beats;
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
            tone(b, t, 220.f); memcpy(c, b, sizeof b); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); at.beats += BPM[k] / 60. / SR * N;
            if (t > blocks / 3 + 180 && t < blocks / 2) same &= !memcmp(b, c, sizeof b);
            if (t > blocks + 60) plain &= !memcmp(b, c, sizeof b);
            float now = fx_unit_far(&R->p[0].u, &FX_LIST[NOISE]);
            if (t >= 100 && t < blocks) { up &= now >= far; far = now; if (now >= 1.f && !top) top = at.beats; }
        }
        double off = fabs(top - floor(top + .5)) * 60000 / BPM[k], len = top - on - LEN[p];
        if (!top) off = 1e9;
        if (off > worst) worst = off;
        if (fabs(len) > late) late = fabs(len);
        struct fx_want w = want(NOISE, 1, 1.f, 1.f); w.pick = p;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); tone(b, 0, 220.f); fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
        again &= fx_unit_far(&R->p[0].u, &FX_LIST[NOISE]) < .01f;
    }
    printf("     the top is at most %.1f ms from a beat, the rise at most %.2f beats longer or shorter than it says\n", worst, late);
    check(worst < 3. && late < .52 && up, "NOISE UP: one rise, only upwards, at the top on a beat, 60 to 200 BPM", NULL);
    check(same && plain && again, "   LEVEL 0 on the way: the plain song, and it runs on; OFF: the plain song after 90 ms; ON again: from the bottom", NULL);
}
/* TRANS GATE: a tone at a quarter of the rate shows its gain at every frame */
static float gain_at(const float *b, int i) { return 2.f * sqrtf(b[2 * i] * b[2 * i] + b[2 * i + 1] * b[2 * i + 1]); }
static void fast(float *b) { for (int i = 0; i < N; i++) { b[2 * i] = i & 1 ? 0.f : i & 2 ? -.5f : .5f; b[2 * i + 1] = i & 1 ? (i & 2 ? -.5f : .5f) : 0.f; } }
/* LEVEL at the middle: the gaps are silent, and half of each step is open. The other places of LEVEL: levels() */
static void gate(void)
{
    static const float BPM[] = { 60, 126, 174, 200 };
    /* where each pattern must be open and where shut, in 1/16 notes of two beats; the ear's idea of it, not the table of the code */
    static const struct { float open[8], shut[8]; int no, ns; } P[5] = {
        { { 0, 1, 2, 3, 4, 5, 6, 7 }, { .75f, 1.75f, 2.75f, 3.75f, 4.75f, 5.75f, 6.75f, 7.75f }, 8, 8 }, { { 2, 3, 6, 7 }, { 0, 1, 4, 5 }, 4, 4 },
        { { 0, 1, 2, 3, 4, 5, 6, 7 }, { 1.85f, 2.6f, 3.6f, 5.85f, 6.6f, 7.6f }, 8, 6 }, { { 0, 1, 3, 4, 6 }, { 2.5f, 5.5f, 7.5f }, 5, 3 },
        { { 0, 4 / 3.f, 8 / 3.f, 4, 16 / 3.f, 20 / 3.f }, { 1, 2.35f, 3.7f, 5, 6.35f, 7.7f }, 6, 6 } };
    int right = 1, next_beat = 1, free_run = 1; float steep = 0;
    for (int p = 0; p < 5; p++) for (int k = 0; k < 4; k++) for (int grid = 0; grid < 2; grid++) {
        float b[2 * N]; double from = 0;
        fresh(); at.bpm = BPM[k]; at.beats = -5 + 9 * rnd();
        for (long t = 0; t < 2600; t++) {
            struct fx_want w = want(GATE, t >= 100, .5f, 1.f); w.pick = p; at.grid = grid;
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fast(b); if (t == 100 && !grid) from = at.beats;
            fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
            for (int i = 0; t > 600 && i < N; i++) {
                double q = (at.beats + i * BPM[k] / 60. / SR - from) * 4; q -= 8 * floor(q / 8); float g = gain_at(b, i); int ok = 1;
                for (int j = 0; j < P[p].no; j++) if (q >= P[p].open[j] && q < P[p].open[j] + .02) ok &= g > .97f;
                for (int j = 0; j < P[p].ns; j++) if (q >= P[p].shut[j] && q < P[p].shut[j] + .02) ok &= g < .05f;
                if (grid) right &= ok; else free_run &= ok;
            }
            at.beats += BPM[k] / 60. / SR * N;
        }
    }
    check(right, "TRANS GATE: every part is fully open on its step and shut in its gap, five patterns, 60 to 200 BPM, ON anywhere", NULL);
    check(free_run, "   no beat grid: the first step is at ON", NULL);
    /* another pattern in the middle of a beat: OFFBEAT (shut on the kick) after STEADY (open on it) */
    fresh(); at.beats = .1;
    for (long t = 0; t < 1200; t++) {
        float b[2 * N]; struct fx_want w = want(GATE, 1, .5f, 1.f); w.pick = at.beats > 4.3;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fast(b); fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
        for (int i = 0; i < N; i++) {
            double q = at.beats + i * 126 / 60. / SR; float g = gain_at(b, i);
            if (fabs(q - 4.755) < .003) next_beat &= g > .97f;             /* still STEADY: a short open part at the fourth 1/16 */
            if (fabs(q - 4.95) < .001) next_beat &= g < .05f;            /* OFFBEAT would be open here */
            if (fabs(q - 5.01) < .001 || fabs(q - 5.25) < .001) next_beat &= g < .05f;
            if (fabs(q - 5.7) < .001) next_beat &= g > .8f;
        }
        next();
    }
    check(next_beat, "   another pattern takes over on the next beat", NULL);
    /* MANUAL, the wheel turned at any moment: each time it opens it is on the grid of one speed and as long as that speed's chops */
    static const int STEP[FX_SPEEDS] = { 48, 24, 12, 8, 6, 3 };          /* 1/24 beat */
    int whole = 1, all = 1, top = 1;
    for (int k = 0; k < 4; k++) {
        double up = 0, tick = BPM[k] / 60. / SR * 24, off = .004 * SR * tick; int open = 0, seen[FX_SPEEDS] = { 0 }, speed = 0, dir = 1;
        fresh(); at.bpm = BPM[k];
        for (long t = 0; t < 30000; t++) {
            if (t && !(t % (t < 15000 ? 1300 : 77 + (int)(600 * rnd())))) { speed += dir; if (speed == 5 || !speed) dir = -dir; }     /* slowly, then as fast as a hand can */
            float b[2 * N]; struct fx_want w = want(GATE, 1, .5f, 1.f); w.pick = 5; w.speed = speed;
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fast(b); fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
            for (int i = 0; i < N; i++) {
                double q = (at.beats + i * BPM[k] / 60. / SR) * 24; float g = gain_at(b, i);
                if (g > .5f && !open) { open = 1; up = q; }
                if (g < .5f && open) {
                    int fits = 0; open = 0;
                    for (int j = 0; j < FX_SPEEDS; j++) if (fabs(up - STEP[j] * floor(up / STEP[j] + .5)) < off && fabs(q - up - STEP[j] / 2.) < off) { fits = 1; seen[j]++; }
                    if (t > 200) whole &= fits;
                }
            }
            at.beats += BPM[k] / 60. / SR * N;
        }
        for (int j = 0; j < 5; j++) all &= seen[j] > 0;
        top &= (seen[5] > 0) == (BPM[k] < 150);
    }
    check(whole && all, "   MANUAL: turned at any moment, every chop is on the grid and never cut short, six speeds, 60 to 200 BPM", NULL);
    top &= !strcmp(fx_speed_name(5, 150.f), "1/32") && !strcmp(fx_speed_name(5, 151.f), "1/16") && !strcmp(fx_speed_name(FX_SPEED_FIRST, 174.f), "1/8");
    check(top, "   MANUAL: 1/32 up to 150 BPM, above it 1/16 is the last, and it is called so", NULL);
    /* cues, loops, tempo, ON and OFF, patterns, all at odd moments: no edge steeper than 2 ms from end to end */
    fresh(); float was = 1.f;
    for (long t = 0; t < 60000; t++) {
        static int on = 1, pick = 0, speed = 2; static float lv = 1.f; float b[2 * N];
        if (rnd() < .01f) at.beats += rnd() < .5f ? -4 : 8 * rnd() - 4;
        if (rnd() < .005f) at.bpm = 60 + 140 * rnd();
        if (rnd() < .01f) on = !on;
        if (rnd() < .01f) pick = (int)(rnd() * 6) % 6;
        if (rnd() < .02f) speed = (int)(rnd() * 6) % 6;
        if (rnd() < .01f) lv = rnd() < .5f ? 1.f : rnd();
        struct fx_want w = want(GATE, on, lv, 1.f); w.pick = pick; w.speed = speed;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fast(b); fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
        for (int i = 0; i < N; i++) { float g = gain_at(b, i); if (t > 2 && fabsf(g - was) > steep) steep = fabsf(g - was); was = g; }
        at.beats += at.bpm / 60. / SR * N;
    }
    printf("     steepest edge: %.2f of the way in a millisecond\n", steep * SR / 1000);
    check(steep * SR / 1000 < .8f, "   cue jumps, loops, tempo, ON, OFF, LEVEL and patterns at odd moments: no edge is steeper than the pattern's own", NULL);
}
/* LEVEL as on the player's own TRANS (measured on it, with a tone): up to the middle the gap goes down with (1 - 2 L) squared and half of
 * a step is open; from there on the gap is silent and the open part goes down in a straight line to a sixteenth. In 1/16 at 126 BPM */
static void levels(void)
{
    static const float L[7] = { .1f, .25f, .4f, .5f, .625f, .75f, 1.f }; int gap = 1, part = 1;
    for (int k = 0; k < 7; k++) {
        double low = 1, open = 0, all = 0; float want_gap = L[k] < .5f ? (1 - 2 * L[k]) * (1 - 2 * L[k]) : 0.f, want_part = L[k] < .5f ? .5f : .5f - .4375f * (L[k] - .5f) / .5f;
        fresh();
        for (long t = 0; t < 1400; t++) {
            float b[2 * N]; struct fx_want w = want(GATE, 1, L[k], 1.f);
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); fast(b); fx_rack_run(R, FXC_DECK1, &at, SR, b, N);
            for (int i = 0; t > 300 && i < N; i++) { float g = gain_at(b, i); if (g < low) low = g; open += g > .5f * (1.f + want_gap); all++; }
            next();
        }
        printf("     LEVEL %.3f: gap %.3f (%.3f), open %.3f (%.3f)\n", L[k], low, want_gap, open / all, want_part);
        gap &= fabs(low - want_gap) < .02; part &= fabs(open / all - want_part) < .03;
    }
    check(gap, "TRANS GATE, LEVEL up to the middle: the gaps get quieter until they are silent", NULL);
    check(part, "   and from there on the open part gets shorter, to a sixteenth of the step", NULL);
}
/* KEEP and SWAP change who holds the controls, never the sound */
static void swapped(void)
{
    static float a[3000][2 * N]; int same = 1;
    for (int turn = 0; turn < 2; turn++) {
        fresh(); seed = 9;
        for (int t = 0; t < 3000; t++) {
            float b[2 * N]; struct fx_want w[2] = { want(SPACE, 1, .6f, .5f), want(NOISE, t > 500, .7f, 1.f) }; int s = 0;
            if (turn && t >= 1000) { if (t == 1000 || t == 2000) fx_rack_swap(R); s = t < 2000; }
            fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w[s]); fx_rack_set(R, FXP_KEPT, FXC_DECK1, &w[1 - s]);
            for (int i = 0; i < 2 * N; i++) b[i] = .5f * (2.f * rnd() - 1.f);
            fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
            if (!turn) memcpy(a[t], b, sizeof b); else same &= !memcmp(a[t], b, sizeof b);
        }
    }
    check(same, "swap and swap back: not one bit of the sound changes", NULL);
}
/* two effects, the way out: ch0 and ch1 are their channels */
static void way_of_two(int ch0, int ch1, int want0, int want1, const char *what)
{
    float b[3][2 * N], z[2] = { 0, 0 }, step = 0, away = 0; int e0 = 0, e1 = 0, same = 1, off = 1, master = ch0 == FXC_MASTER || ch1 == FXC_MASTER, two = !master && ch0 != ch1;
    fresh();
    for (long t = 0; t < 12000; t++) {
        struct fx_want w[2] = { want(SPACE, t > 200, .8f, .5f), want(NOISE, t > 200, .8f, 1.f) };        /* nobody says off: they must stay off all the same */
        fx_rack_set(R, FXP_KEYS, ch0, &w[0]); fx_rack_set(R, FXP_KEPT, ch1, &w[1]);
        fx_rack_way(R, t >= 1500, t >= 1500 && t < 2600, 0);
        tone(b[0], t, 220.f); memcpy(b[2], b[0], sizeof b[0]); memset(b[1], 0, sizeof b[1]);
        fx_rack_run(R, FXC_DECK1, &at, SR, b[0], N);
        if (two) fx_rack_run(R, FXC_DECK2, &at, SR, b[1], N);
        if (master) fx_rack_run(R, FXC_MASTER, &at, SR, b[0], N);
        hush(); next();
        if (t == 1600) { e0 = R->p[0].u.way; e1 = R->p[1].u.way; }
        float m = corner(z, b[0]); if (t > 2 && m > step) step = m;
        if (t > 2400 && t < 2600) for (int i = 0; i < 2 * N; i++) if (fabsf(b[0][i]) > away) away = fabsf(b[0][i]);
        if (t > 11900) { same &= !memcmp(b[0], b[2], sizeof b[0]); off &= !fx_rack_busy(R, 0) && !fx_rack_busy(R, 1); }
    }
    printf("     %s: corner %.5f, held to the end %.3f\n", what, step, away);
    check(!!e0 == want0 && !!e1 == want1, "way out with two, the echo is made only by the last one that is heard", what);
    check(step < 0.004f && away < .25f && same && off, "   no step, the song goes and comes back, both stay off", what);
}
static void way_of_none(void)
{
    float b[2 * N], c[2 * N]; int same = 1, said = 0;
    fresh();
    for (long t = 0; t < 3000; t++) {
        struct fx_want w = want(SPACE, 0, .8f, .5f);
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); said |= fx_rack_way(R, t >= 500, t >= 500 && t < 900, 0) && t == 500;
        tone(b, t, 220.f); memcpy(c, b, sizeof c); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        same &= !memcmp(b, c, sizeof b);
    }
    check(same && !said, "way out while nothing runs: nothing happens, and it says so", NULL);
}
/* an effect of the player runs, none of ours: the way out takes the song into the echo all the same */
static void way_of_the_players(void)
{
    float b[2 * N], c[2 * N], z[2] = { 0, 0 }, step = 0, away = 0; int same = 1, said = 0;
    fresh();
    for (long t = 0; t < 12000; t++) {
        struct fx_want w = want(-1, t < 2600, .8f, .5f);
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w); said |= fx_rack_way(R, t >= 1500, t >= 1500 && t < 2600, 1) && t == 1500;
        tone(b, t, 220.f); memcpy(c, b, sizeof c); fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        float m = corner(z, b); if (t > 2 && m > step) step = m;
        if (t > 2400 && t < 2600) for (int i = 0; i < 2 * N; i++) if (fabsf(b[i]) > away) away = fabsf(b[i]);
        if (t < 1500 || t > 11900) same &= !memcmp(b, c, sizeof b);
    }
    check(said && same && step < .002f && away < .25f, "way out from one of the player's effects: the song goes and comes back, without a step", NULL);
}
/* the four that come from Color FX are what the COLOR knob makes there: the cores beside them, on the same noise */
static double beside(int f, int pick, float lv)
{
    static float line[FX_LINE], jet[4096]; _Alignas(16) static char st[FX_STATE];
    struct fx_in x = { .sr = SR, .lv = lv, .beats = 1.f, .pick = pick, .bpm = 126.f, .step = 126.f / 60.f / SR, .grid = 1, .ref = .5f };
    float a[2 * FX_PIECE], b[2 * FX_PIECE], in[2 * FX_PIECE], at = pick ? -lv : lv; double aa = 0, bb = 0, ab = 0;
    cfx_jet j; cfx_crush c; cfx_vowel v;
    cfx_jet_init(&j, SR, .5f, jet, 4096); cfx_crush_init(&c, SR, .5f); cfx_vowel_init(&v, SR, .5f);
    j.knob.target = c.knob.target = v.knob.target = at; c.peak = x.ref;
    FX_LIST[f].start(st, &x, line); seed = 3;
    for (int t = 0; t < 9000; t++) {
        for (int i = 0; i < 2 * FX_PIECE; i++) in[i] = .5f * (2.f * rnd() - 1.f);
        FX_LIST[f].run(st, &x, in, a, FX_PIECE);
        if (f == JET) cfx_jet_process(&j, in, b, FX_PIECE); else if (f == CRUSH) cfx_crush_process(&c, in, b, FX_PIECE); else cfx_vowel_process(&v, in, b, FX_PIECE);
        x.pos += (double)x.step * FX_PIECE;
        if (t > 5000) for (int i = 0; i < 2 * FX_PIECE; i++) { aa += (double)a[i] * a[i]; bb += (double)b[i] * b[i]; ab += (double)a[i] * b[i]; }
    }
    return 1. - ab / sqrt(aa * bb);                                      /* 0 = the same but for one gain */
}
static void colors(void)
{
    double jet = fmax(beside(JET, 0, .9f), beside(JET, 1, .7f)), vow = fmax(beside(VOWEL, 0, 1.f), beside(VOWEL, 1, .6f)), cr = beside(CRUSH, 0, .2f);      /* higher up it holds every other sample or more: not the same ones */
    printf("     beside the Color FX: JET %.1e, CRUSH %.1e, VOWEL %.1e\n", jet, cr, vow);
    check(jet < 1e-5 && cr < 1e-5 && vow < 1e-3, "JET, CRUSH, VOWEL sound as the Color FX they are", NULL);
    float b[2 * N], on = 9, off = 0, least = 9; int same = 1;
    fresh();
    for (long t = 0; t < 4000; t++) {
        struct fx_want w = want(TREM, 1, 1.f, 1.f); fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        for (int i = 0; i < 2 * N; i++) b[i] = .4f;
        double p = at.beats; fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        if (t < 500) continue;
        for (int i = 0; i < N; i++) {
            double u = p + i * 126. / 60 / SR; u -= floor(u); float g = b[2 * i] / .4f;
            if ((u < .002 || u > .998) && g < on) on = g;
            if (fabs(u - .5) < .002 && g > off) off = g;
            if (g < least) least = g;
            same &= b[2 * i] == b[2 * i + 1];
        }
    }
    check(on > .999f && off < .001f && least >= 0.f && same, "TREMOLO: loudest on the beat, gone half way to the next", NULL);
}
/* K-weighting by hand: a shelf of 4 dB above 1.7 kHz and a high-pass at 38 Hz (BS.1770, 44.1 kHz), the energy of both sides */
static double ear(const float *b, double z[8])
{
    static const double S[5] = { 1.5308412, -2.6509800, 1.1690790, -1.6636551, 0.7125954 }, H[2] = { -1.9891696, 0.9891990 }; double e = 0;
    for (int i = 0; i < 2 * N; i++) {
        double *q = z + 4 * (i & 1), x = b[i], y = S[0] * x + q[0]; q[0] = S[1] * x - S[3] * y + q[1]; q[1] = S[2] * x - S[4] * y;
        double u = y + q[2]; q[2] = -2 * y - H[0] * u + q[3]; q[3] = y - H[1] * u; e += u * u;
    }
    return e;
}
/* NOISE RISER: what it adds to the song, at this LEVEL and BEAT, block by block */
static void riser_adds(float lv, int pick, int f, float gain, int blocks, float *o, double *loud, double *song)
{
    float b[2 * N], c[2 * N]; double z[8] = { 0 }, y[8] = { 0 }; *loud = *song = 0; seed = 5;
    fresh();
    for (int t = 0; t < blocks; t++) {
        struct fx_want w = want(f, 1, lv, 1.f); w.pick = pick;
        fx_rack_set(R, FXP_KEYS, FXC_DECK1, &w);
        for (int i = 0; i < 2 * N; i++) b[i] = c[i] = gain * (.8f * sinf((float)(t * N + i / 2) * .02f) + .2f * (2.f * rnd() - 1.f));
        fx_rack_run(R, FXC_DECK1, &at, SR, b, N); next();
        if (o) for (int i = 0; i < 2 * N; i++) o[t * 2 * N + i] = b[i] - c[i];
        for (int i = 0; i < 2 * N; i++) c[i] = b[i] - c[i];
        double e = ear(c, z), s; for (int i = 0; i < 2 * N; i++) b[i] -= c[i]; s = ear(b, y);
        if (t >= blocks / 2) { *loud += e; *song += s; }
    }
}
static void riser(void)
{
    enum { T = 6000 }; static float a[T * 2 * N], b[T * 2 * N]; double e, s, up, us;
    riser_adds(1.f, 3, NOISE, .23f, 12000, NULL, &up, &us); riser_adds(1.f, 0, RISER, .23f, T, a, &e, &s);
    printf("     at full: %.1f dB against the song, NOISE UP at its top %.1f dB\n", 10 * log10(e / s), 10 * log10(up / us));
    check(e / s <= up / us, "NOISE RISER at full: not louder than NOISE UP at its top", NULL);
    double last = 0; int more = 1; for (int l = 1; l <= 10; l++) { riser_adds((float)l / 10, 0, RISER, .23f, 3000, NULL, &e, &s); more &= e > last; printf("     LEVEL %d: %.1f dB\n", 10 * l, 10 * log10(e / s)); last = e; }
    check(more, "   LEVEL: always more to the right", NULL);
    /* the same noise with and without the tremolo: what is between them is the tremolo's gain */
    int right = 1, soft = 1;
    for (int p = 1; p < 5; p++) {
        riser_adds(1.f, p, RISER, .23f, T, b, &e, &s); float was = 1, most = 0, on = 0, off = 1;
        for (int i = 2000 * N; i < T * N; i++) {
            if (fabsf(a[2 * i]) < .01f) continue;
            float g = b[2 * i] / a[2 * i]; double beat = i * 126.0 / 60 / SR / FX_RISER_LEN[p], ph = beat - floor(beat);
            if (ph < .01 || ph > .99) on = fmaxf(on, 1 - g); if (fabs(ph - .5) < .01) off = fminf(off, 1 - g);
            if (fabsf(g - was) > most && i > 2000 * N + 50) most = fabsf(g - was); was = g;
        }
        printf("     %s: on the beat %.3f are missing, between them %.3f are gone\n", FX_RISER_PICK[p], on, off); right &= on < .05f && off > .95f; soft &= most < .2f;
    }
    check(right && soft, "   the tremolo is open on every step of the grid and shut between two, at each speed", NULL);
}
/* a song near full scale, and one over it: the peaks end at full scale or at the song's own, whichever is higher. Every choice, ON, LEVEL, OFF, the way out */
static void loud(int f)
{
    for (int g = 0; g < 3; g++) {
        float gain = g == 0 ? .9f : g == 1 ? 1.f : 1.6f, b[2 * N], top = 0, in = 0; int picks = FX_LIST[f].picks ? FX_LIST[f].picks : 1; unsigned way = 0;
        fresh();
        for (long t = 0; t < 1500L * picks; t++) {
            long k = t % 1500; struct fx_want w = want(f, k > 40 && k < 1300, k < 700 ? 1.f : k < 800 ? .3f : 1.f, .5f); w.pick = (int)(t / 1500);
            tone(b, t, 110.f);
            for (int i = 0; i < 2 * N; i++) { float x = 1.6f * b[i] + (k % 80 < 6 ? .8f : .3f) * (2.f * rnd() - 1.f); b[i] = gain * (x > 1.f ? 1.f : x < -1.f ? -1.f : x); if (fabsf(b[i]) > in) in = fabsf(b[i]); }
            if (k == 1200) way++;
            fx_rack_set(R, FXP_KEYS, FXC_MASTER, &w); fx_rack_way(R, way, k >= 1200 && k < 1300, w.on);
            fx_rack_run(R, FXC_MASTER, &at, SR, b, N); next();
            for (int i = 0; i < 2 * N; i++) if (!(fabsf(b[i]) <= top)) top = fabsf(b[i]);
        }
        printf("     %s: a song with peaks at %.3f comes out at %.3f\n", FX_LIST[f].name, in, top);
        check(top <= (in > 1.f ? in : 1.f), "a loud song: no peak over full scale, or over its own", FX_LIST[f].name);
    }
}
static void fuzz(void)
{
    float b[2 * N], c[2 * N], top = 0, in = 0; int ok = 1, held = 0; unsigned way = 0;
    struct fx_want w[FXP_N] = { want(-1, 0, 0, 1), want(-1, 0, 0, 1) }; int ch[FXP_N] = { 0, 0 };
    static const float LEN[] = { 1 / 16.f, .125f, .25f, .5f, .75f, 1, 2, 4, 8, 16, 32, 64 };
    fresh();
    for (long t = 0; t < 120000; t++) {
        for (int p = 0; p < FXP_N; p++) if (rnd() < .02f) {
            int k = (int)(rnd() * 7);
            if (k == 0) w[p].fx = rnd() < .1f ? NULL : &FX_LIST[(int)(rnd() * FX_LIST_N) % FX_LIST_N];
            if (k == 1) w[p].on = rnd() < .6f;
            if (k == 2) w[p].level = rnd() < .2f ? 0.f : rnd() < .3f ? 1.f : rnd();
            if (k == 3) w[p].beats = LEN[(int)(rnd() * 12) % 12];
            if (k == 4 && rnd() < .3f) ch[p] = (int)(rnd() * 3) % 3;
            if (k == 5 && rnd() < .3f) { way++; held = 1; }
            if (k == 6) { held = 0; w[p].pick = (int)(rnd() * 9) - 2; }
            if (k == 5 && rnd() < .3f) { struct fx_want q = w[0]; int c = ch[0]; fx_rack_swap(R); w[0] = w[1]; w[1] = q; ch[0] = ch[1]; ch[1] = c; }
        }
        if (rnd() < .01f) { at.bpm = 60.f + 140.f * rnd(); at.beats = 1000. * rnd(); at.grid = rnd() < .8f; }
        for (int d = 0; d < 3; d++) {
            if (d == 2 && t / 5000 % 2) continue;                        /* the third deck comes and goes */
            int n = rnd() < .9f ? N : 1 + (int)(rnd() * (N - 1));
            for (int i = 0; i < 2 * n; i++) { b[i] = c[i] = .9f * (2.f * rnd() - 1.f) * (t / 700 % 3 ? 1.f : .01f); if (fabsf(b[i]) > in) in = fabsf(b[i]); }
            for (int p = 0; p < FXP_N; p++) fx_rack_set(R, p, ch[p], &w[p]);
            fx_rack_way(R, way, held, (t / 3000) & 1);
            fx_rack_run(R, d, &at, SR, b, n);
            for (int i = 0; i < 2 * n; i++) { ok &= isfinite(b[i]) != 0; if (fabsf(b[i]) > top) top = fabsf(b[i]); }
        }
        next();
    }
    printf("     fuzz: song %.3f, out %.3f\n", in, top);
    check(ok && top <= 1.f, "3 minutes of random hands on three decks, two effects at once: never over full scale", NULL);
}

int main(void)
{
    R = malloc(sizeof *R); mem = calloc(FXP_N * FX_MEM, sizeof *mem);
    if (!R || !mem) return 2;
    stock();
    for (int f = 0; f < FX_LIST_N; f++) {
        each(f); way_out(f); same_when_quiet(f); loud(f);
        for (int w = 0; w < 3; w++) moved(f, w, 0);
        moved(f, 0, 1);
        if (FX_LIST[f].picks) choices(f);
    }
    there_and_back(); in_time(); rise(); gate(); levels(); riser(); swapped(); way_of_none(); way_of_the_players(); colors();
    way_of_two(FXC_DECK1, FXC_DECK1, 0, 1, "both on one deck");
    way_of_two(FXC_DECK1, FXC_DECK2, 1, 1, "on two decks");
    way_of_two(FXC_DECK1, FXC_MASTER, 0, 1, "on a deck and on MASTER");
    way_of_two(FXC_MASTER, FXC_DECK1, 1, 0, "the other way round");
    fuzz();
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", done, bad);
    free(R); free(mem);
    return bad != 0;
}
