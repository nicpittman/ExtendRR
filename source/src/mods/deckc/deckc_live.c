/* deckc_live.c -- ExtendRR: the row Number of decks, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"

/* 2, 3 or 4 decks: the setting deckc_decks. settings.c changes it (set_apply). Whether an extra deck runs now is another thing (deckc) */
static int many_now(int l)
{
    char v[24]; int k = 0, st; const char *nm = NULL;
    while (k < xrr_module_count() && !((nm = xrr_module_state(k, &st)) && !strcmp(nm, "deckc"))) k++;
    (void)l;
    if (k == xrr_module_count() || st < 0 || !xrr_module_loaded(k)) return -2;      /* left out, or refused. OFF is no reason: it can be switched on */
    return !xrr_cfg("deckc_decks", v, sizeof v) ? 1 : v[0] == '2' ? 0 : v[0] == '4' ? 2 : 1;
}
static void many_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%d", k + 2); }
static const char *many_help(int l)
{
    if (many_now(l) < 0) return NULL;
    return !many_now(l) ? "2: only decks 1 and 2. 3 or 4: PUSH on a song can load Deck 3 or 4 too"
         : many_now(l) > 1 ? "PUSH on a song, or SHIFT + LOAD 1: Deck 3, LOAD 2: Deck 4. VINYL: that side works its extra deck"
         : "PUSH on a song, or SHIFT + LOAD: Deck 3. VINYL on the left side: it works Deck 3";
}

const live_row xrr_live_deckc[] = { { .l = LV_DECKS, .now = many_now, .n = 3, .text = many_text, .help = many_help }, { 0 } };
