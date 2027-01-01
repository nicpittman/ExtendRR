/* dc_heard.c -- ExtendRR, deck 3: what the room hears of the left side's two decks, and its headphones CUE near full volume. See dc_heard.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "deckc_int.h"
#include "../automix/hold.h"
#pragma weak xrr_hold_hand

static int pct_of(int level) { return level <= 0 ? 0 : level >= 256 ? 100 : (level * 100 + 128) / 256 ? (level * 100 + 128) / 256 : 1; }        /* 0 .. 256; what sounds is never 0 % */

/* Every 10 ms, with the lock, after the volumes are known */
void dc_heard_look(void)
{
    const int seat = D.in.seat, level = D.in.own ? D.in.pct : seat >= 0 ? pct_of(D.in.d[seat].level) : 0;
    const int on = hd_cue_step(&D.full, DS.cueoff && !D.teach.on && !D.hear.how, level, D.phones);
    if (on != D.phones) { D.phones = on; xrr_log("DECKC headphones CUE %s by itself: its volume is at %d of 100", on ? "on again" : "off", level); }          /* crossfader() sends it there with the next step */
    const int at[2] = { D.in.d[D.n].plays && D.in.d[D.n].loaded ? pct_of(D.in.d[D.n].level) : 0, D.in.x == DC_X_PLAYS ? level : 0 };
    const float hand = DS.fader == DC_F_ONE && xrr_hold_hand ? xrr_hold_hand(D.n, HOLD_FADER) : -1;          /* else that fader is the side's own deck's alone */
    D.in.rest = seat == D.n ? (struct hd_rest){ 0 } : hd_rest_of(D.n + 1, D.n + 3, D.h.side == D.n ? D.n + 3 : D.n + 1, at, hand, LH_DOWN);          /* on that channel's own place the two have one fader */
}
