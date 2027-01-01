/* fx_btn.h -- ExtendRR: the row BUTTONS of the FX page: what the unit's own effect buttons play, changed there, and their banks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Eight tiles: DUB ECHO, PITCH, NOISE, FILTER as those four buttons play now; ECHO, REVERB, FLANGER as those three places of the Beat FX
 * switch play now; and the bank that the four buttons have. PUSH on one, TURN: the next choice, seen in the tile, PUSH: it is taken, BACK:
 * as it was. The banks 1 to 4 stay what they are: a button that is given another effect makes MY BANK of the four, and that is chosen.
 * The settings are those of the menu (colorfx_my_.., beatfx_..), so both always say the same.
 */
#ifndef XRR_FX_BTN_H
#define XRR_FX_BTN_H
#include "fx_bank.h"
struct fx_swap;

enum { FXBT_COLOR = 0, FXBT_BEAT = 4, FXBT_BANK = 7 };       /* the first of the four, of the three, and the last tile */
void fx_btn_look(struct fx_guest_bank *o, int cur);          /* every picture. cur: the tile the cursor is on, -1 = none. o->name "" = not there, warn 1 = one is being changed */
const char *fx_btn_of(int i);                /* what tile i is about, as it stands on the unit: "NOISE", "REVERB" */
int  fx_btn_there(int i);                    /* there is something to choose */
int  fx_btn_edit(void);                      /* the tile that is being changed, -1 = none */
void fx_btn_begin(int i);
void fx_btn_turn(int d);
void fx_btn_end(int take, char *said, size_t cap);           /* take 0 = as it was. said: what it did */
/* SHIFT + a pad of the page: 0 .. 3 the banks of the four buttons, the one that is on once more: MY BANK; 4 .. 7 those of the switch, in the same way */
void fx_btn_swaps(struct fx_swap *o);
int  fx_btn_swap(int pad, char *said, size_t cap);           /* -> the tile (FXT_) the cursor goes to, -1 = it stays */
int  fx_btn_beat(int i);                     /* i 0 .. 2: the effect of the page (FXT_) that this place of the switch plays */
#endif
