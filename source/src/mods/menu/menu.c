/* menu.c -- ExtendRR: the on-screen MODS menu (d06 prototype).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Keys for a screen (MENU, BROWSE, TAG LIST, INFO): alone ours, with SHIFT stock (keyrule.h), unless `screen_keys` = stock or
 *        `start` = stock; then it is the other way round, as this file says below and at the keys.
 * Open:  MENU, or with those SHIFT (either deck) + MENU (d28): opens the menu on the press, over
 *        the player view; the press, hold and release are kept from the
 *        player. With the menu open it closes it.
 *        (UTILITY opens only on a MENU hold, 330 ms; so a quick SHIFT +
 *        MENU would not open it anyway.) Also, where MENU alone is the player's: hold INFO for INFO_HOLD_MS.
 *        Where MENU alone is ours INFO has one job, and a long press of it is a tap (mn_info_tap).
 *        SHIFT + BACK does not open the menu: it leaves a view, and the browser.
 * INFO:  a tap is the player's, a hold is the menu's, never both. So a press is
 *        kept until we know: let go before INFO_HOLD_MS, the player gets press and
 *        release right then (core: XRR_KEY_TAP); held that long (our own timer, the
 *        player's is 330 ms, too close to a slow tap), only the menu opens. While
 *        the menu is open INFO is the guide about this row, and the way back (EV_INFO). Straight to the
 *        player at once, as stock: SHIFT + INFO (unless that is Instant Sample, src/mods/lizard), all mods off (holding it opens the
 *        menu as well then, to switch them on again), and whenever the menu could
 *        not open. See info_key().
 * Use:   turn the browse knob = move / change, push = select / apply,
 *        BACK = one level back; on the main list BACK closes the menu.
 *
 * Keys: while the menu is open, and only then, the browse knob (turn and
 * push) and BACK go to the menu and are held back from the player, so the
 * browser underneath never moves. Every other control works as stock all the
 * time. Whether a press belongs to the menu is decided when it goes down: a
 * press the player saw keeps going to the player until it is released, and a
 * press the menu took stays with the menu until release, even if the menu
 * closes in between. The moment the menu closes, knob and BACK are stock.
 *
 * Ways out (the knob can never stay with the menu): INFO or SHIFT + BACK from any
 * page (the title line says so on each), BACK on the first page, and any source (rekordbox, MIDI,
 * USB1/2), USB STOP or top-row (BROWSE, TAG LIST, INFO, MENU) press. No screen of ours closes by time. LOAD loads and the menu
 * stays. The player's own message or page takes the menu or the list away, and then they come back (aside.h). If the
 * screen layer can't be set up, the menu doesn't open and nothing is held.
 * What needs the screen (practice, the headroom test, a game) closes it too. With instant_settings = on so does a choice that only
 * a view can show (set_see): the view comes up with its line of settings open on that row. If that view is on already, such a choice is seen
 * while the knob turns (tryout.h).
 *
 * d22 (lean line): the XZ shell (Browser = MODERN, d20-d21) is not part of this
 * build. Song list is PIONEER or ExtendRR (browser = stock / mods in ExtendRR.txt); browser = modern in
 * an old ExtendRR.txt means PIONEER.
 *
 * d18: the same plane also shows the MODS browser (src/mods/browse/browser.c)
 * at 800 x 310 from the top-left corner, opaque. With Song list = ExtendRR
 * (setting browser = mods), a BROWSE press is kept from the player and opens
 * it; then the knob (with its speed), push, BACK and LOAD 1/2 are the
 * browser's. The same close keys close it (BROWSE itself then reaches the
 * player), and so does SHIFT + BACK; INFO held (as above) switches to the menu.
 *
 * Looks: look.h. This file keeps the keys and the pages; look_original.c and
 * look_professional.c draw them. menu_style picks one (no line: professional) and may change at any
 * time, from the menu too. Both show every row, so there is always a way back.
 *
 * Rows: settings.c has them all in one table, live.c those that are no setting by name. The cursor starts on
 * the first one, Screen. A change counts at once and until power off; ExtendRR.txt is never written.
 *
 * Screen: fb1 ("DISP3 FG", the i.MX foreground plane rbp leaves unused, see
 * d05), 400 x 316 RGB565 in the middle of the 800 x 480 display. Slightly
 * see-through: the plane's global alpha (MXCFB_SET_GBL_ALPHA) is set from
 * menu_alpha (0..255, default 235). Drawn off-screen, then copied in one go.
 * Closing blanks fb1, moves it back to 0,0 and restores its old mode (moving
 * it first fixes d05's 240x300 read-back: the driver clipped the old 240x320
 * mode at y = 180).
 *
 * Changes from the menu apply at once and are not saved: power-off (and for
 * Color FX the next stick insert) brings back what ExtendRR.txt says.
 *
 * Memory (d18b): fb1 starts with smem 460,800 bytes (240x320, virtual
 * 240x960), less than the browser's 800x310 needs. The driver grows smem
 * when a bigger mode is set (d16: 492,800 for 800x308, 768,000 for 800x480),
 * so fb_show() sets the mode first and checks line_length x height against
 * smem afterwards. d18 checked before the set and never opened the browser
 * unless d16's probe (Screenshot) had grown smem earlier in the session.
 *
 * d19: fb1 handling moved to src/platform/display.c and the key table, press
 * ownership and event queue to src/platform/input.h, unchanged.
 *
 * SHIFT held, and SHIFT + turn: shift.c. In the song list SHIFT + turn sorts, SHIFT + push shows only songs like this one.
 * SHIFT + TAG LIST is UP NEXT, from anywhere, and once more back; SHIFT + TAG TRACK puts a song on it.
 * Screenshot: SHIFT + REC, or its row (MENU > Advanced; needs browse = on): the picture lands in
 * ExtendRR_LOG/screenshots/shot-N.png on the stick (browse/shot_file.c).
 *
 * Settings: menu = on (default) / off; menu_alpha = 0..255;
 *           menu_opens = first page (default) | last place: where it opens again, until power off;
 *           menu_dump = <file> (bench only: draw into a file instead of fb1);
 *           menu_rows = on (bench only: the row the cursor is on, in the log);
 *           menu_fb = <device> (bench only: fake fb1, default /dev/fb1).
 */
#include "../../core/xrr_guard.h"
#include "../wave/wave.h"
#include "../../ask/busy.h"
#include "../../ask/rows.h"
#include "../../ask/menu.h"
#include "../cdjview/cdjview.h"
#include "../pagelights/pagelights.h"
#include "../guide/guide.h"
#include "../../ask/listen.h"
#include "../setups/setups.h"
#include "../deckc/deckc.h"
#include "../autoplay/autoplay.h"
#include "../browse/browse.h"
#include "../tips/tips.h"
#include "../samples/samples.h"
#include "../../platform/stockui.h"
#include "../../platform/stockkey.h"
#include "bothshift.h"
#include "buttons.h"
#include "filled.h"
#include "home.h"
#include "../browse/deckfoot.h"
#include "aside.h"
#include "stockscreen.h"
#include "keyrule.h"
#include "../../ask/screens.h"
#include "../../ask/dc_sign.h"
#include "../../ask/live.h"
#include "../../ask/savelog.h"
#include "../../ask/tree.h"
#include "shift.h"
#include "../splash/splash.h"
#include "menu_in.h"

