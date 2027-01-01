/* host_padlights_test.c -- the pad light show: on the beat, never dark for long, never faster than half a beat.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include <stdio.h>
#include "../src/mods/padlights/padlights_core.c"
static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL "); printf(__VA_ARGS__); puts(""); } } while (0)
static unsigned bits(unsigned m) { return (m & 1) + (m >> 1 & 1) + (m >> 2 & 1) + (m >> 3 & 1); }
int main(void)
{
    uint32_t c[4]; int bad = 0;
    for (int b = 0; b < 64; b++) for (int q = 0; q < 16; q++) {
        unsigned m = padl_pattern(PADL_BEAT, ((int64_t)b << 16) + q * 4096, (unsigned)b % 4 + 1, b & 1, c);
        unsigned want = q < 12 ? 1u << b % 4 : 0;
        bad += m != want || c[0] != WHITE;
    }
    CHECK(!bad, "P1 beat: pad 1 to 4 with the bar and on to 1 again, never all four, both decks the same way round (%d)", bad);
    for (int mode = PADL_CHASE; mode <= PADL_COLOUR; mode++) {
        int dark = 0, longest = 0, quick = 0, since = 99, mirrored = 0, ones = 0; unsigned was = 99, seen = 0;
        for (long s = -8 * 32; s < 128 * 32; s++) {                         /* 32 looks a beat, from before the first beat on */
            int64_t at = s * 2048; unsigned bar = (unsigned)(((s >> 5) % 4 + 4) % 4) + 1, m = padl_pattern(mode, at, bar, 0, c), r = padl_pattern(mode, at, bar, 1, NULL);
            unsigned back = (r & 1) << 3 | (r & 2) << 1 | (r & 4) >> 1 | (r & 8) >> 3;
            mirrored += back == m; seen |= m; dark = m ? 0 : dark + 1; if (dark > longest) longest = dark;
            if (bar == 1 && (s & 31) < 4) ones += m == 15;
            if (m != was) { if (since < 16 && !(bar == 1 && ((s & 31) == 4 || (s & 31) == 16))) quick++;      /* the flash takes a part of its half beat */ since = 0; was = m; }
            since++;
            for (int p = 0; p < 4; p++) if (mode != PADL_COLOUR && c[p] != WHITE) bad++;
        }
        CHECK(mirrored == 136 * 32, "P2 mode %d: deck 2 runs the other way round", mode);
        CHECK(ones == (mode == PADL_CHASE ? 0 : 8 * 4), "P3 mode %d: all four on the one of every fourth bar, never in the chase (%d)", mode, ones);
        CHECK(!quick, "P4 mode %d: nothing changes faster than half a beat (%d)", mode, quick);
        CHECK(longest <= 16 && seen == 15, "P5 mode %d: dark for half a beat at most (%d of 32), every pad gets its turn", mode, longest);
    }
    CHECK(!bad, "P6 white, unless colour is asked for");
    int kinds = 0; for (int i = 0; i < 16; i += 4) { static unsigned k[4]; unsigned v = 0; for (int h = 1; h < 8; h++) v = v * 16 + padl_pattern(PADL_SHOW, (((int64_t)i * 4) << 16) + h * 32768, (unsigned)h / 2 + 1, 0, NULL); k[i / 4] = v; int same = 0; for (int j = 0; j < i / 4; j++) same |= k[j] == v; kinds += !same; }
    CHECK(kinds == 4, "P7 the show: another figure every four bars (%d)", kinds);
    CHECK(bits(padl_pattern(PADL_SHOW, 12 << 16 | 40000, 1, 0, NULL)) == 1 && bits(padl_pattern(PADL_SHOW, 14 << 16 | 40000, 3, 0, NULL)) == 3, "P8 and every fourth bar fills up");
    CHECK(!padl_pattern(PADL_SHOW, 5 << 16, 0, 0, NULL) && !padl_pattern(PADL_OFF, 5 << 16, 2, 0, NULL), "P9 no bars in the grid, or off: nothing");
    printf("RESULT %s (%d checks, %d failures)\n", failures ? "FAIL" : "ALL_PASS", checks, failures);
    return failures != 0;
}
