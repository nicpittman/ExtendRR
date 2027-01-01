/* menu_says.c -- ExtendRR: what other modules have on the screen through the menu (menu.h): a box, a line, a readout; and the stems badge.
 * Asked for from any thread, shown on the menu thread, which alone owns the plane. The menu, the song list and the splash go first.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../ask/menu.h"
#include "one_place.h"
#include "../browse/browse.h"
#include "../cdjview/cdjview.h"
#include "../cdjview/cdjview_info.h"
#include "../tips/tips.h"
#include "../samples/samples.h"
#include "bothshift.h"
#include "../../ask/tree.h"
#include "../../ask/view.h"
#include "../splash/splash.h"
#include "menu_in.h"

XRR_MAY_LACK(cdjv_info_up);       /* absent when CDJ View is left out */
XRR_MAY_LACK(xrr_brw_page);       /* the list's actual INFO or tag page */
XRR_MAY_LACK(xrr_tips_line);
XRR_MAY_LACK(xrr_tips_answers);
XRR_MAY_LACK(xrr_samples_sign);
XRR_MAY_LACK(xrr_cdjview_quick_open);

/* ------------------- d30 step 10 (d): stems badge, stock browser ---------- *
 * While the stock browser shows a list and the row under its
 * cursor is a track with a stems bank on the stick (xrr_brw_stock_stems), a small teal box
 * with the four-bar glyph and "STEMS" in the top-right corner of the browser's title bar
 * (box 692..795 x 4..31; the stock rows start at y 36; the corner's own
 * contents *unconfirmed*: check on a screenshot). Checked every 100 ms; lowest priority on
 * the plane: the menu, the MODS browser, the splash and the Beat FX time readout go first.
 * Menu thread only (fb1 has one owner). */
#define BD_X  692
#define BD_Y  4
static int g_bd_shown, g_bd_failed;
static unsigned g_bd_shows;
static long g_bd_last, g_bd_since;
static uint16_t g_bdpx[BD_W * BD_H];
static void bd_draw(void) { mn_look->badge(g_bdpx); }
void mn_bd_hide(const char *why)
{
    if (!g_bd_shown) return;
    rrp_fb1_hide();
    g_bd_shown = 0;
    if (g_bd_shows <= 3 || g_bd_shows % 50 == 0)        /* light: the first few, then every 50th */
        xrr_log("STEMS_BADGE shown %ld ms (%s); %u badges so far", xrr_now_ms() - g_bd_since, why, g_bd_shows);
}

/* --------------------- a mod's own box (menu.h: xrr_box) ----------- *
 * Menu thread only, but for the call itself. */
#define PN_ALIVE PLACE_ALIVE
static const rrp_view *volatile g_pn_want, *volatile g_ln_want;        /* the box; the line under it (xrr_line) */
static volatile unsigned g_pn_req;
static volatile long g_pn_at, g_ln_at, g_nt_at;
static const rrp_view *volatile g_nt_want;         /* the line under both that is only read (xrr_note) */
static const rrp_view *volatile g_pn_out; static volatile long g_pn_out_at;      /* the box that another mod's has taken the place of (one_place.h) */
static volatile int g_pn_failed;
const rrp_view *mn_pn;                      /* the one on the screen */
static const rrp_view *volatile g_pn_there;       /* the same for other threads, NULL while the menu, the splash, a readout or the SHIFT sheet has the plane */
static unsigned g_pn_seen, g_pn_shows;
void mn_pn_hide(const char *why)
{
    if (!mn_pn) return;
    rrp_fb1_hide();
    if (g_pn_shows <= 5 || g_pn_shows % 50 == 0) xrr_log("MENU_PANEL %s hidden (%s); %u boxes so far", mn_pn->name, why, g_pn_shows);
    mn_pn = NULL;
}

/* ------------------------- d28: Beat FX time readout --------------------- *
 * A small opaque box over the stock Beat FX beat number while SHIFT + LEVEL/DEPTH
 * turns (src/mods/fxtime). Where the number is: the play screen's Beat FX indicator
 * (CTRL_PLAY_MODE, a 128 x 260 panel; beat digits at 29..80,212 and the BEAT label at
 * 97,223 in it, CODE). d28 package 1 assumed the panel at the bottom of the middle column
 * (box at 344,426; on the unit: the wrong place). The window
 * record Obj_WS_BROWSER_Normal_WIN_PLAY_MODE (rect 672,0 - 800,260, CODE) puts it in the
 * top-right column. Package 2 (box 680..791 x 210..237; still a little
 * off, too far left): the screenshots (shot-5, no readout) put the stock "1/4" at
 * x 729..762, y 213..230 and the BEAT label at 770..793, y 224..230, with the panel's
 * left frame line at x 690; the old box left the "T" of BEAT showing at 792. The box now
 * covers 695..798 x 208..235: the number and the whole label, inside the frame. Only while
 * neither the menu nor the MODS browser is shown; opening either hides it first. Menu
 * thread only (fb1 has one owner). */
