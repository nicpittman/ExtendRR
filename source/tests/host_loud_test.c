/* host_loud_test.c -- how loud a song is, from its waveform (mods/gain/loud.h). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/gain/loud.h"
#include "../src/mods/gain/gain_dsp.h"
static int n_ok, n_bad;
#define CHECK(c, ...) do { if (c) n_ok++; else { n_bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static uint8_t *song(uint32_t n, int low, int mid, int high) { uint8_t *b = malloc(n * 3); for (uint32_t i = 0; i < n; i++) { b[3 * i] = (uint8_t)low; b[3 * i + 1] = (uint8_t)mid; b[3 * i + 2] = (uint8_t)high; } return b; }
int main(void)
{
    uint32_t n = 150 * 300; uint8_t *a = song(n, 50, 38, 18), *b = song(n, 25, 19, 9), *z = song(n, 0, 0, 0), *f = song(n, 255, 255, 255); int A = loud_of(a, n), B = loud_of(b, n), d = -1;
    CHECK(A > -1400 && A < -600, "L1 an ordinary song: %d", A);
    CHECK(A - B > 750 && A - B < 830, "L2 half as high: %d less", A - B);
    CHECK(loud_of(z, n) == LOUD_NONE && loud_of(a, 100) == LOUD_NONE && loud_of(NULL, n) == LOUD_NONE, "L3 nothing in it, too short, not there");
    CHECK(loud_of(f, n) < 1300 && loud_of(f, n) > A, "L4 as high as it goes: %d", loud_of(f, n));
    memset(a, 1, n * 3 / 2); CHECK(abs(loud_of(a, n) - A) < 15, "L5 half of it is a quiet intro: that does not count, %d", loud_of(a, n));
    CHECK(loud_db(1) == 0 && loud_db(.5f) == -602 && loud_db(2) == 602 && loud_db(0) == LOUD_NONE, "L6 a factor in dB: %d %d %d", loud_db(1), loud_db(.5f), loud_db(2));
    struct loud_deck k[2] = { { -900, -880, 1, 0 }, { -1200, -880, 0, 1 } };
    CHECK(loud_ask(k, &d) == 300 && d == 1, "L7 deck 2 comes in, 3 dB too quiet: TRIM 2 up");
    k[1].trim = -580; CHECK(loud_ask(k, &d) == 0, "L8 the hand has done it");
    k[1].silent = 0; k[1].heard = 1; CHECK(loud_ask(k, &d) == LOUD_NONE, "L9 both are heard: nothing to say");
    k[1] = (struct loud_deck){ LOUD_NONE, -880, 0, 1 }; CHECK(loud_ask(k, &d) == LOUD_NONE, "L10 not known: nothing to say");
    k[1] = (struct loud_deck){ -900, LOUD_NONE, 0, 1 }; CHECK(loud_ask(k, &d) == LOUD_NONE, "L11 TRIM closed: nothing to say");
    k[0] = (struct loud_deck){ -900, -880, 0, 1 }; k[1] = k[0]; CHECK(loud_ask(k, &d) == LOUD_NONE, "L12 none is heard");
    static struct gain_ch g = { 1, 1, 0, { 0 } }; float in[128]; for (int i = 0; i < 128; i++) in[i] = 1;
    CHECK(gain_run(&g, in, 64) == in, "G1 at 1 the player's own block goes on, no copy");
    gain_to(&g, .5f, 100); float last = 1, most = 0; int same = 1;
    for (int k = 0; k < 200; k++) { const float *o = gain_run(&g, in, 64); for (int i = 0; i < 64; i++) { float s = last - o[2 * i]; if (s < 0) s = -s; if (s > most) most = s; last = o[2 * i]; same &= o[2 * i] == o[2 * i + 1]; } }
    CHECK(last > .5f && last < .502f && same, "G2 it arrives, not under - 6 dB, both sides alike: %f", last);
    CHECK(most < .0004f, "G3 no step on the way: %f", most);
    gain_to(&g, 9, 10); for (int k = 0; k < 40; k++) last = gain_run(&g, in, 64)[127]; CHECK(last == GAIN_MAX, "G4 never over + 4 dB: %f", last);
    gain_to(&g, 0.f / (float)(n_bad * 0 + (last > 9)), 10); for (int k = 0; k < 40; k++) last = gain_run(&g, in, 64)[127]; CHECK(last == 1.f && gain_run(&g, in, 64) == in, "G5 a number that is none: the song as it is, %f", last);
    CHECK(gain_run(&g, in, 65) == in && gain_run(&g, in, 0) == in, "G6 a block of another size is left alone");
    free(a); free(b); free(z); free(f);
    printf("RESULT %s (%d checks, %d failures)\n", n_bad ? "FAIL" : "ALL_PASS", n_ok + n_bad, n_bad); return n_bad != 0;
}
