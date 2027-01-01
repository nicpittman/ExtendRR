/* radio_live.c -- ExtendRR: its six rows, which are in radio_rows.c, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "radio.h"

/* in the order of radio.h RR_ */
static int row_now(int l) { return xrr_radio_now(l - LV_RADIO); }
static int row_choices(int l) { return xrr_radio_choices(l - LV_RADIO); }
static void row_text(int l, int k, int now, char *out, size_t n) { (void)now; xrr_radio_text(l - LV_RADIO, k, out, n); }
static int row_apply(int l, int k) { return xrr_radio_set(l - LV_RADIO, k); }

const live_row xrr_live_radio[] = { { .l = LV_RADIO, .last = LV_RADIO_END, .now = row_now, .choices = row_choices, .text = row_text, .apply = row_apply, .asks = 1 }, { 0 } };
