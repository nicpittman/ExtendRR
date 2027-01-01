/* smp_panel.c -- ExtendRR: the sampler on the screen: the eight sounds in the order of the pads, over the view.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It is the sign of smp_sign.c, large: there as long as the pads of a deck are samples, so who sees it knows what a pad does, and gone
 * with them. In the form of the FX page (../../ui/dock.h): whose pads they are at the left, the pages at the right, and the eight pads in one row
 * as they lie. The four of a deck whose pads are samples now stand out, the others are hollow, with the words how to get them. On each pad: the
 * number, how long it is, the name and how it plays. Green: it sounds. An amber frame: it waits for the beat.
 *
 * Small or large: TRACK MARK (platform/panel.h, as all our panels) or BACK makes it the thin line, TRACK MARK brings it back. The sounds go
 * on, and the pads stay samples. It stays as it was left until power off. While another box of ours, the menu or the song list is there it
 * is the thin line at that one's edge, by itself (xrr_samples_show), and in the stock song list as well. The knob is never its own, and it
 * never closes by time.
 *
 * Two pages, SAMPLES and CATCH, by name at the top right as the banks of the FX page (beatx/fx_deck.c), the open one underlined. The
 * button that opens the pads, held once more on a side that is open, goes to the other one (samples.c). A green mark beside a name: that page is not there, and something of it sounds.
 * With catch = off there is one page and none of this.
 *
 * Where: under both decks in little (cdjview/cdjview_top.c), as the FX page and the Groovebox.
 * Threads: the menu's thread draws; hide, show and up from any thread.
 */
#include "../../core/xrr.h"
#include "../../platform/panel.h"
#include "../../platform/stockui.h"
#include "../../ui/dock.h"
#include "../../ask/view.h"
#include "../../ui/say.h"
#include "smp_int.h"
#include "samples.h"
#include "catch.h"

XRR_MAY_LACK(xrr_panel_add);
XRR_MAY_LACK(xrr_panel_from);
XRR_MAY_LACK(xrr_panel_hint);
XRR_MAY_LACK(xrr_cdjview_quick_back);       /* CDJ View's line of settings is open, or this BACK closed it */

#define SAY_MS 4000
#define TILE_H 104
#define HINT_Y (DOCK_TILE_Y + TILE_H + 9)  /* under the four of each deck: the keys for them */
static uint16_t g_px[DOCK_W * DOCK_H];
static int g_small;                       /* the thin line is enough: until power off */
static long g_hid;                        /* since when */
static long g_backed = -1000;             /* when BACK did it: the views may be asked before or after us */
static void draw(void);
static const rrp_view BOX = { DOCK_W, DOCK_H, DOCK_X, DOCK_Y, 255, g_px, draw, "sampler", 1 };

