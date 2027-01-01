/* live.h -- ExtendRR: rows of the MODS menu that ask a module, not ExtendRR.txt.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * settings.c's table has every row. One with an LV_ here is read and changed through the table of its feature
 * (live_row below; menu/live.c looks it up); the rest are settings by name. Menu thread only.
 */
#ifndef XRR_LIVE_H
#define XRR_LIVE_H
#include <stddef.h>
#include <stdint.h>
#include "playerset.h"

enum { LV_NONE, LV_STYLE, LV_AUXKNOB, LV_MICKNOB, LV_WAVE, LV_FX, LV_FXBANK, LV_CFX, LV_LIST, LV_ALL, LV_EXTRA, LV_KEYS, LV_KEEP, LV_MODE, LV_VSA1, LV_VSA2, LV_EQ, LV_FXCH, LV_LIZARD, LV_RADIO, LV_RADIO_END = LV_RADIO + 5, LV_JOG, LV_CLIP, LV_ROLL, LV_AUTOPLAY, LV_ACUE1, LV_ACUE2, LV_PLAYER, LV_PROBE = LV_PLAYER + PS_N, LV_SAVE, LV_SHOT, LV_ARCADE, LV_SAMPLES, LV_DECKS, LV_VISIT, LV_VISIT_END = LV_VISIT + 2, LV_MINE, LV_MINE_END = LV_MINE + 3 };
/* LV_MINE + 0 .. 3: what a button of the Color FX has in MY BANK (colorfx.h) */
/* LV_VISIT + RRP_OPEN_...: a page of the player's own (platform/stockkey.h); the menu closes for it (menu.c) */
/* LV_PLAYER + PS_...: playerset.h. LV_STYLE: another row stands there (settings.c). LV_PROBE, LV_SAVE, LV_SHOT: something to do, not something to set */

int  live_clips(void);                                  /* films in the folder CLIPS (mods/clip), 0 = none: then nothing about them shows */
int  live_now(int l);                                   /* the choice that counts, -1 = another value, -2 = its module does not run */
int  live_choices(int l);
void live_text(int l, int k, char *out, size_t n);      /* choice k, k < 0: what counts now */
int  live_apply(int l, int k);                          /* 0 = taken */
const char *live_help(int l);                           /* what it has to say right now, NULL = its line in settings.c */
/* What is in a bank: key, as the unit prints it, and the effect it plays then, by name. ours: not the one printed there */
struct menu_bank { int n; struct { char key[10], fx[16]; uint8_t ours; } at[4]; };
int  live_bank(int l, int k, struct menu_bank *o);      /* choice k, k < 0: what counts now. -> how many keys, 0 = the row has no banks */
int  live_knob_use(int k, const char *first, const char *second);      /* two settings that share a knob: 0 = nobody has it, 1 the first, 2 the second. 0 = taken */

/* What a feature hands over for its rows: a table in its own folder, <feature>_live.c, that ends with an empty line. What is missing in a line is
 * the menu's own answer: "does not run", two choices, no text, not taken, the help line of settings.c. A new one: its name here and in the list of
 * menu/live.c. A feature that is not in the build has no table, and its rows are not to be had. Menu thread only, like all of this */
typedef struct {
    int  l, last;                                       /* LV_; last: up to this one, 0 = only l */
    int  n;                                             /* so many choices, or */
    int  (*choices)(int l);
    int  (*now)(int l);                                 /* as live_now */
    void (*text)(int l, int k, int now, char *out, size_t n);      /* now 1: what counts now is asked for, and k is what .now said (never -2) */
    int  asks;                                          /* 1: .text finds that out itself, k < 0 */
    int  (*apply)(int l, int k);
    const char *(*help)(int l);
    int  (*bank)(int k, struct menu_bank *o);           /* o is empty. Any case of letters: the menu makes them capitals */
} live_row;
extern const live_row xrr_live_param[], xrr_live_riser[], xrr_live_wave[], xrr_live_rrfx[], xrr_live_colorfx[], xrr_live_browse[], xrr_live_beatx[], xrr_live_keys[], xrr_live_slip[],
    xrr_live_mixer[], xrr_live_lizard[], xrr_live_radio[], xrr_live_jog[], xrr_live_clip[], xrr_live_autoplay[], xrr_live_arcade[], xrr_live_samples[], xrr_live_deckc[];

#endif
