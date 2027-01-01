/* browse_live.c -- ExtendRR: the rows Song list and Screenshot, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "browse.h"
#include "../../ask/look.h"

static int list_now(int l) { (void)l; return xrr_browse_running() ? menu_list_mods() : -2; }
static void list_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", k > 0 ? XRR_PRODUCT : "STOCK"); }
static int list_apply(int l, int k) { (void)l; menu_list_set(k); return 0; }

static int shot_now(int l) { (void)l; return xrr_browse_running() ? 0 : -2; }
static void shot_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)k; (void)now; snprintf(out, n, "SAVE"); }

const live_row xrr_live_browse[] = {
    { .l = LV_LIST, .now = list_now, .n = 2, .text = list_text, .apply = list_apply },
    { .l = LV_SHOT, .now = shot_now, .n = 1, .text = shot_text },      /* no apply: the screenshot is menu.c's, it has to close the menu first */
    { 0 } };
