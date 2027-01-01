/* stockui.h -- ExtendRR platform: what the player itself has on the screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player draws its warnings and errors on fb0. An opaque picture on fb1 hides them, and with
 * them the only sign that something went wrong. So whoever covers the whole screen has to ask.
 * Every answer is read from the words the player's own drawing code reads, so it is as early as the
 * player's screen. Any thread.
 */
#ifndef RRP_STOCKUI_H
#define RRP_STOCKUI_H

/* a message over the whole screen: its number, 0 = none, -1 = ExtendRR cannot tell */
int rrp_stock_message(void);
/* its two halves, which can be there both: the bar along the top (200 to 211), and the box in the middle, which may be a
 * question that waits for push or BACK */
int rrp_stock_line(void);
int rrp_stock_box(void);
/* the text the player shows over deck 0/1's part (an error with its number, "SYNC ON"): its
 * number, 0 = none, -1 = ExtendRR cannot tell */
int rrp_stock_deck_message(int deck);
/* 1 = the plain PLAY screen is up; 0 = another screen, or the menu over it; -1 = ExtendRR cannot tell */
int rrp_stock_play_screen(void);
/* the deck the player's own screen works on, 0 / 1: DECK 1/2 changes it, and so do LOAD and a track search. -1 =
 * ExtendRR cannot tell */
int rrp_stock_active_deck(void);
/* the number of its screen: 1 PLAY, 2 its song list, 3 TAG LIST, 4 track details, 6 UTILITY, 10 calibration; -1 = ExtendRR cannot tell */
int rrp_stock_screen(void);
/* 1 = its own menu window is up, over whichever screen that is */
int rrp_stock_menu(void);
/* 1 = it records to the stick, 0 = it does not, -1 = ExtendRR cannot tell */
int rrp_stock_records(void);
/* Bring back its PLAY screen from any of the others, without a key. It comes a moment later, on the player's own thread.
 * 1 = asked for, 0 = it is there already, -1 = not possible here: nothing was done */
int rrp_stock_home(void);
/* 1 = its BACK does nothing on the page that is up: UTILITY outside a list of values, the song list and TAG LIST at the top. 0 = it goes back
 * there, or another page is up, or its menu window. -1 = ExtendRR cannot tell */
int rrp_stock_back_dead(void);
/* all of it but the decks' texts: NULL = the plain PLAY screen and nothing over it; else what is up, or
 * that ExtendRR cannot tell */
const char *rrp_stock_elsewhere(void);
/* the same, but a message that told() says is told on our own screen does not count. box: 0 = the bar, 1 = the box */
const char *rrp_stock_elsewhere_but(int (*told)(int box, int msg));

#endif
