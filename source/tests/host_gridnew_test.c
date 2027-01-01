/* host_gridnew_test.c -- ExtendRR: host test of a beat grid for a song that has none (src/mods/phrases/gridnew.c).
 *   from source/: HOST_ONLY=1 HOST_TESTS="gridnew" sh tools/test_host.sh       GN_SEEDS=20: more songs of each kind, GN_FROM=100: others, GN_ALL=1: a line for each
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two kinds of made-up songs: 48 whole ones with parts, as rekordbox would draw them (keysongs_list.h), and here simple ones made as sound at 44.1 kHz and
 * drawn by our own waveform code (src/mods/open_library/ol_bands.c), each kind hard in its own way. The truth is known to the sample.
 * Right = no line in the whole song further than 12 ms from a beat (or from half of one, where the song is slower than the range). WRONG WHILE SURE HAS TO
 * BE NONE. This says nothing about real music.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../src/mods/open_library/ol_bands.c"
#undef PART
#undef HEAD
#include "../src/mods/phrases/gridfix.c"
#include "../src/mods/phrases/gridnew.c"
#include "keysongs_list.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
#define SR 44100
static uint32_t rs = 1;
static double rnd(double a, double b) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return a + (b - a) * (rs / 4294967296.); }

/* ---- the simple songs ---- */
enum { STRAIGHT, OFFBASS, BREAKS, SWING, HALFTIME, FOUR174, FOUR87, SILENCE, DELAY, BROKEN, TRIPLETS, TRESILLO, GHOSTS, NEAR100, TRUTHS, DRIFT = TRUTHS, TAPE, CHANGE, SMALLCHANGE, DRUMLESS, ROLLS, KINDS };
static const char *const KIND[KINDS] = { "straight kicks, 60 to 200 BPM", "offbeat bass, half to 1.3 times the kick", "breaks without kicks", "swing", "half-time drums", "174, a kick on each beat", "87, a kick on each beat",
    "silence at the start, to 20 s", "an MP3 encoder's delay", "broken beat", "bass in triplets", "kicks 3 + 3 + 2", "kicks and ghost kicks", "99.9 to 100.1 and 199.9 to 200.1 BPM",
    "a live drummer", "a tape that runs away, 0.3 %", "another tempo from the middle on", "the same by 0.4 %", "a bass on each 3rd, 5th or 6th sixteenth, no drums", "kicks at random" };
