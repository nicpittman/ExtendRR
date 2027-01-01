/* beatx_live.c -- ExtendRR: the row Extra Beat FX, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "beatx.h"

static int x_now(int l) { (void)l; int a = 0; return xrr_beatx_info(&a) < 0 ? -2 : a; }
static void x_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_beatx_name(k)); }
static int x_apply(int l, int k) { (void)l; return xrr_beatx_set(k); }

const live_row xrr_live_beatx[] = { { .l = LV_EXTRA, .now = x_now, .n = 3, .text = x_text, .apply = x_apply }, { 0 } };
