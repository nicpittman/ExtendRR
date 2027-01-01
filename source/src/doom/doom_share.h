/* doom_share.h -- ExtendRR: the one block of memory between the player's side (src/mods/arcade/doom_port.c) and the Doom program.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Doom runs as a program of its own: what goes wrong in it ends that program and nothing else. This block is all that the two
 * have in common. There is no pointer in it, and the player's side believes no number in it before it has looked whether it fits.
 *
 * The picture: three places. Doom draws into the one that is its own and then swaps it with the middle one, the player's side
 * swaps its own with the middle one when that is new. Neither ever waits for the other, and no picture is seen half done.
 */
#ifndef XRR_DOOM_SHARE_H
#define XRR_DOOM_SHARE_H
#include <stdint.h>

#define DOOM_W 320
#define DOOM_H 200
#define DOOM_MAGIC 0x4d4f4f44u
#define DOOM_FD_SHARE 3                   /* what the program is started with: the block, */
#define DOOM_FD_WAD   4                   /* the open game file, */
#define DOOM_FD_SELF  5                   /* and itself. It closes everything else */
#define DOOM_NEW 4u                       /* in middle: not looked at yet */

enum { DOOM_AHEAD, DOOM_BACK, DOOM_LEFT, DOOM_RIGHT, DOOM_FIRE, DOOM_USE, DOOM_NEXT, DOOM_PREV, DOOM_MAP, DOOM_KEYS };
enum { DOOM_LOADS, DOOM_PLAYS, DOOM_BAD };      /* BAD: why says it, and the program is about to end */

struct doom_share {
    uint32_t magic, bytes;                /* both sides mean the same */
    /* written by the player's side */
    volatile uint32_t beat;               /* goes on for as long as somebody is there: after DOOM_LOST_MS without, the program ends itself */
    volatile uint32_t ms;                 /* the game's clock. It stands while the game is paused or covered, and so does Doom */
    volatile uint32_t held;               /* 1 << DOOM_ */
    volatile uint32_t waits;              /* 1 = the music needs the player: Doom does nothing at all, not even read its file */
    volatile uint32_t downs[DOOM_KEYS];   /* how often it was pressed: a tap that is over before Doom looks still counts */
    volatile int32_t  jog;                /* the wheel, all steps so far */
    /* written by Doom */
    volatile uint32_t state, percent;
    volatile uint32_t middle;             /* 0 .. 2, | DOOM_NEW */
    volatile uint32_t pictures;
    char why[80];
    uint16_t pal[3][256];                 /* RGB565 */
    uint8_t  px[3][DOOM_W * DOOM_H];
};
#define DOOM_LOST_MS 10000
#endif
