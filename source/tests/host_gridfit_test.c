/* host_gridfit_test.c -- ExtendRR: host test of the beat grid check (src/mods/phrases/gridfit.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The songs are made in code (keysongs.h): their grid is right to the millisecond. It is moved, stretched and broken by known amounts here.
 * A right grid called wrong is the worse mistake: with any song, any gain and any bass line there may be none.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/mods/phrases/gridfit.c"
#include "keysongs_list.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
enum { SONGS = sizeof KS_LIST / sizeof *KS_LIST, SEEDS = 3 };
static struct ks_data g_d[SONGS];
static uint32_t *g_ms[SONGS], g_b[40000];
static const char *const WHAT[] = { "unknown", "fits", "shifted", "between", "part" };
static struct grid_fit fit(int i, const uint32_t *b) { struct grid_fit f; grid_fit(b, g_d[i].beats, g_d[i].bands, g_d[i].count, &f); return f; }
static int beat_ms(int i) { return (int)((g_ms[i][g_d[i].beats - 1] - g_ms[i][0]) / (g_d[i].beats - 1)); }
/* a tempo or a kick on every beat: the only songs one can say something about */
static int four(int i) { int n = 0, all = 0; for (int p = 0; p < KS_LIST[i].n; p++) { int b = KS_LIST[i].p[p].bars; all += b; if ((KS_LIST[i].p[p].kick & 15) == K_FOUR) n += b; } return n * 2 >= all; }