XRR_MAY_LACK(xrr_guide_at);       /* ../guide/guide.h */
XRR_MAY_LACK(guide_for);
XRR_MAY_LACK(xrr_listen_end);
XRR_MAY_LACK(xrr_upnext_stock_tick);
XRR_MAY_LACK(xrr_setups_start);       /* ../setups */
XRR_MAY_LACK(xrr_deckc_list_load);       /* ../deckc: SHIFT + LOAD in our song list is for deck 3, and switches it on */
XRR_MAY_LACK(xrr_brw_tag);
XRR_MAY_LACK(xrr_brw_upnext);       /* 1 = it was opened by its keys alone: close */
XRR_MAY_LACK(xrr_brw_sort);
XRR_MAY_LACK(xrr_brw_go);       /* SHIFT + push or LOAD: that load closes the list; xrr_brw_close() 1, once = now */
XRR_MAY_LACK(xrr_brw_close);
XRR_MAY_LACK(xrr_brw_kept);       /* a LOAD that waits for its deck */
XRR_MAY_LACK(xrr_brw_shift);
XRR_MAY_LACK(xrr_brw_stick);       /* the open list goes to that stick (2 USB1, 3 USB2) */
XRR_MAY_LACK(xrr_autoplay_go);       /* ../autoplay/autoplay.h */
XRR_MAY_LACK(xrr_brw_stems);       /* SONGS WITH STEMS (../browse/browse.h) */
XRR_MAY_LACK(xrr_brw_stay);       /* the next open: also UP NEXT where it was left */
XRR_MAY_LACK(xrr_onkey_claim);
XRR_MAY_LACK(xrr_tips_list);
XRR_MAY_LACK(xrr_tips_list_draw);
XRR_MAY_LACK(xrr_brw_whole);       /* GALAXY is open: the list has the whole screen, and nothing else is drawn over it */
XRR_MAY_LACK(xrr_samples_show);
XRR_MAY_LACK(xrr_samples_turn);
XRR_MAY_LACK(xrr_samples_pads);
XRR_MAY_LACK(xrr_cdjview_quick_show);       /* cdjview.h: the view's line of settings, on that row */
XRR_MAY_LACK(xrr_cdjview_quick_tick);
#define INFO_HOLD_MS 500              /* INFO held this long is a hold. On a unit: 28 taps of 57 to 243 ms, 19 holds from 630 ms on */
#define MENU_HOLD_MS 400              /* MENU held: Player settings. The player opens UTILITY after 330 ms */
static const char *const CLOSE_WHY[] = { "?", "LOAD", "source button", "USB STOP", "top-row button", "SHIFT + MENU", "SHIFT + BACK", "a stock page, by SHIFT + its key", "CUE/LOOP CALL opens a panel" };
#define N_WHY ((int)(sizeof CLOSE_WHY / sizeof *CLOSE_WHY))

/* ------------------------------ menu state ------------------------------- */
#define MX ((800 - MENU_W) / 2)              /* where the small menu's plane is: the middle of the screen */
#define MY ((480 - MENU_H) / 2)
static uint16_t g_px[MENU_W * MENU_H];       /* off-screen picture */
static const menu_look *const LOOKS[] = { &look_professional, &look_original };   /* the first: no menu_style line */
const menu_look *mn_look = &look_professional;
int mn_page, mn_row[PG_ALL];             /* the open page, and each page's cursor (a row of settings.h's table). Menu thread only */
static long g_no;                             /* PUSH on a row that cannot be used, since (ms); 0 = no */
static int g_edit, g_cand;                   /* the row is being changed: this is offered */
static int g_before;                         /* a row that is tried while the knob turns (the menu's see-through): what it was, + 1. 0 = none is */
volatile int mn_shown;                 /* fb1 shows something */
static long g_shown_ms;

static int no_rows(int page) { return page == PG_INFO || filled(page); }
/* what the open page shows: draw again when it changed (a gesture or a switch may change things) */
static unsigned page_hash(void)
{
    unsigned h = (unsigned)mn_page + (g_no != 0) * 7919u;
    char t[24], help[96]; struct menu_bank b;
    if (no_rows(mn_page)) return h;
    for (const char *p = set_help(mn_row[mn_page], help, sizeof help); *p; p++) h = h * 31u + (unsigned char)*p;
    for (int k = set_bank(mn_row[mn_page], g_edit ? g_cand : -1, &b); k > 0; ) for (const char *p = b.at[--k].fx; *p; p++) h = h * 31u + (unsigned char)*p;
    for (int i = 0; i < set_count(); i++) {
        if (!set_on_page(i, mn_page)) continue;
        set_text(i, -1, t, sizeof t);
        for (const char *p = t; *p; p++) h = h * 31u + (unsigned char)*p;
        h = h * 31u + (unsigned)(i * 16 + set_state(i, -1) * 4 + set_usable(i) + 1);
    }
    return h;
}
static int g_info_at;                        /* Info: so many turns down its modules */
static void page_enter(int page)
{
    mn_page = page; g_edit = 0;
    uint16_t row[TREE_LINES];
    mn_row[page] = !no_rows(page) && set_rows(page, row, TREE_LINES) ? row[0] : 0;
    if (page == PG_INFO) { g_info_at = 0; mn_info_update(1); }
    filled_show(page);
}
static uint8_t g_from[PG_ALL];                   /* the page that opened it with PAGE_GO (page.h), 0 = none */
static int g_asked;                              /* the row that the guide was asked about: g_from[PG_GUIDE] is its page */
static int g_way_page = -1, g_way_row;           /* a refusal sent the DJ to this page, from that row (set_way) */
static int g_over_list;                          /* MENU held in the list: BACK leads there */
/* The page above. CDJ View and VJ View have two doors: on the first page while that view is on, and always in Screen */
static int page_up(int page)
{
    int up = tree_up(page);
    for (int i = 0; up >= 0 && i < set_count(); i++) if (set_opens(i) == page && set_on_page(i, up)) return up;
    return tree_up_always(page);
}
static int page_parent(int page)
{
    if (!xrr_mods_on()) return PG_MAIN;
    if (g_from[page] == PG_ALL) return PG_MAIN;  /* INFO on the first page */
    return g_from[page] ? g_from[page] : page_up(page);
}
static void page_back(void)                      /* to the row that opens it, also when a key opened it (MENU held) */
{
    int was = mn_page;
    mn_page = page_parent(was);
    int from = g_from[was]; g_from[was] = 0;
    if (was == PG_GUIDE && from) mn_row[mn_page] = g_asked;
    else if (was == g_way_page) { mn_row[mn_page] = g_way_row; g_way_page = -1; }      /* to try it again */
    else if (set_opens(mn_row[mn_page]) != was) for (int i = 0; i < set_count(); i++) if (set_opens(i) == was && set_on_page(i, mn_page)) mn_row[mn_page] = i;
    filled_show(mn_page);
}
/* INFO: what the guide says about this row, and back to it. 0 = it has nothing to say here */
static int guide_has(void) { return guide_for && xrr_guide_at && mn_page != PG_GUIDE && !no_rows(mn_page) && guide_for(mn_row[mn_page]) >= 0; }
static void edit_leave(void);
static int guide_go(void)
{
    if (mn_page == PG_GUIDE) { page_back(); return 1; }
    if (!guide_has() || !xrr_guide_at(mn_row[mn_page])) return 0;
    edit_leave(); g_asked = mn_row[mn_page]; g_from[PG_GUIDE] = mn_page ? (uint8_t)mn_page : PG_ALL; page_enter(PG_GUIDE);
    return 1;
}
static int page_there(int page)                  /* a group: while its door is */
{
    uint16_t row[TREE_LINES];
    if (page == PG_MAIN || page == PG_INFO || !xrr_mods_on()) return page == PG_MAIN || page == PG_INFO;
    int up = page_up(page);
    if (page == PG_LIVE) return filled(page) && page_there(up);
    for (int i = 0; i < set_count(); i++) if (set_opens(i) == page || (page == PG_JOG && set_at(i)->live == LV_JOG && set_usable(i) > 0)) if (set_on_page(i, up)) return (filled(page) || set_rows(page, row, TREE_LINES)) && page_there(up);
    return 0;
}
/* The menu opens on its first page, or where it was left for as long as the power is on (menu_opens = last place). Its first row is
 * Screen, or All mods while they are off. What is gone meanwhile: the nearest row above it, or the page above. */
