/* dc_guard.c -- ExtendRR, deck C: when does it have to stop? See dc_guard.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The limits come from the deck test on a real player (test10, 24 December 2026: nine parts with 3 decks that were all good,
 * three with 4 decks that were not):
 *                                        3 decks            4 decks          the limit
 *   longest time between two blocks      1.58 to 1.80 ms    up to 2.14 ms    2.90 ms, or 3 times over 2.40 ms in two seconds
 *   deck C's blocks too late             0                  5 to 8 %         20 in two seconds (1.5 %)
 *   fewest blocks waiting, of 96         73 to 86           0                24: Master Tempo goes, if nobody but you hears it
 *   decks 1 and 2, decoded               17.1 s             17.1 s           4 s
 *   decks 1 and 2, Master Tempo          1312 to 1464       1312 to 1441     512 frames, in 3 looks of 8
 *   processor 2 left, fullest second     21 to 41 %         13 to 26 %       12 %
 *   what deck C takes, dearest second    19 to 27 %                          22 % without Master Tempo, 30 % with it
 *   memory left                          192 to 212 MB      176 to 190 MB    60 MB
 *
 * A hot cue or a jump on deck 1 or 2 throws away what was decoded, and Master Tempo starts again from nothing: for a moment both
 * look as if the deck starved. A deck that starves loses no more than it plays. So a sudden fall is a jump, and the deck counts
 * again once it has plenty. Near its end a song has little decoded and needs no more; whoever jumps back from there has little ahead and did not fall
 * by much (MEASURED on 26 December 2026: deck 3 was paused for that), so a deck that is at its end counts anew, too. Master Tempo is full again within a few ms after a jump, so it only counts when it was short and still
 * is at the moment of the look, three times in two seconds: hot cues played like a drum are no fault.
 *
 * "Normal here" is not learned: the longest gap before the first song used to count as normal, up to 20 ms, and one hiccup
 * while a stick was read would have made the guard blind for the rest of the evening.
 */
#include <stdio.h>
#include <string.h>
#include "dc_guard.h"

int dc_guard(struct dc_guard *g, int song, const struct xd_diag *d, const struct xd_real r[2], int mb, uint32_t gap_us, char *why, unsigned n)
{
    if (!song) { memset(g, 0, sizeof *g); return 0; }
    unsigned late = 0, close = 0, at = g->n++ % DC_LOOKS;
    g->late[at] = (uint16_t)(d->late > 9999 ? 9999 : d->late); g->close[at] = gap_us > DC_HOLDS_US ? 0 : (uint16_t)(d->gaps[1] > 99 ? 99 : d->gaps[1]);
    for (int i = 0; i < DC_LOOKS; i++) { late += g->late[i]; close += g->close[i]; }
    if (d->gap_us > gap_us) { snprintf(why, n, "A GAP OF %u.%u ms IN THE SOUND", (unsigned)d->gap_us / 1000, (unsigned)d->gap_us / 100 % 10); return 2; }
    if (close >= DC_CLOSE) { snprintf(why, n, "THE SOUND CAME CLOSE TO A GAP"); return 1; }
    for (int i = 0; i < 2; i++) {
        const struct xd_real *k = &r[i];
        if (!k->loaded || k->at_end || (k->ahead >= 0 && g->ahead[i] - k->ahead > 2 * XD_RATE)) g->armed[i] = 0;      /* another song, a jump, or all of it is decoded: from there only a jump goes on */
        if (k->ahead > 2 * DC_LOW && !k->at_end) g->armed[i] = 1;
        g->ahead[i] = k->ahead;
        if (g->armed[i] && k->playing && !k->at_end && k->ahead >= 0 && k->ahead < DC_LOW) { snprintf(why, n, "DECK %d RAN SHORT OF SOUND", i + 1); return 2; }
        g->mt[i] = (uint8_t)(g->mt[i] << 1 | (k->playing && d->tempo_least[i] < DC_MT_LOW && k->tempo >= 0 && k->tempo < DC_MT_LOW)); int times = 0;
        for (unsigned b = g->mt[i]; b; b >>= 1) times += b & 1;
        if (times >= 3) { snprintf(why, n, "MASTER TEMPO OF DECK %d WAS LATE", i + 1); return 2; }
    }
    if (mb >= 0 && mb < DC_LOW_MB) { snprintf(why, n, "NOT ENOUGH MEMORY"); return 1; }
    if (late > DC_LATE && gap_us == DC_HOLDS_US) { snprintf(why, n, "DECK %d COULD NOT KEEP UP", d->late_of[1] > d->late_of[0] ? 4 : 3); return 2; }
    g->few = d->blocks && d->least < DC_READY ? g->few + 1 : 0;
    return 0;
}
int dc_hole(struct dc_hole *h, unsigned stops, uint32_t back_ms, uint32_t now)
{
    const int more = h->known && stops != h->stops, over = h->open && h->back != h->was;      /* over: the sound had come back by the last look */
    if (more && (!h->open || over)) {
        const int old = back_ms != h->back && now - back_ms >= DC_HOLE_MS, may = !h->ever || now - h->at >= DC_HOLE_FREE_MS;      /* old: nobody looked then */
        h->open = !old && may;
        if (h->open) { h->was = h->back; h->at = now; h->ever = 1; }
    }
    h->known = 1; h->stops = stops; h->back = back_ms;
    if (h->open && (h->back != h->was ? now - h->back >= DC_HOLE_MS : now - h->at >= DC_HOLE_LONG_MS)) h->open = 0;
    return h->open;
}
int dc_guard_near(const struct dc_guard *g)
{
    unsigned late = 0, close = 0;
    for (int i = 0; i < DC_LOOKS; i++) { late += g->late[i]; close += g->close[i]; }
    return g->few >= DC_FEW || late > DC_LATE / 2 || close == DC_CLOSE - 1;
}