#define RO_X  695
#define RO_Y  208
#define RO_SHOW 1500
volatile int mn_menu_up;
static volatile int g_ro_val, g_ro_kind;
static char g_ro_txt[16];                  /* d35: a short text readout (RO_TEXT); more than 11 letters only where a view says it (cdjview_foot.c) */
static volatile int g_ro_decks;
volatile unsigned mn_ro_req;
volatile long mn_ro_at;
int mn_ro_shown, mn_ro_failed;
unsigned mn_ro_seen, mn_ro_n, mn_ro_shows;
static long g_ro_since;
static uint16_t g_ropx[RO_W * RO_H];
void xrr_say_fx_time(int value, int pct)
{
    if (!mn_menu_up) return;
    g_ro_val = value; g_ro_kind = pct ? RO_PCT : RO_MS; mn_ro_at = xrr_now_ms();
    __atomic_add_fetch(&mn_ro_req, 1, __ATOMIC_RELEASE); mn_stir();
}
static void ro_text(int decks, const char *t)
{
    if (!mn_menu_up || !t) return;
    g_ro_decks = decks;
    snprintf(g_ro_txt, sizeof g_ro_txt, "%s", t);
    g_ro_val = 0; g_ro_kind = RO_TEXT; mn_ro_at = xrr_now_ms();
    __atomic_add_fetch(&mn_ro_req, 1, __ATOMIC_RELEASE); mn_stir();
}
void xrr_say(const char *t) { ro_text(0, t); }
void xrr_say_deck(int d, const char *t) { ro_text(d ? 2 : 1, t); }
int xrr_say_ok(void) { return mn_menu_up; }
int xrr_said(char *t, size_t cap)
{
    char v[12];
    if (!mn_ro_at || mn_shown || xrr_now_ms() - mn_ro_at >= RO_SHOW) return -1;
    if (g_ro_kind == RO_TEXT) snprintf(t, cap, "%s", g_ro_txt);
    else if (g_ro_kind == RO_BRAKE) { menu_vsa_text(g_ro_val, v, sizeof v); snprintf(t, cap, "BRAKE %s", v); }
    else snprintf(t, cap, "FX TIME %d %s", g_ro_val, g_ro_kind == RO_PCT ? "%" : "ms");
    return g_ro_kind == RO_TEXT || g_ro_kind == RO_BRAKE ? g_ro_decks : 0;
}
/* d42: SHIFT + AUX vinyl brake time: the deck's number (both with both SHIFTs), then the time as the
 * Deck settings page shows it */
void xrr_say_brake(int decks, int v)
{
    if (!mn_menu_up || !(decks & 3)) return;
    g_ro_decks = decks & 3;
    g_ro_val = v; g_ro_kind = RO_BRAKE; mn_ro_at = xrr_now_ms();
    __atomic_add_fetch(&mn_ro_req, 1, __ATOMIC_RELEASE); mn_stir();
}
static void ro_draw(void)
{
    const menu_ro r = { g_ro_kind, g_ro_val, g_ro_decks, g_ro_txt };
    mn_look->readout(g_ropx, &r);
}
void mn_ro_hide(const char *why)
{
    if (!mn_ro_shown) return;
    rrp_fb1_hide();
    mn_ro_shown = 0;
    if (mn_ro_shows <= 3 || mn_ro_shows % 50 == 0)        /* light: the first few, then every 50th */
        xrr_log("FXTIME_READOUT shown %ld ms, %u updates (%s); %u readouts so far", xrr_now_ms() - g_ro_since, mn_ro_n, why, mn_ro_shows);
}
void mn_ro_tick(long now)
{
    unsigned r = __atomic_load_n(&mn_ro_req, __ATOMIC_ACQUIRE);
    if (mn_shown || splash_up() || mn_sheet) { mn_ro_seen = r; return; }   /* menu / browser / splash / what SHIFT shows own the plane */
    if (xrr_cdjview_shows && xrr_cdjview_shows(NULL)) { mn_ro_hide("CDJ View says it"); mn_ro_seen = r; return; }
    if (mn_sign_up()) { mn_ro_hide("the sample pad's sign says it"); mn_ro_seen = r; return; }
    static int line; const int was = line;
    line = xrr_cdjview_quick_open && xrr_cdjview_quick_open();
    if (line && !was) { mn_ro_hide("the settings of VJ View opened there"); mn_ro_seen = r; }
    if (!mn_ro_shown) {
        if (r != mn_ro_seen && now - mn_ro_at < RO_SHOW && !mn_ro_failed) {
            mn_bd_hide("Beat FX time readout");             /* d30 step 10 (d): the readout goes first */
            mn_pn_hide("a readout");
            rrp_view v = { RO_W, RO_H, RO_X, RO_Y, 255, g_ropx, ro_draw, "readout", 1 };
            if (rrp_fb1_show(&v) == 0) { mn_ro_shown = 1; g_ro_since = now; mn_ro_n = 1; mn_ro_shows++; }   /* no second render on the live plane; the bench file is drawn on the next present */
            else { mn_ro_failed = 1; xrr_log("FXTIME_READOUT fb1 not available -- no readout this session (the stock screen still shows the nearest beat)"); }
        }
        mn_ro_seen = r;
        return;
    }
    if (r != mn_ro_seen) { mn_ro_seen = r; mn_ro_n++; rrp_fb1_present(); }
    if (now - mn_ro_at >= RO_SHOW) mn_ro_hide("1.5 s after the last change");
}