volatile int mn_ask_page = -1, mn_ask_row;      /* xrr_menu_open_at: this page, and that row of it */
/* A page that was asked for (HOLD MENU, a card's row) is a visit: the next MENU opens where the menu was before, not there */
static int g_left = -1, g_left_row, g_visited;
static void page_visit(int to)
{
    if (g_left < 0) { g_left = mn_page; g_left_row = no_rows(mn_page) ? -1 : mn_row[mn_page]; }
    g_visited = to; page_enter(to);
}
static void page_open(int back)                  /* back: from a page of the player's, or from a card: to where it was */
{
    static int been;
    char v[16];
    int ask = __atomic_exchange_n(&mn_ask_page, -1, __ATOMIC_ACQ_REL);
    if (ask >= 0) ask = tree_page(ask);
    if (ask >= 0 && page_there(ask)) {
        if (!been) page_enter(PG_MAIN);
        been = 1; page_visit(ask); if (mn_ask_row >= 0 && set_on_page(mn_ask_row, ask)) mn_row[ask] = mn_ask_row;
        return;
    }
    if (g_left >= 0) { if (mn_page == g_visited) { page_enter(g_left); if (g_left_row >= 0) mn_row[mn_page] = g_left_row; } g_left = -1; }
    if (!been || !(back || (xrr_cfg("menu_opens", v, sizeof v) && !strcmp(v, "last place")))) { been = 1; page_enter(PG_MAIN); return; }
    while (!page_there(mn_page)) page_back();
    filled_show(mn_page);
    if (mn_page == PG_INFO) { mn_info_update(1); return; }
    if (filled(mn_page)) return;
    int i = tree_above(mn_page, mn_row[mn_page]);
    if (i < 0 || (i != mn_row[mn_page] && !mn_all_on)) page_enter(mn_page); else mn_row[mn_page] = i;      /* the mods were switched off meanwhile: on All mods, one push from all of it */
}

static int g_alpha = 235;

/* The page as the look gets it */
/* The row under the cursor can go away by its own choice or by another control: then the nearest row above it */
static int rows_now(uint16_t *item)
{
    int n = set_rows(mn_page, item, TREE_LINES), k = 0;
    while (k < n && item[k] != mn_row[mn_page]) k++;
    if (k == n && n) { int up = tree_above(mn_page, mn_row[mn_page]); mn_row[mn_page] = up >= 0 ? up : item[0]; g_edit = 0; }
    return n;
}
static void now_fill(menu_now *m)
{
    static uint16_t item[TREE_LINES];
    memset(m, 0, sizeof *m);
    m->page = mn_page; if (!no_rows(mn_page)) m->n = rows_now(item);
    m->cur = mn_row[mn_page]; m->edit = g_edit; m->cand = g_cand;
    m->item = item;
    static const char *keys[3];
    if (filled(mn_page) && !filled_whole(mn_page)) { keys[0] = keys[1] = keys[2] = NULL; filled(mn_page)->keys(keys); m->keys = keys; }
    if (mn_page) m->parent = tree_title(page_parent(mn_page));
    if (m->keys && (!m->keys[2] || strcmp(m->keys[2], "back"))) m->back = m->keys[2];
    else if (m->edit) m->back = "cancel";
    else if (m->parent) m->back = m->parent;
    else m->back = g_over_list ? "song list" : "decks";
    for (int k = 0; k < m->n; k++) if (item[k] == m->cur) m->at = k;
    m->info = (const char (*)[48])mn_info; m->mod = mn_imod; m->nmod = mn_nimod;
    m->busy = mn_cpu_part; m->cores = (int)mn_cpu_n;
    m->alpha = g_alpha; m->info_at = g_info_at; m->guide = guide_has(); m->no = g_no != 0; m->left = deck_sign_now();
}
static int g_full, g_aside;                  /* the menu is over the whole screen (full.h), as it was last shown; it is a strip now (TO_, tryout.h) */
uint16_t mn_bpx[FM_W * FM_H];          /* that picture, a page's that has the whole screen (page.h), or the browser's: only one at a time */
static const char *g_leave;                      /* close the menu, and why: a choice needs the screen, or the page fell */
#include "tryout.h"
static void page_draw(void *m) { if (g_aside) tryout_draw(mn_bpx, mn_row[mn_page], g_cand, g_before - 1); else if (g_full) full_menu(mn_bpx, m); else mn_look->menu(g_px, m); }
static void draw(void) { menu_now m; now_fill(&m); if (xrr_guarded("menu", page_draw, &m)) { xrr_fell_title = "THE MENU"; g_leave = "it fell"; } }
/* bench: menu_rows = on writes where the cursor is, each time the picture is drawn */
static void row_log(void)
{
    static const char *const KIND[] = { "shown", "switch", "choose", "open", "do" };
    char v[24] = "";
    static int mn_told;
    if (!xrr_cfg_on("menu_rows", 0)) return;
    for (char w[96]; !mn_told && tree_ways(0, w, sizeof w); mn_told = 1) for (int k = 0; tree_ways(k, w, sizeof w); k++) xrr_log("MENU_WAY %s", w);      /* once: how to get to each row */
    if (!no_rows(mn_page)) set_text(mn_row[mn_page], g_edit ? g_cand : -1, v, sizeof v);
    xrr_log("MENU_ROW %s|%s|%s|%d|%s", set_title(mn_page), no_rows(mn_page) ? filled_row() : set_at(mn_row[mn_page])->label, v, g_edit, KIND[no_rows(mn_page) ? 0 : set_kind(mn_row[mn_page])]);
}

