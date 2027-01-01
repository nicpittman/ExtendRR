/* dc_obey.c -- ExtendRR: decks 3 and 4 are silent when they are off, also while nobody follows their setting.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * `deckc` and All mods are followed by deckc's poll. If that is given up, or the poll thread stands (core/xrr_watch.c), deckc's own thread does
 * the least: off is silent. The two calls are what go_down() begins with; they take no lock. The rest waits for power off.
 */
#include "deckc_int.h"

void dc_obey(unsigned n)                         /* deckc's own thread, every round (10 ms) */
{
    static int said; char v[24];
    if (n % 25 || !xrr_poll_lost || !xrr_poll_lost("deckc")) return;
    const int on = xrr_mods_on() && ((xrr_cfg("deckc", v, sizeof v) && strcmp(v, "off")) || D3.hear.how || D3.teach.on);
    const int four = xrr_cfg("deckc_decks", v, sizeof v) && v[0] == '4';
    for (int x = on ? four ? DS.ours : 1 : 0; x < DS.ours; x++) { xd_play(x, 0); xd_out(x, XD_NOWHERE); }
    if (!on && !said++) xrr_log("DECKC is off and silent. Its poll stands");
}
