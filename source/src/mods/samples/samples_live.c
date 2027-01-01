/* samples_live.c -- ExtendRR: the row Sample pad, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "samples.h"

static int smp_now(int l) { char t[12]; int r = xrr_samples_row(t, sizeof t); (void)l; return r == SMP_ROW_REFUSED ? -2 : r != SMP_ROW_OFF; }
static void smp_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)k; (void)now; xrr_samples_row(out, n); }
static const char *smp_help(int l) { (void)l; return xrr_samples_help(); }

const live_row xrr_live_samples[] = { { .l = LV_SAMPLES, .now = smp_now, .n = 2, .text = smp_text, .help = smp_help }, { 0 } };
