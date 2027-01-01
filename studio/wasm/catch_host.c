/* catch_host.c -- ExtendRR Studio: what the decks sound like, for CATCH (source/src/mods/samples/ctc_*.c).
 * All of CATCH is ExtendRR' own; the player's part is here: the table that says where a deck's sound lies, and a made-up song in it, made
 * from the song's own beats: a kick on each, a snare on 2 and 4, hats between, more of it in every fourth bar. Studio plays no audio.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"

#ifdef MIXCH_CODE
static uint32_t g_way[2][2]; static float g_sound[2][128];
void sim_catch_reset(void)
{
    static const uint32_t W[][2] = { MIXCH_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) POKE(W[i][0], W[i][1]);
    for (unsigned d = 0; d < 2; d++) { g_way[d][ROUTE_SOUND / 4] = (uint32_t)(uintptr_t)g_sound[d]; POKE(MIXCH_ROUTE + 4 * d, (uint32_t)(uintptr_t)g_way[d]); }
}
/* one block of 64 frames, 1.45 ms: `ago` ms before now. The decks stand where they stood then */
static long g_was[2];
void sim_catch_block(double ago)
{
    static unsigned noise = 1;
    for (int d = 0; d < 2; d++) {
        sim_deck *s = &sim_decks[d]; double own = s->track_bpm_x100 / 100.0, rate = own > 0 ? s->bpm_x100 / 100.0 / own : 1;
        g_was[d] = s->ms;
        if (s->playing) s->ms = (long)(s->ms - ago * rate);
        double beat = own > 0 ? s->ms * own / 60000 : 0, in = beat - (long)beat; int n = (int)((long)beat & 15), half = in >= 0.5;
        float kick = in < 0.3 ? (float)(0.8 - in * 2.6) : 0, snare = n % 2 && in < 0.2 ? (float)(0.5 - in * 2.4) : 0, hat = half && in < 0.62 ? 0.25f : 0, pad = n >= 12 ? 0.35f : 0.12f + 0.02f * (float)(n % 4);
        for (int i = 0; i < 64; i++) {
            noise = noise * 1103515245u + 12345u;
            float w = (float)(int)(noise >> 16 & 0x7fff) / 16384.f - 1, v = s->playing ? (i & 32 ? kick : -kick) * 0.8f + w * (snare + hat) + (i & 16 ? pad : -pad) * 0.6f : 0;
            g_sound[d][2 * i] = g_sound[d][2 * i + 1] = v;
        }
    }
}
void sim_catch_after(void) { for (int d = 0; d < 2; d++) sim_decks[d].ms = g_was[d]; }
#else
void sim_catch_reset(void) { }
void sim_catch_block(double ago) { (void)ago; }
void sim_catch_after(void) { }
#endif
