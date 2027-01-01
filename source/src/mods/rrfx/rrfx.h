/* rrfx.h -- ExtendRR: public interface of the Beat FX (RRFX) module (src/mods/rrfx).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_RRFX_H
#define XRR_RRFX_H
#include <stddef.h>
#include <stdint.h>

/* <0 = module not running. *type = Beat FX in effect (1..8, see
 * xrr_rrfx_name; 2 = TRANS also while one of ours plays in its place), *on = 1 when the 8-type gesture is active. */
int   xrr_rrfx_info(int *type, int *on);
const char *xrr_rrfx_name(int type);             /* 1 .. 8 and XRR_RRFX_GATE .. */
unsigned xrr_rrfx_moves(void);                   /* how often the Beat FX switch was moved, or its place got another effect: whoever plays in its place makes way */
int   xrr_rrfx_set_type(int type);               /* applies on the message thread */
/* The switch's three places as a bank, like those of the Color FX: STOCK = as printed on the unit, bit for bit the player's own; BANK 2, 3, 4 = the
 * others of a Pioneer mixer, each effect once; MY BANK = what the settings beatfx_echo, .._reverb, .._flanger say. A file that has one of the three
 * starts with it. RAM only, the settings stay. Any thread; it counts within 250 ms, also for the place the switch stands at */
#define XRR_RRFX_BANKS 5
#define XRR_RRFX_MINE  4
/* what a place can play beside the player's 1 .. 8: four effects of the FX page (beatx/fx_play.c plays them, the player stands on TRANS then) */
enum { XRR_RRFX_GATE = 9, XRR_RRFX_REVROLL, XRR_RRFX_FILTER, XRR_RRFX_CRUSH, XRR_RRFX_TYPES };
int   xrr_rrfx_bank(void);
int   xrr_rrfx_set_bank(int bank);
int   xrr_rrfx_mine(void);                       /* 1 = the settings say something of their own */
int   xrr_rrfx_wants(int bank, int place);       /* place 0 ECHO, 1 REVERB, 2 FLANGER: the effect the bank has there, a number as in xrr_rrfx_name */
int   xrr_rrfx_place(int bank, int place);       /* and what is heard there: without the FX page its four are not there, then the place's own */
const char *xrr_rrfx_where(int place);           /* "ECHO" */
int   xrr_rrfx_here(void);                       /* the effect of ours that the place of the switch plays now, 0 = none: for whoever plays it */
int   xrr_rrfx_switch(int on);                   /* FX ON / OFF as the button does it, on the message thread */
int   xrr_rrfx_beat(int steps);                  /* BEAT, so many presses of its keys, < 0 = to the left; on the message thread */
int   xrr_rrfx_percent(int *is);                 /* 0 = read: what BEAT is with REVERB and PITCH */
int   xrr_rrfx_set_percent(int to);
int   xrr_rrfx_set_on(int on);                   /* off: back to the switch's type, gesture off */
int   xrr_beatfx_on(void);                       /* Beat FX switch: 1 on, 0 off, -1 unknown */
float xrr_beatfx_level(void);                    /* LEVEL/DEPTH as the player has it, 0 .. 1, also while FX is OFF; -1 unknown */

#endif
