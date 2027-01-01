/* autoplay_live.c -- ExtendRR: the rows Autoplay and Auto cue, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "acue.h"

static void on_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, k ? "ON" : "OFF"); }
static int play_now(int l) { (void)l; int a = xrr_autoplay_get(); return a < 0 ? -2 : a; }
static int play_apply(int l, int k) { (void)l; return xrr_autoplay_set(k); }
static int cue_now(int l) { int a = xrr_acue_row ? xrr_acue_row() : -1; return a < 0 ? -2 : a >> (l - LV_ACUE1) & 1; }
static int cue_apply(int l, int k) { return xrr_acue_set ? xrr_acue_set(l - LV_ACUE1, k) : -1; }

const live_row xrr_live_autoplay[] = {
    { .l = LV_AUTOPLAY, .now = play_now, .n = 2, .text = on_text, .apply = play_apply },
    { .l = LV_ACUE1, .last = LV_ACUE2, .now = cue_now, .n = 2, .text = on_text, .apply = cue_apply },
    { 0 } };
