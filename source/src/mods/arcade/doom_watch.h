/* doom_watch.h -- ExtendRR: RR Arcade, DoomRR: when the program that is Doom has to wait or to end, because the music needs the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Doom runs on processor time that nobody else wants, so it should never be in the way. This is for the case that it is, all the same:
 *   - while a deck loads a song, and a moment longer, it waits: a load needs the stick, the memory and a processor;
 *   - the sound came late (xrr_prof_late, over half way to a gap that is heard): it waits DOOM_REST_MS;
 *   - that DOOM_LATE_MOST times within DOOM_LATE_MS, always while it ran: it ends, and says why.
 * What comes late while it waits, or as a load begins, is not its doing and does not count. The poll thread's, once in 250 ms.
 */
#ifndef XRR_DOOM_WATCH_H
#define XRR_DOOM_WATCH_H
#include <stdint.h>

#define DOOM_REST_MS   3000
#define DOOM_AFTER_MS  1000               /* after a load */
#define DOOM_LATE_MS   60000
#define DOOM_LATE_MOST 3
enum { DOOM_MAY_RUN, DOOM_HAS_TO_WAIT, DOOM_HAS_TO_END };
struct doom_watch { int began, waits, times; uint32_t late; long until, first; };      /* all 0 at the start of a game */

/* late: how often the sound came late since it is counted; loads: a deck loads a song */
static inline int doom_may(struct doom_watch *w, uint32_t late, int loads, long now)
{
    const int more = w->began && late != w->late, ran = !w->waits;
    w->began = 1; w->late = late;
    if (more && ran && !loads) {
        if (!w->times || now - w->first > DOOM_LATE_MS) { w->times = 0; w->first = now; }
        if (++w->times >= DOOM_LATE_MOST) return DOOM_HAS_TO_END;
    }
    if (more && w->until - now < DOOM_REST_MS) w->until = now + DOOM_REST_MS;
    if (loads && w->until - now < DOOM_AFTER_MS) w->until = now + DOOM_AFTER_MS;
    w->waits = w->until - now > 0;
    return w->waits ? DOOM_HAS_TO_WAIT : DOOM_MAY_RUN;
}
#endif
