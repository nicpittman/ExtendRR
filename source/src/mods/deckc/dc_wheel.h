/* dc_wheel.h -- ExtendRR, deck C: the jog wheel with VINYL on, as the player has it on its own decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A hand on the top while it plays holds the song: it slows down in the player's TOUCH time. Turning moves it, both ways, as fast as the
 * wheel. Let go: a wheel that stands lets the song start again in the player's RELEASE time; one that was thrown leads on, as long as it turns
 * faster than the song, or backwards until it rests. How long a throw lasts is JOG ADJUST's, with the same sum as for decks 1 and 2 (jog/jogadjust.c).
 * Without a hand on the top (the outer ring), and with VINYL off, the wheel nudges: dc_wheel_nudge.
 * The rule only: numbers in, one order out. The engine's part is xd_hand.c.
 */
#ifndef XRR_DC_WHEEL_H
#define XRR_DC_WHEEL_H

struct dc_wheel_in {
    long  ms;                    /* now */
    int   vinyl, plays;          /* VINYL is on; the song runs and a hand may hold it */
    int   stop_ms, start_ms;     /* the player's TOUCH and RELEASE times, 0 = at once */
    int   adjust;                /* JOG ADJUST, -8 .. 8, 0 = the player's own */
    float song;                  /* how fast the song runs by itself: 1 = as it was recorded */
};
struct dc_wheel_do { int set, on; float speed; int ms; };        /* as xd_wheel() takes it */
enum { DC_WL_OFF, DC_WL_HAND, DC_WL_FREE };                      /* nobody; the hand is on it; it was thrown */
struct dc_wheel { int st, down, turned; float v, from, to; long at; };           /* down: a hand is on the top, whatever the deck does; v: the last speed, at that time; a throw: this speed of the wheel counts as that */

void dc_wheel_touch(struct dc_wheel *w, const struct dc_wheel_in *i, int down, struct dc_wheel_do *o);
int  dc_wheel_turn(struct dc_wheel *w, const struct dc_wheel_in *i, float v, struct dc_wheel_do *o);     /* a step of the wheel; 1 = it leads, 0 = that was a nudge */
void dc_wheel_look(struct dc_wheel *w, const struct dc_wheel_in *i, struct dc_wheel_do *o);              /* every 10 ms */
float dc_wheel_nudge(float v);   /* a nudge at that speed: so much faster or slower the song runs, 0.1 = 10 %. As the player: slower than half a turn of the record is none, 42 % at most */
#endif
