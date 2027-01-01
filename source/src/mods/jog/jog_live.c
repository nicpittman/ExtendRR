/* jog_live.c -- ExtendRR: the row Jog feel, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "jog.h"

static int jog_now(int l) { (void)l; return xrr_jog_choice(); }
static void jog_text(int l, int k, int now, char *out, size_t n) { (void)l; snprintf(out, n, "%s", xrr_jog_text(now ? -1 : k)); }
static int jog_apply(int l, int k) { (void)l; return k > 2 ? 0 : xrr_jog_adjust_set(k == 0 ? JOG_LOW : k == 1 ? JOG_MEDIUM : JOG_HIGH); }      /* CUSTOM: menu.c opens its page */

const live_row xrr_live_jog[] = { { .l = LV_JOG, .now = jog_now, .n = 4, .text = jog_text, .apply = jog_apply }, { 0 } };
