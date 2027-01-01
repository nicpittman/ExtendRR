/* menu_in.h -- ExtendRR: the menu, for its own files only (menu.c, menu_keys.c, menu_says.c, menu_info.c).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * menu.c has the pages, the picture and the thread. The keys come in on the player's key thread (menu_keys.c) and go to the menu thread
 * through one queue, mn_q. What other modules want to have on the screen is in menu_says.c, the numbers on Info in menu_info.c.
 */
#ifndef XRR_MENU_IN_H
#define XRR_MENU_IN_H
#include "../../core/xrr.h"
#include "../../platform/display.h"
#include "../../platform/input.h"
#include "../../platform/nap.h"
#include "../../ask/full.h"
#include "../../ask/look.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"

/* ------------------------------- keys ------------------------------------ */


enum { EV_OPEN = 1, EV_CLOSE, EV_TURN, EV_PUSH, EV_BACK, EV_LOAD, EV_BOPEN, EV_BTAG, EV_BUP, EV_BSORT, EV_BGO, EV_STURN, EV_DECK, EV_INFO };
#define WHY_TOP_ROW 4
#define WHY_SHIFT_MENU 5
#define WHY_SHIFT_BACK 6
#define WHY_STOCK 7
#define WHY_PANEL 8
#define WHY_NEXT 0x100                   /* with it: another one of ours opens at once (menu_end) */
/* The menu thread looks around every 15 ms; with nothing of ours up and no key for 2 s every 50 ms, and a key ends that at once.
 * Any thread: something is there for it. What is new in its loop and does not begin with a key has to say so here */
#define REST_MS    50
#define REST_AFTER 2000
#define ev_push(t, d) rrp_ev_push(&mn_q, (t), (d))
#define ev_pop(t, d) rrp_ev_pop(&mn_q, (t), (d))
/* Key thread. Our list opens, whatever is on the screen. Returns what the core is to do with the key: the player goes to its decks */
#define OPEN_USB1 5                      /* how: see open_view */
#define OPEN_USB2 6
#define OPEN_STEMS 7

/* ---- menu.c ---- */
extern const menu_look *mn_look;
extern int mn_page, mn_row[PG_ALL];  /* the open page, and each page's cursor (a row of settings.h's table). Menu thread only */
extern volatile int mn_shown;  /* fb1 shows something */
extern volatile int mn_ask_page, mn_ask_row;  /* xrr_menu_open_at: this page, and that row of it */
extern uint16_t mn_bpx[FM_W * FM_H];  /* that picture, a page's that has the whole screen (page.h), or the browser's: only one at a time */
extern int mn_shown_mode;  /* what fb1 shows: 0 menu, 1 MODS browser (d18) */
extern int mn_sheet;  /* SHIFT_ of shift.h: what a held SHIFT shows; over the list it is drawn into the list's picture */
int mn_plane_show(const rrp_view *v);
int mn_sign_up(void);

/* ---- menu_keys.c ---- */
int mn_told(int what, int msg);
int mn_box_up(void);
extern volatile int mn_open;  /* keys go to the menu (key thread sets 1, menu thread 0) */
extern volatile int mn_shift[3];
extern volatile unsigned mn_nheld;  /* keys held back (for the log) */
extern volatile long mn_beat;
extern volatile long mn_info_down;  /* INFO went down at (ms) and it is not settled yet; 0 = it is. Whoever takes it (exchange) decides */
extern volatile int mn_info_tap;  /* this press of it is a tap however long: MENU alone is ours, so holding INFO does not open the menu (one job for each key) */
extern volatile int mn_info_no;  /* a hold could not open the menu: INFO is stock until the menu opens again */
extern volatile int mn_all_on;  /* All mods, for the key thread */
extern volatile int mn_mode;  /* while mn_open: 0 = menu, 1 = MODS browser (set by the key thread) */
extern volatile int mn_brw_mods;  /* Song list: 0 STOCK, 1 ExtendRR */
extern volatile int mn_screens;  /* All screens = ExtendRR (screens.h), for the key thread */
extern volatile long mn_menu_down;  /* MENU opened the menu at (ms) and is still held; 0 = not */
extern volatile int mn_brw_failed;  /* the browser couldn't be shown: the next BROWSE is the player's, then ours is tried again */
extern int mn_cfg_brw;
extern rrp_nap_t mn_nap;
extern volatile long mn_stirred;
void mn_stir(void);
extern rrp_evq mn_q;
int mn_answers_box(void);
int mn_menu_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b);

/* ---- menu_says.c ---- */
void mn_bd_hide(const char *why);
extern const rrp_view *mn_pn;  /* the one on the screen */
void mn_pn_hide(const char *why);
extern volatile int mn_menu_up;
extern volatile unsigned mn_ro_req;
extern volatile long mn_ro_at;
extern int mn_ro_shown, mn_ro_failed;
extern unsigned mn_ro_seen, mn_ro_n, mn_ro_shows;
void mn_ro_hide(const char *why);
void mn_ro_tick(long now);
extern const char *mn_brw_leave;
extern int mn_brw_main;
void mn_pn_tick(long now);
void mn_bd_tick(long now);

/* ---- menu_info.c ---- */
extern char mn_info[N_INFO][48];
extern menu_mod mn_imod[XRR_MAX_MODULES];
extern int mn_nimod;
extern long mn_cpu_ms, mn_cpu_n;
extern int mn_cpu_part;
unsigned long mn_num(const char **p);
void mn_info_update(int first);

#endif
