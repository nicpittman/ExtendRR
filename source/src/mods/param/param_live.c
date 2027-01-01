/* param_live.c -- ExtendRR: the row AUX knob of the menu (ask/live.h): STOCK, or COLOR FX.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "param.h"

static int knob_now(int l) { (void)l; return !xrr_param_there() ? -2 : xrr_cfg_on("parameter", 0); }
static int knob_choices(int l) { (void)l; return 2; }
static void knob_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", k ? "COLOR FX" : "STOCK"); }
/* what the knob does right now, and what to do until it works */
static const char *knob_help(int l)
{
    static const char *const AUX_FX[] = {
        [KNOB_WORKS] = "On now: the AUX knob shapes the Color FX. In the centre the Color FX are stock",
        [KNOB_IN_USE] = "No effect now: the AUX switch is not at OFF. Set it to OFF to shape the Color FX",
        [KNOB_CENTRE_ONCE] = "No effect yet: turn the AUX knob to the centre once. Then it shapes the Color FX",
        [KNOB_AWAY] = "SHIFT + AUX moved the knob, but not the effect. Turn the knob back to where it was to continue",
    };
    int on, k = knob_now(l), w;
    if (k == -2) return xrr_module_switch("parameter", &on) < 0 ? NULL : "Off since power-on. Add this line to ExtendRR.txt: parameter = on";
    if (!k) return NULL;
    w = xrr_param_why();
    return w < 0 ? NULL : AUX_FX[w];
}
static int knob_apply(int l, int k) { (void)l; return xrr_cfg_set("parameter", k ? "on" : "off"); }
const live_row xrr_live_param[] = {
    { .l = LV_AUXKNOB, .now = knob_now, .choices = knob_choices, .text = knob_text, .apply = knob_apply, .help = knob_help },
    { 0 }
};
