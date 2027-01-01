/* listen.h -- ExtendRR, LISTEN: the song under the cursor in the headphones, before any deck has it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the screen and in the settings it is called PREVIEW (preview = on (default) / off; listen = in a file from before 27 December 2026). In our song list CUE/LOOP CALL > is held: the song plays from a good place, in the headphones
 * only; let go and it is gone. A short press of the key is what it was before: it goes on when it is let go. While it is held TURN jumps through the song. Others declare what they call weak.
 */
#ifndef XRR_LISTEN_H
#define XRR_LISTEN_H
#include <stdint.h>
#include "../ui/ui.h"

/* ---- key thread (../menu/menu.c) ---- */
int xrr_listen_key(unsigned id, unsigned ch, unsigned op, int list);         /* every key; list: our list has the keys, and no SHIFT. 1 = kept;
                                                                                2 = it was a short press: all of it is for whoever had it before */
int xrr_listen_here(int shift);          /* a press of the key now would be LISTEN's */
/* For one who takes the key before the menu does (deck 3, automix), with every event of it; waits: a word of its own for this side. 0 = as ever,
 * 1 = not now, 2 = it was a short press: now do all of it */
int xrr_listen_waits(int *waits, unsigned id, unsigned ch, unsigned op, int shift);

/* ---- the menu's thread (../browse/browser.c) ---- */
int xrr_listen_start(void);              /* the row Listen in the list's menu: it plays without a hand on the key, until PUSH, BACK, the key, LOAD, another row or no list. 1 = it does */
int xrr_listen_end(void);                /* PUSH, BACK (they come through the list, not xrr_listen_key): 1 = it played without a hand on the key, and stops */
int xrr_listen_lamp(void);               /* the rekordbox button: 0 = the player's, 1 = a press plays the song under the cursor, 2 = it plays */
int xrr_listen_hint(void);               /* 1 = the cursor rests on a song and nobody has used LISTEN yet: the headings may say how */
int xrr_listen_hint_draw(const ui_surface *s, int y, int r);   /* as xrr_listen_head; 0 = there is no room */
int xrr_listen_turn(int d);              /* TURN: 1 = it went to the song that is heard, not to the cursor */
int xrr_listen_tick(int song);           /* with every tick of the list; song: the cursor stands on one. 1 = draw again */
unsigned xrr_listen_mark(void);          /* what the row of the cursor shows, 0 = nothing. Another number: draw it again */
/* over the row at y, as ui_row left it: from x to its end r is ours */
void xrr_listen_row(const ui_surface *s, int x, int r, int y, int h, ui_ink in);
void xrr_listen_head(const ui_surface *s, int y, int r);      /* instead of the headings, 20 high, up to r: what the hands do meanwhile */
#endif
