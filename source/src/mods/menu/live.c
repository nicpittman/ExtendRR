/* live.c -- ExtendRR: rows of the MODS menu that ask a module, not ExtendRR.txt (see live.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One row for one thing: Beat FX is STOCK or an effect, Color FX is OFF or a bank. The first choice is the player's own.
 * What a row says and does is in the folder of its feature, <feature>_live.c. Here is the way to it, and the rows that are the menu's own.
 */
#include "../../core/xrr.h"
#include "../../platform/stockkey.h"
#include "../../ask/busy.h"
#include "../../ask/look.h"
#include "../../ask/live.h"
#include "../../ask/playerset.h"
#include "../../ask/savelog.h"

XRR_MAY_LACK(xrr_live_param);
XRR_MAY_LACK(xrr_live_riser);
XRR_MAY_LACK(xrr_live_wave);
XRR_MAY_LACK(xrr_live_rrfx);
XRR_MAY_LACK(xrr_live_colorfx);
XRR_MAY_LACK(xrr_live_browse);
XRR_MAY_LACK(xrr_live_beatx);
XRR_MAY_LACK(xrr_live_keys);
XRR_MAY_LACK(xrr_live_slip);
XRR_MAY_LACK(xrr_live_mixer);
XRR_MAY_LACK(xrr_live_lizard);
XRR_MAY_LACK(xrr_live_radio);
XRR_MAY_LACK(xrr_live_jog);
XRR_MAY_LACK(xrr_live_clip);
XRR_MAY_LACK(xrr_live_autoplay);
XRR_MAY_LACK(xrr_live_arcade);
XRR_MAY_LACK(xrr_live_samples);
XRR_MAY_LACK(xrr_live_deckc);

static const live_row *in(const live_row *r, int l) { for (; r && r->l; r++) if (l == r->l || (l > r->l && l <= r->last)) return r; return NULL; }
static const live_row *row_of(int l)             /* NULL: one of the menu's own, or its feature is not in this build */
{
    const live_row *r;
    return (r = in(xrr_live_param, l)) ? r : (r = in(xrr_live_riser, l)) ? r : (r = in(xrr_live_wave, l)) ? r : (r = in(xrr_live_rrfx, l)) ? r
         : (r = in(xrr_live_colorfx, l)) ? r : (r = in(xrr_live_browse, l)) ? r : (r = in(xrr_live_beatx, l)) ? r : (r = in(xrr_live_keys, l)) ? r
         : (r = in(xrr_live_slip, l)) ? r : (r = in(xrr_live_mixer, l)) ? r : (r = in(xrr_live_lizard, l)) ? r : (r = in(xrr_live_radio, l)) ? r
         : (r = in(xrr_live_jog, l)) ? r : (r = in(xrr_live_clip, l)) ? r : (r = in(xrr_live_autoplay, l)) ? r : (r = in(xrr_live_arcade, l)) ? r
         : (r = in(xrr_live_samples, l)) ? r : (r = in(xrr_live_deckc, l)) ? r : NULL;
}

XRR_MAY_LACK(xrr_clip_count);
int live_clips(void) { return xrr_clip_count ? xrr_clip_count() : 0; }

#define IS_VISIT(l) ((l) >= LV_VISIT && (l) <= LV_VISIT_END)
#define IS_PLAYER(l) ((l) >= LV_PLAYER && (l) < LV_PLAYER + PS_N)
int live_now(int l)
{
    const live_row *r = row_of(l);
    if (r && r->now) return r->now(l);
    if (IS_VISIT(l)) return rrp_stock_can_open(l - LV_VISIT) < 0 ? -2 : 0;
    if (IS_PLAYER(l)) return playerset_now(l - LV_PLAYER);
    return l == LV_ALL ? xrr_mods_on() : l == LV_SAVE ? 0 : -2;
}

int live_choices(int l)
{
    const live_row *r = row_of(l);
    if (r && r->choices) return r->choices(l);
    if (r && r->n) return r->n;
    if (IS_PLAYER(l)) return playerset_choices(l - LV_PLAYER);
    return IS_VISIT(l) || l == LV_SAVE ? 1 : l == LV_CLIP ? 0 : 2;
}

void live_text(int l, int k, char *out, size_t n)
{
    const live_row *r = row_of(l);
    int now = k < 0;
    if (r && r->asks) { r->text(l, k, now, out, n); return; }
    if (IS_VISIT(l)) { snprintf(out, n, "GO THERE"); return; }
    if (now) k = live_now(l);
    out[0] = 0;
    if (k == -2) return;
    if (r && r->text) r->text(l, k, now, out, n);
    else if (IS_PLAYER(l)) snprintf(out, n, "%s", k < 0 ? "?" : playerset_text(l - LV_PLAYER, k));
    else if (l == LV_SAVE) snprintf(out, n, "%s", savelog_text());
    else if (l == LV_ALL) snprintf(out, n, k > 0 ? "ON" : "OFF");
}

int live_bank(int l, int k, struct menu_bank *o)
{
    const live_row *r = row_of(l);
    memset(o, 0, sizeof *o);
    if (!r || !r->bank) return 0;
    if (k < 0) k = live_now(l);
    if (k < 0 || !r->bank(k, o)) return 0;
    for (int i = 0; i < o->n; i++) for (char *c = o->at[i].fx; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
    return o->n;
}

const char *live_help(int l)
{
    const live_row *r = row_of(l);
    if (r && r->help) return r->help(l);
    if (l == LV_VISIT + RRP_OPEN_GRID && !rrp_stock_can_open(RRP_OPEN_GRID)) return "Not available now. Load a song with a beat grid and open this menu from the decks' screen";
    return NULL;
}

/* one of two settings has the knob: first the one that is to have it, then the other goes off, so it is nobody's for no moment */
int live_knob_use(int k, const char *first, const char *second)
{
    int r = 0;
    if (k == 2) return xrr_cfg_set(second, "on");
    r |= xrr_cfg_set(first, k ? "on" : "off");
    r |= xrr_cfg_set(second, "off");
    return r;
}
int live_apply(int l, int k)
{
    const live_row *r = row_of(l);
    if (r && r->apply) return r->apply(l, k);
    if (IS_PLAYER(l)) return playerset_apply(l - LV_PLAYER, k);
    return l == LV_ALL ? xrr_cfg_set("mods", k ? "on" : "off") : l == LV_SAVE ? savelog_start() : -1;      /* the screenshot is menu.c's: it has to close the menu first */
}
