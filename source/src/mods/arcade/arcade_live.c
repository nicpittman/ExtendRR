/* arcade_live.c -- ExtendRR: the row RR Arcade, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "arcade_mod.h"

static int arc_now(int l) { (void)l; return xrr_arcade_on() != 0; }
static void arc_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)k; (void)now; snprintf(out, n, "RUN"); }      /* opening the menu has ended it */
static int arc_apply(int l, int k) { (void)l; (void)k; return xrr_arcade_open(); }

const live_row xrr_live_arcade[] = { { .l = LV_ARCADE, .now = arc_now, .n = 1, .text = arc_text, .apply = arc_apply }, { 0 } };
