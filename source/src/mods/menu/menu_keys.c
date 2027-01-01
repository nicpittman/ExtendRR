/* menu_keys.c -- ExtendRR: the keys of the menu and of our song list. All of it runs on the player's key thread and does no more than
 * note what was pressed; the menu thread (menu.c) does the work. Which key does what: the head of menu.c, and keyrule.h.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../ask/menu.h"
#include "../cdjview/cdjview.h"
#include "../automix/automix_keys.h"
#include "../browse/browse.h"
#include "../../ask/listen.h"
#include "../deckc/deckc.h"
#include "../../ask/warn.h"
#include "../../platform/stockui.h"
#include "../../platform/stockkey.h"
#include "filled.h"
#include "home.h"
#include "aside.h"
#include "keyrule.h"
#include "../../ask/saveline.h"
#include "../../ask/tree.h"
#include "shift.h"
#include "menu_in.h"

XRR_MAY_LACK(xrr_automix_knob);       /* automix/automix_keys.h: its window offers a choice */
XRR_MAY_LACK(xrr_automix_back);       /* the same: this BACK folds that window */
XRR_MAY_LACK(xrr_listen_key);       /* ask/listen.h */
XRR_MAY_LACK(xrr_tag_deck_key);       /* the key thread: TAG TRACK is for the song on the deck (../browse/taglist_deck.c) */
XRR_MAY_LACK(xrr_upnext_stock_key);       /* the key thread: SHIFT + TAG TRACK is for the player's own list of songs */
XRR_MAY_LACK(xrr_deckc_list_load);
XRR_MAY_LACK(xrr_brw_upnext);
XRR_MAY_LACK(xrr_brw_sort);
XRR_MAY_LACK(xrr_brw_go);
XRR_MAY_LACK(xrr_warn_tells);
XRR_MAY_LACK(xrr_brw_knob_down);       /* ../browse/browser_keys.c: on the map of GALAXY the knob is pressed, turned now it is up and down */

int mn_told(int what, int msg) { return xrr_warn_tells && xrr_warn_tells(what, msg) && rrp_fb1_sign_room(); }
int mn_box_up(void)
{
    int b = rrp_stock_box(), l = rrp_stock_line();
    return (b > 0 && !mn_told(1, b)) || (l > 0 && (l < 200 || l > 211));      /* a number of the bar that nobody knows: as careful as with a question */
}

volatile int mn_open;                  /* keys go to the menu (key thread sets 1, menu thread 0) */
volatile int mn_shift[3];
static volatile int g_cap[2];                /* [0] browse push, [1] BACK: this press is the menu's */

volatile unsigned mn_nheld;            /* keys held back (for the log) */
volatile long mn_beat;
volatile long mn_info_down;            /* INFO went down at (ms) and it is not settled yet; 0 = it is. Whoever takes it (exchange) decides */
volatile int mn_info_tap;              /* this press of it is a tap however long: MENU alone is ours, so holding INFO does not open the menu (one job for each key) */
volatile int mn_info_no;               /* a hold could not open the menu: INFO is stock until the menu opens again */
volatile int mn_all_on = 1;            /* All mods, for the key thread */
volatile int mn_mode;                  /* while mn_open: 0 = menu, 1 = MODS browser (set by the key thread) */
volatile int mn_brw_mods;              /* Song list: 0 STOCK, 1 ExtendRR */
volatile int mn_screens;               /* All screens = ExtendRR (screens.h), for the key thread */
volatile long mn_menu_down;            /* MENU opened the menu at (ms) and is still held; 0 = not */
volatile int mn_brw_failed;            /* the browser couldn't be shown: the next BROWSE is the player's, then ours is tried again */
/* Last values read from ExtendRR.txt (menu thread after init). */
int mn_cfg_brw = -1;
rrp_nap_t mn_nap;
volatile long mn_stirred;
void mn_stir(void) { mn_stirred = xrr_now_ms(); rrp_nap_end(&mn_nap); }

/* single producer (key thread) / single consumer (menu thread) */
rrp_evq mn_q;

/* INFO, on the key thread (see the top of this file). Returns what the core is to do with the key. Every press ends as one of
 * these, with a line in the log: the player's at once, handed over as a tap, or the menu's. */
