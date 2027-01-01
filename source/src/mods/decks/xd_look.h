/* xd_look.h -- ExtendRR: what the engine of the extra decks measures, of itself and of the real decks. Only read. And its clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_XD_LOOK_H
#define XRR_XD_LOOK_H
#include "decks.h"

struct xd_diag {                                 /* since the last look, for the test and the log */
    uint32_t blocks, late;                       /* taken by the audio thread; asked for and not there */
    uint32_t unheard;                            /* not there before the first block of a start was heard: no lateness */
    uint32_t least;                              /* fewest blocks that waited */
    uint32_t cost_us, most_us;                   /* our part of the audio thread: all blocks, the longest one */
    uint32_t work_us, work_most_us;              /* processor time of the whole audio thread: all blocks, the longest one */
    uint32_t calls, gap_us, gaps[4];             /* the audio thread's blocks; the longest time between two; how many over 2.0, 2.4, 2.9, 5.8 ms */
    uint32_t window_ms;                          /* decoded sound left after the place, now, the least of the decks */
    uint32_t tempo_least[2];                     /* the real decks: fewest frames Master Tempo had waiting, UINT32_MAX = it was off */
    uint32_t sum;                                /* of every sample so far: proves the work was done */
    uint32_t late_of[XD_MAX], anew[XD_MAX];      /* late, by deck; how often Master Tempo began anew by itself */
    struct xd_stood { uint32_t us, own, line, woke; const char *by; } stood;      /* the one that works ahead: the longest time between two of its turns, less the sleep it asked for; of it its own work, waiting for the line, which `by` had, and waking too late */
};
void xd_look(struct xd_diag *o);                 /* one reader */
struct xd_load_info { uint32_t bytes, read_ms, worst_ms, wait_ms, ready_ms; int hungry; const char *format; };
void xd_load_info(int x, struct xd_load_info *o);

/* The real decks. ahead: frames decoded, -1 = cannot tell; tempo: frames Master Tempo has waiting, -1 = off or cannot tell;
 * needs: the stick should be left to it (it loads, or has less than 10 s and is not at its end) */
struct xd_real { int32_t ahead, tempo; int loaded, playing, needs, at_end; };
void xd_real_deck(int deck, struct xd_real *o);

int64_t xd_clock(void);     /* us since power-on, for everything that is kept or compared. Any thread */
void xd_worker_prio(void);                       /* the calling thread: below the player's own sound threads */

#endif
