/* track_keys.c -- ExtendRR: TRACK > and TRACK < for a song that came from our list (autoplay.h xrr_autoplay_step).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player goes on in the list a song was loaded from; a song loaded by id has none, so nothing happened. A song from its own list
 * stays its own. While RR Radio or AUTOMIX is on, the keys are theirs.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/computer.h"
#include "../../platform/stockkey.h"
#include "../keep/keep.h"
#include "autoplay.h"
#include "../../ask/busy.h"

XRR_MAY_LACK(xrr_automix_deck);        /* ../automix/automix.h */

static int track_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int cap[2][2];
    (void)b;
    if ((id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV) || ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1, fwd = id == RRP_KEY_TRACKFWD;
    return rrp_press(&cap[d][fwd], op, op == RRP_OP_DOWN && xrr_mods_on() && !(xrr_automix_deck && xrr_automix_deck(d)) &&
                     rrp_computer_mode() != 1 && (xrr_autoplay_step(d, fwd ? 1 : -1) || (xrr_keep_track && xrr_keep_track(d, fwd ? 1 : -1))));      /* then a song in memory: ../keep/keep_jump.c */
}
void xrr_track_keys(void)
{
    if (xrr_onkey_install() || xrr_onkey_claim(track_key)) xrr_log("TRACK_KEY no place to see the keys: for a song from our list they do nothing");
}
