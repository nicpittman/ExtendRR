/* gfx.h -- ExtendRR: what the files of the graphics test share. What others may call is in gfxtest.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   gfxtest.c     the setting, the boxes, the songs, the one who watches the chip's thread (poll thread)
 *   gfx_screen.c  GX_SCREEN: compares the player's pictures, on a thread that only gets idle time
 *   gfx_windows.c which windows the player lays over each other: read in its own screen task, right before it does
 *   gfx_chip.c    GX_CHIP and GX_SONGS: the threads that talk to the chip. Nobody waits for them
 *   gfx_dots.c    pictures to test with, the same work by the processor, and comparing. Numbers in, numbers out
 *   gfx_read.c    what the player says about its chip: only reading, before anything is asked of it
 */
#ifndef XRR_GFX_H
#define XRR_GFX_H
#include <stddef.h>
#include <stdint.h>
#include "../../platform/chip_lib.h"      /* finds the library in the running player, and makes sure that it is the one we have read */
#include "gfxtest.h"

#define GX_W 800
#define GX_H 480
#define GX_DOTS (GX_W * GX_H)

/* ---- gfx_windows.c ---- */
#define GW_MOST 48
struct gw_rect { int16_t x, y, w, h; uint8_t keyed, solid; };     /* on the screen, lowest first */
struct gw_pic {
    int32_t n, owns, all;                        /* copies this time; boxes that were drawn into; windows that are shown */
    int32_t dots, keyed, box;                    /* as in struct gx_page */
    struct gw_rect copy[GW_MOST], own[GW_MOST], win[GW_MOST];
};
int  gw_known(void);                             /* 1 = the player's code is the one we have read */
void gw_walk(int layer, struct gw_pic *o);       /* the player's screen task only, before its update */
int  gw_inside(const struct gw_rect *what, int n, const struct gw_rect *of, int k);       /* dots of all `what` that lie in at least one `of`. scratch free, any thread */

/* ---- gfx_screen.c ---- */
int  gs_start(int quick);                        /* poll thread. 0 = begun */
void gs_stop(void);
int  gs_busy(void);
void gs_ended(void);                             /* once for each gs_start, when it is not busy any more */
void gs_run(int on);                             /* 1 = the songs play and the clock runs, 0 = it waits */
int  gs_done_ms(void);                           /* so long it has looked at the PLAY screen, on the player's clock */
#define GS_MS 20000                              /* so long it looks */
void gs_numbers(struct gx_screen *o);
int  gs_windows(struct gw_pic *o, int whole);    /* 1 = there is one: a usual picture while playing, or (whole) all windows. Any thread */
void gs_ask_windows(int on);                     /* poll thread: the list only, without the thread */

/* ---- gfx_read.c ---- */
void gfx_read(void);                             /* GFXTEST_ lines about chip, devices, DirectFB */
void gfx_interrupts(const char *when);           /* the counts of the chip's two parts */

/* ---- gfx_dots.c ---- */
uint32_t gfx_us(void);                           /* a clock in us that goes round after 71 minutes; only differences count */
uint32_t gfx_own_us(void);                       /* the calling thread's own time, the same way */
uint32_t gd_noise(uint32_t *s);
void gd_flat(uint16_t *px, int stride, int w, int h, int side, uint32_t seed);              /* squares of one colour */
void gd_dots(uint16_t *px, int n, uint32_t seed);                           /* every dot another colour */
void gd_larger(uint16_t *to, const uint16_t *from, int w, int h);           /* w x h becomes twice as wide and high, plain */
int  gd_differ(uint16_t a, uint16_t b);          /* the largest difference of the three colours, in 565's own steps (green halved) */
/* the largest difference of two pictures. side: 0 = every dot, else only the inside of squares, `rim` dots from their edge */
int  gd_compare(const uint16_t *a, int as, const uint16_t *b, int bs, int w, int h, int side, int rim);
int  gd_blocks(const uint16_t *a, const uint16_t *b, uint8_t *map);         /* two screens: dots that differ; map[50 x 30]: 1 = a block of 16 x 16 with one */
#define GD_BW 50
#define GD_BH 30
int  gd_in_blocks(const struct gw_rect *r, int n, const uint8_t *map);      /* dots of these windows in marked blocks */

/* ---- gfx_chip.c. All of it returns at once, poll thread ---- */
int  gc_start(int part, int quick);              /* 0 = begun; -1 = at work; -2 = the chip is not asked any more */
void gc_stop(void);                              /* any thread */
int  gc_state(int part, struct gx_show *o);       /* GX_ */
const char *gc_why(void);                        /* in words, "" = nothing to say */
void gc_go(int may);                             /* both decks are stopped (GX_CHIP), or both songs play (GX_SONGS): it goes on, or does the step again */
int  gc_watch(long now);                         /* the watcher: 1 = the chip has not answered for 2 s. From then on it is never asked again */
int  gc_dead(void);
int  gc_clean(void);                             /* GX_CHIP was clean since power on */
int  gc_takes(int part);
void gc_chip(struct gx_chip *o);
void gc_songs(struct gx_songs *o);
#define GC_SILENT_MS 2000
#endif