static void test_right(void)
{
    int wrong = 0, said = 0, could = 0, most = 0;
    for (int i = 0; i < SONGS; i++) {
        struct grid_fit f = fit(i, g_ms[i]);
        if (f.what > GRID_FITS) { wrong++; printf("INFO %s: %s by %d ms from %u, %d of %d parts heard, %d fit\n", KS_LIST[i].name, WHAT[f.what], f.off_ms, f.from_ms, f.heard, f.parts, f.fits); }
        if (four(i)) { could++; said += f.what == GRID_FITS; if (f.what != GRID_FITS) printf("INFO %s: %s, %d of %d parts heard\n", KS_LIST[i].name, WHAT[f.what], f.heard, f.parts); }
        if (abs(f.off_ms) > most) most = abs(f.off_ms);
    }
    CHECK(!wrong, "F1 %d songs with their right grid: none is called wrong", SONGS);
    CHECK(said == could && could >= 4, "F2 of the %d with a kick on every beat for half the song it says so", could);
    CHECK(most <= 8, "F3 and measures nothing where there is nothing: at most %d ms", most);
}
static void test_shifted(void)
{
    static const int BY[] = { -90, -60, -40, -35, 35, 40, 60, 90 };
    int right = 0, all = 0, far = 0, quiet = 0, small = 0;
    for (int i = 0; i < SONGS; i++) if (four(i)) {
        for (unsigned k = 0; k < sizeof BY / sizeof *BY; k++) {
            for (uint32_t b = 0; b < g_d[i].beats; b++) { int64_t t = (int64_t)g_ms[i][b] + BY[k]; g_b[b] = t < 0 ? 0 : (uint32_t)t; }
            struct grid_fit f = fit(i, g_b); all++;
            if (f.what == GRID_SHIFTED) { right++; if (abs(f.off_ms - BY[k]) > far) far = abs(f.off_ms - BY[k]); }
            else printf("INFO %s moved by %d: %s, %d of %d parts heard, %d fit\n", KS_LIST[i].name, BY[k], WHAT[f.what], f.heard, f.parts, f.fits);
        }
        for (int by = -12; by <= 12; by += 6) { for (uint32_t b = 0; b < g_d[i].beats; b++) { int64_t t = (int64_t)g_ms[i][b] + by; g_b[b] = t < 0 ? 0 : (uint32_t)t; } small++; quiet += fit(i, g_b).what == GRID_FITS; }
    }
    CHECK(right * 100 >= all * 98, "F4 moved by 35 to 90 ms, early or late: %d of %d found", right, all); CHECK(far <= 8, "F5 and by how much, to %d ms", far);
    CHECK(quiet == small, "F6 moved by 12 ms or less: %d of %d are left in peace", quiet, small);
}
static void test_between(void)
{
    int right = 0, all = 0;
    for (int i = 0; i < SONGS; i++) if (four(i)) {
        int half = beat_ms(i) / 2; for (uint32_t b = 0; b < g_d[i].beats; b++) g_b[b] = g_ms[i][b] + (uint32_t)half;
        struct grid_fit f = fit(i, g_b); all++; right += f.what == GRID_BETWEEN; if (f.what != GRID_BETWEEN) printf("INFO %s half a beat off: %s %d ms, %d of %d heard, %d fit\n", KS_LIST[i].name, WHAT[f.what], f.off_ms, f.heard, f.parts, f.fits);
    }
    /* a bass line that hits between the kicks looks just like that: then nothing at all is better than a wrong word */
    CHECK(right * 2 >= all, "F7 lines half a beat off: %d of %d found", right, all);
}
static void test_part(void)
{
    int right = 0, all = 0, near = 0, drift = 0;
    for (int i = 0; i < SONGS; i++) if (four(i)) {
        uint32_t n = g_d[i].beats, at = n * 6 / 10, last = 0;
        for (uint32_t b = 0; b < n; b++) g_b[b] = g_ms[i][b] + (b >= at ? 60 : 0);
        struct grid_fit f = fit(i, g_b); all++; int ok = f.what == GRID_PART && f.off_ms > 45 && f.off_ms < 75; right += ok; { uint32_t k = at / 32 * 32; struct ks_data *o = &g_d[i]; while (k < n && (o->truth[k / 4 < o->bars ? k / 4 : o->bars - 1] == PHR_BREAK || o->truth[k / 4 < o->bars ? k / 4 : o->bars - 1] == PHR_BUILD)) k += 4; int far = ok ? (int)f.from_ms - (int)g_ms[i][k] : 0; near += ok && far > -34 * beat_ms(i) && far < 66 * beat_ms(i); if (ok && !(far > -34 * beat_ms(i) && far < 66 * beat_ms(i))) printf("INFO %s: from %u, wanted %u\n", KS_LIST[i].name, f.from_ms, g_ms[i][k]); }
        if (!ok) printf("INFO %s, 60 ms late from %u s: %s %d ms from %u s, %d of %d heard, %d fit\n", KS_LIST[i].name, g_ms[i][at] / 1000, WHAT[f.what], f.off_ms, f.from_ms / 1000, f.heard, f.parts, f.fits);
        for (uint32_t b = 0; b < n; b++) { g_b[b] = g_ms[i][b] + (uint32_t)((uint64_t)90 * b / n); last = b; } (void)last;
        f = fit(i, g_b); drift += f.what == GRID_PART; if (f.what != GRID_PART) printf("INFO %s, runs away by 90 ms: %s %d ms, %d of %d heard, %d fit\n", KS_LIST[i].name, WHAT[f.what], f.off_ms, f.heard, f.parts, f.fits);
    }
    CHECK(right * 10 >= all * 9, "F8 60 ms off in the last 4 tenths of the song: %d of %d", right, all); CHECK(near == right, "F9 and from where on: the first kicks there"); CHECK(drift == all, "F10 a tempo that is a little wrong, so that the lines run away: %d of %d", drift, all);
}
static void test_odd(void)
{
    struct grid_fit f; uint8_t *w = malloc(3 * 9000); uint32_t *b = malloc(300 * sizeof *b); int quiet = 1;
    grid_fit(NULL, 0, NULL, 0, &f); quiet &= f.what == GRID_UNKNOWN; memset(w, 0, 3 * 9000); for (int i = 0; i < 300; i++) b[i] = (uint32_t)i * 200; grid_fit(b, 300, w, 9000, &f); quiet &= f.what == GRID_UNKNOWN;
    for (int r = 0; r < 400; r++) { for (int i = 0; i < 27000; i++) w[i] = (uint8_t)ks_rnd(); uint32_t t = 0; for (int i = 0; i < 300; i++) { t += r % 4 == 0 ? ks_rnd() % 900 : r % 4 == 1 ? 0 : 200 + ks_rnd() % 9; b[i] = r % 7 == 6 ? ks_rnd() : t; } grid_fit(b, 300, w, ks_rnd() % 9001, &f); quiet &= f.what <= GRID_FITS; }
    CHECK(quiet, "F11 nothing, silence, noise and grids that are no grids: nothing is said"); free(w); free(b);
}
int main(int argc, char **argv)
{
    struct timespec a, z; long us = 0; int n = 0;
    for (int seed = 1; seed <= (argc > 1 ? atoi(argv[1]) : SEEDS); seed++) {
        for (int i = 0; i < SONGS; i++) { ks_make(&KS_LIST[i], &g_d[i], (uint32_t)seed * 977); g_ms[i] = malloc(g_d[i].beats * 4 + 4); for (uint32_t b = 0; b < g_d[i].beats; b++) g_ms[i][b] = g_d[i].grid[b] >> 3; }
        test_right(); test_shifted(); test_between(); test_part();
        clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < SONGS; i++) { (void)fit(i, g_ms[i]); n++; } clock_gettime(CLOCK_MONOTONIC, &z); us += (z.tv_sec - a.tv_sec) * 1000000 + (z.tv_nsec - a.tv_nsec) / 1000;
        for (int i = 0; i < SONGS; i++) { ks_free(&g_d[i]); free(g_ms[i]); }
    }
    test_odd();
    printf("INFO %ld us for a song here\nRESULT %s (%d checks, %d failures)\n", us / n, fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
