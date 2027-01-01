/* clip_live.c -- ExtendRR: the rows Clip and Rickroll, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "clip.h"

static int clip_now(int l) { (void)l; return xrr_clip_count() ? xrr_clip_now() : -2; }
static int clip_choices(int l) { (void)l; return xrr_clip_count() > 1 ? xrr_clip_count() : 0; }      /* one: nothing to choose */
static void clip_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_clip_name(k)); }
static int clip_apply(int l, int k) { (void)l; return xrr_clip_choose(k); }

static int roll_now(int l) { (void)l; return xrr_roll_now(); }
static void roll_text(int l, int k, int now, char *out, size_t n) { (void)l; snprintf(out, n, "%s", now || k == xrr_roll_now() ? xrr_roll_text() : k ? "ARM" : "OFF"); }
static int roll_apply(int l, int k) { (void)l; return xrr_roll_set(k); }
static const char *roll_help(int l) { (void)l; return xrr_roll_help(); }

const live_row xrr_live_clip[] = {
    { .l = LV_CLIP, .now = clip_now, .choices = clip_choices, .text = clip_text, .apply = clip_apply },
    { .l = LV_ROLL, .now = roll_now, .n = 2, .text = roll_text, .apply = roll_apply, .help = roll_help },
    { 0 } };
