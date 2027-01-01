/* wave_live.c -- ExtendRR: the row Waveform, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "wave.h"

static int wave_now(int l) { (void)l; return xrr_wave_pick() < 0 ? -2 : xrr_wave_pick(); }
static void wave_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_wave_word(k)); }
static int wave_apply(int l, int k) { (void)l; return xrr_wave_set(k); }
static const char *wave_says(int l)              /* the choice that says nothing by itself: what the stick says */
{
    (void)l;
    const char *is = xrr_wave_pick() == WL_STICK ? xrr_wave_stick() : NULL;
    return !is ? NULL : !strcmp(is, "BLUE") ? "Set to BLUE in rekordbox for this stick, drawn by the player. 3-BAND: three colours. BASS: the kicks"
         : !strcmp(is, "RGB") ? "Set to RGB in rekordbox for this stick, drawn by the player. 3-BAND: three colours. BASS: the kicks"
         : is[0] ? "Set to 3Band in rekordbox for this stick. BASS: shows the kicks. LOUDNESS: louder is brighter"
         : "The colour set in rekordbox for this stick. None found yet, so it is 3-BAND";
}

const live_row xrr_live_wave[] = { { .l = LV_WAVE, .now = wave_now, .n = WL_PICKS, .text = wave_text, .apply = wave_apply, .help = wave_says }, { 0 } };
