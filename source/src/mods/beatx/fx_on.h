/* fx_on.h -- ExtendRR: the player's Color FX, for the FX page. One effect on at a time is what the page is for: it shows a Color FX that
 * is on beside the Beat FX, and switches it off.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_ON_H
#define XRR_FX_ON_H
#include <stddef.h>

int  fx_color_check(void);                           /* at the start: 1 = the player's calls are as known. 0: the page leaves the Color FX alone */
int  fx_color_on(void);                              /* which one is on, by the player's number 1 .. 4; 0 = none. Any thread */
void fx_color_set(int type);                         /* that one on both decks, as its button does it */
int  fx_color_button(int i);                         /* the number of the one on button i: 0 DUB ECHO, 1 PITCH, 2 NOISE, 3 FILTER */
void fx_color_off(void);                             /* on both decks, as the player's own button does it */
/* all there are: the player's four, then those of the banks 2 to 4. A page shows them side by side, so nobody has to know in which bank one is */
int  fx_color_all(char name[][14], int *on);         /* how many can be chosen now: 0, 4 or 16. *on: 1 + the one that is on, 0 = none */
int  fx_color_go(int k);                             /* that one: its bank comes into the buttons first, or MY BANK plays it. -> the number of its button */
void fx_color_home(void);                            /* often: MY BANK had to go for one of them, that one is off again: MY BANK is back */
int  fx_color_knob(int ch, int *at);                 /* 1 = *at is where the COLOR knob of channel 0 / 1 stands: -100 .. 100, 0 = in the middle, where nothing is heard. 0 = it cannot be read */
void fx_color_name(int type, char *o, size_t cap);   /* as it is called in the bank that is in the buttons now. Not on the key thread */
#endif
