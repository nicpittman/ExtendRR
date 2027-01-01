/* lizard_live.c -- ExtendRR: the row Instant sample, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "lizard.h"

static int liz_now(int l) { (void)l; return xrr_lizard_ready() ? xrr_cfg_on("instant_sample", 0) : -2; }
static void liz_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, k > 0 ? "ON" : "OFF"); }
static int liz_apply(int l, int k) { (void)l; return xrr_cfg_set("instant_sample", k ? "on" : "off"); }
static const char *liz_help(int l) { (void)l; return xrr_lizard_help(); }

const live_row xrr_live_lizard[] = { { .l = LV_LIZARD, .now = liz_now, .n = 2, .text = liz_text, .apply = liz_apply, .help = liz_help }, { 0 } };