/* ------------------------------- views ----------------------------------- */
int mn_shown_mode;                     /* what fb1 shows: 0 menu, 1 MODS browser (d18) */
_Static_assert(BRW_W * BRW_H <= FM_W * FM_H, "the browser's picture is in g_bpx");
static int g_whole;                          /* a page with the whole screen of its own is up, as it was last shown */
static void draw_whole(void) { filled_whole_draw(mn_bpx); }
int mn_sheet;                          /* SHIFT_ of shift.h: what a held SHIFT shows; over the list it is drawn into the list's picture */
static int g_sky;                            /* so it is, as it was last shown */
static int g_foot, g_foot_only;               /* both songs under the list are ours (deckfoot.h), as it was last shown; only they have changed */
static void list_draw(void *a)
{
    (void)a;
    if (g_sky) { if (!g_foot_only) xrr_brw_draw(mn_bpx, mn_look); return; }
    if (!g_foot_only) { xrr_brw_draw(mn_bpx, mn_look); if (mn_sheet) shift_over_list(mn_bpx, BRW_W, BRW_H); else if (xrr_tips_list_draw) xrr_tips_list_draw(mn_bpx, BRW_W, BRW_H); }
    if (g_foot) brw_foot_draw(mn_bpx);
}
static void render_brw(void) { if (xrr_guarded("list", list_draw, NULL)) { xrr_fell_title = "THE SONG LIST"; mn_brw_failed = 1; g_leave = "it fell"; } }      /* BROWSE is the player's then */
/* d18: one plane, two layouts. Menu: 800 x 480, opaque, or small (menu_size) 400 x 316 in the middle, alpha menu_alpha.
 * Browser: 800 x 310 at 0,0, opaque (the stock deck strip below y 312 stays visible), or 800 x 480 with both songs in our look (list_foot). */
static rrp_view view(int mode)
{
    if (mode) return (rrp_view){ BRW_W, g_foot || g_sky ? FM_H : BRW_H, 0, 0, 255, mn_bpx, render_brw, "browser", 0 };
    if (g_whole) return (rrp_view){ FM_W, FM_H, 0, 0, 255, mn_bpx, draw_whole, "page", 0 };
    if (g_aside) return tryout_view(g_aside, mn_bpx, draw);
    if (g_full) return (rrp_view){ FM_W, FM_H, 0, 0, 255, mn_bpx, draw, "menu", 0 };
    return (rrp_view){ MENU_W, MENU_H, MX, MY, g_alpha, g_px, draw, "menu", 0 };
}
static void present(void) { rrp_fb1_present(); }
int mn_plane_show(const rrp_view *v) { return xrr_samples_show ? xrr_samples_show(v) : rrp_fb1_show(v); }
int mn_sign_up(void) { return xrr_samples_pads && (xrr_samples_pads(0) || xrr_samples_pads(1)); }
static int fb_show(void)
{
    char v[16];
    g_alpha = 235;
    if (xrr_cfg("menu_alpha", v, sizeof v)) {
        const char *p = v; unsigned long a = mn_num(&p);
        if (p != v && !*p) g_alpha = a > 255 ? 255 : (int)a;
    }
    mn_look->reset();                             /* every opening draws everything once */
    g_whole = !mn_shown_mode && filled_whole(mn_page); filled_whole_new();
    full_reset(); g_full = full_on(); g_aside = g_full && !mn_shown_mode && g_edit && g_before ? tryout(mn_row[mn_page]) : TO_NONE;
    g_foot = mn_shown_mode && brw_foot_on && brw_foot_on(); g_foot_only = 0; g_sky = mn_shown_mode && xrr_brw_whole && xrr_brw_whole();
    if (g_foot) { brw_foot_fresh(); brw_foot_tick(xrr_now_ms()); }
    rrp_view w = view(mn_shown_mode);
    return mn_plane_show(&w);
}

/* The start animation, and the small card: ../splash/splash.c. It begins and ends on this thread (fb1 has one owner) */
static volatile int g_sp_again;                  /* Info, PUSH: the menu closes and it shows again */

/* ------------------------------ menu thread ------------------------------ */
static struct { const char *by; int turns, presses, changes; } g_visit;      /* for the log: how a visit to the menu went */
#include "visit.h"
static int alpha(int i) { return !strcmp(set_at(i)->key, "menu_alpha"); }
static int tries(int i) { return alpha(i) || tryout(i); }       /* seen while the knob turns. Every other row waits for PUSH */
static void edit_leave(void)                     /* not taken: as it was */
{
    if (g_edit && g_before) set_apply(mn_row[mn_page], g_before - 1);
    g_edit = g_before = 0;
}
/* The song list opens over the menu, the menu over the list, and either over itself: the new picture goes over the old one, for between a
 * hide() and a show() the player's own screen flashes up (measured: 37 to 75 ms). Since when the old picture waits for the new one, 0 = none does */
#define OVER_MS 200
static long g_over;
static void over_end(void) { if (g_over) { g_over = 0; rrp_fb1_hide(); } }
static void menu_end(const char *why, int next)          /* next: another one of ours opens at once */
{
    edit_leave();
    mn_open = 0;                                  /* knob and BACK are stock again now */
    g_edit = 0;                                  /* page and row stay: page_open */
    set_forget();
    filled_show(-1);
    if (mn_shown) {
        if (next) g_over = xrr_now_ms() | 1; else rrp_fb1_hide();
        mn_shown = 0;
        if (g_foot) brw_foot_gone();
        xrr_log("%s (%s) after %ld ms, %u keys held back while open", mn_shown_mode ? "BRW_CLOSED" : "MENU_CLOSED",
                why, xrr_now_ms() - g_shown_ms, mn_nheld);
        if (!mn_shown_mode) xrr_log("MENU_VISIT %ld ms, %d turns, %d presses, %d changes; opened by %s, closed by %s", xrr_now_ms() - g_shown_ms,
                                   g_visit.turns, g_visit.presses, g_visit.changes, g_visit.by, why);
        if (!mn_shown_mode) path_end();
    }
}
static void menu_close(const char *why) { menu_end(why, 0); }

/* Song list = v (0 STOCK, 1 ExtendRR); what: the log line's start */
static void brw_set(int v, const char *what)
{
    mn_brw_mods = v;
    mn_brw_failed = 0;
    xrr_log("%s %s (%s)", what, v ? "ExtendRR" : "STOCK", v ? "BROWSE opens the ExtendRR song list" : "BROWSE is stock");
}
int  menu_list_mods(void) { return mn_brw_mods; }
void menu_list_set(int v) { brw_set(!!v, "MENU Song list ->"); }

/* Follow ExtendRR.txt at start and when the stick's values change (re-insert).
 * Applied only while nothing of ours is shown; the menu item changes them for this boot. */
/* `browser` and `start` (screens.h). d22: "modern" (the parked XZ shell) and anything else = STOCK */
static void cfg_follow(void)
{
    int b = screens_list();
    screens_follow();
    screens_seen();
    keyrule_follow(); callkeys_follow();
    mn_screens = screens_extendrr();
    if (b != mn_cfg_brw) { mn_cfg_brw = b; if (b != mn_brw_mods) brw_set(b, "MENU Song list from ExtendRR.txt ->"); }
}

