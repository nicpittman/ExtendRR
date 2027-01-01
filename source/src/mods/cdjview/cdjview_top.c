/* cdjview_top.c -- ExtendRR: both decks above the FX page, the sample pad with CATCH, and the Groovebox.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * While the FX page is open WITH DECKS (../beatx/fx_deck.c), or one of the others (../../ui/dock.h), it has the screen from row 290 on. Above it this puts both decks, the same in
 * every layout of CDJ View and in VJ View: title, time, tempo, key, phase meter and both waveforms, one against the other (CDJV_TOP). So one
 * can mix while it is open. It is a picture of its own: the one that was there rests as it is, and comes back whole when the page closes.
 * The memory (1 MB) is there only for so long. Without it, and while deck 3 is on and CDJ View shows three decks, the page lies over the
 * picture that is there.
 */
#include "../../core/xrr.h"
#include "cdjview.h"
#include "cdjview_top.h"
#include "cdjview_zoom.h"
#include "../beatx/beatx.h"
#include "../../ask/busy.h"
#include "../../ask/dc_sign.h"

XRR_MAY_LACK(xrr_fxpage_decks);        /* ../beatx/fx_play.c: 1 = the page is up, and wants the decks above it */
XRR_MAY_LACK(xrr_samples_pads);       /* ../samples: its line of names goes along above the page (smp_sign.c) */
XRR_MAY_LACK(xrr_samples_docks);       /* ../samples/smp_panel.c: its panel is up */
XRR_MAY_LACK(xrr_groove_docks);        /* ../groove/gro_show.c: the Groovebox's is */
XRR_MAY_LACK(xrr_stems_docks);         /* ../stems/stempage.c: the STEMS page is */
XRR_MAY_LACK(xrr_deckc_sign);          /* ../deckc: not 0 = deck 3 is on */
static struct cdjv_canvas *g_t;
static int wanted(void) { return (xrr_fxpage_decks && xrr_fxpage_decks()) || (xrr_samples_docks && xrr_samples_docks()) || (xrr_groove_docks && xrr_groove_docks()) || (xrr_stems_docks && xrr_stems_docks()); }

struct cdjv_canvas *cdjv_top(int can, int three)
{
    static int none;
    if (!can || (three && xrr_deckc_sign && xrr_deckc_sign()) || !wanted()) { none = 0; return NULL; }
    if (!g_t && !none && !(g_t = calloc(1, sizeof *g_t))) { none = 1; xrr_log("CDJVIEW_TOP no memory: the panel without the decks above it"); }
    return g_t;
}
int cdjv_top_extra(void) { return xrr_samples_pads && !(xrr_samples_docks && xrr_samples_docks()) && (xrr_samples_pads(0) || xrr_samples_pads(1)) ? CDJV_X_LESS : 0; }
void cdjv_top_free(void) { free(g_t); g_t = NULL; }
void cdjv_top_lost(void) { g_t = NULL; }                 /* it fell: that memory may be damaged */
/* Its waveforms go over the whole width. From half of that twice as much shows, so the beats stay as far apart as they were */
int cdjv_top_zoom(int layout, int step) { return (layout == CDJV_DOUBLE || layout == CDJV_VERTICAL) && step < ZOOM_64 ? step + 1 : step; }
