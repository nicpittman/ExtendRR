/* rrfx_live.c -- ExtendRR: the rows Beat FX and Beat FX bank, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "rrfx.h"

static int fx_now(int l) { (void)l; int a = 0, b = 0; return xrr_rrfx_info(&a, &b) < 0 ? -2 : b ? a : 0; }
static void fx_text(int l, int k, int now, char *out, size_t n) { (void)l; (void)now; snprintf(out, n, "%s", k ? xrr_rrfx_name(k) : "STOCK"); }
static int fx_apply(int l, int k) { (void)l; return !k ? xrr_rrfx_set_on(0) : xrr_rrfx_set_on(1) ? -1 : xrr_rrfx_set_type(k); }

static int bank_now(int l) { (void)l; int a = 0, b = 0; return xrr_rrfx_info(&a, &b) < 0 ? -2 : b ? xrr_rrfx_bank() : 0; }      /* the eight are at STOCK: so is the switch */
static void bank_text(int l, int k, int now, char *out, size_t n)
{
    (void)l; (void)now;
    if (!k) snprintf(out, n, "STOCK"); else if (k == XRR_RRFX_MINE) snprintf(out, n, "MY BANK"); else snprintf(out, n, "BANK %d", k + 1);
}
static int bank_apply(int l, int k) { (void)l; return xrr_rrfx_set_bank(k); }
static int bank_has(int k, struct menu_bank *o)
{
    for (o->n = 0; o->n < 3; o->n++) {
        const int i = o->n, t = xrr_rrfx_place(k, i);
        o->at[i].ours = t != xrr_rrfx_place(0, i);
        snprintf(o->at[i].key, sizeof o->at[i].key, "%s", xrr_rrfx_where(i)); snprintf(o->at[i].fx, sizeof o->at[i].fx, "%s", xrr_rrfx_name(t));
    }
    return o->n;
}

const live_row xrr_live_rrfx[] = {
    { .l = LV_FX, .now = fx_now, .n = 9, .text = fx_text, .apply = fx_apply },
    { .l = LV_FXBANK, .now = bank_now, .n = XRR_RRFX_BANKS, .text = bank_text, .apply = bank_apply, .bank = bank_has },
    { 0 } };
