/* dt_measure.h -- ExtendRR, deck test: what is measured while a part runs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A thread of its own on the second processor looks every 10 ms, so that the extra decks are gone 10 ms after a block that came
 * close to a gap, not at the next turn of the module (250 ms). It only reads: the engine's counters, the player's memory, /proc.
 */
#ifndef XRR_DT_MEASURE_H
#define XRR_DT_MEASURE_H
#include "dt_rules.h"

struct dt_worker { char name[16]; int tid, core; int32_t ran, queued, stick; };        /* thousandths of the time: it ran, was ready and had no processor, waited for the stick; -1 = this player does not say */
#define DT_WORKERS 12
struct dt_extra { char format[16]; uint32_t ready_ms, wait_ms, bytes, read_ms, worst_ms; };
struct dt_measured {
    int32_t v[DT_RULES];                 /* for the judge */
    uint32_t ms, calls, gaps[4], work_us, work_most, mine_us, mine_most, made, sum;       /* blocks of the audio thread; over 2.0, 2.4, 2.9, 5.8 ms; its own work, ours in it */
    int32_t seconds, full[2], row[2];    /* once the extra decks played: seconds, those with under 5 % free, the most of them in a row with under 1 % */
    int32_t idle[2], least[2], bare[2];  /* % free in all, in its fullest second (what only takes idle time counts as free), and with that counted as used */
    int32_t loading[2];                  /* % free in the fullest second while a song was loaded; -1 = none */
    struct dt_extra x[2];
    struct dt_worker w[DT_WORKERS]; int workers;
    int32_t cost[5], costs;              /* decks.h xd_power: thousandths of processor 2, the dearest second */
    int trips;                           /* times the extra decks were sent away */
    uint32_t late_of[2], late_at[2], anew[2];    /* blocks late by deck; ms after they played: the first look that saw one, the last; how often Master Tempo began anew by itself */
    uint32_t stood, own, line, woke; const char *by;      /* us, xd_int.h xd_stood: the longest time the thread that works ahead stood, and why */
};
struct dt_live { int32_t v[DT_RULES], idle[2]; int trips; };              /* the last second, for the screen */

void dt_measure_bench(int scale, int gap_div, const char *stat);         /* thousandths of the real times; a busy computer's gaps are divided by so much; another /proc/stat */
int  dt_measure_start(void);             /* its thread; 0 = it runs */
void dt_measure_stop(void);
/* A part begins, with 0 .. 2 extra decks. They load from here on. trip_us: a longer time between two blocks sends them away; 0 = never */
void dt_measure_begin(int extras, uint32_t trip_us, long now);
void dt_measure_plays(long now);         /* they play: the seconds are counted from here */
void dt_measure_loaded(int x);           /* that extra deck had its song: its numbers are kept */
void dt_measure_loads(int x);            /* and gets another one now: its waiting starts from nothing */
void dt_measure_end(struct dt_measured *o, long now);
int  dt_measure_tripped(uint32_t *us);   /* how often so far in this part; the longest time between two blocks */
void dt_measure_live(struct dt_live *o);
void dt_measure_look(long now);          /* what the thread does; the tests call it themselves */
#endif