static int info_key(unsigned op, int sh, int rule, int stock)      /* rule: without `sh` it is ours; stock: this press is the player's, with SHIFT or on its own page */
{
    enum { STOCK, WAITS, CLOSES };
    static int mine;                              /* this press, until it is let go */
    static long down;
    long now = xrr_now_ms();
    if (op == RRP_OP_DOWN) {
        int lost = mine == WAITS && __atomic_exchange_n(&mn_info_down, 0, __ATOMIC_ACQ_REL) != 0, silent = now - mn_beat > 1500;
        if (lost) xrr_log("MENU_KEY INFO again and never let go: the press before is handed to the player as a tap");
        if (mn_open && mn_mode == 0 && !stock) {
            mine = CLOSES;
            ev_push(EV_INFO, 0);
            xrr_log("MENU_KEY INFO with the menu open: the guide about this row, kept from the player");
        } else {
            int shifted = sh || stock;
            mine = shifted || silent || mn_info_no || !mn_all_on ? STOCK : WAITS;
            down = now ? now : 1;
            mn_info_tap = rule && xrr_key_alone(RRP_KEY_MENU);          /* menu_screen = stock: MENU alone is the player's, and holding INFO opens ours */
            mn_info_down = shifted || silent || mn_info_no ? 0 : down;
            if (mine == STOCK) xrr_log("MENU_KEY INFO straight to the player (%s)", shifted ? mn_shift[1] || mn_shift[2] ? "SHIFT" : "a stock page" : silent ? "the menu does not answer" : mn_info_no ? "the menu could not open" : "all mods off");
        }
        return (mine != STOCK) | (lost ? XRR_KEY_TAP : 0);
    }
    if (op != RRP_OP_UP && op != RRP_OP_CANCEL) return mine != STOCK;
    int was = mine, waits = __atomic_exchange_n(&mn_info_down, 0, __ATOMIC_ACQ_REL) != 0;
    mine = STOCK;
    if (was != WAITS) return was == CLOSES;
    if (!waits) { xrr_log("MENU_KEY INFO let go after %ld ms: the hold opened the menu, kept from the player", now - down); return 1; }
    int list = mn_open && mn_mode == 1;
    if (list && xrr_browser_info_tap && xrr_browser_info_tap()) { xrr_log("MENU_KEY INFO tap of %ld ms: the song list's own", now - down); return 1; }
    if (!list && xrr_cdjview_info_tap && xrr_cdjview_info_tap()) { xrr_log("MENU_KEY INFO tap of %ld ms: the view's own", now - down); return 1; }
    if (rule) {
        xrr_say("SHIFT + INFO");
        xrr_log("MENU_KEY INFO tap of %ld ms: showing SHIFT + INFO for stock details", now - down);
        return 1;
    }
    if (list) ev_push(EV_CLOSE, WHY_TOP_ROW);     /* a top-row button, as BROWSE */
    xrr_log("MENU_KEY INFO tap of %ld ms: handed to the player", now - down);
    return 1 | XRR_KEY_TAP;
}
static int g_box_cap;                    /* a key that is kept, because the player's box is up */
static int brw_open_key(int how)
{
    if (mn_open) ev_push(EV_CLOSE, WHY_TOP_ROW | WHY_NEXT);    /* the menu was up */
    mn_mode = 1; mn_open = 1;
    ev_push(EV_BOPEN, how);
    int k = home_key();
    return k ? k : 1;
}
int xrr_menu_stem_songs(void) { if (!mn_all_on || !mn_brw_mods || !xrr_browse_running()) return 0; brw_open_key(OPEN_STEMS); return 1; }      /* key thread: menu.h */
/* BACK with nothing of ours open. SHIFT + BACK always ends on the decks (home.h); alone it is the player's, but not under a view:
 * on the PLAY screen it opens the player's list, which nobody asked for there (the view says how to leave it). 0 = the player's */
/* A game or the demo has the whole screen AND is on it. While the player's own list, menu or a message of its is up, they are hidden (cdjview.c,
 * elsewhere()): the knob, BACK and TAG TRACK are the player's then. Cannot tell = as if they were on it */
static int lent_up(void) { return xrr_cdjview_lent() && rrp_stock_play_screen() != 0 && (rrp_stock_screen() < 0 || rrp_stock_screen() == (int)UIB_MODE_PLAY); }
static int back_key(int sh)
{
    if (!mn_all_on || !shift_free()) return 0;
    if (sh) return home_key();
    if (rrp_fb1_black_up()) return 1;             /* the black screen: the key wakes it, and that is all */
    if (xrr_cdjview_shows_any() || lent_up()) return 1;
    /* on the stock PLAY screen it opens the list: ours, where BROWSE does too (keyrule.h) */
    if (!mn_brw_mods || !xrr_browse_running() || mn_box_up() || rrp_stock_play_screen() != 1 || rrp_stock_grid() == 1 || xrr_now_ms() - mn_beat > 1500 || !xrr_screen_keys()) return 0;
    /* a full-screen box of ours covers the view, or Automix' window is up: BACK is theirs, they hear it as well. One press, one thing */
    if (xrr_box_up() || (xrr_automix_back && xrr_automix_back()) || (xrr_automix_knob && xrr_automix_knob(0))) return 1;
    return brw_open_key(0);
}