/* ---- on the screen or not ---- */
static int pads(void) { return xrr_samples_pads(0) | xrr_samples_pads(1) << 1; }
static int room(void) { return xrr_cdjview_shows_any() || (rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere()); }      /* over the decks, never over the stock song list */
int smp_panel_wanted(void) { return pads() && !__atomic_load_n(&g_small, __ATOMIC_RELAXED) && room(); }
static int up(void) { return !pads() ? -1 : smp_panel_wanted() && !xrr_box_up(); }
int xrr_samples_docks(void) { return up() == 1 && !xrr_page_open(); }      /* for CDJ View and VJ View: both decks go above it */
static void hide(void) { __atomic_store_n(&g_hid, xrr_now_ms(), __ATOMIC_RELAXED); __atomic_store_n(&g_small, 1, __ATOMIC_RELEASE); }
static void show(void) { __atomic_store_n(&g_small, 0, __ATOMIC_RELAXED); }      /* never the pads themselves: that is HOT CUE, held */
static const struct xrr_panel PANEL = { "Sampler", up, hide, show };
void smp_panel_in(void) { if (xrr_panel_add && xrr_panel_add(&PANEL)) xrr_log("SAMPLES no place among the panels: BACK makes it small"); }
void smp_panel_opens(int d) { if (xrr_panel_from && !pads()) xrr_panel_from(d); }      /* the other deck has it already: it stays where it is */
/* for the thin line, just after it became one: how to get the panel back. NULL = it shows the sounds */
const char *smp_panel_says(void)
{
    return xrr_panel_hint && __atomic_load_n(&g_small, __ATOMIC_ACQUIRE) && xrr_now_ms() - __atomic_load_n(&g_hid, __ATOMIC_RELAXED) < SAY_MS ? xrr_panel_hint(0) : NULL;
}
/* BACK alone, key thread: 1 = it was for the panel, which is the thin line now */
static int ours(void) { return up() == 1 && !xrr_page_open() && !xrr_knob_taken() && !(xrr_cdjview_quick_back && xrr_cdjview_quick_back()); }      /* one step: what lies over it, or came after it, goes first */
int xrr_samples_back(void) { return ours() || xrr_now_ms() - __atomic_load_n(&g_backed, __ATOMIC_RELAXED) < 50; }      /* for CDJ View: it keeps its own words about BACK to itself */
int smp_panel_back(void)
{
    if (!ours()) return 0;
    __atomic_store_n(&g_backed, xrr_now_ms(), __ATOMIC_RELAXED); hide(); xrr_log("SAMPLES panel hidden with BACK, the pads stay samples");
    return 1;
}

/* ---- the two pages ---- */
static int two(void) { return ctc_on && ctc_on(); }
static int catching(void) { return two() && ctc_page(); }
int smp_marks(void) { return !two() ? 0 : ctc_page() ? (smp_sounding() & 255) != 0 : (ctc_sounding(0) | ctc_sounding(1)) != 0 ? 2 : 0; }

