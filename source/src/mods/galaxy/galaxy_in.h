/* galaxy_in.h -- ExtendRR: GALAXY, between the menu's thread (galaxy.c) and its own (galaxy_work.c, galaxy_lib.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GALAXY_IN_H
#define XRR_GALAXY_IN_H
#include "../browse/chips.h"
#include "gal_draw.h"
#include "galaxy.h"

#define GAL_ROUTE 40                             /* tonight's last songs */
typedef struct {                                 /* what the map is to be */
    struct gal_scope of; int by, colour, look; struct brw_ref plays; unsigned heard;     /* look: GAL_ISLANDS ..; heard: xrr_history_gen */
} gal_quest;
typedef struct {                                 /* one map, finished: nobody writes in it as long as the menu has it */
    gal g; union { gal_land land; gal_space space; gal_board rows; }; gal_quest q;           /* q.of.set is only a number here, q.of.nr */
    int route[GAL_ROUTE], routes;
    unsigned lib, nr;                            /* g_lib_gen it is from; another number for each one */
    uint32_t read, of, heard; int drawn;         /* heard: waveforms known when the songs were laid out; drawn: land, space or the rows are those of q */
} gal_world;
enum { GW_WAIT, GW_READY, GW_NONE, GW_ROOM, GW_EMPTY };      /* being made; there; no library; not enough memory; no songs in it */
static inline int gal_same(const struct gal_scope *a, const struct gal_scope *b) { return a->what == b->what && a->src == b->src && a->id == b->id && a->nr == b->nr; }
int  gal_ask(const gal_quest *q, gal_back **b, const gal_world **w);         /* menu: this is wanted, and what there is now, GW_. They stay as they are until the next call */
uint32_t gal_read(void);                         /* menu: how many waveforms are known by now, also those that no map knows yet */
int  gal_touch(void);                            /* menu, before they are used again: 0 = they are gone, nobody had asked for a while */
/* galaxy_once.c: the first time ever that the rows are on the screen */
void gal_once_look(void);                        /* the map's thread */
int  gal_once_new(void);                         /* 1 = nobody has seen them yet. Menu, the next one too */
void gal_once_said(void);                        /* now somebody has: it is written down */
/* galaxy_lib.c, its own thread: the songs of s out of the library as it is at *gen, each once. GW_; GW_WAIT = the library changed meanwhile. Free g in any case */
int  gal_copy(gal *g, const struct gal_scope *s, unsigned *gen);
#endif
