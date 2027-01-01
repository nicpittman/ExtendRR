/* keyrule.h -- ExtendRR: whose the keys for a screen are, and a stock page as a visit (keyrule.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * THE RULE, for MENU, BROWSE, TAG LIST, INFO, TAG TRACK and TRACK MARK, on every screen: the key alone is ours, SHIFT + the key is stock.
 * Setting `screen_keys` = extendrr (default) / stock: SHIFT + the key is ours, the key alone is stock (as before the rule).
 * (`keys` was taken: that is how a song's key is written.)
 *
 * SCREEN BY SCREEN: menu_screen, info_screen, tag_list = stock and browser = stock (BROWSE, USB 1 and 2) turn that one key round while
 * the rule holds: alone it is the player's, with SHIFT ours. With a screen of ours open all keys are what they are there.
 */
#ifndef XRR_KEYRULE_H
#define XRR_KEYRULE_H

#include "../../ask/keys.h"          /* xrr_screen_keys, xrr_key_alone, visit_begin: for other modules too */

void keyrule_follow(void);                       /* menu thread: the settings may have changed */
int  keyrule_for(unsigned id);                   /* 1 = that key opens a screen: MENU, BROWSE, TAG LIST, INFO */
int  keyrule_alone(unsigned id);                 /* any thread: 1 = this key's screen is ours, 0 = its screen is on STOCK */

/* CUE/LOOP CALL < and > (callkeys.c). _follow, menu thread: the settings may have changed. _key, key thread: 1 = ours, and its panel comes or goes */
void callkeys_follow(void);
int  callkeys_key(unsigned id, unsigned ch, unsigned op, int shift);

/* A visit (visit_begin, VISIT_: ask/keys.h) */
int  visit_on(void);                             /* any thread */
void visit_key(unsigned id, unsigned op);        /* key thread: a key during a visit, for how it ends */
void visit_end(const char *why);                 /* any thread: over, and nowhere to go back to */
int  visit_back(void);                           /* key thread, BACK goes down: 1 = to our menu, whose page this is: the player's BACK does nothing here */
int  visit_tick(long now);                       /* menu thread, every tick: VISIT_LIST or VISIT_MENU once, when it was left and that is to open again */
#endif
