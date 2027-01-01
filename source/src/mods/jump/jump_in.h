/* jump_in.h -- ExtendRR: what jump.c, jump_far.c and jump_follow.c share, and nobody else.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_JUMP_IN_H
#define XRR_JUMP_IN_H
#include <stdint.h>

/* ---- d37: page 4 direct jump ---- */
typedef long (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);
typedef long (*fn_pl_long)(void *pl);
typedef void (*fn_pl_setpos)(void *pl, long pos, int flag);
#define FS_NP   8

/* ---- jump.c ---- */
struct jp_deck {
    volatile int bank3;                            /* 0 stock, 3 page 3, 4 page 4 */
    volatile int own[4];                           /* pad presses kept (press ownership) */
    volatile int own_key;                          /* the BEAT JUMP press we kept (its hold / release are ours) */
    volatile int back;                             /* 3 / 4: the page another pad mode interrupted; 0 none */
    volatile int ret;                              /* BEAT JUMP was pressed to come back: resume() may take back */
};
extern struct jp_deck jp_deck[2];
extern int jp_far;  /* 0 no page 4, 1 stock path (d38), 2 direct jump (d37 fallback) */

/* ---- jump_far.c ---- */
extern int jp_phase_on;  /* jump_phase: correct the lag after a far jump */
extern volatile unsigned jp_far_jumps, jp_far_refused;
int jp_far_check(void);
void *jp_far_player(int d, void **pe);
int jp_stock_path_check(void);
extern unsigned jp_flog, jp_flog_drop;
int jp_far_log_ok(void);
int jp_far_stock(int d, int n);
int jp_far_jump(int d, int n);
void jp_far_followup(void);

/* ---- jump_follow.c ---- */
struct jp_press { int n; long t, delta; };
extern struct jp_press jp_press[2][FS_NP];      /* key thread -> follower */
extern volatile unsigned jp_np[2];  /* presses written (entry = count % FS_NP) */
extern volatile unsigned jp_far_corr, jp_far_corr_skip, jp_far_runs, jp_far_kept, jp_far_d2;
extern volatile unsigned jp_far_drop, jp_far_unm, jp_far_rest, jp_far_relag;  /* d39c: samples dropped (preempted); unmatched landings counted; kept phases restored; landings during the lag work */
extern volatile unsigned jp_far_d2drop, jp_far_lineoff;  /* other deck dropped mid-run; line refused (its rate not the deck's) */
int jp_follows(void);
void jp_follow_step(void);
void *jp_follow_thread(void *arg);

#endif
