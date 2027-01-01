/* riser_live.c -- ExtendRR: the row MIC EQ knobs, which it shares with FX EQ, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "../fxeq/fxeq.h"
#include "riser.h"

static int knob_now(int l) { (void)l; return !xrr_fxeq_there() ? -2 : xrr_riser_there() && xrr_cfg_on("riser", 0) ? 2 : xrr_cfg_on("fxeq", 0); }
static int knob_choices(int l) { (void)l; return xrr_riser_there() ? 3 : 2; }
static void knob_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", !k ? "STOCK" : k == 1 ? "FX EQ" : "RISER"); }
static const char *knob_help(int l)              /* as the AUX knob's: param/param_live.c */
{
    static const char *const MIC_EQ[] = {
        [FXEQ_WORKS] = "On now: the mic EQ knobs shape the effects, not the music. LOW: their bass. HI: their highs",
        [FXEQ_IN_USE] = "No effect now: the MIC switch is not at OFF. Set it to OFF to shape the effects",
        [FXEQ_CENTRE_ONCE] = "No effect yet: turn both knobs to the centre once. Then they shape the effects, not the music",
        [FXEQ_LOW_ONCE] = "MIC EQ HI is on. Turn MIC EQ LOW to the centre once too",
        [FXEQ_HIGH_ONCE] = "MIC EQ LOW is on. Turn MIC EQ HI to the centre once too",
        [FXEQ_DECK3] = "No effect now: the extra decks have both knobs, on MIC KNOBS. HI is the volume of Deck 3",
    }, *const RISE[][2] = {                        /* MIC EQ HI, and with riser_knob = lo */
        [RISER_WORKS] = { "On now: MIC EQ HI right of the centre raises a noise. MIC EQ LOW is its volume", "On now: MIC EQ LOW right of the centre raises a noise. MIC EQ HI is its volume" },
        [RISER_MIC_IN_USE] = { "No noise now: the MIC switch is not at OFF. Set it to OFF, then turn MIC EQ HI to the centre", "No noise now: the MIC switch is not at OFF. Set it to OFF, then turn MIC EQ LOW to the centre" },
        [RISER_NOT_MASTER] = { "No noise now: Beat FX is not on MASTER. Set it to MASTER, then turn MIC EQ HI to the centre", "No noise now: Beat FX is not on MASTER. Set it to MASTER, then turn MIC EQ LOW to the centre" },
        [RISER_CENTRE_ONCE] = { "No noise yet: turn MIC EQ HI to the centre once. Right of the centre the noise rises", "No noise yet: turn MIC EQ LOW to the centre once. Right of the centre the noise rises" },
    };
    int on, k = knob_now(l), w;
    if (k == -2) return xrr_module_switch("fxeq", &on) < 0 ? NULL : "Off since power-on. Add this line to ExtendRR.txt: fxeq = on";
    if (!k) return NULL;
    if (xrr_fxeq_lent() > 1) return k == 2 ? "No noise now: the extra decks are on MIC KNOBS and have both. HI is the volume of Deck 3" : "No effect now: the extra decks are on MIC KNOBS and have both. HI is the volume of Deck 3";
    w = k == 2 ? xrr_riser_why() : xrr_fxeq_why();
    return w < 0 ? NULL : k == 2 ? RISE[w][xrr_riser_low()] : MIC_EQ[w];
}
static int knob_apply(int l, int k) { (void)l; return live_knob_use(k, "fxeq", "riser"); }

const live_row xrr_live_riser[] = { { .l = LV_MICKNOB, .now = knob_now, .choices = knob_choices, .text = knob_text, .apply = knob_apply, .help = knob_help }, { 0 } };