/* For the song list's own files (browse/browser_keys.c, browser_more.c): it is on the screen and answers; a tap of the knob or BACK, once
 * it is clear that it is no hold (key thread); it wants to close for something else, and why (menu thread) */
const char *mn_brw_leave;
int  xrr_brw_keys(void) { return mn_open && mn_mode == 1 && mn_shown && xrr_now_ms() - mn_beat <= 1500; }
void xrr_brw_key(int k) { ev_push(k == 2 ? EV_CLOSE : k ? EV_BACK : EV_PUSH, k == 2 ? WHY_TOP_ROW : 0); }
int  xrr_brw_leave(const char *why) { mn_brw_leave = why; return 1; }
int mn_brw_main;
void xrr_brw_main(void) { mn_brw_main = 1; }

int xrr_page_open(void) { return mn_open || mn_shown; }
int xrr_menu_page(void)
{
    if (mn_box_up()) return 0;                                /* the player's warning is on top, not the page below it */
    if (mn_shown) return mn_shown_mode ? xrr_brw_page ? xrr_brw_page() : PL_BROWSE : mn_page == PG_INFO ? PL_INFO : PL_MENU;
    return cdjv_info_up && cdjv_info_up() ? PL_INFO : 0;   /* the view's INFO panel is above the decks */
}
int xrr_menu_list_open(void) { return mn_open && mn_mode == 1; }
int xrr_box(const rrp_view *v, int changed)
{
    if (v && (!mn_menu_up || g_pn_failed)) return 0;
    if (v && !place_box(v, g_pn_want, xrr_now_ms() - g_pn_at, &g_pn_out, &g_pn_out_at, xrr_now_ms())) return 0;
    if (v && !g_pn_want) mn_ro_at = 0;                  /* the box says more than a readout still there: that one goes now */
    int fresh = v != g_pn_want;
    g_pn_want = v; g_pn_at = xrr_now_ms(); if (fresh) mn_stir();
    if (changed) __atomic_add_fetch(&g_pn_req, 1, __ATOMIC_RELEASE);
    return v != NULL;
}
int xrr_box_up(void) { return g_pn_want != NULL && xrr_now_ms() - g_pn_at < PN_ALIVE && !mn_box_up(); }
int xrr_box_is(const rrp_view *v) { return g_pn_want == v; }
/* On the key thread only: it is what puts events into the queue */
void xrr_menu_open_at(int page, int row)
{
    if (mn_open || mn_box_up() || xrr_now_ms() - mn_beat > 1500) return;
    mn_ask_row = row; __atomic_store_n(&mn_ask_page, page, __ATOMIC_RELEASE);
    mn_mode = 0; mn_open = 1;
    ev_push(EV_OPEN, 2);
}
int xrr_knob_taken(void) { return xrr_box_up() || (g_ln_want != NULL && xrr_now_ms() - g_ln_at < PN_ALIVE && !mn_box_up()); }
int xrr_line(const rrp_view *v, int changed)
{
    if (v && (!mn_menu_up || g_pn_failed || !place_line(v, g_ln_want, xrr_now_ms() - g_ln_at))) return 0;
    if (v && !g_ln_want) mn_ro_at = 0;                  /* as with a box */
    int fresh = v != g_ln_want;
    g_ln_want = v; g_ln_at = xrr_now_ms(); if (fresh) mn_stir();
    if (changed) __atomic_add_fetch(&g_pn_req, 1, __ATOMIC_RELEASE);
    return v != NULL;
}
int xrr_note_mine(const rrp_view *v) { return !g_nt_want || g_nt_want == v || xrr_now_ms() - g_nt_at >= PN_ALIVE; }
int xrr_note_shows(const rrp_view *v) { return v && g_pn_there == v && !xrr_page_open() && !xrr_knob_taken() && xrr_now_ms() - mn_beat <= 1500; }
int xrr_note(const rrp_view *v, int changed)
{
    if (v && (!mn_menu_up || g_pn_failed || !place_line(v, g_nt_want, xrr_now_ms() - g_nt_at))) return 0;
    int fresh = v != g_nt_want;
    g_nt_want = v; g_nt_at = xrr_now_ms(); if (fresh) mn_stir();
    if (xrr_knob_taken()) return 0;               /* a box or a line is over it */
    if (changed) __atomic_add_fetch(&g_pn_req, 1, __ATOMIC_RELEASE);
    return v != NULL;
}
void mn_pn_tick(long now)
{
    unsigned r = __atomic_load_n(&g_pn_req, __ATOMIC_ACQUIRE);
    const rrp_view *v = now - g_pn_at < PN_ALIVE ? g_pn_want : NULL;
    int lent = xrr_cdjview_lent && xrr_cdjview_lent();                    /* a game or the demo: what is only said there would lie across it */
    int fresh = 0;
    if (!v && !lent && now - g_ln_at < PN_ALIVE) v = g_ln_want;
    if (!v && xrr_samples_sign) v = xrr_samples_sign();                   /* the sample pad's sign, before what is only read */
    if (!v && !lent && xrr_menu_sign) v = xrr_menu_sign(&fresh);
    if (!v && !lent && xrr_fxpage_sign) v = xrr_fxpage_sign(&fresh);
    if (!v && !lent && now - g_nt_at < PN_ALIVE) v = g_nt_want;
    const int tip = !lent && !mn_shown && splash_rest() && !mn_ro_shown && !mn_sheet;
    if (!v && tip && xrr_tips_answers && xrr_tips_answers()) v = xrr_tips_line(&fresh);
    if (!v && !lent && xrr_keep_stock_sign) v = xrr_keep_stock_sign(&fresh);
    const rrp_view *both = both_view(now, mn_bpx);
    if (both) v = both;
    if (!v && tip && xrr_tips_line) v = xrr_tips_line(&fresh);      /* nobody else has anything to say */
    if (v && mn_box_up()) v = NULL;                       /* not over the player's own */
    if (mn_shown || !splash_rest() || mn_ro_shown || mn_sheet) { g_pn_there = NULL; return; }      /* they own the plane, or the splash is still to come; it is back after them */
    if (mn_pn && mn_pn != v) mn_pn_hide(v ? "another size" : "no longer wanted");
    if (v && !mn_pn) {
        mn_bd_hide("a mod's box");
        if (mn_plane_show(v) == 0) { mn_pn = v; g_pn_shows++; }             /* show already rendered it on the live plane */
        else { g_pn_failed = 1; xrr_log("MENU_PANEL %s: fb1 not available, no box this session", v->name); }
    } else if (mn_pn && (r != g_pn_seen || fresh)) rrp_fb1_present();
    g_pn_seen = r; g_pn_there = mn_pn;
}

void mn_bd_tick(long now)
{
    if (mn_shown || !splash_rest() || mn_ro_shown || mn_pn || mn_sheet) return;  /* menu / browser / splash / readout / a mod's box own the plane */
    if (now - g_bd_last < 100) return;
    g_bd_last = now;
    int want = xrr_brw_stock_stems() == 1;
    if (want && !g_bd_shown && !g_bd_failed) {
        rrp_view v = { BD_W, BD_H, BD_X, BD_Y, 255, g_bdpx, bd_draw, "stems badge", 1 };
        if (rrp_fb1_show(&v) == 0) {
            rrp_fb1_present(); g_bd_shown = 1; g_bd_since = now; g_bd_shows++;
            if (g_bd_shows <= 3) xrr_log("STEMS_BADGE on: the stock browser's cursor is on a track with a stems bank");
        } else { g_bd_failed = 1; xrr_log("STEMS_BADGE fb1 not available -- no stems badge this session"); }
    } else if (!want && g_bd_shown) mn_bd_hide("cursor left the track, or the list closed");
}
