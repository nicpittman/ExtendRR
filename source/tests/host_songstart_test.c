/* host_songstart_test.c -- ExtendRR: host test of src/mods/songstart/ss_pick.c, which beat a song starts on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/songstart/songstart.h"

static int fails;
#define CHECK(c, t) do { int ok_ = !!(c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", t); fails += !ok_; } while (0)
static struct bm_beat B[4000]; static uint32_t N; static int32_t OFF; static int broken = -1;
static int rd(void *c, uint32_t i, struct bm_beat *b) { (void)c; if (i >= N || (int)i == broken) return -1; *b = B[i]; return 0; }
static int32_t pick(int32_t sound, int32_t len, int how) { struct bm_grid g = { .read = rd, .n = N, .offset_ms = OFF }; return ss_pick(&g, sound, len, how); }
static void grid(uint32_t first, double ms, uint32_t n, int bar)      /* bar: what the first beat is in its bar, 1 .. 4 */
{
    N = n; OFF = 0; broken = -1;
    for (uint32_t i = 0; i < n; i++) B[i] = (struct bm_beat){ (uint16_t)((bar - 1 + i) % 4 + 1), (uint16_t)(int)(6000000 / ms), (uint32_t)(first + ms * i + .5) };
}
#define MS(x) ((int32_t)((int64_t)(x) * 441 / 10))
#define LEN (300 * 44100)

static void songs(void)
{
    grid(50, 500, 600, 1);
    CHECK(pick(MS(45), LEN, SS_BEAT) == MS(50) && pick(MS(45), LEN, SS_BAR) == MS(50), "S1 a kick at the start: on its beat");
    CHECK(pick(MS(50) - 200, LEN, SS_BEAT) == MS(50), "S1 AUTO CUE rounds the first sound down: still that beat");
    CHECK(pick(MS(60), LEN, SS_BEAT) == MS(50) && pick(MS(99), LEN, SS_BEAT) == MS(50), "S2 the line lies up to 50 ms before the sound: that kick is not skipped");
    CHECK(pick(MS(101), LEN, SS_BEAT) == MS(550), "S2 further than that it is not this sound's beat: the next one");
    CHECK(pick(MS(8050 - 300), LEN, SS_BEAT) == MS(8050), "S3 eight seconds of silence, a pickup, the beat: the lines over the silence are passed, it starts on the beat");
    CHECK(pick(MS(550), LEN, SS_BEAT) == MS(550) && pick(MS(550), LEN, SS_BAR) == MS(2050), "S4 the sound begins on beat 2: FIRST BEAT is there, FIRST BAR waits for the next 1");
    CHECK(pick(MS(120), LEN, SS_BEAT) - MS(120) <= MS(500), "S5 an ambient intro: the beat beside where it begins, not a minute later");
    grid(9000, 500, 500, 1);
    CHECK(pick(MS(100), LEN, SS_BEAT) == -1 && pick(MS(100), LEN, SS_BAR) == -1, "S6 the grid begins 9 s after the sound: the first sound");
    CHECK(pick(MS(7100), LEN, SS_BEAT) == MS(9000) && pick(MS(6900), LEN, SS_BEAT) == -1 && pick(MS(5100), LEN, SS_BAR) == MS(9000), "S6 2 s is the most for a beat, 4 s for a bar");
    grid(50, 1500, 100, 2);
    CHECK(pick(MS(60 + 1500), LEN, SS_BEAT) == MS(1550), "S7 40 BPM, the slowest"); CHECK(pick(MS(200), LEN, SS_BAR) == -1, "S7 its next 1 is 4.35 s away: the first sound");
    N = 0; CHECK(pick(0, LEN, SS_BEAT) == -1, "S8 no beats: the first sound"); N = 1; CHECK(pick(0, LEN, SS_BEAT) == -1, "S8 one beat is no grid");
    grid(50, 500, 600, 1); CHECK(pick(MS(100), LEN, SS_STOCK) == -1 && pick(MS(100), LEN, 7) == -1, "S9 stock, or a word nobody knows: never");
    CHECK(pick(MS(700), MS(1000), SS_BEAT) == -1, "S10 the beat lies behind the end of the song: the first sound");
}
static void tempo_and_adjust(void)
{
    grid(40, 500, 8, 1); uint32_t t = B[7].ms;
    for (uint32_t i = 8; i < 400; i++) { t += 500 + i % 90; B[i] = (struct bm_beat){ (uint16_t)(i % 4 + 1), 12000, t }; } N = 400;
    int ok = 1; for (uint32_t i = 1; i < 399; i++) ok &= pick(MS(B[i].ms) - MS(200), LEN, SS_BEAT) == MS(B[i].ms);
    CHECK(ok, "S11 a tempo that changes with every beat: the beat of the list, no BPM");
    grid(50, 500, 600, 1); OFF = 23; CHECK(pick(MS(60), LEN, SS_BEAT) == MS(73), "S12 GRID ADJUST by +23 ms counts"); OFF = -60;
    CHECK(pick(0, LEN, SS_BEAT) == 0, "S12 it puts the first beat 10 ms before the song: 0:00 is that beat, not one beat later");
    CHECK(pick(MS(300), LEN, SS_BEAT) == MS(490), "S12 and by -60 ms"); OFF = 0;
}
static void damaged(void)
{
    grid(50, 500, 600, 1); for (uint32_t i = 0; i < N; i++) B[i].ms = 50;
    CHECK(pick(MS(60), LEN, SS_BEAT) == -1, "S13 every beat at the same place: no grid"); grid(50, 40, 600, 1); CHECK(pick(MS(60), LEN, SS_BEAT) == -1, "S13 1500 BPM: no grid");
    grid(50, 500, 600, 1); for (uint32_t i = 0; i < N; i++) B[i].bar = 0; CHECK(pick(MS(60), LEN, SS_BEAT) == MS(50) && pick(MS(60), LEN, SS_BAR) == -1, "S13 no bars in it: FIRST BEAT works, FIRST BAR is the first sound");
    grid(50, 500, 600, 1); int ok = 1; for (broken = 0; broken < 600; broken++) { int32_t a = pick(MS(300), LEN, SS_BEAT); ok &= a == -1 || a == MS(550); } broken = -1; CHECK(ok, "S13 a beat that cannot be read: the first sound, or the right beat");
    unsigned r = 7; ok = 1;
#define R() (r = r * 1103515245u + 12345u, r >> 8)
    for (int k = 0; k < 400000; k++) {
        N = R() % 40; OFF = (int32_t)(R() % 200) - 100; if (k % 9 == 0) OFF = (int32_t)(R() * 256);
        for (uint32_t i = 0; i < N; i++) B[i] = (struct bm_beat){ (uint16_t)(R() % 6), (uint16_t)R(), k % 3 ? i * 450 + R() % 60 : R() * 256 + R() };
        int32_t s = (int32_t)(R() % (20 * 44100)), len = (int32_t)(R() % (40 * 44100)); int how = 1 + (int)(R() % 2); int32_t a = pick(s, len, how);
        ok &= a == -1 || (a >= 0 && a >= s - SS_EARLY && a <= s + (how == SS_BAR ? SS_FAR_BAR : SS_FAR_BEAT) && a < len - 2);
    }
    CHECK(ok, "S14 400000 made up and broken grids: never further than 50 ms before and 2 s (bar 4 s) after the sound, never outside of the song");
}
int main(void)
{
    songs(); tempo_and_adjust(); damaged();
    printf("RESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails != 0;
}
