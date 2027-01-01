/* tests.h -- ExtendRR: MODS menu > More > Tests. What the page, the small tests, the profile and the older tests share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   tests.c        the list of tests and their last results, the small tests, "run all that need no hands" (setting tests)
 *   tests_page.c   the page and its cards
 *   tests_box.c    one box for every test here: a line or a box, PUSH and BACK
 *   songs.c        the songs a test needs: started with PUSH, kept going until it is done (songs.h)
 *   left.h         how far a test is and how long it still takes, the same line in every box
 *   look.h         how every box of a test looks: one width, the same places
 *   deck3.c        a test that needs the engine of Deck 3 asks first, and Deck 3 gets its song back (deck3.h)
 *   tests_save.c   result and log to the stick, at the end of every test
 *   tests_live.c   the last lines of the log, live
 */
#ifndef XRR_TESTS_H
#define XRR_TESTS_H
#include <stdint.h>
#include "../../ask/rows.h"          /* ts_live_there */

/* ---- for every test, also those of other files. All weak: a build without the page has none of it ---- */
enum { TS_FULL, TS_HEADROOM, TS_DECKTEST, TS_DECKDEMO, TS_PROFILE, TS_STICK, TS_SCREEN, TS_SOUND, TS_LIGHTS, TS_CONTROLS, TS_SCREENWORK, TS_CHIP, TS_SAVINGS, TS_INJECT, TS_STEMS, TS_CHIPSUM, TS_N };
enum { TG_NONE, TG_OK, TG_LOOK };                /* not run, good, look at this */
/* A test ended, by itself or stopped: its result in a few plain words, for the page. saved: 1 = it puts result and log on the stick
 * itself; 0 = that is done here. Any thread */
void xrr_tests_said(int test, int grade, const char *text, int saved) __attribute__((weak));
/* The one line in the log that says how a test ended, whatever ended it: "TEST_END Deck test: stopped with BACK, part 5 of 12". Before
 * the log goes on the stick. Any thread */
void xrr_tests_ended(int test, const char *fmt, ...) __attribute__((weak, format(printf, 2, 3)));
/* So many seconds the older tests take from their start to their end, for "run all" and Full check */
int  xrr_headroom_takes(void) __attribute__((weak));
int  xrr_decktest_takes(void) __attribute__((weak));
int  pf_takes(int *steps) __attribute__((weak));
/* 1 = "run all" started you: do not ask, leave nothing on the screen, do not save, only xrr_tests_said */
int  xrr_tests_leads(void) __attribute__((weak));
/* Full check's hand-over of the headroom test's and the deck test's box (fullcheck.h), while it is "run all" that leads */
struct hr_box; struct dt_show;
int  xrr_tests_headroom(const struct hr_box *b) __attribute__((weak));
int  xrr_tests_decktest(const struct dt_show *d) __attribute__((weak));

/* ---- the last results ---- */
struct ts_result { int32_t grade; char text[72]; };
void ts_result(int test, struct ts_result *o);
extern const char *const ts_name[TS_N];

/* ---- the setting "tests": off, all, or one of the small ones ---- */
int  ts_start(int test, int choice);             /* the page: 0 = begun. choice: of its row in menu/settings.c; TS_ALL: all of them */
#define TS_ALL TS_N
#define TS_QUICK (TS_N + 1)                      /* the quick ones of them: sticks, screen, sound */
#define TS_HARD  (TS_N + 2)                      /* the hardware: graphics chip, screen work, speed for stems, injector, one after the other */
int  ts_hard_minutes(void);
/* What TS_ALL is in this test mode: how many tests, about how many minutes, whether they need two songs, and what it is called.
 * whole: 1 = as on the page, 0 = short, as in a title */