/* menu_style, at any time: what is shown is drawn again in the other look */
static int look_follow(void)
{
    char v[16];
    const menu_look *l = LOOKS[0];
    if (xrr_cfg("menu_style", v, sizeof v))
        for (int i = 0; i < (int)(sizeof LOOKS / sizeof *LOOKS); i++) if (!strcmp(v, LOOKS[i]->name)) l = LOOKS[i];
    if (l == mn_look) return 0;
    mn_look = l;
    mn_look->reset();
    xrr_log("MENU_STYLE %s", l->name);
    return 1;
}
/* instant_settings = on: a choice that the decks' screen shows closes the menu, to see it. Off, the default: the menu stays until it is left */
static int instant(void) { return xrr_cfg_on("instant_settings", 0); }
static const char *needs_screen(const setting *s, int k)      /* only ever asked about a choice that was confirmed */
{
    if (!strcmp(s->key, "view") && k) return instant() ? "a view is on" : NULL;
    if (!strcmp(s->key, "start") && !k) return instant() ? "our screens are on" : NULL;
    if (!strcmp(s->key, "practice") && k) return "practice starts";
    if (!strcmp(s->key, "deckc_teach") && k) return "the lesson starts";
    if (s->live == LV_ARCADE) return "the arcade opens";
    if (!strcmp(s->key, "demo") && k == 1) return "the demo starts";
    if (s->live == LV_ROLL && k) return "Rickroll is armed: press PLAY";
    if ((!strcmp(s->key, "decktest") || !strcmp(s->key, "fullcheck") || !strcmp(s->key, "profile") || !strcmp(s->key, "find_savings")) && k) return "the test asks first";
    if (!strcmp(s->key, "deckdemo") && k) return "the deck demo starts";
    return !strcmp(s->key, "headroom") && k ? "a test starts" : NULL;
}
/* the same view again, in another size or with a new menu_alpha: over the one that is there */
static void reshow(void)
{
    if (fb_show() == 0) return;
    edit_leave(); mn_shown = 0; mn_open = 0;
    filled_show(-1);
    xrr_log("MENU_NOT_OPENED again -- knob and BACK stay stock");
}

/* PUSH: by the row's kind only (settings.h) */
static void do_push(void)
{
    char v[24];
    int i = mn_row[mn_page], live = set_at(i)->live;
    if (mn_page == PG_INFO) { g_sp_again = 1; return; }  /* the load splash again */
    if (filled(mn_page)) {
        int to = filled_push();
        if (to == PAGE_LEAVE) g_leave = "a test starts";
        else if (to > PAGE_GO(0) && to < PAGE_GO(PG_ALL)) {
            int row = mn_page == PG_BUTTONS && btn_goes ? btn_goes() : -1;      /* from "Buttons" onto the row of that button */
            to -= PAGE_GO(0); g_from[to] = (uint8_t)mn_page; page_enter(to);
            if (row >= 0 && set_on_page(row, to)) mn_row[to] = row;
        }
        return;
    }
    int kind = set_kind(i), way = g_edit ? -1 : set_way(i);
    if (way >= 0) { int to = PG_XDECKS; set_forget(); g_way_page = to; g_way_row = i; g_from[to] = (uint8_t)mn_page; page_enter(to); mn_row[to] = way; return; }
    if (kind == ROW_OPEN) { int to = set_opens(i); g_from[to] = to == PG_GUIDE ? 0 : (uint8_t)mn_page; page_enter(to); return; }      /* the guide: from there means asked about a row */
    if (kind == ROW_SHOWN) { g_no = xrr_now_ms() | 1; xrr_log("MENU_PUSH %s: not available", set_at(i)->label); return; }
    if (live >= LV_VISIT && live <= LV_VISIT_END) {      /* a page of the player's own: ours goes, and is back when that one is left (cdjview.c elsewhere) */
        int what = live - LV_VISIT;
        if (rrp_stock_can_open(what) != 1) return;       /* the row says why */
        menu_close("a stock page");
        int rc = rrp_stock_open(what);
        if (!rc) visit_begin(VISIT_MENU);
        xrr_log("MENU_VISIT_PLAYER %s rc=%d", set_at(i)->label, rc);
        return;
    }
    if (live == LV_SHOT) {
        menu_close("Screenshot");
        rrp_fb1_probe();
        xrr_log("MENU_SHOT screenshot of the screen in 0.7 s rc=%d", xrr_browse_capture(700));
        return;
    }
    if (set_locked(i)) { edit_leave(); xrr_log("MENU_LOCKED %s: Club lock is on", set_at(i)->label); return; }      /* its help line says how to open it */
    int now = set_now(i);
    if (!g_edit && kind == ROW_CHOOSE) { g_edit = 1; g_cand = set_begin(i); g_before = tries(i) ? g_cand + 1 : 0; if (g_full && tryout(i)) reshow(); return; }
    int k = g_edit ? g_cand : kind == ROW_DO && !(set_at(i)->key[0] && now > 0) ? set_choices(i) - 1 : now <= 0;      /* a lesson that runs: PUSH ends it */
    if (g_before) now = g_before - 1;
    const int before = g_before;
    g_edit = g_before = 0;
    const int film = live == LV_ALL && k != now && splash_switch(k);      /* from this screen, the menu, to the one after it */
    int rc = set_choose(i, k);
    if (rc == SET_ASKS) { g_edit = 1; g_cand = k; g_before = before; xrr_log("MENU_ASK %s: a deck that the room hears would go", set_at(i)->label); return; }
    set_text(i, rc ? -1 : k, v, sizeof v);
    xrr_log("MENU_SET %s -> %s rc=%d", set_at(i)->label, v, rc);
    if (film) { menu_close("All mods: to see it"); return; }
    if (rc) return;
    if (k != now) g_visit.changes++;
    if (live == LV_JOG && k == 3) { page_enter(PG_JOG); return; }      /* CUSTOM: its value is chosen on a page */
    if (!strcmp(set_at(i)->key, "start") || !strcmp(set_at(i)->key, "screen_keys")) cfg_follow();
    g_leave = needs_screen(set_at(i), k);
    int see = instant() && xrr_cdjview_quick_show ? set_see(i) : -1;
    if (see >= 0) { g_leave = "to see it"; xrr_cdjview_quick_show(see); }      /* what is under the menu cannot be judged from the menu */
    look_follow();
    if (alpha(i)) reshow();      /* its see-through is the plane's, not the picture's */
}

/* SHIFT + TURN on a list: the first row under the next heading, or back to the first one of this part, then of the part before */
static void do_part(int d)
{
    uint16_t row[TREE_LINES]; tree_line l[TREE_LINES]; menu_now m; int at, to = -1;
    memset(&m, 0, sizeof m); m.page = mn_page; m.n = rows_now(row); m.item = row;
    while (m.at < m.n - 1 && row[m.at] != mn_row[mn_page]) m.at++;
    const int n = tree_lines(&m, l, &at);
    if (d > 0) { for (int k = at + 1; k < n - 1 && to < 0; k++) if (l[k].head) to = k + 1; if (to < 0) to = n - 1; }
    else { for (int k = at - 1; k >= 0 && to < 0; k--) if (l[k].head && k + 1 < at) to = k + 1; if (to < 0) to = n && l[0].head ? 1 : 0; }
    if (to >= 0 && to < n && !l[to].head) mn_row[mn_page] = l[to].item;
    set_forget();
}
static void do_turn(int d)
{
    if (!d) return;
    int i = mn_row[mn_page];
    d = d > 0 ? 1 : -1;                          /* the player counts a quick turn as 10 or 20: one step here too */
    if (mn_page == PG_INFO) {                     /* down the modules; it stops at the ends */
        menu_now m; now_fill(&m);
        int at = g_info_at + d, last = g_full ? full_info_last(m.nmod) : mn_look->info_last(&m);
        g_info_at = at > last ? last : at < 0 ? 0 : at;
        return;
    }
    set_forget();
    if (g_edit) {                                /* it stops at the ends, as the rows do */
        int c = g_cand + d, n = set_choices(i);
        g_cand = c < 0 ? 0 : c >= n ? n - 1 : c;
        if (g_before && g_cand != set_now(i)) { set_apply(i, g_cand); if (alpha(i)) reshow(); }      /* seen at once */
        return;
    }
    uint16_t row[TREE_LINES]; int n = rows_now(row), k = 0;
    i = mn_row[mn_page];
    while (k < n - 1 && row[k] != i) k++;
    if (k + d >= 0 && k + d < n) mn_row[mn_page] = row[k + d];
}

