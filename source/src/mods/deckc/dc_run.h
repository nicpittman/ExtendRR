/* dc_run.h -- ExtendRR: what deckc.c, dc_orders.c and dc_relief.c share, and nobody else. They run one deck: the thread and the setting, the commands,
 * and what is done when the player is short of something. With the lock, but where it says so.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_RUN_H
#define XRR_DC_RUN_H
#include "deckc_int.h"
#include "dc_guard.h"

#define MT_FROM   2000                           /* % x 1000: from this tempo on Master Tempo is on by itself */
#define SLIDER    10                             /* % x 1000 for a thousandth of the slider's way: 10 % from the middle to the end */
#define RECENT    4                              /* seconds: the least of them counts */

/* ---- deckc.c ---- */
extern volatile int dk_mode, dk_state, dk_plays;  /* dk_plays: its song plays, for other threads */
extern int dk_known, dk_gap_us, dk_left;  /* the last two: for the bench */
struct dk_watch { struct dc_guard g; int seconds, full, left[RECENT], least, costs; };       /* the guard's notes */
extern struct dk_watch dk_watch;
void dk_count_shown(void);  /* with the lock, after a change of anything it looks at */
void dk_choose_decks(int n);  /* with the lock */
void dk_each(void (*f)(void));
int dk_any(int (*is)(void));
void dk_whose(void);  /* the log's lines say deck 3 or nothing */

/* ---- dc_orders.c ---- */
void dk_orders(const struct dc_do *o);
int32_t dk_late(int mt, int32_t tempo);
void dk_silent(void);  /* and its fader has to be at the silent end first */
void dk_out_of_mix(void);
void dk_crossfader(void);
void dk_give(int d);
void dk_giving(void);  /* where it is, and what comes after it */
int dk_follows(void);  /* enum dc_follow */
int dk_sync_light(void);
void dk_headphones(void);
int dk_room_hears(void);
void dk_look(int64_t us);  /* both songs, at one moment */
void dk_choose_ref(void);
void dk_follow_master(void);
void dk_stands_ready(void);
void dk_obey(const struct dc_cmd *c);

/* ---- dc_relief.c ---- */
void dk_stop_it(const char *why);
void dk_halted(void);  /* at the place where it is */
int dk_sounds(void);
int dk_ends(void);  /* with the lock. 1 = quiet */
int dk_is_off(void);  /* the setting says so, and nobody else wants the extra decks */
void dk_costs(long now);
void dk_make_room(void);
int dk_act(const struct dl_do *o, const char *why, int fade_ms);
void dk_guard(void);  /* one look for both: the engine tells it once */

#endif
