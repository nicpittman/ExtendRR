/* dc_guard.h -- ExtendRR, deck C: when does it have to stop? Only numbers in, one answer out. See dc_guard.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_GUARD_H
#define XRR_DC_GUARD_H
#include <stdint.h>
#include "../decks/xd_look.h"

/* The processor of deck C, in thousandths of the core it works on (processor 2) */
#define DC_NEED      220                 /* have to be left before a song comes ... */
#define DC_NEED_MT   300                 /* ... and for Master Tempo */
#define DC_TOO_FULL  120                 /* less than this for three seconds: Master Tempo goes, if the room does not hear it */
/* The sound */
#define DC_HOLDS_US  2902                /* the output holds two blocks of 1.45 ms: a longer gap is heard */
#define DC_CLOSE     3                   /* so many gaps of 2.4 to 2.9 ms in two seconds are too close to it */
#define DC_LATE      20                  /* deck C's own blocks that were not there, in two seconds */
#define DC_READY     24                  /* of 96 blocks: fewer waiting than this is the first sign */
#define DC_LOW       (4 * XD_RATE)       /* decoded sound of deck 1 or 2 */
#define DC_MT_LOW    512                 /* frames that Master Tempo of deck 1 or 2 has waiting */
#define DC_LOW_MB    60                  /* memory; before a song loads 80 have to be left over (decks/xd_int.h) */
#define DC_LOOKS     8                   /* looks in the two seconds */

struct dc_guard {
    int armed[2]; int32_t ahead[2];      /* decks 1 and 2 had plenty; what they had at the last look */
    uint8_t mt[2];                       /* the last looks: 1 = Master Tempo of that deck was short */
    unsigned n; uint16_t late[DC_LOOKS], close[DC_LOOKS];
    int few;                             /* looks in a row with few blocks waiting */
};
/* Every 250 ms. gap_us: DC_HOLDS_US. The bench allows more, then its own slowness is no reason either (gaps close to it, late blocks).
 * -> 0 = go on, 1 = it is too much, and why; 2 = and something of it was heard, or deck 1 or 2 is about to have none: at once */
int dc_guard(struct dc_guard *g, int song, const struct xd_diag *d, const struct xd_real r[2], int mb, uint32_t gap_us, char *why, unsigned n);
/* The sound guard (sound/sound.h) started the output again: its hole, and the blocks lost in it, are no fault of these decks. One repair in DC_HOLE_FREE_MS;
 * a next one counts as a gap, for a fault of theirs would come again. Before each look. stops, back_ms: xrr_sound_stops -> 1 = say nothing about gaps now */
#define DC_HOLE_MS      1000             /* so long after the sound is back */
#define DC_HOLE_LONG_MS 5000             /* it does not come back: no longer than this */
#define DC_HOLE_FREE_MS 30000
struct dc_hole { int known, open, ever; unsigned stops; uint32_t back, was, at; };
int dc_hole(struct dc_hole *h, unsigned stops, uint32_t back_ms, uint32_t now);
/* Not yet: but the sound comes closer to it than is good, for a second or more. With two decks of ours one of them can go before anybody hears something */
#define DC_FEW 4                         /* looks in a row with fewer than DC_READY blocks waiting */
int dc_guard_near(const struct dc_guard *g);
#endif
