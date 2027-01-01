/* ctc_cpu.c -- workload for counting what CATCH costs in the sound thread (run by tools/fx_cpu.sh under qemu, see there).
 * Usage: ctc_cpu off | listen | <loops: 1 .. 8>[c][t]     off: the sample pad is there, CATCH is not switched on. listen: both decks are written
 * down, no loop sounds. c: the loops have no lows (a deck has the bass). t: the deck plays 2 % faster than the loops were caught.
 * Both decks play, WARM blocks of 64 frames, then COUNT more; every block starts and ends with block_mark().
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
#ifdef __ARM_NEON
#include <arm_neon.h>                                               /* before host.h, as host_catch_test.c */
#endif
#include "host.h"
#include "../src/platform/peek.h"
#undef MIXCH_CODE
#undef MIXCH_ROUTE
#undef ROUTE_SOUND
#undef A_PE_GETPOS
#undef A_PE_ISPLAY
static uintptr_t t_word = 7, t_route[2]; static struct { uintptr_t none, sound; } t_way[2];
static long t_pos; static long t_getpos(void *e, int ch) { (void)e; (void)ch; return t_pos; }
static long t_isplay(void *e, int ch) { (void)e; (void)ch; return 1; }
#define MIXCH_CODE { (uintptr_t)&t_word, 7 }
#define MIXCH_ROUTE ((uintptr_t)t_route)
#define ROUTE_SOUND sizeof(uintptr_t)
#define A_PE_GETPOS ((uintptr_t)t_getpos)
#define A_PE_ISPLAY ((uintptr_t)t_isplay)
int rrp_peek(uint32_t a, void *to, size_t n) { memcpy(to, (const void *)a, n); return 0; }
void xrr_master_run(int slot, int on) { (void)slot; (void)on; }
#include "../src/mods/samples/ctc_sound.c"

enum { WARM = 100, COUNT = 200, LEN = 16 * 21000 };                  /* 4 bars at 126 BPM */
__attribute__((noinline)) void block_mark(void) { __asm__ volatile("" ::: "memory"); }

int main(int argc, char **argv)
{
    static int16_t pcm[CTC_PADS][2 * (LEN + 2 * CTC_EDGE)]; static struct ctc_loop l[CTC_PADS]; static float snd[2][128], lr[128];
    const char *a = argc > 1 ? argv[1] : "off"; int loops = a[0] >= '1' && a[0] <= '8' ? a[0] - '0' : 0, cut = strchr(a, 'c') != NULL; float sum = 0;
    double speed = loops && strchr(a, 't') ? 1.02 : 1, pos = 0; unsigned seed = 1;
    for (int p = 0; p < loops; p++) for (int i = 0; i < 2 * (LEN + 2 * CTC_EDGE); i++) { seed = seed * 1664525u + 1013904223u; pcm[p][i] = (int16_t)((int)(seed >> 16) - 32768) / 4; }
    for (int d = 0; d < 2; d++) { t_way[d].sound = (uintptr_t)snd[d]; t_route[d] = (uintptr_t)&t_way[d]; }
    if (strcmp(a, "off")) { if (ctc_sound_start()) return 2; ctc_sound_run(1); }
    for (int i = 0; i < WARM + COUNT; i++) {
        struct ctc_room r = { .ref = 0, .lows = !cut };
        for (int d = 0; d < 2; d++) r.l[d] = (struct ctc_line){ .pos = 0, .beat = 0, .each = 1 / 21000., .rate = speed / 21000, .speed = speed, .engine = 1, .ok = 1 };
        if (!(i % 17)) ctc_sound_room(&r);
        if (i == 20) for (int p = 0; p < loops; p++) {
            l[p] = (struct ctc_loop){ .pcm = pcm[p] + 2 * CTC_EDGE, .len = LEN, .bars = 4, .beat = 21000, .gain = .25f }; ctc_sound_loop(p, &l[p]); ctc_sound_want(p, 1, 1);
        }
        for (int d = 0; d < 2; d++) for (int j = 0; j < 128; j++) { seed = seed * 1664525u + 1013904223u; snd[d][j] = (float)(seed >> 9) / 8388608.f - .5f; }
        for (int j = 0; j < 128; j++) lr[j] = .25f * (snd[0][j] + snd[1][j]);
        pos += 64 * speed; t_pos = (long)pos;
        block_mark(); ctc_sound_mix(lr, 64, 1); block_mark();
        sum += lr[5];
    }
    int on = 0; for (int p = 0; p < CTC_PADS; p++) on += ctc_sound_is(p, NULL) == CTC_SOUNDS;
    if (on != loops) { fprintf(stderr, "ctc_cpu: %d loops sound, %d wanted\n", on, loops); return 1; }
    return sum > 1e9f;
}