struct made { double *at; int n; uint8_t *bands; uint32_t count; };       /* where the beats are, ms */
static void hit(float *x, uint32_t n, double ms, double f0, double f1, double fall, double level, double len)
{
    const uint32_t a = (uint32_t)(ms * SR / 1000 + .5); double p = 0;
    for (uint32_t i = 0; i < (uint32_t)(len * SR) && a + i < n; i++) { const double t = (double)i / SR; p += (f1 + (f0 - f1) * exp(-t * 35)) / SR; x[a + i] += (float)(level * sin(2 * 3.14159265 * p) * exp(-t * fall)); }
}
static void hiss(float *x, uint32_t n, double ms, double level, double fall) { const uint32_t a = (uint32_t)(ms * SR / 1000 + .5); float was = 0; for (uint32_t i = 0; i < SR / 8 && a + i < n; i++) { const float v = (float)rnd(-1, 1); x[a + i] += (float)(level * exp(-(double)i / SR * fall)) * (v - was); was = v; } }
static struct made make_song(int kind, uint32_t seed)
{
    rs = seed * 2654435761u + (uint32_t)kind * 40503u + 7; for (int i = 0; i < 8; i++) rnd(0, 1);
    double bpm = kind == FOUR174 ? 174 : kind == FOUR87 ? 87 : kind == HALFTIME ? rnd(130, 150) : kind == BROKEN ? rnd(125, 180) : kind == NEAR100 ? (seed & 1 ? 100 : 200) + rnd(-.1, .1) : kind == STRAIGHT ? rnd(60, 200) : kind == TRESILLO ? rnd(85, 130) : rnd(100, 175);
    if (seed % 3) bpm = floor(bpm * (kind == NEAR100 ? 100 : 1) + .5) / (kind == NEAR100 ? 100 : 1);
    const double secs = rnd(150, 330), lead = kind == SILENCE ? rnd(500, 20000) : kind == DELAY ? 1105 * 1000. / SR : rnd(0, 400), f1 = rnd(42, 60), f0 = rnd(110, 260), fall = rnd(7, 16), kick = rnd(.45, .8);
    const uint32_t n = (uint32_t)(secs * SR); float *x = calloc(n, sizeof *x); struct made m = { malloc(4096 * sizeof(double)), 0, NULL, 0 }; const double bassf = rnd(45, 95), swing = rnd(.56, .67), much = kind == OFFBASS ? rnd(.5, 1.3) : rnd(.15, .45);
    double t = lead, slow = rnd(0, 6), part = secs * rnd(.4, .6) * 1000;
    for (int b = 0; t < secs * 1000 - 700 && m.n < 4096; b++) {
        double one = 60000 / bpm; const int bar = b / 4, q = b % 4;
        if (kind == DRIFT) one *= 1 + .012 * sin(t / 1000 / 23 + slow) + rnd(-.012, .012); else if (kind == TAPE) one *= 1 + .003 * t / 1000 / secs; else if (kind == CHANGE && t > part) one /= 1.035; else if (kind == SMALLCHANGE && t > part) one /= 1.004;
        m.at[m.n++] = t; const int rest = kind == BREAKS ? bar / 16 % 3 == 2 || bar < 8 : bar % 32 == 31, hum = kind == DRIFT;
#define K(off, l) hit(x, n, t + (off) * one + (hum ? rnd(-4, 4) : 0), f0, f1, fall, kick * (l), .3)
        if (!rest) switch (kind) {
            case HALFTIME: if (q == 0) K(0, 1); if (q == 3 && bar % 2) K(.5, .8); break;
            case BROKEN: if (q == 0) K(0, 1); if (q == 2) K(.5, 1); if (q == 1 && bar % 4 == 3) K(.5, .7); break;
            case TRESILLO: K(0, q % 2 ? .0001 : 1); if (q % 2 == 0) K(.75, .9); else K(.5, .9); break;
            case GHOSTS: K(0, 1); if (q == 1) K(.75, .5); if (q == 3) K(.5, .6); break;
            case DRUMLESS: break;
            case ROLLS: K(rnd(0, 1), rnd(.5, 1)); if (rnd(0, 1) > .5) K(rnd(0, 1), rnd(.4, 1)); break;
            default: K(0, 1); }
        if (q % 2 && kind != DRUMLESS && kind != ROLLS && (kind != HALFTIME || q == 3)) hiss(x, n, t - (kind == HALFTIME ? one : 0), .25, 18);
        for (int k = 0; k < 4; k++) { const double off = kind == TRIPLETS ? (k < 3 ? k / 3. : 0) : k * .25 + (k & 1 && (kind == SWING) ? (swing - .5) * .5 : 0); if (kind != DRUMLESS || seed % 5) hiss(x, n, t + off * one, k == 2 ? .08 : .04, 60);
            const int plays = kind == OFFBASS ? k == 2 : kind == TRIPLETS ? k < 3 : kind == SWING ? k != 0 : kind == DRUMLESS ? (b * 4 + k) % (int)(seed % 4 == 0 ? 6 : seed % 4 == 1 ? 5 : 3) == 0 : (b + k * 3 + (int)seed) % 4 == 1;
            if (plays && bar >= 4) hit(x, n, t + off * one, bassf * (1 + .19 * (bar / 2 % 3)), bassf * (1 + .19 * (bar / 2 % 3)), 6, much * .7, one / 1000 * .22); }
        t += one;
    }
    struct ol_bands w; memset(&w, 0, sizeof w); ol_bands_open(&w, SR); static int16_t pcm[2 * 1024];
    for (uint32_t i = 0; i < n; ) { int k = 0; for (; k < 1024 && i < n; k++, i++) { const float v = tanhf(x[i]); pcm[2 * k] = pcm[2 * k + 1] = (int16_t)(v * 30000); } ol_bands_add(&w, pcm, k); }
    ol_bands_end(&w); m.bands = w.b; m.count = w.n; free(x);
    return m;
}
static double worst(const struct made *m, double first, double beat)      /* of all lines: how far from the nearest beat, or half of one if the song is the slower */
{
    double far = 0; int k = 0; const double mean = (m->at[m->n - 1] - m->at[0]) / (m->n - 1); const int twice = mean > beat * 1.5;
    for (double t = first; t < m->at[m->n - 1]; t += beat) {
        if (t < m->at[0] - beat / 2) continue;
        while (k + 2 < m->n && m->at[k + 1] <= t) k++;
        const double one = m->at[k + 1] - m->at[k]; double p = (t - m->at[k]) / one; if (twice) p *= 2;
        p = fabs(p - floor(p + .5)) * one / (twice ? 2 : 1); if (p > far) far = p;
    }
    const double song = twice ? mean / 2 : mean > beat * .75 ? mean : mean * 2;        /* 200.01 BPM is out of the range: its place there is 100.005, a line on every other beat */
    if (fabs(song / beat - 1) > .02 || (mean < beat * .75 && 60000 / mean < 199.99)) far = 999;
    return far;
}

