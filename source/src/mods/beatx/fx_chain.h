/* fx_chain.h -- ExtendRR: two effects of the FX page one after the other, on one set of controls.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No effect of its own. The first is one of the player's, REV ROLL or one of FX_LIST; the second is one of FX_LIST, and works on
 * what the first one made. LEVEL/DEPTH is the level of both. BEAT is the first one's, or where the table says so the second one's;
 * the other keeps its choice. The player runs one effect of its own at a time and ours come after it, so one of the
 * player's can only be the first.
 */
#ifndef XRR_FX_CHAIN_H
#define XRR_FX_CHAIN_H
#include "fx_ctl.h"

struct fx_chain {
    int8_t first, second;                /* tiles of the page */
    int8_t beat;                         /* whose the BEAT keys are, where both have a use for them: 0 the first's, 1 the second's */
    int8_t pick[2];                      /* a choice instead of a length: where each stands at the start; only the one with the BEAT keys is moved */
};
extern const struct fx_chain FX_CHAIN[FX_CHAINS - 1];      /* OWN, the last, is put together on the page */

/* what is on the controls, taken apart: the same for one effect */
struct fx_parts {
    int8_t tile[2];                      /* tile[1] = -1: one effect, no chain. tile[0] = -1: nothing */
    int8_t stock;                        /* the player's effect it needs under it, by the player's number; 0 = one of this mod's, in the place of TRANS */
    int8_t f[2];                         /* what the two places of the rack play, FXL_; -1 = nothing */
    int8_t beat;                         /* in which of the two places BEAT goes through choices; -1 = BEAT is a length, the player's */
};
float fx_loudest(const float *lr, int n);                                /* the highest peak of a block */
struct fx_parts fx_parts(int tile, int own);                             /* own: first | second << 8, -1 = none yet */
/* LEVEL/DEPTH moves both. The gate goes only as far as TRANS does at half way: silent gaps, open half the time. Further on it opens for
 * a tick only, and the first of the two would be gone just where it is meant to be strongest */
static inline float fx_part_level(const struct fx_parts *p, int i, float level) { return p->tile[1] >= 0 && p->f[i] == FXL_TRANS_GATE ? 0.5f * level : level; }
int  fx_chain_can(int first, int second);                                /* these two can be a chain; second = -1: this one can be the first */
void fx_chain_name(char *o, size_t cap, int first, int second);          /* "ECHO+GATE"; -1 = "?" */
extern const char *const FX_SHORT[FXT_N];                                /* the tiles' names, short */

/* An effect is pushed while a, and b after it (-1 = none), play: what plays then. It joins where it can: one that plays in the player's
 * own place (its 8, REV ROLL) and one of ours after it, or two of ours. Where it can not, the one it can not live with goes, and why.
 * two = 0: no memory for a second one. two = 2: of two stock effects one can be played by one of ours that does the same (TRANS GATE for TRANS,
 * JET for FLANGER, SPACE for REVERB), so ECHO and REVERB are on together; stand says for which */
enum { FXJ_JOINS, FXJ_STOCK, FXJ_MOST, FXJ_MEMORY };
struct fx_join { int8_t a, b, gone; uint8_t why; int8_t stand; };        /* gone = -1: nothing had to go. stand: the stock effect b plays for, -1 = none */
struct fx_join fx_join(int a, int b, int x, int two);
void fx_join_says(char *o, size_t cap, const struct fx_join *j, int x);  /* one line for the page, "" = nothing to say */

/* behind the two, on the sound thread: song_now = the song's peak in this block before the first of them, song = the same over the last seconds.
 * Nothing goes over full scale or over the song, whichever is higher. act = 0: no chain any more, the gain goes back */
void fx_chain_hold(float *gain, float *lr, int n, float song, float song_now, int act, float sr);
#endif
