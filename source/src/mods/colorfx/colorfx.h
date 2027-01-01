/* colorfx.h -- ExtendRR: public interface of the Color FX module (src/mods/colorfx).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_COLORFX_H
#define XRR_COLORFX_H
#include <stddef.h>
#include <stdint.h>

#define CFX_MAXOBJ       160           /* effect objects made at most: they are never freed; caps re-installs */

/* <0 = nothing installed (colorfx = off / stock / refused).
 * *bank 0..3, *banks = 1 if colorfx_bank2..4 are in use, *on = 0 while
 * switched off from the menu (stock effects in the slots). */
int   xrr_cfx_info(int *bank, int *banks, int *on);
/* Does PARAMETER (the AUX knob) change the Color FX that is on? The player's own Pitch and Noise have none. Any thread, no lock; as old as the last poll */
enum { CFX_HEARS_NO_FX, CFX_HEARS, CFX_HEARS_NOT_PITCH, CFX_HEARS_NOT_NOISE };
int   xrr_cfx_hears(void);
int   xrr_cfx_set_on(int on);
int   xrr_cfx_set_bank(int bank);
/* What a bank holds now, for the four Color FX buttons in the order they are held for banks 1-4:
 * fx[k] = the effect's name for a screen, or NULL = the button's own stock effect. -1 = nothing installed. */
#define XRR_CFX_BUTTONS 4
#define XRR_CFX_MINE    4             /* the bank behind the four: MY BANK, what the DJ put on each button (colorfx_my_echo .. colorfx_my_filter) */
int   xrr_cfx_bank_fx(int bank, const char *fx[XRR_CFX_BUTTONS]);
const char *xrr_cfx_button(int k);
/* What a button of MY BANK can play, for a list: 0 = its own stock effect, then every effect that the banks 1-4 have. n = how many;
 * the setting that button k has, its word for choice i, and which choice is set. Without banks there is only 0 */
int   xrr_cfx_choices(void);
const char *xrr_cfx_choice(int i, int show);            /* show 1: its name for a screen, "" = the stock one; 0: its word in ExtendRR.txt */
int   xrr_cfx_mine(int k);                              /* 0 = stock, or not one of them */
int   xrr_cfx_mine_set(int k, int i);                   /* it plays from now on, if MY BANK is chosen. An effect is on one button only: the two change places */

#endif
