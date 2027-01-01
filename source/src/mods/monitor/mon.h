/* mon.h -- ExtendRR: the Performance page and its line: how much of the player is in use, and how much of that is ours.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   mon_read.c   the numbers out of /proc, once a second and only while somebody looks (poll thread)
 *   mon_sum.c    what they mean, in words: "Fine", or what to switch off. Pure: tested on a computer
 *   monitor.c    the module, setting `monitor`: the line at the bottom of the screen
 *   mon_page.c   MODS menu > More > Logs and tests > Performance
 *
 * With the page closed and the line off nothing is read. What it costs while it is on stands in mon_read.c, and the page says it.
 */
#ifndef XRR_MON_H
#define XRR_MON_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_monitor_there */

/* ---- one reading: counters that only grow, and the memory (mon_read.c) ---- */
#define MON_OURS 24                              /* threads of ours that are followed */
enum { MS_COLOR, MS_BEAT, MS_MASTER, MS_N };     /* what of ours runs inside the player's sound thread */
struct mon_raw {
    long ms;
    unsigned long all[2], busy[2];               /* processor 0 and 1, in hundredths of a second */
    int  sound; unsigned long sound_t;           /* the player's sound thread was found; its time */
    int  n; struct mon_thread { long tid; unsigned long t; uint8_t core, spare; char name[16]; } th[MON_OURS];      /* spare: it only runs when nobody else wants to */
    int  fine; uint32_t fx_us[MS_N];             /* fine: the clocks round our effects run (core/xrr_span.h) */
    int  counted; uint32_t drops;                /* the blocks of the sound are counted; how often it broke off since then */
    int  left_mb, all_mb;                        /* -1 = it cannot be read */
    int  heat;                                   /* degrees C of the processor, -1 = the player does not say */
    int  own_kb;                                 /* memory that is ours for sure (lookinside/li_size.h), 0 = not known */
    int  rescue[2], rescue_mb;                   /* SONG RESCUE (setting keep_songs): percent of each deck's song that is in memory; both together, 0 = not known */
    int  bare[2];                                /* 1 = it is on, and this deck's song is not protected */
    uint32_t cost_us, reads;                     /* what this reading took, and how many files it opened */
};
void mon_read(struct mon_raw *o, int fine);      /* poll thread. fine: also what our effects take of the sound */
long mon_us(void);                                /* what the calling thread has worked so far, for the cost: goes round after 1,000 s */
void mon_read_end(void);                         /* nobody looks any more: the clocks stop */

/* ---- what they mean (mon_sum.c) ---- */
#define MON_MEAN 5                               /* seconds: no number jumps with a single moment */
#define MON_PAST 60
#define MON_PARTS 12
enum { MP_CORE0, MP_CORE1, MP_BOTH, MP_SOUND };      /* MP_SOUND: inside the player's sound thread, on processor 1 */
enum { MG_WAIT, MG_FINE, MG_BUSY, MG_BAD };      /* nothing to say yet; all is well; something may get slow; the sound is in danger */
struct mon_now {
    int  grade; char say[80], todo[96];          /* the verdict; what to do about it, or where it comes from */
    int  core[2], ours[2], spare[2];             /* percent of each processor: used, of that ours; and what ours uses besides when nobody else wants it. -1 = not known */
    int  sound, sound_ours;                      /* percent of the time the sound has: used, of that ours. -1 = not known */
    int  counted; uint32_t drops; int drop_s;    /* broken off since it is watched; so many seconds ago, -1 = never */
    int  left_mb, all_mb, own_kb, rescue[2], rescue_mb, bare[2], heat;
    int  nparts;                                 /* what ours is made of, the most first (the page's second view) */
    struct mon_part { char name[28]; int v; uint8_t where, spare; } part[MON_PARTS];      /* tenths of a percent of a processor; where: MP_ */
    int  self;                                   /* the monitor itself, hundredths of a percent of one processor */
    int  npast; uint8_t past[3][MON_PAST], past_ours[3][MON_PAST];      /* the last minute, the newest last: processor 0, 1, the sound */
};
struct mon_sum { struct mon_raw r[MON_MEAN + 1]; int n; struct mon_now now; uint32_t drops0; long drop_ms; int full[2], tight, low; };
void mon_sum_begin(struct mon_sum *s);
void mon_sum_add(struct mon_sum *s, const struct mon_raw *r, int vj);      /* vj: VJ View has the screen, not CDJ View */
void mon_calm(struct mon_now *shown, const struct mon_now *is);      /* the same without the small ups and downs, for the line */
void mon_line(const struct mon_now *n, char *left, size_t nl, char *right, size_t nr);      /* the line: the verdict, and the numbers */

/* ---- the module (monitor.c) ---- */
void mon_look(int on);                           /* menu thread: the page is open. The readings begin with the next quarter of a second */
unsigned mon_get(struct mon_now *o);             /* any thread: the newest, and its number (0 = none yet) */
int  xrr_monitor_strip(int on);                  /* the line: 1, 0, or -1 = only ask. -> it is on (../tests/tests.h) */
int  mon_heat(void);                              /* degrees C of the processor, -1 = the player does not say. Any thread */
#endif