/* Key thread. MENU alone opens our menu (keyrule.h). Where the rule does not hold only over our list, under which the player's would open */
static int menu_ours(int rule, int brw, int alive)
{
    return mn_all_on && alive && !mn_box_up() && (rule || (mn_screens && brw && shift_free()));
}
/* Key thread. SHIFT + a key for a screen: the player gets it, ours goes, and its page is a visit */
static int stock_key(unsigned id, int from)
{
    const int alone = !mn_open && !keyrule_alone(id);              /* that screen is on STOCK: no SHIFT was needed */
    visit_begin(from);
    if (mn_open) ev_push(EV_CLOSE, WHY_STOCK);
    xrr_log("MENU_KEY %s%s: stock", alone ? "" : "SHIFT + ", id == RRP_KEY_MENU ? "MENU" : id == RRP_KEY_BROWSE ? "BROWSE" : id == RRP_KEY_TAGLIST ? "TAG LIST" : id == RRP_KEY_INFO ? "INFO" : "USB");
    return 1;
}

/* Push, turn and BACK are the answer to the player's box, past everybody (xrr.h). With SHIFT held it is also the way to the decks */
int mn_answers_box(void)
{
    int up = mn_box_up();
    if (up && (mn_shift[1] || mn_shift[2])) aside_end("SHIFT: to the decks");
    return up;
}