int  ts_all_count(void);
int  ts_all_minutes(void);
int  ts_all_songs(void);
const char *ts_all_name(int whole);
void ts_stop_all(void);                          /* one of them was stopped by hand: "run all" is over too */
int  ts_from_audit_page(void) __attribute__((weak));                    /* consume only a fresh request for Injector audit */
int  ts_from_page(int take) __attribute__((weak));                     /* the page started the next test: it has said what there is to say, so nobody asks again. take: 1 = and forget it */

/* ---- the box (tests_box.c). Poll thread, at least once a second ---- */
#define TB_LINES 8
struct ts_box {                                  /* compared as bytes: clear it first */
    int32_t small;                               /* one line at the top, to see the screen that is measured */
    char    title[40], head[64];
    int32_t head_look;                           /* TG_: its colour, 0 = white */
    struct { int32_t look; char text[96]; } line[TB_LINES];
    int32_t done, of;                            /* a bar; of = 0: none */
    char    left[32], foot[72], push[24];        /* left.h: ts_left; the last line; what PUSH does, "" = nothing */
    char    back[16];
};
int  ts_box(const struct ts_box *b);             /* NULL = away. 1 = it is up */
struct so_say;                                   /* songs.h */
void ts_songs_lines(struct ts_box *b, int at, const struct so_say *s);         /* a question: lines at .. at + 1 say what the songs need, and what START does about it; NULL = both play */
void ts_still_lines(struct ts_box *b, int at, const struct so_say *s);         /* the same for a test that begins with both decks stopped and starts two songs later; NULL = nothing plays */
void ts_songs_box(struct ts_box *b, const struct so_say *s);                   /* it waits for them: head, first lines and PUSH */
void ts_box_ends(struct ts_box *b, int deck3);   /* a result: where the log is, PUSH and BACK close it. deck3: 1 = and what became of the song on Deck 3 */
enum { TA_NONE, TA_PUSH, TA_BACK, TA_USB };      /* USB STOP: nothing may be written any more */
int  ts_box_answer(void);                        /* what came since it was last asked */
/* There is one box, and it is whose test began last: a result or a question that is still up makes way (ts_box_lost), a question
 * that nobody asked for by hand waits (ts_box_free) */
enum { TB_NOBODY, TB_TESTS, TB_PROFILE, TB_DECK3, TB_GFX, TB_INJECT };          /* DECK3: the question of deck3.h */
int  ts_box_free(int who);
int  ts_box_lost(int who);
int  ts_box_runs(void) __attribute__((weak));    /* any thread: a test that has the box is at work */
void ts_box_begin(int who, void (*stop)(void));  /* a test begins: old keys are forgotten; stop (may be NULL) is called on the key thread, the moment BACK or USB STOP comes */
void ts_box_end(void);
int  ts_box_init(void);                          /* once: 0 = it hears the keys */
int  ts_covered(void);                           /* the player says something, or the DJ is in a list: no box, and the test waits */

/* ---- the live log (tests_live.c) ---- */
void ts_live_tick(void);                         /* poll thread: the lines that stay on the screen */
/* There is one strip at the bottom of the screen, and only one part has it: whoever is switched on last. Each part calls the other's
 * with 0 when its own goes on (weak: the other may not be in the build). on: 1, 0, or -1 = only ask. -> it is on */
int  ts_live_strip(int on);
int  xrr_monitor_strip(int on);                  /* the live performance monitor's (part `monitor`) */

/* ---- the stick (tests_save.c). Poll thread. THE JOIN: the one call all tests share takes the place of what is in that file ---- */
void ts_save(const char *name, const char *text);        /* begins: text as a file <name>-N.txt, then the log. Both NULL: only the log */
int  ts_save_tick(long now);                     /* 1 = still at work */
const char *ts_save_says(void);                  /* "SAVING TO USB", "SAVED TO USB: ...", or plainly why not; "" = nothing yet */
void ts_save_later(void);                        /* USB STOP: that stick may go any moment. If it is still in a little later (it was the other one), it is written then; else it says how the log gets there */

#endif