/* What a held SHIFT shows (shift.c). 1 = the song list is to be drawn again, with it or without */
static void sheet_hide(void)
{
    if (mn_sheet && !mn_shown) rrp_fb1_hide();
    mn_sheet = 0;
}
static int sheet_tick(long now)
{
    /* a panel (FX page, stems, INFO) keeps the screen: its last line says what SHIFT does there */
    int changed, plane = splash_up() || xrr_box_up() || mn_open != mn_shown || (mn_shown && !mn_shown_mode) ? SHIFT_BUSY : mn_shown ? SHIFT_LIST : SHIFT_FREE;
    int what = shift_tick(now, plane, mn_ro_shown || mn_ro_req != mn_ro_seen, &changed);
    if (plane == SHIFT_LIST) {
        int was = mn_sheet, tip = xrr_tips_list ? xrr_tips_list(what) : 0;
        mn_sheet = what;
        if ((was && !what) || tip == 2) mn_look->reset();      /* the list draws only what changed: now all of it */
        return was != what || changed || tip;
    }
    if (what && what == mn_sheet) { if (changed) rrp_fb1_present(); return 0; }
    if (what == mn_sheet) return 0;
    sheet_hide();
    if (!what) return 0;
    mn_bd_hide("SHIFT"); mn_ro_hide("SHIFT"); mn_pn_hide("SHIFT");
    if (mn_plane_show(shift_view(what, mn_bpx))) { shift_hidden(); return 0; }
    rrp_fb1_present();
    mn_sheet = what;
    return 0;
}

/* The sample pad's sign came, went or changed. 1 = the menu or the list is to be drawn again */
/* Menu thread, once, after the splash: a stick was put in and BROWSE pressed before we were there, so the player's own list was up already in our first round. Ours takes
 * its place. A list that somebody asked for since then (SHIFT + BROWSE, SHIFT + USB) stays */
static int open_view(int want, int d);
static void list_first(void)
{
    static int done, before = -1;
    if (before < 0) before = home_on_list();
    if (done || !splash_rest() || !xrr_browse_running()) return;
    done = 1;
    if (!before || visit_on() || mn_open || mn_shown || !mn_all_on || !mn_brw_mods || !xrr_screen_keys() || mn_box_up() || !home_on_list()) return;
    xrr_log("BRW_FIRST the player's own list was up before the start: ours takes its place");
    mn_mode = 1;
    if (open_view(1, 0)) rrp_stock_home();
}
static int sign_tick(void)
{
    int turn = xrr_samples_turn ? xrr_samples_turn() : 0;
    if (turn == 2) { if (mn_shown) reshow(); else if (mn_sheet) sheet_hide(); else mn_pn_hide("the sample pad's sign"); }
    else if (turn && !mn_shown && (mn_sheet || mn_pn)) rrp_fb1_present();
    return turn && mn_shown;
}
/* open the menu (want 0) or the MODS browser (want 1); d: 1 = INFO hold, 2 = its key for UP NEXT, 3 = MENU alone, 4 = back from a stock page, OPEN_USB1 / 2, OPEN_STEMS. 1 = shown */
static int open_view(int want, int d)
{
    if (mn_shown && mn_shown_mode == want) return 0;
    if (xrr_fell(want ? "list" : "menu")) { mn_open = 0; over_end(); if (want) mn_brw_failed = 1; xrr_say("RESTART"); return 0; }      /* it stopped (xrr_guard.h) */
    if (mn_box_up()) {                              /* it came between the key and now */
        xrr_log("MENU_NOT_OPENED the player's box %d is up", rrp_stock_box());
        over_end();
        if (mn_shown) menu_close("the player's message"); else mn_open = 0;
        return 0;
    }
    visit_end("ours opened"); aside_end("ours opened");
    sheet_hide();
    mn_bd_hide("menu or browser opened");           /* d30 step 10 (d): the stems badge too */
    mn_ro_hide("menu or browser opened");           /* d28: the readout gives the plane up */
    splash_hide("menu or browser opened");       /* v1.0.0: so does the splash */
    mn_pn_hide("menu or browser opened");
    if (mn_shown) {                               /* browser -> menu (INFO hold or SHIFT + MENU) */
        mn_shown = 0;
        if (g_foot) brw_foot_gone();
        xrr_log("BRW_CLOSED (MODS menu opened) after %ld ms", xrr_now_ms() - g_shown_ms);
    }
    mn_open = 1;                                  /* an earlier close in the queue may have cleared it */
    mn_shown_mode = want;
    if (want) {
        xrr_log("BRW_OPEN_KEY %s", d == OPEN_USB1 ? "USB 1" : d == OPEN_USB2 ? "USB 2" : d == OPEN_STEMS ? "the Stems page" : d == 2 ? xrr_screen_keys() ? "TAG LIST" : "SHIFT + TAG LIST" : d == 4 ? "back from a stock page" : "BROWSE (Song list = ExtendRR)");
        if (d == 4 && xrr_brw_stay) xrr_brw_stay();
        xrr_brw_open();
        if (d == 2 && xrr_brw_upnext) xrr_brw_upnext(1);
        if (d == OPEN_USB1 || d == OPEN_USB2) xrr_brw_stick(d == OPEN_USB1 ? 2 : 3);
        if (d == OPEN_STEMS && xrr_brw_stems) xrr_brw_stems();
    }
    else {
        memset(&g_visit, 0, sizeof g_visit);
        g_visit.by = d == 1 ? "INFO hold" : d == 3 ? "MENU" : d == 4 ? "back from a stock page" : d == 5 ? "MENU held in the song list" : "SHIFT + MENU";
        g_over_list = d == 5;
        xrr_log("MENU_OPEN (%s)", g_visit.by);
        savelog_rest();
        page_open(d == 4);
        path_now(mn_page, mn_row[mn_page]);
    }
    mn_nheld = 0; g_over = 0;
    if (fb_show() != 0) {
        mn_open = 0;
        filled_show(-1);
        xrr_log("%s -- knob and BACK stay stock", want ? "BRW_NOT_OPENED" : "MENU_NOT_OPENED");
        if (want) { mn_brw_failed = 1; xrr_log("BRW_FALLBACK the next BROWSE is the player's, then ours is tried again"); }
        return 0;
    }
    mn_shown = 1; g_shown_ms = xrr_now_ms(); mn_info_no = 0;
    return 1;
}

