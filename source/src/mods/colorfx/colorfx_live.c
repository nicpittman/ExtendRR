/* colorfx_live.c -- ExtendRR: the row Color FX and the four of MY BANK, what the menu needs to know of it (ask/live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/live.h"
#include "colorfx.h"

static int cfx_there(void) { int b, n = 0, on; return xrr_cfx_info(&b, &n, &on) == 0 && n; }
static int cfx_now(int l) { (void)l; int a = 0, b = 0, c = 0; return xrr_cfx_info(&a, &b, &c) < 0 ? -2 : c ? (b ? a : 0) + 1 : 0; }
static int cfx_choices(int l) { (void)l; int bank, banks = 0, on; xrr_cfx_info(&bank, &banks, &on); return banks ? 6 : 2; }
static void cfx_text(int l, int k, int now, char *out, size_t n)
{
    (void)now;
    if (!k) snprintf(out, n, "STOCK"); else if (cfx_choices(l) == 2) snprintf(out, n, "ON"); else if (k > XRR_CFX_MINE) snprintf(out, n, "MY BANK"); else snprintf(out, n, "BANK %d", k);
}
static int cfx_apply(int l, int k) { return !k ? xrr_cfx_set_on(0) : xrr_cfx_set_on(1) ? -1 : cfx_choices(l) == 2 ? 0 : xrr_cfx_set_bank(k - 1); }
static int cfx_has(int k, struct menu_bank *o)
{
    static const char *const OWN[XRR_CFX_BUTTONS] = { "DUB ECHO", "PITCH", "NOISE", "FILTER" };
    const char *fx[XRR_CFX_BUTTONS] = { NULL };
    if (cfx_choices(LV_CFX) == 2 || (k && xrr_cfx_bank_fx(k - 1, fx))) return 0;
    for (o->n = 0; o->n < XRR_CFX_BUTTONS; o->n++) {
        const int i = o->n;
        o->at[i].ours = fx[i] != NULL;
        snprintf(o->at[i].key, sizeof o->at[i].key, "%s", xrr_cfx_button(i)); snprintf(o->at[i].fx, sizeof o->at[i].fx, "%s", fx[i] ? fx[i] : OWN[i]);
    }
    return o->n;
}

static int mine_now(int l) { return cfx_there() ? xrr_cfx_mine(l - LV_MINE) : -2; }
static int mine_choices(int l) { (void)l; return xrr_cfx_choices(); }
static void mine_text(int l, int k, int now, char *out, size_t n) { if (now) k = xrr_cfx_mine(l - LV_MINE); snprintf(out, n, "%s", k > 0 ? xrr_cfx_choice(k, 1) : "STOCK"); }
static int mine_apply(int l, int k) { return xrr_cfx_mine_set(l - LV_MINE, k); }

const live_row xrr_live_colorfx[] = {
    { .l = LV_CFX, .now = cfx_now, .choices = cfx_choices, .text = cfx_text, .apply = cfx_apply, .bank = cfx_has },
    { .l = LV_MINE, .last = LV_MINE_END, .now = mine_now, .choices = mine_choices, .text = mine_text, .apply = mine_apply, .asks = 1 },
    { 0 } };
