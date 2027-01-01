/* guard_core.h -- ExtendRR: tempo slider guard, the sums (no player addresses, no clock: tested on a computer).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All values are the slider's, -1 .. 1, as the player takes them. A slider that has rested for a while on a deck that plays is
 * locked where it is. From there the player is told:
 *   up to GU_DEAD away    the old value: a bump does nothing, and nothing is left of it when the slider is put back
 *   up to GU_BACK away    a value that goes on from the old one and catches up with the slider
 *   from there on         the slider's own value, until it has rested again
 * So the value never jumps, it moves at most GU_STEEP times as fast as the hand. The middle and the two ends are places one
 * aims for: if one is nearer than GU_BACK, the value has caught up there, and the first zone is shorter to that side.
 */
#ifndef GUARD_CORE_H
#define GUARD_CORE_H
#define GU_DEAD  0.04f                    /* 2 % of the slider's whole way: 0.24 % of tempo at 6, 0.4 at 10, 0.64 at 16 */
#define GU_BACK  0.12f
#define GU_STEEP 3.0f
#define GU_STILL 0.006f                   /* it wavers that much by itself: an estimate */
struct guard {
    int   seen, on;                       /* on: locked, or on the way back from it */
    float at, was;                        /* locked with the slider here, and the player told this */
    float v, out;                         /* the last event, and what the player was told */
    float rest; long since;               /* it has been near `rest` since then */
};
/* A slider event. guarded: the deck plays and its tempo is the slider's; rest_ms: locks after that, 0 = never anew. What to tell the
 * player; *held = 1: it was moved, and the player is told the old value. */
static float gu_slider(struct guard *g, float v, long now, int guarded, long rest_ms, int *held)
{
    #define GU_ABS(x) ((x) < 0 ? -(x) : (x))
    int rested = g->seen && rest_ms > 0 && now - g->since >= rest_ms;
    float far = GU_ABS(g->v - g->at), off = GU_ABS(g->v - g->out);
    *held = 0;
    if (!guarded) g->on = 0;
    else if (rested && (!g->on || (far > GU_DEAD && off <= GU_DEAD + 0.0001f))) { g->on = 1; g->at = g->v; g->was = g->out; }
    if (!g->seen || GU_ABS(v - g->rest) > GU_STILL) { g->rest = v; g->since = now; }
    g->seen = 1; g->v = v;
    if (!g->on) return g->out = v;

    float s = v < g->at ? -1.0f : 1.0f, away = s * (v - g->at), ahead = s * (g->was - g->at), dead = GU_DEAD, back = GU_BACK;
    float room = s * g->at < -GU_STILL ? -s * g->at : 1.0f - s * g->at;       /* to the middle if that is on this side, else to the end */
    if (room < back && room > ahead) {
        float d = room / 3 < dead ? room / 3 : dead;
        if (room - ahead <= GU_STEEP * (room - d)) { dead = d; back = room; }
    }
    if (away >= back) { g->on = 0; return g->out = v; }
    if (away <= dead) { *held = away > GU_STILL; return g->out = g->was; }
    return g->out = g->was + s * (back - ahead) * (away - dead) / (back - dead);
}
#endif