/* A stock page was left, or the player's message is gone: what was up before is there again (keyrule.c, aside.c). 1 = draw */
static int back_tick(long now)
{
    int to = visit_tick(now), again = aside_tick(mn_box_up() || (xrr_sleep_covers && xrr_sleep_covers()), rrp_stock_line(), rrp_stock_play_screen(), now);
    if (!(to || again) || mn_open || mn_shown || xrr_cdjview_lent()) return 0;
    int list = to ? to == VISIT_LIST : again == ASIDE_LIST;
    if (!list) {
        mn_ask_row = no_rows(mn_page) ? -1 : mn_row[mn_page]; mn_ask_page = mn_page;
        if (mn_page == PG_GUIDE && g_from[PG_GUIDE] && xrr_guide_at) xrr_guide_at(g_asked);
    }
    mn_mode = list;
    return open_view(list, 4);
}
/* What the player shows by itself takes ours away: a message, or a page; and so does the screen saver. aside.c brings ours back */
static void player_tick(long now)
{
    static int said, was_play;
    int play = rrp_stock_play_screen(), msg = rrp_stock_line(), fresh = msg > 0 && msg != said && !mn_told(0, msg), box = mn_box_up(), what = mn_shown_mode ? ASIDE_LIST : ASIDE_MENU;
    said = msg;
    if (mn_shown && mn_open && (fresh || box)) {
        xrr_log("MENU_WARNING the player shows message %d", fresh ? msg : rrp_stock_box());
        menu_close("the player's message"); aside_begin(what, msg > 0 ? msg : 0, was_play, now);
    } else if (mn_shown && mn_open && was_play == 1 && play == 0) {      /* a computer took over, for one: no key told us */
        menu_close("the player went to a page of its own"); aside_begin(what, 0, 1, now);
    } else if (mn_shown && mn_open && xrr_sleep_covers && xrr_sleep_covers() == 2) {
        menu_close("the screen saver"); aside_begin(what, 0, was_play, now);
    }
    was_play = mn_shown && mn_open ? play : -1;      /* only what happens under ours counts: opened over the player's list it stays */
}

/* Nothing of ours is up, asked for or held: then the thread may sleep longer. 1 = it did */
static int rest(void)
{
    unsigned seen = rrp_nap_seen(&mn_nap);
    if (mn_shown || mn_open || !splash_rest() || mn_sheet || mn_pn || mn_ro_shown || mn_info_down || mn_menu_down || g_leave || g_sp_again) return 0;
    if (mn_shift[0] || mn_shift[1] || mn_shift[2] || rrp_ev_pending(&mn_q) || xrr_now_ms() - mn_stirred < REST_AFTER) return 0;
    return rrp_nap(&mn_nap, seen, REST_MS);
}

