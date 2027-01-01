/* keys_live.c -- ExtendRR: the row Key names, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "keys.h"

static int keys_now(int l) { (void)l; int a = 0; return xrr_keys_info(&a) < 0 ? -2 : a; }
static void keys_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_keys_name(k)); }
static int keys_apply(int l, int k) { (void)l; return xrr_keys_set(k); }

const live_row xrr_live_keys[] = { { .l = LV_KEYS, .now = keys_now, .n = 4, .text = keys_text, .apply = keys_apply }, { 0 } };
