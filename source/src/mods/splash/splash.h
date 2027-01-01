/* splash.h -- ExtendRR: the start animation, and the small card (splash.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: splash = explode (default, also without the line) | transform | load | page turn | simple | instant; `on` and `off` of an older file are transform and instant.
 *           splash_length = short | normal | long (default, also without the line)
 *           splash_playing = full (default) | simple | none: what comes instead while a song plays
 * At power-on it waits for a message of the player's and for time to spare on its core, and comes before the tips and a menu that was asked for
 * meanwhile. Only a touch, a warning or a question of the player's, and both SHIFT end it. The log has a line for each reason.
 */
#ifndef XRR_SPLASH_H
#define XRR_SPLASH_H
#include <stdint.h>
#include "../../ask/look.h"

enum { SPLASH_INSTANT, SPLASH_SIMPLE, SPLASH_LOAD, SPLASH_TRANSFORM, SPLASH_EXPLODE, SPLASH_PAGE };      /* in the order of the row in the menu; from LOAD on it is a film */
int  splash_which(void);                         /* what `splash` says now */
/* ---- the menu's thread: it has the plane, and all of this ---- */
void splash_early(void);                         /* at the start: a view that opens now waits for the animation */
void splash_tick(long now, int shown, const menu_look *look);      /* every tick. shown: something of ours is open, it waits */
int  splash_first(void);                         /* 1 = the one at power-on is about to come, or runs and nobody touched anything since: what was asked for before it comes after it */
int  splash_up(void);                            /* 1 = it has the plane */
int  splash_rest(void);                          /* 1 = it is over, and nothing is to come */
void splash_hide(const char *why);               /* now. What is next is there when it returns */
void splash_never(const char *why);              /* the same, and one that still waits does not come */
void splash_again(long now);                     /* Info, PUSH */
/* All mods is about to be switched in the menu, which is up: from this screen to the one after it. 1 = it runs, and the menu is to close; 0 = no picture for it */
int  splash_switch(int on);
/* All mods is on again with both SHIFT, and nothing of ours is open any more: the same film. Its setting: splash_shift = on (default) | off.
 * 1 = it runs, 0 = no picture for it. SHIFT does not end it: it is still held */
int  splash_shift(void);
/* ---- the key thread, every key, before anyone keeps it ---- */
void splash_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b);

/* ---- splash_shot.c ---- */
int  splash_shot(uint16_t *img);                 /* 800 x 480: what the screen shows. 0 = done */
const char *splash_shot_said(void);              /* a line for the log about the last one, for when nothing runs any more; NULL = none */
/* ---- splash_card.c ---- */
#define CARD_W 400
#define CARD_H 208
void splash_card(uint16_t *px, long el, long of, int loaded, int refused);
#endif
