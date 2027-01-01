/* mixer_live.c -- ExtendRR: the rows EQ style and Beat FX channel, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "mixer.h"

static int eq_now(int l)
{
    int a = 0, b = 0;
    (void)l;
    if (xrr_mixer_info(&a, &b) < 0 || a < 0) return -2;
    for (int p[EQP_N], n = xrr_mixer_eq_styles(p), k = 0; k < n && a != 2 && a != 3; k++) if (xrr_mixer_eq(0) == p[k] && xrr_mixer_eq(1) == p[k]) return k;
    return -1;                                   /* two styles, one that only ExtendRR.txt has, or only half of DJM600 is switched */
}
static int eq_choices(int l) { (void)l; int p[EQP_N]; return xrr_mixer_eq_styles(p); }
static void eq_text(int l, int k, int now, char *out, size_t n)
{
    int p[EQP_N];
    (void)l; (void)now;
    if (k < 0 && xrr_mixer_eq(0) != xrr_mixer_eq(1)) snprintf(out, n, "%s / %s", xrr_eq_word(xrr_mixer_eq(0)), xrr_eq_word(xrr_mixer_eq(1)));
    else if (k < 0) snprintf(out, n, "%s", xrr_mixer_eq_name());
    else snprintf(out, n, "%s", k >= xrr_mixer_eq_styles(p) ? "STOCK" : xrr_eq_word(p[k]));
}
static int eq_apply(int l, int k)
{
    int p[EQP_N], n = xrr_mixer_eq_styles(p), rc = k >= 0 && k < n ? 0 : -1;
    if (!rc && eq_now(l) != k) rc = xrr_mixer_set_eq(p[k]);
    return rc;
}
static const char *eq_help(int l)                /* the two reasons why nothing is heard of it */
{
    int iso = 0, mid = xrr_mixer_eq_centred(&iso);
    if (iso && eq_now(l) != 0 && xrr_mixer_eq(0) != EQP_DJM600) return "No effect now: EQ curve is on ISOLATOR. This style is for EQUALIZER";
    return mid ? "All styles sound the same with the knobs in the centre. PUSH: a large curve and the styles" : NULL;
}

static int ch_now(int l) { (void)l; int a = 0, b = 0; return xrr_mixer_info(&a, &b) < 0 || b < 0 ? -2 : b; }
static void ch_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", xrr_mixer_fx_name(k)); }
static int ch_apply(int l, int k) { (void)l; return xrr_mixer_set_fx(k); }

/* The player's own EQ curve: only what comes with it is here, the rest of that row is the menu's (playerset.c).
 * SUB works on the player's EQUALIZER, not on its ISOLATOR.
 * Taking one leaves that setting alone, for it stays after power off: the row says that it has no effect */
static int curve_apply(int l, int k)
{
    int rc = playerset_apply(PS_EQCURVE, k);
    (void)l;
    if (!rc && k == 1 && eq_now(LV_EQ) != -2 && xrr_mixer_eq(0) != EQP_STOCK && xrr_mixer_eq(0) != EQP_DJM600) xrr_mixer_set_eq(EQP_STOCK);      /* the ISOLATOR has the player's sound, or +12 DB */
    return rc;
}

const live_row xrr_live_mixer[] = {
    { .l = LV_EQ, .now = eq_now, .choices = eq_choices, .text = eq_text, .apply = eq_apply, .help = eq_help },
    { .l = LV_FXCH, .now = ch_now, .n = 3, .text = ch_text, .apply = ch_apply },
    { .l = LV_PLAYER + PS_EQCURVE, .apply = curve_apply },
    { 0 } };
