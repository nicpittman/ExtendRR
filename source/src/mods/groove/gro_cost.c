/* gro_cost.c -- ExtendRR: the groovebox: pieces of it for the performance profile (src/mods/profile), so that a log says what it
 * really costs on a player. The same functions as in the sound thread, on a groove of its own that nobody hears.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../lizard/lizard_voice.h"
#include "gro_int.h"
#include "groove.h"

enum { NOTHING, DRUMS, CHORDS, ECHO, ROOM, ALL, PIECES };
static const char *const NAME[PIECES] = { "GROOVE EMPTY", "GROOVE 6 DRUMS", "GROOVE 2 CHORDS", "GROOVE ECHO", "GROOVE INTO THE ROOM", "GROOVE ALL OF IT" };
#define LEAD 2000                         /* blocks, 2.9 s: the drums begin with the next bar and the first chord with the one after it. Counted earlier, "all of it" was silence */
static struct cost { struct gro g; struct gro_kit kit; struct gro_set set; struct gro_line line; struct gro_ask ask; int32_t pos; int k; float echo[2 * GRO_ECHO], out[2 * GRO_BLOCK], music[2 * GRO_BLOCK]; } *C;

const char *xrr_groove_cost_begin(int k)
{
    if (k < 0 || k >= PIECES) return NULL;
    if (!C) {
        if (!(C = calloc(1, sizeof *C))) return NULL;
        if (gro_kit_make(GRO_K_HOUSE, &C->kit) || gro_set_make(14, 0, GRO_K_HOUSE, &C->set)) { xrr_groove_cost_end(); return NULL; }
    }
    gro_start(&C->g, C->echo); C->k = k; C->pos = 0;
    C->line = (struct gro_line){ .qpf = (int32_t)(GRO_BEAT / 21000), .speed = 65536, .ok = 1 };
    C->ask = (struct gro_ask){ .energy = 4, .volume = 50, .pitch = 65536 + 2000, .kit = &C->kit, .set = &C->set, .parts = k == ALL ? 15 : 0, .held = k == ALL ? 3 : 0 };
    for (int i = 0; k == ALL && i < LEAD; i++) { xrr_groove_cost_block(); if (i % 100 == 99) usleep(1000); }      /* not in one go: the music plays */
    return NAME[k];
}
void xrr_groove_cost_block(void)
{
    struct gro *g = &C->g;
    if (C->k == ROOM) { for (int i = 0; i < 2 * GRO_BLOCK; i++) C->music[i] = liz_fit(0.2f, C->out[i] * 0.25f + 0.05f); return; }
    if (C->k == DRUMS) for (int i = 0; i < GRO_SOUNDS; i++) if (g->v[i].at >= g->v[i].n) g->v[i] = (struct gro_voice){ C->kit.s[GRO_KICK].pcm, C->kit.s[GRO_KICK].n, 0, 0, 1e-5f, 1e-5f, 0, i };
    if (C->k == CHORDS || C->k == ECHO) g->ring = C->k == ECHO ? 100 : 0;
    if (C->k == CHORDS) for (int i = 0; i < 2; i++) if (g->s[i].at >= g->s[i].n) g->s[i] = (struct gro_stab){ .pcm = C->set.c[i].pcm, .n = C->set.c[i].n, .g = 1e-5f, .of = 1, .send = 0.5f, .rate = 65536 };
    gro_block(g, &C->ask, &C->line, C->pos, 1, C->out);
    C->pos += GRO_BLOCK;
}
void xrr_groove_cost_end(void) { if (C) { gro_kit_free(&C->kit); gro_set_free(&C->set); free(C); C = NULL; } }
