/* doom.h -- ExtendRR: RR Arcade, DoomRR: between the game on the arcade's page (doom.c) and the program that is Doom (doom_port.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * doom.c is as pure as every game: it asks this table for everything. Without it (Studio, the tests of the games) it says that it
 * needs the player.
 */
#ifndef XRR_ARC_DOOM_H
#define XRR_ARC_DOOM_H
#include "arcade.h"
#include "../../doom/doom_share.h"

enum { DOOM_IS_COMING, DOOM_IS_LOADING, DOOM_IS_ON, DOOM_IS_GONE };
struct doom_look { int is, percent, waits; const uint8_t *px; const uint16_t *pal; const char *why; };      /* waits: it stands still for the music; px: NULL until there is a picture; as pal valid until the next look */
/* All three on the thread that plays and draws. None of them waits for anything */
struct doom_table {
    void (*start)(int skill);             /* 1 .. 5, from the beginning. One that runs is ended */
    void (*step)(uint32_t held, const uint8_t downs[DOOM_KEYS], int jog);      /* ARC_STEP_MS further. Not called: Doom stands still */
    void (*look)(struct doom_look *o);
    const char *(*missing)(void);         /* why it could not start now, for the start page; NULL = nothing is in the way, or not known yet */
};
extern const struct doom_table *arc_doom_table;      /* doom.c's; doom_port.c puts its own there. NULL: there is none */

/* doom_port.c. The poll thread: */
int  doom_port_there(void);               /* looks at the sticks: 1 = there is a game file, and this build has Doom in it */
void doom_port_poll(int loads);           /* starts, ends and looks after the program. loads: a deck loads a song, so it has to wait */
/* any thread; the program is gone after the next poll */
void doom_port_stop(void);
#endif
