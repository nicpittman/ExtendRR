/* gro_show.c -- ExtendRR: the groovebox on the screen: what, when and where. The drawing is gro_draw.c. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The panel is a mod's box (menu.h), and the knob is ours. In CDJ View with STACKED both decks stay as they are and it lies over the waveforms of the
 * one that does not play, where INFO lies too (../cdjview/cdjview_info.c); while both play, over the one with more of its song left. Its title and time
 * stay in sight. It goes to the other deck once it lies over the only one that plays, and only while no hand is on it. Everywhere else a deck has no
 * place of that form: there it is under both decks in little (../cdjview/cdjview_top.c), as the FX page and the sample pad. The line is a note: it is only
 * read, and the knob is free. The menu, the player's own messages, a game and the demo go first, and it is back after them. Drawn here
 * by the groove's own thread on cpu1 into the one of two pictures nobody looks at; the menu's thread only copies.
 */
#include <pthread.h>
#include "../../platform/stockui.h"
#include "../../ui/dock.h"
#include "../../ask/view.h"
#include "../../ask/menu.h"
#include "gro_mod.h"
#include "groove.h"

static uint16_t g_shown[DOCK_W * DOCK_H], g_px[2][DOCK_W * DOCK_H];
static int g_front; static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
static void r_copy(void) { pthread_mutex_lock(&g_m); memcpy(g_shown, g_px[g_front], sizeof g_shown); pthread_mutex_unlock(&g_m); }
_Static_assert(GRO_W == DOCK_W, "the line is as wide as the panel");
static const rrp_view BOX = { DOCK_W, DOCK_H, DOCK_X, DOCK_Y, 255, g_shown, r_copy, "groovebox", 1 },
    OVER[2] = { { DOCK_W, GRO_OVER1_H, DOCK_X, GRO_OVER1_Y, 255, g_shown, r_copy, "groovebox", 1 }, { DOCK_W, GRO_OVER2_H, DOCK_X, GRO_OVER2_Y, 255, g_shown, r_copy, "groovebox", 1 } };
_Static_assert(GRO_OVER1_H <= DOCK_H && GRO_OVER2_H <= DOCK_H, "one memory for all three");
static int is_box(const rrp_view *v) { return v == &BOX || v == &OVER[0] || v == &OVER[1]; }
static const rrp_view FOOT = { GRO_W, GRO_LH, DOCK_X, 480 - GRO_LH, 255, g_shown, r_copy, "groovebox line", 1 }, HIGH = { GRO_W, GRO_LH, DOCK_X, 0, 255, g_shown, r_copy, "groovebox line", 1 };
static const rrp_view *g_was;

#define GO_MS   2000                       /* the other deck plays alone for that long */
#define HAND_MS 3000                       /* and nobody has touched it for that long */
static int g_side = -1;                    /* the deck it lies over */
static int panel_is(void) { return xrr_box_is(&BOX) || xrr_box_is(&OVER[0]) || xrr_box_is(&OVER[1]); }
int gro_panel_mine(void) { return xrr_box_up() && panel_is(); }
static int stacked(void) { int mode = 0; return xrr_cdjview_info(&mode) >= 0 && mode == 4 && xrr_cdjview_shows_any(); }      /* cdjview.c: STACKED */
/* for CDJ View and VJ View: both decks go above it. The song list, or another mod's box: they do not */
int xrr_groove_docks(void) { return !stacked() && GRO_GET(gro_dj.runs) && GRO_GET(gro_dj.panel) && !xrr_page_open() && (!xrr_box_up() || panel_is()); }
/* STACKED: the deck to lie over. Fresh: it opens */
static int side(int fresh, long now)
{
    static unsigned turn; static long hand, alone; int plays[2], to = xrr_cdjview_aside(plays); unsigned t = GRO_GET(gro_dj.turn);
    if (t != turn || GRO_GET(gro_dj.held)) { turn = t; hand = now; }
    if (fresh || g_side < 0) { alone = 0; return to > 0; }
    if (!plays[g_side] || plays[!g_side]) { alone = 0; return g_side; }      /* it lies over one that stands, or both play: it stays */
    if (!alone) alone = now;
    if (now - alone < GO_MS || now - hand < HAND_MS) return g_side;
    alone = 0; xrr_log("GROOVE panel: deck %d plays alone, it goes over deck %d", g_side + 1, !g_side + 1);
    return !g_side;
}
static const rrp_view *place(const struct gro_face *f, long now)
{
    int mode = 0;
    if ((!f->dj.runs && !f->said) || xrr_page_open() || rrp_stock_message() > 0 || (xrr_cdjview_lent && xrr_cdjview_lent())) return NULL;
    if (f->dj.runs && f->dj.panel) {              /* a word of ours stands in the panel: without it the knob would be the player's */
        if (!xrr_box_up() || panel_is()) {
            if (!stacked()) { g_side = -1; return &BOX; }
            g_side = side(!is_box(g_was), now); return &OVER[g_side];
        }
        if (!f->said) return NULL;                /* another mod's box stays */
    }
    return xrr_cdjview_shows_any() && xrr_cdjview_info(&mode) >= 0 && mode == 3 ? &HIGH : &FOOT;       /* VJ View has its own words below */
}
static void tell(const rrp_view *v, int changed) { if (is_box(v)) xrr_box(v, changed); else xrr_note(v, changed); }
void gro_show_off(void)
{
    if (is_box(g_was)) { if (xrr_box_is(g_was)) xrr_box(NULL, 0); } else if (g_was && xrr_note_mine(g_was)) xrr_note(NULL, 0);
    g_was = NULL;
}
void gro_show(const struct gro_face *f, long now)
{
    static struct gro_face last; static long drawn; const rrp_view *to = place(f, now);
    if (to != g_was && !(is_box(to) && is_box(g_was))) gro_show_off();             /* from one place to another it goes at once */
    if (!to) return;
    int changed = to != g_was || (memcmp(f, &last, sizeof last) && now - drawn >= 50);
    if (changed) {
        uint16_t *px = g_px[!g_front];
        if (is_box(to)) gro_draw_panel(px, f, (int)to->h); else gro_draw_line(px, f);
        if (pthread_mutex_trylock(&g_m)) changed = 0;                /* it is just being copied: with the next look */
        else { g_front = !g_front; pthread_mutex_unlock(&g_m); last = *f; drawn = now; }
    }
    if (changed || to == g_was) { tell(to, changed); g_was = to; }
}