static void *menu_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("menu", "xrr-menu");                /* CPU log */
    long last_snap = 0, last_info = 0, last_cfg = 0, last_look = -250;
    unsigned drawn = 0; int left = 0;
    for (;;) {
        mn_beat = xrr_now_ms();
        if (!rest()) usleep(15 * 1000);
        mn_beat = xrr_now_ms();
        if (xrr_watch_look) xrr_watch_look();              /* does the poll thread still come round? */
        mn_all_on = xrr_mods_on();
        if (!mn_shown && mn_beat - last_cfg >= 500) { cfg_follow(); last_cfg = mn_beat; }
        int t, d, dirty = 0;
        if (xrr_setups_start) xrr_setups_start(mn_open);              /* how everything was at the start: Profiles, DEFAULT */
        if (mn_beat - last_look >= 250) { dirty = look_follow(); last_look = mn_beat; }
        long held = mn_info_down;
        if (held && !mn_info_tap && !mn_info_no && mn_beat - held >= INFO_HOLD_MS && !mn_box_up() && __atomic_exchange_n(&mn_info_down, 0, __ATOMIC_ACQ_REL)) {
            int was = mn_mode;
            xrr_log("MENU_KEY INFO held %ld ms: opens the menu", mn_beat - held);
            mn_mode = 0;
            if (open_view(0, 1)) dirty = 1;
            else if (!mn_shown) {                     /* then INFO is the player's: this press when it is let go, the next ones at once */
                mn_mode = was; mn_info_no = 1; mn_info_down = held;
                xrr_log("MENU_KEY INFO stays the player's: the menu could not open");
            }
        }
        while (!splash_first() && ev_pop(&t, &d)) {   /* a menu asked for while the modules start: after the start animation */
            if (t == EV_OPEN || t == EV_BOPEN) {
                if (open_view(t == EV_BOPEN, d)) dirty = 1;
                continue;
            }
            if (!mn_shown) continue;                  /* keys queued before a failed open */
            if (t == EV_CLOSE) { const int why = d & ~WHY_NEXT; menu_end(CLOSE_WHY[why > 0 && why < N_WHY ? why : 0], (d & WHY_NEXT) != 0); continue; }
            if (t == EV_INFO) { if (mn_shown_mode || !guide_go()) menu_close(CLOSE_WHY[WHY_TOP_ROW]); else dirty = 1; continue; }
            if (mn_shown_mode) {                      /* the MODS browser */
                if (t == EV_TURN) xrr_brw_turn(d);
                else if ((t == EV_PUSH || t == EV_BACK) && xrr_listen_end && xrr_listen_end()) ;      /* it stops, and that is all */
                else if (t == EV_PUSH) xrr_brw_push();
                else if (t == EV_LOAD && d & 8) xrr_deckc_list_load((d & 3) - 1);
                else if (t == EV_LOAD) { if (d & 4 && xrr_brw_go) xrr_brw_go(); xrr_brw_load((d & 3) - 1); }
                else if (t == EV_BSORT) xrr_brw_sort(d);      /* pushed only if the build has them */
                else if (t == EV_BGO) { xrr_brw_go(); xrr_brw_push(); }
                else if (t == EV_BTAG && xrr_brw_tag) xrr_brw_tag(d);
                else if (t == EV_BUP && xrr_brw_upnext(0)) { menu_close("UP NEXT"); continue; }
                else if (t == EV_BACK && xrr_brw_back()) { menu_close("BACK"); continue; }
                dirty = 1;
                continue;
            }
            if (t == EV_TURN || t == EV_STURN) { g_visit.turns++; if (filled(mn_page)) filled_turn(d, t == EV_STURN); else if (t == EV_STURN && !g_edit && mn_page != PG_INFO) do_part(d); else do_turn(d); }
            else if (t == EV_DECK) filled_deck(d);
            else if (t == EV_PUSH) { g_visit.presses++; path_key("PUSH"); do_push(); }
            else if (t == EV_BACK) {
                g_visit.presses++;
                path_key("BACK");
                set_forget();
                if (filled_back()) { dirty = 1; continue; }
                if (g_edit) { int was = g_before; edit_leave(); if (was && !g_aside && full_on() == g_full) reshow(); }
                else if (mn_page) page_back();
                else {
                    const int list = g_over_list;
                    menu_close("BACK");
                    if (list) { mn_mode = 1; dirty = open_view(1, 4); }
                    continue;
                }
            }
            if (mn_open && !mn_mode) path_now(mn_page, mn_row[mn_page]);
            dirty = 1;
        }
        if (g_over && xrr_now_ms() - g_over > OVER_MS) over_end();      /* it did not come */
        long menu = mn_menu_down;
        if (menu && mn_shown && !mn_shown_mode && mn_beat - menu >= MENU_HOLD_MS && page_there(PG_PLAYER)) {
            mn_menu_down = 0; edit_leave();
            page_visit(PG_PLAYER); dirty = 1;
            xrr_log("MENU_KEY MENU held: Player settings, where the player has UTILITY");
        }
        if (g_leave) { const char *why = g_leave; g_leave = NULL; rrp_stock_home(); menu_close(why); }      /* all of them are for the decks' screen, also if the menu was opened over a list of the player's */
        if (mn_brw_main) { mn_brw_main = 0; if (mn_shown && mn_shown_mode) { mn_mode = 0; if (open_view(0, 5)) dirty = 1; } }
        if (mn_brw_leave) { const char *why = mn_brw_leave; mn_brw_leave = NULL; menu_close(why); visit_begin(VISIT_LIST); }      /* to the player's own list, which has its key by now: not home */
        if (back_tick(mn_beat)) dirty = 1;
        xrr_page_lights();                               /* after opening and closing: which buttons light for it */
        if (xrr_brw_kept) xrr_brw_kept(mn_shown && mn_shown_mode);
        if (xrr_autoplay_go) xrr_autoplay_go();      /* TRACK > / <: sooner than the poll thread, which is there without the menu */
        if (g_sp_again) {                            /* Info, PUSH */
            g_sp_again = 0;
            if (!splash_up()) { menu_close("splash again"); splash_again(xrr_now_ms()); }
        }
        home_tick(mn_beat);
        if (both_tick(mn_beat)) {                     /* out of everything, and what it says is there at once */
            visit_end("both SHIFT keys");
            if (mn_shown || mn_open) menu_close("both SHIFT keys");
            sheet_hide(); shift_hidden(); splash_never("both SHIFT keys"); mn_ro_hide("both SHIFT keys"); mn_ro_at = 0;
            if (both_on() && splash_shift()) both_silent();
        }
        home_tick(mn_beat);
        if (!splash_up() && !splash_rest() && !mn_shown) mn_pn_hide("splash");
        splash_tick(xrr_now_ms(), mn_shown || mn_sheet || mn_ro_shown, mn_look);  /* the start animation */
        list_first();
        if (sign_tick()) dirty = 1;                  /* the pads became samples, or are not any more */
        if (sheet_tick(xrr_now_ms())) dirty = 1;     /* what a held SHIFT shows */
        mn_ro_tick(xrr_now_ms());                       /* d28: Beat FX time readout */
        if (xrr_upnext_stock_tick) xrr_upnext_stock_tick();      /* SHIFT + TAG TRACK in the player's own list */
        mn_pn_tick(xrr_now_ms());                       /* a mod's own box */
        mn_bd_tick(xrr_now_ms());                       /* d30 step 10 (d): stems badge over the stock browser */
        if (xrr_cdjview_quick_tick && !(mn_shown && !mn_shown_mode)) xrr_cdjview_quick_tick(xrr_now_ms());
        player_tick(xrr_now_ms());
        stockscreen_tick(!mn_shown ? "nothing" : mn_shown_mode ? "the list" : "the menu", xrr_now_ms());
        if (!mn_shown) continue;
        long now = xrr_now_ms();
        if (!mn_open) { if (!rrp_ev_pending(&mn_q)) menu_close("released by the key watchdog"); continue; }
        if (mn_shown_mode) {                          /* browser: redraw on library / deck changes */
            if (xrr_brw_shift) xrr_brw_shift(mn_shift[1] || mn_shift[2]);
            if (xrr_brw_tick()) dirty = 1;
            if (xrr_brw_close && xrr_brw_close()) { menu_close("a song was loaded with SHIFT: to the decks"); dirty = 0; continue; }
            if (xrr_brw_whole && xrr_brw_whole() != g_sky) { if (g_foot) { g_sky = !g_sky; brw_foot_fresh(); } else { reshow(); if (!mn_shown) continue; } dirty = 1; }
            const int foot = g_foot && brw_foot_tick(now);
            if (dirty || foot) { g_foot_only = !dirty; present(); g_foot_only = 0; }
            continue;
        }
        if (full_on() != g_full || (g_aside && !g_edit)) { reshow(); if (!mn_shown) continue; dirty = 1; }      /* Menu, Menu style, or ExtendRR.txt; or nothing is tried any more: the whole menu again */
        if (g_full && !g_aside && full_tick(now)) dirty = 1;      /* the line with the decks */
        if (g_no && now - g_no > 1200) { g_no = 0; dirty = 1; }
        int said = filled_tick(now);
        if (said) { dirty = 1; if (said == 2) page_back(); }
        if (dirty || now - last_snap >= 250) {
            unsigned h = page_hash();
            if (h != drawn) { drawn = h; dirty = 1; }
            last_snap = now;
        }
        if (filled_whole(mn_page) != g_whole) { reshow(); if (!mn_shown) continue; dirty = 1; }      /* into such a page, or out of it */
        if (mn_page == PG_INFO && now - last_info >= 1000) { mn_info_update(0); last_info = now; dirty = 1; }
        if (dirty) { present(); row_log(); }
    }
    return NULL;
}

/* the CPU log's state text: what fb1 shows, Waveform, Song list (read on the poll thread) */
static void cpu_state(char *out, size_t n)
{
    static const char *const V[2] = { "MODS menu open", "MODS browser open" };
    int on = 0, w = xrr_wave_info(&on), m = mn_shown_mode;
    int left = 0, ph = xrr_screen_playhead_info(&left);
    char sc[32] = "";
    if (ph >= 0) snprintf(sc, sizeof sc, ", Playhead %s", left ? "LEFT" : "CENTRE");   /* d31 */
    snprintf(out, n, "%s, Waveform %s, Song list %s%s", mn_shown && m >= 0 && m < 2 ? V[m] : "nothing of ours shown",
             w < 0 ? "not available" : xrr_wave_word(xrr_wave_look()), mn_brw_mods ? "ExtendRR" : "STOCK", sc);
}

static int menu_init(void)
{
    if (xrr_onkey_install() != 0) { xrr_log("MENU_REFUSED KeyManager::onKey not stock -- no menu"); return -1; }
    both_start();
    xrr_onkey_subscribe(mn_menu_key);
    xrr_onkey_answers(mn_answers_box);
    if (!xrr_onkey_claim || xrr_onkey_claim(shift_watch)) xrr_log("SHIFT_SHEET not there: no place to see the keys");
    xrr_cpu_state_provider(cpu_state);
    splash_early();
    mn_brw_mods = mn_cfg_brw = screens_list(); mn_screens = screens_extendrr(); keyrule_follow(); callkeys_follow();
    { char f[128]; if (xrr_cfg("menu_fb", f, sizeof f) && f[0] == '/') rrp_fb1_set_device(f); }
    pthread_t th;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, menu_thread, NULL) != 0) { xrr_log("MENU thread failed"); return -1; }
    mn_menu_up = 1;
    xrr_log("MENU ready: %sMENU, or hold INFO for %d ms, to open; Song list = %s", xrr_screen_keys() ? "" : "SHIFT + ", INFO_HOLD_MS, mn_brw_mods ? "ExtendRR" : "STOCK");
    return 0;
}

const xrr_module xrr_mod_menu = { "menu", 1, menu_init, both_poll, 0 };
