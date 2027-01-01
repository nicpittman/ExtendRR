/* songlist_none.c -- ExtendRR host tests: the song list without the menu, the player's keys and the player's own list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A test turns its keys with t_keys and sees in t_left and t_stock what our list asked for.
 */
#include <stdint.h>
#include <stddef.h>
#include "../src/core/xrr.h"
#include "../src/platform/stockkey.h"
xrr_onkey_fn t_onkey;                            /* what the list put in front of the player's keys */
int t_keys = 1, t_tap[3], t_left, t_stock, t_can = 1, t_stick[2];
int xrr_onkey_claim(xrr_onkey_fn fn) { t_onkey = fn; return 0; }
int xrr_brw_keys(void) { return t_keys; }
void xrr_brw_key(int back) { t_tap[back]++; }
int xrr_brw_leave(const char *why) { (void)why; t_left++; return 1; }
int rrp_stock_can_open(int what) { (void)what; return t_can; }
int rrp_stock_open(int what) { (void)what; t_stock++; return t_can > 0 ? 0 : -1; }
int rrp_media_state(int kind) { return kind == 2 || kind == 3 ? t_stick[kind - 2] : 0; }
/* the tag list's file (taglist_file.c), as if it was on the stick already */
int t_tag_state = 1, t_tag_why;
void brw_tag_start(void) { }
int brw_tag_state(void) { return t_tag_state; }
int brw_tag_why(void) { return t_tag_why; }
#ifndef FAVS_REAL                                /* host_songlist2_test.c has the real one, favs_file.c */
int brw_fav_state(void) { return t_tag_state; }
int brw_my_state(void) { return t_tag_state; }
int brw_my_why(void) { return 0; }
#endif
