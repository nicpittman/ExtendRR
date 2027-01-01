/* look.h -- ExtendRR: what a look of the MODS menu is (menu_style in ExtendRR.txt).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The menu keeps what is true (menu.c: keys, pages, rows, the readout, the splash's clock; browser.c:
 * the library list, in the structs of mods/browse/brw_look.h) and hands it over in the structs below. A look
 * turns that into pixels and words and keeps nothing but its own idea of what is already drawn. Each look has
 * its own files; nothing else in the menu asks which one is in use.
 *   original      mods/menu/look_original.c, mods/browse/browser_original.c: drawn as RRMODS was when first released
 *   professional  mods/menu/look_professional.c, mods/browse/browser_professional.c: drawn with src/ui
 * Everything here runs on the menu thread.
 */
#ifndef XRR_LOOK_H
#define XRR_LOOK_H
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------- the menu -------------------------------- */
#define MENU_W 400
#define MENU_H 316
enum { PG_MAIN, PG_INFO, PG_MORE, PG_CDJ, PG_VJ, PG_TEMPO, PG_DECKS, PG_FX, PG_DISPLAY, PG_LOGS, PG_RADIO, PG_EQ, PG_JOG, PG_PLAYER, PG_SAMPLES, PG_LOOK, PG_TERM, PG_TESTS, PG_LIVE, PG_WARN, PG_CREDITS, PG_GUIDE, PG_MONITOR, PG_MOVIES, PG_PRE, PG_TRACK, PG_PROFILES, PG_BUTTONS, PG_EQSTYLE, PG_FILES, PG_N };      /* names: settings.c PAGE */
/* A page is rows of settings.h's table, those that are on it; Info has none, and PG_JOG, PG_CREDITS, PG_GUIDE, PG_MOVIES, PG_BUTTONS, PG_SAMPLES, PG_LOOK, PG_FILES, PG_TERM, PG_TESTS, PG_LIVE, PG_LIVE, PG_PRE, PG_LIVE and PG_MONITOR PG_TRACK PG_PROFILES are other files', as the picture below the rows of PG_EQ is (filled.h) */

#define N_INFO 6
typedef struct { const char *name; signed char st; } menu_mod;   /* st: >0 on, 0 off, <0 refused */
typedef struct menu_now {
    int page, cur;                           /* the row under the cursor, as settings.h counts them */
    int edit, cand;                          /* it is being changed, and this is offered */
    int n, at; const uint16_t *item;          /* the page's rows, and which of them the cursor is on */
    const char (*info)[48];                  /* Info: [0], [2]..[4] as lines; [1] and [5] are each look's own */
    const menu_mod *mod; int nmod;           /* refused ones first, then A to Z, by the names the menu has for them */
    const char *parent, *back;                /* the page we came from and what BACK does now */
    const char *const *keys;                 /* not NULL: another file fills this page; what turn, push and BACK do there */
    int info_at;                             /* so many turns down the modules, 0 .. info_last */
    int left;                                /* the deck that the left side works, ask/dc_sign.h; 0 = deck 3 is off */
    int alpha;
    int busy, cores;                         /* Info: the part of all its processors that the player takes, in % (cpu_words.h); -1 = not measured yet */
    int guide;                               /* INFO: the guide has something about this row */
    int no;                                  /* PUSH on a row that cannot be used: its help says why, and stands out for a moment */
} menu_now;
const char *menu_ro_short(const char *t);             /* a word of xrr_say that is too long for the small box: its short form, or the same */
void menu_vsa_text(int v, char *o, size_t n);       /* a brake value as its ramp time: "0 ms", "330 ms", "5.54 s" */
int  menu_list_mods(void);                          /* what BROWSE opens: 0 the player's list, 1 the MODS browser */
void menu_list_set(int mods);

/* ------------------- the small boxes: readout, badge, splash ------------- */
#define RO_W 104
#define RO_H 28
enum { RO_MS, RO_PCT, RO_TEXT, RO_BRAKE };
typedef struct { int kind, val, decks; const char *txt; } menu_ro;      /* decks: bit 0 deck 1, bit 1 deck 2 */
#define BD_W 104
#define BD_H 28
#define SP_W 384                             /* the splash of the Original look ... */
#define SP_H 172
#define SP_MOST (480 * 264)                   /* ... and room for the largest there is */

/* -------------------------------- a look --------------------------------- */
struct brw_now;                              /* what the song list hands over: mods/browse/brw_look.h */
typedef struct menu_look {
    const char *name;                        /* menu_style = this */
    void (*reset)(void);                     /* the pictures hold something else: draw everything next time */
    void (*menu)(uint16_t *px, const menu_now *m);
    void (*readout)(uint16_t *px, const menu_ro *r);
    void (*badge)(uint16_t *px);
    int  sp_w, sp_h;                         /* the splash: how large */
    void (*splash)(uint16_t *px, long ms, long of, int loaded, int refused);      /* the small card (mods/splash) */
    void (*browser)(uint16_t *px, const struct brw_now *b);
    int  (*info_last)(const menu_now *m);    /* Info: the turn that brings the last module into view */
    int  sp_fade;                            /* 1 = its card stands still, and comes and goes softly; 0 = it is drawn again as it fills */
} menu_look;
extern const menu_look look_original, look_professional;

#endif