/* Key thread (uif::IKeyManager::onKey, before stock). 1 = hold back, or what xrr.h has for the player to get in its place. */
int mn_menu_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    if (id == RRP_KEY_USBSTOP && op == RRP_OP_DOWN && savelog_line_usbstop) savelog_line_usbstop();
    if (op != RRP_OP_ANALOG) mn_stir();                              /* knobs and faders move all the time; what they are to show says so itself */
    if (id == RRP_KEY_SHIFT) rrp_shift_track(mn_shift, ch, op);
    if (shift_key(id, ch, op, b, mn_open, mn_all_on && xrr_now_ms() - mn_beat <= 1500)) { mn_nheld++; return 1; }
    if (id == RRP_KEY_SHIFT) { mn_all_on = xrr_mods_on(); return 0; }      /* both of them may just have switched it, and the menu's thread may hang */
    if (mn_open) {                     /* watchdog: never keep the knob if the menu thread is stuck */
        long now = xrr_now_ms();
        if (now - mn_beat > 1500) {
            mn_open = 0;
            xrr_log("MENU_RELEASED by the key thread (menu thread %ld ms silent) -- knob and BACK stock", now - mn_beat);
        }
    }
    int open = mn_open, brw = open && mn_mode == 1, sh = mn_shift[1] || mn_shift[2], alive = xrr_now_ms() - mn_beat <= 1500;
    if (op == RRP_OP_DOWN && ((id >= RRP_KEY_SRC_FIRST && id <= RRP_KEY_MENU) || id == RRP_KEY_LOAD)) home_forget();
    /* rule: these keys alone are ours, with SHIFT stock. st: a stock page is up that was asked for, so they are all stock (where the rule
     * does not hold SHIFT + MENU stays ours). Only a press asks: whose it is stays until it is let go */
    const int own = keyrule_for(id) || id == RRP_KEY_TAGTRACK || id == RRP_KEY_USB1 || id == RRP_KEY_USB2, rule = own && alive && xrr_screen_keys();
    if (visit_on() && op != RRP_OP_ANALOG && op != RRP_OP_TURN) visit_key(id, op);
    aside_key(id, op, sh);
    const int turned = rule && !open && !keyrule_alone(id);       /* its screen is on STOCK: from here on `sh` says that the stock one is wanted, for this key */
    if (turned) sh = !sh;
    int st = visit_on() && (turned ? sh : !sh || rule);
    if (!st && op == RRP_OP_DOWN && rule && sh && id != RRP_KEY_TAGTRACK && !mn_box_up()) st = stock_key(id, brw ? VISIT_LIST : open ? VISIT_MENU : VISIT_DECKS);
    if (id == RRP_KEY_USB1 || id == RRP_KEY_USB2) {               /* our list, at that stick, also while it is being read. The player's own never by itself: one without a library has a row in ours that leads there */
        static volatile int cap_u[2];
        const int two = id == RRP_KEY_USB2;
        if (rrp_press(&cap_u[two], op, op == RRP_OP_DOWN && !st && rule && (mn_brw_mods || turned) && xrr_browse_running() && !mn_box_up() && home_browse(1)))
            return op == RRP_OP_DOWN ? brw_open_key(two ? OPEN_USB2 : OPEN_USB1) : 1;
    }
    if (rule && !st && !sh && op == RRP_OP_DOWN && !open && mn_box_up() && id != RRP_KEY_TAGTRACK) {       /* its box is answered with PUSH or BACK; a page over it nobody asked for */
        xrr_log("MENU_KEY %04x: the player shows box %d, message %d: kept from it", id, rrp_stock_box(), rrp_stock_line());
        g_box_cap = id;
    }
    if (g_box_cap == id) { if (op == RRP_OP_UP || op == RRP_OP_CANCEL) g_box_cap = 0; mn_nheld++; return 1; }
    if (id == RRP_KEY_BROWSE) {                                   /* d18: BROWSE opens our browser (Song list = ExtendRR) */
        static volatile int cap_b;
        int ours = op == RRP_OP_DOWN && !st && (turned ? !sh : mn_brw_mods) && alive && xrr_browse_running() && !mn_box_up() && home_browse(rule);
        if (ours && !brw && mn_brw_failed) ours = mn_brw_failed = 0;
        /* with our list open it only closes that: the player would open its own list, which nobody asked for. Press to release is ours */
        if (rrp_press(&cap_b, op, op == RRP_OP_DOWN && !st && (brw || ours))) {
            mn_nheld++;
            if (op == RRP_OP_DOWN && brw) ev_push(EV_CLOSE, WHY_TOP_ROW);
            else if (op == RRP_OP_DOWN) return brw_open_key(0);
            return 1;
        }
    }
    if (id == RRP_KEY_KNOB || id == RRP_KEY_BACK) {
        int k = id == RRP_KEY_BACK;
        if (op == 4) {                                            /* knob turn */
            if (!open) return lent_up();                          /* under a game or the demo nobody sees the player's zoom */
            int d = *(const int32_t *)(b + 12);
            if (brw && xrr_brw_sort && (sh || (xrr_brw_knob_down && xrr_brw_knob_down()))) ev_push(EV_BSORT, d > 0 ? 1 : -1);
            else ev_push(!brw && sh ? EV_STURN : EV_TURN, d > 100 ? 100 : d < -100 ? -100 : d);   /* the browser uses the speed (+-1/10/20), and a row with a percentage */
            mn_nheld++;
            return 1;
        }
        int home = !k || op != RRP_OP_DOWN || open ? 0 : !st ? back_key(sh) : !sh && visit_back() ? rrp_stock_screen() > 1 ? home_key() : 1 : 0;
        if (home && sh) visit_end("SHIFT + BACK");
        if (!rrp_press(&g_cap[k], op, open || home)) return 0;    /* owner of this press */
        if (home) { mn_nheld++; return home; }
        if (k && !open) return 1;                                 /* the rest of such a press */
        if (k && op == 0 && sh) {         /* SHIFT + BACK leaves, here too: all of it, not one level, and what the player has under it */
            ev_push(EV_CLOSE, WHY_SHIFT_BACK);
            mn_nheld++;
            home = home_key();
            return home ? home : 1;
        }
        if (op == 0) ev_push(k ? EV_BACK : brw && sh && xrr_brw_go ? EV_BGO : EV_PUSH, 0);
        mn_nheld++;
        return 1;
    }
    if (id == RRP_KEY_MENU) {
        /* d28: MENU, or where the rule does not hold SHIFT (either deck) + MENU, opens the MODS menu over the player view,
         * or closes it when the menu is open. The press and its release are kept
         * from the player. Held, it goes on to Player settings, as the
         * player's goes on to UTILITY: menu_thread. The
         * owner is decided on the press: SHIFT let go before MENU's release still
         * keeps the release. Stock (CODE, rbp 1.08): the MENU key never asks
         * isShifted() (that answers only for deck-channel keys), so SHIFT + MENU
         * is a plain MENU press in stock. UTILITY opens on the MENU hold (330 ms),
         * not the press, so a quick SHIFT + MENU never reached
         * it; keeping the hold too covers a slow press. */
        static volatile int cap_m;
        if (op == RRP_OP_UP || op == RRP_OP_CANCEL) mn_menu_down = 0;
        if (rrp_press(&cap_m, op, op == RRP_OP_DOWN && !st && (sh || (open && !brw) || menu_ours(rule, brw, alive)))) {      /* with the menu open alone too: it closes, as with INFO, and that is all */
            if (op == RRP_OP_DOWN) {
                if (open && mn_mode == 0) {
                    ev_push(EV_CLOSE, WHY_SHIFT_MENU);
                    xrr_log("MENU_KEY %sMENU: closes the menu (kept from the player)", sh ? "SHIFT + " : "");
                } else if (mn_box_up()) xrr_log("MENU_KEY SHIFT + MENU: the player's box %d is up, no menu over it (kept from the player)", rrp_stock_box());      /* to the player it would be an answer */
                else {
                    mn_mode = 0; mn_open = 1;               /* from the player view or the MODS browser */
                    ev_push(EV_OPEN, sh ? 2 : 3);
                    mn_menu_down = xrr_now_ms();
                    xrr_log("MENU_KEY %sMENU: opens the menu (kept from the player)", sh ? "SHIFT + " : "");
                }
            }
            mn_nheld++;
            return 1;
        }
    }
    if (id == RRP_KEY_TAGLIST) {
        /* TAG LIST (SHIFT + it where the rule does not hold): our list at UP NEXT, and once more back to where it was. Where that cannot be, the key is the player's */
        static volatile int cap_t;
        if (rrp_press(&cap_t, op, op == RRP_OP_DOWN && !st && (rule || (sh && shift_free())) && xrr_brw_upnext && (brw || ((rule || !open) && alive && mn_all_on && xrr_browse_running() && !mn_box_up())))) {
            mn_nheld++;
            if (op == RRP_OP_DOWN && brw) ev_push(EV_BUP, 0);
            else if (op == RRP_OP_DOWN) return brw_open_key(2);
            return 1;
        }
    }
    if (id == RRP_KEY_TAGTRACK) {
        /* With our list open the player would tag the song under the cursor of its own list behind it, so the press is kept, and
         * the song goes to UP NEXT or out of it. In the player's own list TAG TRACK alone does the same (with SHIFT where the rule does
         * not hold), if that is a list of songs (xrr_upnext_stock_key). Everything else is the player's. */
        static volatile int cap_a;
        if (rrp_press(&cap_a, op, op == RRP_OP_DOWN && !st && (brw || lent_up() || (sh == !rule && !open && mn_all_on && shift_free() && alive &&
                                                                xrr_upnext_stock_key && xrr_upnext_stock_key()) ||
                                                        (!sh && rule && !open && mn_all_on && !mn_box_up() && xrr_tag_deck_key && xrr_tag_deck_key())))) {      /* on the decks: the loaded song */
            if (op == RRP_OP_DOWN && brw) ev_push(EV_BTAG, sh);
            mn_nheld++;
            return 1;
        }
    }
    if (id == RRP_KEY_DECKSELECT) {                               /* on a page that has one deck at a time */
        static volatile int cap_d;
        if (rrp_press(&cap_d, op, open && !brw && filled_wants_deck())) {
            if (op == RRP_OP_DOWN) ev_push(EV_DECK, sh);
            mn_nheld++;
            return 1;
        }
    }
    if (id == RRP_KEY_INFO) return info_key(op, sh, rule, st);
    if (id == RRP_KEY_LOAD && (ch == 1 || ch == 2)) {         /* LOAD 1 / LOAD 2 */
        static volatile int cap_load[3];
        if (rrp_press(&cap_load[ch], op, brw)) {              /* d18: LOAD in the browser loads its track */
            if (op == 0) { ev_push(EV_LOAD, (int)ch | (!sh ? 0 : xrr_deckc_list_load ? 8 : 4)); mn_nheld++; }     /* SHIFT: 8 = for deck 3; without that module 4 = and close the list, as SHIFT + PUSH */
            return 1;
        }
    }
    if (xrr_listen_key) {                                     /* held in our list: the song in the headphones. A short press goes on when it is let go */
        const int l = xrr_listen_key(id, ch, op, brw && !sh);
        if (l) { mn_nheld++; return l == 2 ? 1 | XRR_KEY_TAP : 1; }
    }
    if (id == RRP_KEY_CALLPREV || id == RRP_KEY_CALLNEXT) {   /* one of our panels, which is over the decks */
        int k = callkeys_key(id, ch, op, sh);
        if (k && op == RRP_OP_DOWN && open) ev_push(EV_CLOSE, WHY_PANEL);
        return k;
    }
    if (open && op == 0 && id != RRP_KEY_LOAD) { int w = rrp_close_key(id); if (w) ev_push(EV_CLOSE, w); }      /* LOAD: the song comes under the menu, which stays */
    return 0;
}
