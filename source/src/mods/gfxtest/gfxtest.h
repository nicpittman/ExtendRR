/* gfxtest.h -- ExtendRR: what the player's screen costs, and what its graphics chip can do. For the Tests page and for any run that
 * wants the numbers ("Find savings").
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Three parts, each started by itself. All of it only while the setting gfxtest is not off (default: off).
 *   GX_SCREEN  only looks: how many dots the player copies for one picture of its own screen, and how many of them really changed. Two songs play
 *   GX_CHIP    asks the graphics chip, off screen. BOTH DECKS STOPPED: it waits until they are
 *   GX_SONGS   the chip again while two songs play. Only after GX_CHIP was clean since power on
 * So a run without hands takes GX_CHIP first, before its songs start.
 *
 * A caller has its own box and asks the DJ itself ("Covers may stop loading until you power off. Not during a set." before GX_CHIP).
 * Poll thread, unless it says otherwise. Everything goes on by itself (gfxtest.c's poll); xrr_gx_state says how far it is. Songs are held
 * here (songs.h), a caller may hold them too. While GX_SONGS runs nobody else may call xrr_prof_fine or xrr_prof_gap. All weak: a build without this part has none of it.
 */
#ifndef XRR_GFXTEST_H
#define XRR_GFXTEST_H
#include <stdint.h>

enum { GX_SCREEN, GX_CHIP, GX_SONGS, GX_PARTS };
enum { GX_NOT_YET,                               /* never started since power on */
       GX_RUNS,
       GX_DONE,                                  /* the numbers are there */
       GX_STOPPED,                               /* by xrr_gx_stop, or nobody did what it waited for */
       GX_LATE,                                  /* the sound came close to a gap: it stopped by itself */
       GX_NOT_CLEAN,                             /* the chip answered, but something was wrong: dots, or it refused. GX_SONGS is not run */
       GX_DEAD,                                  /* the chip did not answer. It is never asked again until power off */
       GX_CANNOT };                              /* not with this player's code or library: nothing was done */
struct gx_show { int32_t part, at, of, left_s;   /* step at of of; s until its end */
                 int32_t waits;                  /* 0, 1 = for both decks to stop, 2 = for two songs that play, 3 = for the player's PLAY screen */
                 char what[48]; };
int  xrr_gx_offered(void) __attribute__((weak));                 /* 1 = the setting is not off and it can run here. Any thread */
int  xrr_gx_takes(int part) __attribute__((weak));               /* s, from its start to its end */
int  xrr_gx_start(int part, int quick) __attribute__((weak));    /* 0 = begun; -1 = one is at work; -2 = this one may not run (xrr_gx_state says why). quick: thousandths of every time, 1000 on the player */
void xrr_gx_stop(void) __attribute__((weak));                    /* any thread: it ends as soon as the call it is in comes back */
int  xrr_gx_state(int part, struct gx_show *o) __attribute__((weak));       /* GX_: how the last start of this part stands. o may be NULL */

/* ---- the numbers. Everything per picture is a mean. 1 point = 1 % of one core; points are tenths: 254 = 25.4 ---- */
#define GX_PAGES 4
struct gx_page {                                 /* one of the player's own screens */
    int32_t screen;                              /* rrp_stock_screen(): 1 PLAY, 2 song list, 3 TAG LIST, 4 details, 6 UTILITY; 0 = none */
    int32_t seconds, pictures10;                 /* looked at for so long; pictures a second, tenths */
    int32_t copies10;                            /* windows laid over each other for one picture, tenths */
    int32_t dots;                                /* copied for one picture, all windows together. A whole screen is 384,000 */
    int32_t keyed;                               /* of these, in windows with a see-through colour */
    int32_t box;                                 /* dots of the one box round everything that changed */
    int32_t known;                               /* would be copied if only the boxes the player keeps for each window were copied, through all windows */
    int32_t blocks;                              /* would be copied if only the blocks of 16 x 16 that really changed were copied, through all windows */
    int32_t changed;                             /* dots that are another colour than in the picture before */
    int32_t pairs;                               /* so many pictures were compared with the one before */
    int32_t copy_us, wall_us;                    /* the processor's time for one copy; from its start to its end */
    int32_t points10;                            /* what the copy costs of core 1 */
    int32_t save_known10, save_blocks10;         /* at most so many points less, if ... as above. The time to find the blocks is not in it */
};
struct gx_screen { int32_t pages; struct gx_page page[GX_PAGES]; };         /* the one that was up longest comes first */

enum { GX_COPY1, GX_COPY10, GX_COPY100, GX_LARGER, GX_FILL, GX_PIECES, GX_THERE_BACK, GX_WINDOWS, GX_STEPS };
struct gx_step {
    int32_t is;                                  /* 0 = not run, 1 = good, 2 = the dots are not what the processor makes, 3 = the chip refused it */
    int32_t n;                                   /* pictures */
    int32_t chip_us, chip_best_us;               /* one picture, from the order to the end of the wait; the shortest */
    int32_t chip_own_us;                         /* what it took of the processor meanwhile */
    int32_t free_pc;                             /* so much of that core was free meanwhile, 0 to 100 */
    int32_t cpu_us;                              /* the processor alone, for the same picture */
    int32_t differ;                              /* the largest difference of a dot, steps of a colour */
};
extern const char *const xrr_gx_step_name[GX_STEPS] __attribute__((weak));
struct gx_chip { int32_t clean, open_us, sleeps; /* sleeps: 1 = the wait sleeps, 0 = it keeps the core busy, -1 = not known */
                 int32_t windows, windows_keyed; /* in GX_WINDOWS: so many windows of the player, so many of them with a see-through colour. The library has none: they are copied whole here, so this is the chip's best case */
                 int32_t write_us, read_us;      /* in GX_THERE_BACK: the processor writes a whole picture into the chip's memory; it reads one out of it */
                 struct gx_step step[GX_STEPS]; };
enum { GX_ALONE, GX_AT20, GX_AT30, GX_COVERS, GX_LOADS };                   /* without the chip; 20 and 30 pictures a second; 30, and a second one shrinks covers */
struct gx_load { int32_t is, pictures, late_pictures, chip_us; int32_t longest_us, late_blocks, gap_us, drops; };           /* longest_us: the sound's longest block; late: over 1,500 us, a block is 1,451; gap: longest between two writes */
struct gx_songs { struct gx_load load[GX_LOADS]; };
/* 1 = there are numbers since power on (also of a run that was stopped: what was measured is in it) */
int  xrr_gx_screen(struct gx_screen *o) __attribute__((weak));
int  xrr_gx_chip(struct gx_chip *o) __attribute__((weak));
int  xrr_gx_songs(struct gx_songs *o) __attribute__((weak));

#endif
