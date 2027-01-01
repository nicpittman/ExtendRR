/* host_keepbar_test.c -- ExtendRR: where a loop of src/mods/keep begins (keep_beat.c), on a beat grid as the player has it in memory.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#undef uint32_t                                                                  /* this part of the player is real 32 bit words here */
#include "../src/mods/phrases/phrases.h"
#define GRID 0x20000u                                                            /* the player's addresses are 32 bit: a small memory of its own */
static uint8_t g_mem[GRID + 8 * 4096];
int rrp_peek(uint32_t a, void *o, size_t n) { if (a < 0x1000 || a + n > sizeof g_mem) return -1; memcpy(o, g_mem + a, n); return 0; }
static struct xrr_phrase g_ph[8]; static int g_nph;
int xrr_wave_phrases_copy(int d, struct xrr_phrase *o, int room) { (void)d; (void)room; memcpy(o, g_ph, sizeof *o * (size_t)g_nph); return g_nph; }
#undef PE_CELL
#define PE_CELL 0x1000u
#include "../src/mods/keep/keep_beat.c"
static void word(uint32_t a, uint32_t v) { memcpy(g_mem + a, &v, 4); }
static uint32_t g_beat_ms[4096];
static void grid(int n, int bpm100, int first, int offset)                       /* first: the first beat's number in its bar */
{
    word(0x1000, 0x1100); word(0x1100 + PE_PLAYERS, 0x2000); word(0x2000, 0x3000); word(0x3000 + PLAYER_PCMREADER, 0x5000); word(0x5000 + PCMR_FILE, 0x6000); word(0x6000 + PCMR_FILE_BEATS, 0x7000);
    word(0x6000 + PCMR_FILE_INFO, 0x7800); word(0x7800 + PCMR_INFO_LENGTH, 13230000);
    word(0x7000, 1); word(0x7000 + BP_OFFSET, (uint32_t)offset); word(0x7000 + BP_BEATS, GRID); word(0x7000 + BP_BEATS + 4, GRID + 8 * (uint32_t)n);
    for (int i = 0; i < n; i++) { uint16_t v[2] = { (uint16_t)((first - 1 + i) % 4 + 1), (uint16_t)bpm100 }; g_beat_ms[i] = (uint32_t)(37 + (int64_t)i * 6000000 / bpm100); memcpy(g_mem + GRID + 8 * i, v, 4); word(GRID + 8 * (uint32_t)i + 4, g_beat_ms[i]); }
}
static int beat_at(int i, int offset) { return (int)((int64_t)(int)(g_beat_ms[i] + (uint32_t)offset) * 441 / 10); }
int main(void)
{
    int kind, bad = 0;
    grid(4000, 12800, 1, 0); g_nph = 0;
    int one = 44100 * 60 / 128;
    int32_t s = kp_start(0, beat_at(100, 0) - 40 * one, beat_at(100, 0) + 50, &kind); CHECK(kind == 3 && s == beat_at(96, 0), "B1 no phrases: 8, 16 .. bars from the first bar on");
    s = kp_start(0, beat_at(97, 0), beat_at(103, 0), &kind); CHECK(kind == 2 && s == beat_at(100, 0), "B2 none of those: the last bar");
    s = kp_start(0, beat_at(97, 0), beat_at(99, 0) + 7, &kind); CHECK(kind == 1 && s == beat_at(99, 0), "B3 no bar: the last beat");
    s = kp_start(0, beat_at(97, 0) + 1, beat_at(98, 0) - 1, &kind); CHECK(kind == 0 && s == -1, "B4 not even a beat");
    g_ph[0] = (struct xrr_phrase){ 0, 1 }; g_ph[1] = (struct xrr_phrase){ 80, 2 }; g_ph[2] = (struct xrr_phrase){ 400, 3 }; g_nph = 3;
    s = kp_start(0, 0, beat_at(130, 0), &kind); CHECK(kind == 3 && s == beat_at(112, 0), "B5 with phrases: 8 bars after the phrase began");
    s = kp_start(0, 0, beat_at(401, 0), &kind); CHECK(kind == 3 && s == beat_at(400, 0), "B6 and where the next one begins");
    g_nph = 0; grid(4000, 9050, 3, 520);
    s = kp_start(0, 0, beat_at(70, 520), &kind); CHECK(kind == 3 && s == beat_at(66, 520), "B7 a song that begins in the middle of a bar, and whose grid is shifted");
    for (int i = 40; i < 3990; i++) { s = kp_start(0, beat_at(i, 520) - 5 * 44100, beat_at(i, 520) + i % 900, &kind); if (kind < 2 || s > beat_at(i, 520) || (s != beat_at(i - (i - 2) % 4, 520) && (kind != 3))) bad++; } CHECK(!bad, "B8 anywhere in the song");
    for (int i = 0; i < 4000; i++) g_mem[GRID + 8 * i] = 9;
    s = kp_start(0, 0, beat_at(70, 520), &kind); CHECK(kind == 1 && s == beat_at(70, 520), "B9 bars that make no sense: the beat");
    grid(0, 12000, 1, 0); CHECK(kp_start(0, 0, 1000000, &kind) == -1 && !kind, "B10 no grid"); grid(4000, 12000, 1, 0); CHECK(kp_start(0, 500, 400, &kind) == -1, "B11 no room");

    /* the frame of a byte: the front of the file may be a picture, not sound */
    word(0x3000 + PLAYER_AT, 1000000); word(0x5000 + PCMR_POSITION, 1000000); word(0x5000 + PCMR_AHEAD, 700000); word(0x9000 + PBS_AT, 5000000);
    CHECK(kp_frame_of(0, 0x9000, 4000000, 20000000) == 1700000, "F1 what is decoded already"); int f = kp_frame_of(0, 0x9000, 12500000, 20000000);
    CHECK(f == 1700000 + (13230000 - 1700000) / 2, "F2 half of the rest"); CHECK(kp_frame_of(0, 0x9000, 20000000, 20000000) == 13230000, "F3 to the end"); CHECK(kp_frame_of(0, 0, 10000000, 20000000) == 6615000, "F4 nothing known: the same share of both");
    RESULT();
}
