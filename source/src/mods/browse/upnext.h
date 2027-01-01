/* upnext.h -- ExtendRR: UP NEXT, the songs to play next, in order, for whoever loads them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The DJ fills it in the browser (SHIFT + TAG TRACK). In memory only: gone after power off, nothing is written to
 * a stick. A song leaves it when it counts as played (setlist/history.h), when the DJ takes it out, or with
 * xrr_upnext_take. Loading it changes nothing, so whoever changes their mind loses nothing. A song whose stick is
 * not in keeps its place and is passed over until the stick is back, in either slot.
 * From any thread but the audio and the key thread.
 */
#ifndef XRR_UPNEXT_H
#define XRR_UPNEXT_H
#include <stdint.h>

typedef struct {
    unsigned nr;                          /* this entry: never 0, never used again */
    int kind;                             /* the stick it is on now, 2 = USB1, 3 = USB2, and its number there: for rrp_load_id */
    uint32_t id;
} upnext_song;

int xrr_upnext_first(upnext_song *s);     /* 1 = the first song that can be loaded: its stick is in, and no deck has it loaded or is loading it; 0 = none */
int xrr_upnext_count(void);               /* how many such songs there are */
int xrr_upnext_take(unsigned nr);         /* takes that entry off; 1 = it was there */
unsigned xrr_upnext_changed(void);        /* another number after every change of the queue or of the sticks; not for what a deck loads */
#endif
