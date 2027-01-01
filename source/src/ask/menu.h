/* menu.h -- ExtendRR: what other modules may ask of the MODS menu (src/mods/menu).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_MENU_H
#define XRR_MENU_H
#include "../platform/display.h"
#include "../ui/say.h"          /* words, boxes and lines on the screen */

int  xrr_menu_stem_songs(void);     /* key thread, the Stems page: our song list opens with only the songs that have stems. 0 = it is the player's own that is set */
int  xrr_menu_list_open(void);                   /* only the MODS browser: it takes LOAD itself */
/* Menu thread: the buttons that light for the page of ours on top (PL_, lit by mods/pagelights), 0 = none of ours is */
enum { PL_BROWSE = 1, PL_TAGLIST = 2, PL_INFO = 4, PL_MENU = 8, PL_USB1 = 16, PL_USB2 = 32, PL_PREVIEW = 64, PL_PLAYS = 128 };      /* together: all that is lit */
int  xrr_menu_page(void);
/* The key rule (keyrule.h): 1 = MENU, BROWSE, TAG LIST, INFO, TAG TRACK, TRACK MARK alone are ours and stock with SHIFT; 0 = as before it.
 * It asks for a computer: at a press, not all the time. Any thread */
int  xrr_screen_keys(void) __attribute__((weak));
/* Opens the menu on a page (look.h PG_) with the cursor on that row of settings.h, -1 = its first. For a key a mod took: key thread only */
void xrr_menu_open_at(int page, int row);
/* Asked of another module, if the build has it, with every tick of the menu's thread: a line that has to be seen for as long as something is armed.
 * Below a box and a line, before a note. NULL = nothing; *changed = 1: draw it again */
const rrp_view *xrr_menu_sign(int *changed) __attribute__((weak));
int xrr_load_locked(void) __attribute__((weak));      /* the player's LOAD LOCK: a deck that plays takes no song. 1 on, 0 off, -1 not known */
#define XRR_FXPAGE_SIZE "all effects"     /* the FX page as delivered: "all effects", "with decks", "small" or "full screen". The line fx_page_size in config/ExtendRR.txt says the same */
const rrp_view *xrr_keep_stock_sign(int *changed) __attribute__((weak));  /* the last of them all, also with all mods off: which songs are in memory (keep/keep_sign.c) */
const rrp_view *xrr_fxpage_sign(int *changed) __attribute__((weak));      /* the same, after that one: an effect is on and the screen has no word of it */
/* Asked of another module, if the build has it. INFO was tapped (let go within half a second) while the MODS
 * browser is open: called once for it, on the player's key thread, so be quick and wait for nothing. 1 = done,
 * the list stays open and the player never sees that INFO; 0 or no such function = the list closes and it is the player's. */
int  xrr_browser_info_tap(void) __attribute__((weak));
/* The same while CDJ View or VJ View shows, and no list and no menu: 1 = it showed or hid the loaded songs (cdjview_info.c) */
int  xrr_cdjview_info_tap(void) __attribute__((weak));
struct cdjv_guest;
int  xrr_cdjview_lent(void) __attribute__((weak));      /* RR Arcade or the demo has the whole screen, or is about to */
int  xrr_cdjview_shows(const struct cdjv_guest *g) __attribute__((weak));      /* NULL: CDJ View itself is on the screen */
/* our song list, which the menu draws. Any thread */
int  xrr_brw_keys(void);                         /* it is on the screen, has the keys, and its thread is alive */
void xrr_brw_key(int k);                         /* a tap: 0 the knob, 1 BACK, 2 a button of the top row that closes it */
int  xrr_brw_leave(const char *why);             /* menu thread: it closes; 1 = it will */
void xrr_brw_main(void);                         /* menu thread: the menu opens, and BACK there leads back here */
#endif
