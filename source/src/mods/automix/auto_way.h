/* auto_way.h -- ExtendRR: Radio and Automix are one mode with two questions, and this is where their answers are kept.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   Next song   MANUAL (Up Next, then the list the song came from)     RADIO (songs that fit)
 *   Change      MANUAL (nothing starts by itself)     JUST START (when the song ends)     MIX
 *
 * Both on MANUAL is off. In ExtendRR.txt: radio = on is RADIO, automix = on is MANUAL (both on: RADIO), and auto_change = mix, just start
 * or manual ("by hand" was its word up to test11, and still counts). Without that line it is a mix, so files from before mean what they meant.
 */
#ifndef AUTO_WAY_H
#define AUTO_WAY_H
#include <string.h>
#include "../../core/xrr.h"
#include "mix_run.h"
static inline int auto_radio(void) { return xrr_cfg_on("radio", 0) != 0; }
static inline int auto_change(void)              /* MXC_ */
{
    char v[16];
    return !xrr_cfg("auto_change", v, sizeof v) ? MXC_MIX : !strcmp(v, "just start") ? MXC_START : !strcmp(v, "manual") || !strcmp(v, "by hand") ? MXC_HAND : MXC_MIX;
}
static inline int auto_on(void) { return auto_radio() || (xrr_cfg_on("automix", 0) && auto_change() != MXC_HAND); }
#endif