/* ---- drawing ---- */
/* the name, as large as its words have room for */
static void name(const ui_surface *s, int x, int y, const char *t, uint16_t c, uint16_t bg)
{
    int w = DOCK_TILE - 14, big = dock_words(NULL, 0, 0, w, 0, 2, &UI_M, t, 0, 0) <= 2;
    dock_words(s, x, y, w, big ? 22 : 18, big ? 2 : 3, big ? &UI_M : &UI_B, t, c, bg);
}
static void field(const ui_surface *s, int p, int mine)
{
    int x = dock_tile(p), y = DOCK_TILE_Y;
    if (ctc_field && ctc_field(s, x, y, DOCK_TILE, TILE_H, p, mine)) return;
    unsigned now = smp_sounding(); int st = smp_st(p), good = st == SMP_GOOD, on = good && now >> p & 1, waits = good && (now & SMP_WAITS(p)); char no[2] = { (char)('1' + p), 0 }, how[24];
    uint16_t bg = on ? UI_GREEN : mine && good ? DOCK_REST : UI_BLACK, text = on ? UI_BLACK : !good ? UI_DIM : mine ? UI_WHITE : UI_GREY, low = on ? UI_BLACK : mine && good ? UI_GREY : UI_DIM;
    dock_pad(s, x, y, TILE_H, bg, waits ? UI_AMBER : 0);
    ui_text(s, x + 8, y + 8, &UI_B, no, low, bg);
    name(s, x + 8, y + 32, good || st == SMP_BAD ? smp_pad[p].name : st == SMP_NAMED ? "reading" : "empty", text, bg);
    if (st == SMP_BAD) { dock_words(s, x + 8, y + TILE_H - 31, DOCK_TILE - 14, 14, 2, &UI_S, smp_pad[p].why, UI_DIM, bg); return; }
    if (!good) return;
    if (waits) { ui_text(s, x + 8, y + TILE_H - 18, &UI_B, "WAITS", UI_AMBER, bg); return; }
    ui_text(s, x + 8, y + TILE_H - 18, &UI_S, SMP_MODE_NAME[smp_mode(p)], low, bg);
    snprintf(how, sizeof how, "%u.%u s", (unsigned)((smp_pad[p].ms + 50) / 1000), (unsigned)((smp_pad[p].ms + 50) % 1000 / 100));
    ui_text_right(s, x + DOCK_TILE - 8, y + 8, &UI_S, how, low, bg);
}
static int hint(const ui_surface *s, int x, int end, const char *t, uint16_t c) { return x + ui_text_w(&UI_S, t) > end ? x : ui_text(s, x, HINT_Y, &UI_S, t, c, UI_BLACK) + 18; }      /* whole, or not at all */
static void ways(const ui_surface *s, int d)              /* what the button does for this deck's four */
{
    int x = dock_side(d) + 2, end = dock_side(d) + DOCK_SIDE; char key[16], t[48];
    ui_caps(key, sizeof key, SMP_KEY_NAME[smp_key()]);
    if (!xrr_samples_pads(d)) { snprintf(t, sizeof t, "HOLD %s: %s", key, catching() ? "catch" : "samples"); hint(s, x, end, t, UI_WHITE); return; }
    if (smp_no_beat(d)) x = hint(s, x, end, "NO BEAT GRID: STARTS AT ONCE", UI_WHITE);
    snprintf(t, sizeof t, "%s: close", key); x = hint(s, x, end, t, UI_GREY);
    if (two()) { snprintf(t, sizeof t, "HOLD %s: %s", key, catching() ? "SAMPLES" : "CATCH"); hint(s, x, end, t, UI_GREY); }
}
static void head(const ui_surface *s)
{
    int x = DOCK_EDGE, right = DOCK_W - DOCK_EDGE, m = smp_marks(); char t[40]; const char *what = catching() ? "CATCH" : "SAMPLES";
    if (two()) { right = dock_page(s, right, "CATCH", catching(), m >> 1 & 1); dock_page(s, right, "SAMPLES", !catching(), m & 1); }
    if (pads() == 3) { snprintf(t, sizeof t, "PADS = %s", what); dock_chip(s, x, t, 1, UI_BLACK, DOCK_LIGHT); return; }
    for (int d = 0; d < 2; d++) { int mine = xrr_samples_pads(d); snprintf(t, sizeof t, mine ? "DECK %d PADS: %s" : "DECK %d PADS", d + 1, what); x = dock_chip(s, x, t, mine, UI_BLACK, DOCK_LIGHT); }
}
static void foot(const ui_surface *s)
{
    char say[12] = "", t[64]; int y = DOCK_FOOT + 5; const char *loop = ctc_foot ? ctc_foot(1) : NULL;
    if (xrr_panel_hint) snprintf(t, sizeof t, "BACK or %s", xrr_panel_hint(1)); else snprintf(t, sizeof t, "BACK: back");
    ui_text_right(s, DOCK_W - DOCK_EDGE, y, &UI_S, t, UI_GREY, UI_BLACK);
    if (xrr_said(say, sizeof say) >= 0) ui_text(s, DOCK_EDGE, y, &UI_B, say, UI_WHITE, UI_BLACK);      /* what the small readouts would say: they do not get the plane */
    else ui_text(s, DOCK_EDGE, y, &UI_S, loop ? loop : "SHIFT + pad: stop", UI_WHITE, UI_BLACK);
}
static void draw(void)
{
    const ui_surface s = { g_px, DOCK_W, DOCK_H };
    dock_clear(&s); head(&s);
    for (int p = 0; p < SMP_PADS; p++) field(&s, p, xrr_samples_pads(p / 4));
    ways(&s, 0); ways(&s, 1); foot(&s);
}

/* ---- for smp_sign.c, menu thread ---- */
const rrp_view *smp_panel_view(void) { return &BOX; }
int smp_panel_is(const rrp_view *v) { return v == &BOX; }
