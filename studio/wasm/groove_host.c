/* groove_host.c -- ExtendRR Studio: the clock of the Groovebox's sound thread.
 * All of the Groovebox is ExtendRR' own (source/src/mods/groove), its sound file
 * gro_out.c too: which step, which bar, which drums and which chord are what it
 * calculates. This file only calls its block function as often as time passes,
 * 64 frames at a time as the player's mixer does, and throws the sound away.
 * Studio plays no audio. Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/mods/groove/gro_mod.h"

#define MOST_MS 100                                /* a longer gap is no time that passed for a listener */
void sim_channels(int frames);                     /* player_fx.c */
int sim_sound_back;                                /* player.c f_position: the block is so many frames before the clock */

void sim_groove_blocks(long now)
{
    static long was; static int rest;
    long ms = now - was; void *hook; float b[2 * GRO_BLOCK];
    was = now;
    if (ms <= 0 || ms > MOST_MS || !xrr_master_runs(XRR_MASTER_GROOVE) || !sim_hook_at(A_TALKOVER_ATT, &hook)) { rest = 0; return; }
    for (rest += (int)(ms * 441 / 10); rest >= GRO_BLOCK; rest -= GRO_BLOCK) {
        memset(b, 0, sizeof b);
        sim_sound_back = rest - GRO_BLOCK;
        sim_channels(GRO_BLOCK);
        ((void (*)(void *, float *, int))hook)(NULL, b, GRO_BLOCK);
    }
    sim_sound_back = 0;
}
