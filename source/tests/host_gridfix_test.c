/* host_gridfix_test.c -- ExtendRR: host test of the line through all kicks of a song (src/mods/phrases/gridfix.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The songs are made in code (keysongs.h), their grid is right to the millisecond. It is moved and stretched by known amounts here. A right grid
 * called wrong is the worse mistake: there may be none, and none where it says it is sure.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/phrases/gridfix.c"
#include "../src/mods/phrases/gridfit.h"
#include "keysongs_list.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
enum { SONGS = sizeof KS_LIST / sizeof *KS_LIST };
static uint32_t g_b[40000]; static struct ks_data D;
static struct grid_line line_of(uint32_t n) { struct grid_line o; if (grid_line(g_b, n, D.bands, D.count, &o)) memset(&o, 0, sizeof o); return o; }
static int four(int i) { int n = 0, all = 0; for (int p = 0; p < KS_LIST[i].n; p++) { int b = KS_LIST[i].p[p].bars; all += b; if ((KS_LIST[i].p[p].kick & 15) == K_FOUR) n += b; } return n * 2 >= all; }
int main(void)
{
    static const int BY[] = { -90, -60, -40, 40, 60, 90 }, PC[] = { -20, -5, 5, 20 };       /* ms; hundredths of a percent */
    int songs = 0, wrong = 0, named = 0, moved = 0, right = 0, far = 0, sure = 0, sure_bad = 0, bpms = 0, said = 0, off = 0, a = 0, b = 0;
    for (int seed = 1; seed <= 3; seed++) for (int i = 0; i < SONGS; i++) {
        ks_make(&KS_LIST[i], &D, (uint32_t)seed * 977); uint32_t n = D.beats; songs++;
        for (uint32_t k = 0; k < n; k++) g_b[k] = D.grid[k] >> 3;
        struct grid_line o = line_of(n); int bad = (o.what == GF_MOVE || o.what == GF_BPM) && o.worst >= GRID_LIMIT_MS;
        if (bad) printf("INFO %s with its right grid: %d, move %d, worst %d, share %.2f peak %.2f\n", KS_LIST[i].name, o.what, o.move, o.worst, o.share, o.peak);
        wrong += bad; named += grid_line_bpm(&o, g_b, n, &a, &b);
        if (four(i)) for (unsigned k = 0; k < sizeof BY / sizeof *BY; k++) {
            for (uint32_t j = 0; j < n; j++) { int64_t t = (int64_t)(D.grid[j] >> 3) + BY[k]; g_b[j] = t < 0 ? 0 : (uint32_t)t; }
            o = line_of(n); moved++; int d = abs(o.move + BY[k]), ok = o.what == GF_MOVE && d <= 8; right += ok; if (o.what == GF_MOVE && d > far) far = d;
            if (grid_line_sure(&o)) { sure++; sure_bad += !ok; }
        }
        double one = (D.grid[n - 1] - D.grid[0]) / 8. / (n - 1); if (four(i)) for (unsigned k = 0; k < sizeof PC / sizeof *PC; k++) {
            uint32_t m = 0; for (; m < n; m++) g_b[m] = (uint32_t)((D.grid[0] >> 3) + m * one * (1 + PC[k] / 1e4) + .5);
            o = line_of(m); bpms++; if (grid_line_bpm(&o, g_b, m, &a, &b)) { said++; off += abs(a - (int)(6000000 / one + .5)) > 1 || abs(b - (int)(6000000 / one / (1 + PC[k] / 1e4) + .5)) > 1; }
        }
        ks_free(&D);
    }
    CHECK(!wrong && !named, "L1 %d songs with their right grid: none has to move, none has another BPM (%d, %d)", songs, wrong, named);
    CHECK(right * 100 >= moved * 95 && far <= 8, "L2 moved by 40 to 90 ms: %d of %d found, to %d ms", right, moved, far);
    CHECK(sure && !sure_bad, "L3 where it is sure (%d) it is right", sure);
    CHECK(said * 2 >= bpms && !off, "L4 a BPM that is wrong by 0.05 or 0.2 %%: %d of %d named, never with a wrong number", said, bpms);
    /* what is no grid, or no song */
    struct grid_line o; uint8_t *w = calloc(3, 30000); int quiet = !grid_line(NULL, 0, NULL, 0, &o) && !o.what; for (int i = 0; i < 400; i++) g_b[i] = (uint32_t)i * 480; quiet &= !grid_line(g_b, 400, w, 30000, &o) && !o.what;
    for (int r = 0; r < 28; r++) { uint32_t t = 0; for (int i = 0; i < 90000; i++) w[i] = (uint8_t)ks_rnd(); for (int i = 0; i < 400; i++) { t += r % 4 == 0 ? ks_rnd() % 900 : r % 4 == 1 ? 0 : 400 + ks_rnd() % 9; g_b[i] = r % 7 == 6 ? ks_rnd() : t; } grid_line(g_b, 400, w, 30000, &o); quiet &= !grid_line_sure(&o) && !grid_line_bpm(&o, g_b, 400, &a, &b); }
    CHECK(quiet, "L5 nothing, silence, noise and grids that are no grids: never sure, no BPM"); free(w);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