/* ---- folding ---- */
static struct grid_new G(double bpm, int sure, int one, int of, int strong) { return (struct grid_new){ sure, 1000, 60000 / bpm, 0, one, of, strong }; }
static int is(struct grid_new g, int low, double bpm, double first, int one) { struct grid_fold f; grid_fold(&g, low, &f); return fabs(60000 / f.beat - bpm) < .001 && fabs(f.first - first) < .001 && f.one == one; }
static void t_fold(void)
{
    static const int LOW[] = { 60, 70, 80, 100 }; int ok = 1, in = 1; struct grid_fold f;
    CHECK(is(G(174, 2, 0, 0, -1), 100, 174, 1000, -1) && is(G(128, 2, 0, 0, -1), 100, 128, 1000, -1), "F1 100 to 200: 87 is kept as 174 and shown as that, 128 is 128");
    CHECK(is(G(100, 2, 0, 0, -1), 100, 100, 1000, -1) && is(G(200, 2, 0, 0, -1), 100, 100, 1000, -1) && is(G(99.998, 2, 0, 0, -1), 100, 99.998, 1000, -1) && is(G(199.999, 2, 0, 0, -1), 100, 99.9995, 1000, -1) && is(G(199.98, 2, 0, 0, -1), 100, 199.98, 1000, -1), "F2 its edges: 100 is in, 200 becomes 100, and a hair beside them is the same");
    CHECK(is(G(174, 2, 0, 0, -1), 60, 87, 1000, -1) && is(G(174, 2, 0, 0, -1), 70, 87, 1000, -1) && is(G(174, 2, 0, 0, -1), 80, 87, 1000, -1), "F3 the same song at every choice: 87 at 60, 70 and 80");
    CHECK(is(G(128, 2, 0, 0, -1), 60, 64, 1000, -1) && is(G(128, 2, 0, 0, -1), 70, 128, 1000, -1) && is(G(128, 2, 0, 0, -1), 80, 128, 1000, -1) && is(G(120, 2, 0, 0, -1), 60, 60, 1000, -1) && is(G(140, 2, 0, 0, -1), 70, 70, 1000, -1) && is(G(160, 2, 0, 0, -1), 80, 80, 1000, -1), "F4 128 is 64 only at 60 to 120; the upper edge of each choice is its lower one");
    CHECK(is(G(174, 2, 3, 4, 0), 60, 87, 1000 + 60000 / 174., -1), "F5 half as fast, and beat 3 is a 1: the beats that stay are those with it. Every other 1 is one then: which is not known");
    CHECK(is(G(174, 2, 6, 8, 1), 60, 87, 1000, 3) && is(G(174, 2, 5, 8, 0), 60, 87, 1000 + 60000 / 174., 2) && is(G(174, 2, 6, 8, 1), 100, 174, 1000, 2), "F6 a 1 that is known for 8 beats: it is still known, and goes before the louder kicks");
    CHECK(is(G(174, 2, 0, 0, 1), 60, 87, 1000 + 60000 / 174., -1) && is(G(174, 2, 0, 0, 0), 60, 87, 1000, -1), "F7 no 1: the beats with the louder kicks stay; no difference: the first one that was heard");
    CHECK(is(G(87, 2, 1, 4, 0), 100, 174, 1000, 2) && is(G(50, 2, 0, 0, 0), 100, 100, 1000, -1), "F8 twice as fast: a new beat between two, the 1 stays where it is");
    for (int b = 1000; b < 2000; b++) for (int k = 0; k < 4; k++) { struct grid_new g = G(b / 10., 2, b & 7, 8, 0); grid_fold(&g, LOW[k], &f); const int x = (int)(6000000 / f.beat + .5); in &= x >= LOW[k] * 100 && x < LOW[k] * 200;
        const double was = (f.first - g.first) / g.beat, r = f.beat / g.beat; ok &= fabs(was - floor(was + .5)) < 1e-6 && (fabs(r - 1) < 1e-9 || fabs(r - 2) < 1e-9); }
    CHECK(in && ok, "F9 1000 tempos at each choice: always inside, and only beats that were there");
    struct grid_new no = G(120, 0, 0, 0, -1); grid_fold(&no, 60, &f); CHECK(f.beat == no.beat && f.one == -1, "F10 no grid: nothing is folded");
}
/* one song at each choice, from its sound: a slow one with a kick on each beat and a clap on 2 and 4 */
static void t_choices(void)
{
    static const int LOW[] = { 60, 70, 80, 100 }; struct made m = make_song(FOUR87, 5); struct grid_new g; struct grid_fold f; int ok = !grid_new(m.bands, m.count, &g) && g.sure == GN_SURE; char t[80] = "";
    for (int k = 0; k < 4; k++) { grid_fold(&g, LOW[k], &f); const double far = worst(&m, f.first, f.beat); snprintf(t + strlen(t), sizeof t - strlen(t), " %.2f", 60000 / f.beat); ok &= far < 12; }
    CHECK(ok, "C1 87 BPM, measured once: at the four choices%s, and each line on a beat", t); free(m.bands); free(m.at);
}
int main(void)
{
    const int seeds = getenv("GN_SEEDS") ? atoi(getenv("GN_SEEDS")) : 4, all = getenv("GN_ALL") != NULL, from = getenv("GN_FROM") ? atoi(getenv("GN_FROM")) : 0; int T[3][2] = { { 0 } }, one[3] = { 0 }; struct ks_data D; double slowest = 0;
    t_fold(); t_choices();
    for (int seed = 1; seed <= (seeds + 3) / 4; seed++) for (int i = 0; i < KS_SONGS; i++) {
        ks_make(&KS_LIST[i], &D, (uint32_t)(seed + from) * 977); struct made m = { malloc(D.beats * sizeof(double)), (int)D.beats, D.bands, D.count }; const double b = (D.grid[D.beats - 1] - D.grid[0]) / 8. / (D.beats - 1);
        for (int k = 0; k < m.n; k++) m.at[k] = D.grid[0] / 8. + k * b;
        struct grid_new g; clock_t c = clock(); grid_new(D.bands, D.count, &g); const double s = (double)(clock() - c) / CLOCKS_PER_SEC; if (s > slowest) slowest = s;
        const int ok = g.sure && worst(&m, g.first, g.beat) < 12; T[g.sure][ok]++;
        if (g.sure == GN_SURE) { int o = 0; if (g.of) { const double at = (g.first + g.one * g.beat - m.at[0]) / b; const long k = lround(at); o = fabs(at - (double)k) < .05 && ((k - KS_LIST[i].lead_in) % 4 + 4) % 4 == 0 ? 1 : 2; } one[o]++; }
        if (g.sure && !ok) printf("INFO %s seed %d: %s and wrong, %.3f BPM\n", KS_LIST[i].name, seed, g.sure == GN_SURE ? "SURE" : "maybe", 60000 / g.beat);
        free(m.at); ks_free(&D);
    }
    CHECK(!T[2][0] && T[2][1] * 2 >= T[0][0] + T[1][0] + T[1][1], "S1 whole songs: SURE %d, all right (%d wrong); MAYBE %d right, %d wrong; NONE %d", T[2][1], T[2][0], T[1][1], T[1][0], T[0][0]);
    CHECK(one[1] && !one[2], "S2 the 1 of the bar where it is sure: %d right, %d wrong, %d not known", one[1], one[2], one[0]);
    int sum[3][2] = { { 0 } }, truth_none = 1;
    for (int kind = 0; kind < KINDS; kind++) {
        int t[3][2] = { { 0 } };
        for (int seed = 1; seed <= seeds; seed++) {
            struct made m = make_song(kind, (uint32_t)(seed + from)); struct grid_new g; clock_t c = clock(); grid_new(m.bands, m.count, &g); const double s = (double)(clock() - c) / CLOCKS_PER_SEC, far = g.sure ? worst(&m, g.first, g.beat) : 0; if (s > slowest) slowest = s;
            const int ok = g.sure && kind != ROLLS && kind != DRUMLESS && far < 12; t[g.sure][ok]++; sum[g.sure][ok]++;
            if (all || (g.sure && !ok)) printf("INFO %s, seed %d: %s, %.3f BPM for %.3f, %.0f ms off at most\n", KIND[kind], seed, g.sure == GN_SURE ? "SURE" : g.sure ? "maybe" : "none", g.beat ? 60000 / g.beat : 0, 60000 * (m.n - 1) / (m.at[m.n - 1] - m.at[0]), far);
            free(m.bands); free(m.at);
        }
        if (kind == DRIFT || kind == CHANGE || kind == SMALLCHANGE || kind == TAPE || kind == ROLLS) truth_none &= t[0][0] == seeds;
        CHECK(!t[2][0], "M%d %s: SURE %d right, %d wrong; MAYBE %d right, %d wrong; NONE %d", kind + 1, KIND[kind], t[2][1], t[2][0], t[1][1], t[1][0], t[0][0]);
    }
    CHECK(!sum[2][0], "M all of these: SURE %d right, %d wrong; MAYBE %d right, %d wrong; NONE %d", sum[2][1], sum[2][0], sum[1][1], sum[1][0], sum[0][0]);
    CHECK(truth_none, "N1 a live drummer, a tape that runs away, two tempos, kicks at random: always NONE");
    struct grid_new g; uint8_t *w = calloc(3, 40000); int quiet = !grid_new(NULL, 0, &g) && !g.sure && !grid_new(w, 40000, &g) && !g.sure; for (int r = 0; r < 12; r++) { for (int i = 0; i < 120000; i++) w[i] = (uint8_t)rnd(0, r % 2 ? 255 : 90); quiet &= !grid_new(w, 40000, &g) && !g.sure; }
    CHECK(quiet, "N2 nothing, silence and noise: NONE"); free(w);
    printf("INFO the slowest song took %.0f ms of processor time here, one after the other\n", slowest * 1000);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
