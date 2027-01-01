/* fx_ctl.h -- ExtendRR: what is chosen on the FX page, and how the player's own FX controls play it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No player in here: fx_play.c reads the player's controls and hands them over with every block. The page and
 * the keys write on their own threads, one value at a time; the sound thread takes what is there.
 */
#ifndef XRR_FX_CTL_H
#define XRR_FX_CTL_H
#include "fx_list.h"
#include "fx_rack.h"

#define FXT_ROWS 3
#define FXT_COLS 6
#define FXT_MORE 12                      /* from here on: only with the setting fx_more */
#define FXT_RISER 18                     /* one more in the last row */
#define FXT_N    19
#define FXT_REV_ROLL 9
#define FX_CHAINS 6                      /* two effects one after the other (fx_chain.h): the numbers after the tiles' */
#define FX_OWN (FX_CHAINS - 1)           /* the one that is put together on the page */
struct fx_tile {
    const char *name;
    int8_t stock;                        /* 1 .. 8: the player's own effect, by the number the player gives it. 0 = one of this mod's */
    int8_t ours;                         /* its place in FX_LIST; -1 = the player's, or REV ROLL (beatx.c) */
};
extern const struct fx_tile FX_TILE[FXT_N];
extern const char *const FX_TILE_ROW[FXT_ROWS];
enum { FXW_CUT, FXW_ECHO, FXW_BACKSPIN, FXW_N };
extern const char *const FX_WAY_NAME[FXW_N];

/* the player's FX controls in this block, and where the song is */
struct fx_look {
    int on, trans;                       /* FX ON/OFF; its effect is TRANS, in whose place ours play */
    int type;                            /* its effect by number, for a chain that begins with it */
    int ch, leaves;                      /* FXC_; the channel switch has moved, this is one of the last blocks here */
    float level, beats;                  /* LEVEL/DEPTH 0 .. 1; BEAT as a length */
    float song;                          /* a chain is taken: the song's peak in this block, before the player's effect */
    struct fx_beat at;
};
struct fx_ctl {
    /* page and keys -> sound */
    int tile;                            /* which one of this mod's is taken, FXT_N + n = chain n, -1 = none: what plays is the player's */
    int own;                             /* the chain OWN: its tiles, first | second << 8, -1 = none yet */
    int chain_pick[FX_CHAINS];           /* BEAT where a chain's is a choice */
    int pick[FXL_N], speed;              /* BEAT where it is a choice, for each effect; the speed set by hand */
    int part[FXL_N];                     /* how much of it, percent of LEVEL/DEPTH: set for one of two while its pad is held */
    int quiet;                           /* 1: nothing of ours, though FX is on: a BACKSPIN has it (fx_play.c) */
    unsigned echo, drop;                 /* presses: the way out with an echo; the effect goes at once and stays away until FX is OFF */
    int held;                            /* the way out: 0 no, 1 the button is down, 2 it was let go, the player has yet to switch off */
    /* sound -> page */
    int on, ch, level, far;              /* FX ON/OFF, FXC_, LEVEL and how far the effect is on its course, both in 1/1000 */
    float beats, bpm; int grid;
    /* the sound thread's own */
    struct fx_rack rack;
    unsigned dropped; int gone, since;
    int low, waits;                      /* one that makes sound itself (fx_def.zero): LEVEL was at 0 since it is taken. waits, for the page: not yet */
    float song, hold;                    /* chains: the song's peak lately; the gain behind the two */
    int was, was_own, coming;            /* what was taken at the last block; frames the player's effect may still be on its way to this one, 0 = it is there */
};

void fx_ctl_init(struct fx_ctl *c, float *mem);                          /* mem: 2 * FX_MEM zeros; the second half is for chains. Written once before an effect plays in it */
void fx_ctl_run(struct fx_ctl *c, const struct fx_look *k, float sr, float *lr, int n);       /* a block, after the player's own effect */
/* the page's thread and the keys' */
const struct fx_def *fx_ctl_def(const struct fx_ctl *c);                 /* the effect of this mod that is taken, in a chain the one BEAT has choices for; or NULL */
void fx_ctl_take(struct fx_ctl *c, int tile);
void fx_ctl_own(struct fx_ctl *c, int first, int second);                /* put the chain OWN together: before it is taken */
int  fx_ctl_choice(const struct fx_ctl *c);                              /* the taken effect's BEAT, where it is a choice; else -1 */
int  fx_ctl_stays(const struct fx_ctl *c);                               /* a chain: the choice the other one keeps; -1 = it has none */
void fx_ctl_beat(struct fx_ctl *c, int step);                            /* BEAT < and > on such an effect; stops at the ends */
/* the row of choices on the page: those BEAT goes through, or for OWN, where BEAT is the other one's, those of the effect that has some */
int  fx_ctl_row(const struct fx_ctl *c, int *n);                         /* whose, FXL_, -1 = there is none; how many */
int  fx_ctl_row_at(const struct fx_ctl *c);
void fx_ctl_row_set(struct fx_ctl *c, int to);
void fx_ctl_keep(struct fx_ctl *c);                                      /* OWN is about to change: each of the two keeps its choice */
void fx_ctl_pick(struct fx_ctl *c, int f, int to);                       /* the choice effect f (FXL_) stands at, wherever it plays next */
int  fx_ctl_step(struct fx_ctl *c, int f, int step);                     /* BEAT < > for this one of the two alone. 0 = it has no choices, BEAT is a length */
int  fx_ctl_manual(const struct fx_ctl *c);                              /* 1 = the speed is set by hand now */
void fx_ctl_speed(struct fx_ctl *c, int step);
#define FX_GET(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define FX_SET(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
#endif
