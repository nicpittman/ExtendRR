/* page.h -- ExtendRR: a page of the MODS menu that another file fills (a curve, a meter).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The menu keeps the frame, the title, the line with the keys and the way back to the row that opened the page. The
 * page has the ground between them. It draws with the pen it is given, which brings the letters and colours. Everything here is called on the menu thread, only while the page is shown.
 */
#ifndef XRR_PAGE_H
#define XRR_PAGE_H
#include <stdint.h>

enum { PEN_SMALL, PEN_TEXT, PEN_VALUE };         /* letters: notes and scales; words; values, bold in Professional */
enum { PEN_PLAIN, PEN_NOW, PEN_OFFER };          /* a chip: one of several, the one that counts, the one PUSH would take */
enum { PC_BG, PC_TEXT, PC_DIM, PC_LINE, PC_ON, PC_OFFER, PC_WARN, PC_DECK1, PC_DECK2, PC_N };

#define PAGE_LEAVE 2
#define PAGE_GO(page) (100 + (page))

typedef struct page_pen {
    uint16_t *px; int stride;                    /* the menu's whole picture, RGB565; for curves: stay inside the ground */
    int x, y, w, h;                              /* the page's ground in it, already filled with PC_BG: 376 x 252, or 776 x 336 over the whole screen (letters a size larger) */
    int original;                                /* always 0: such a page has the Professional letters in both looks */
    uint16_t c[PC_N];
    void (*fill)(int x, int y, int w, int h, uint16_t c);
    int  (*text)(int x, int y, int size, const char *t, uint16_t fg, uint16_t bg);     /* y: top of the capitals; -> x after it */
    int  (*text_w)(int size, const char *t);
    int  (*cap)(int size);                       /* how high its capitals are */
    int  (*chip)(int x, int y, const char *t, int state);        /* PEN_PLAIN .. OFFER, chip_h high; -> x after it */
    int  (*chip_w)(const char *t);
    int  chip_h;
} page_pen;

typedef struct menu_page {
    const char *title;                           /* after "MODS >" */
    void (*open)(void);                          /* before its first picture */
    void (*close)(void);                         /* left, or the menu closed: nothing was cancelled by hand. May be NULL */
    int  (*turn)(int d, int fast);               /* d: 1 or -1, one a detent; fast: a quick turn. 1 = draw again */
    int  (*push)(void);                          /* 1 = draw again; PAGE_GO(PG_...): that page now, and BACK comes back here; PAGE_LEAVE: close the menu, something starts */
    int  (*back)(void);                          /* 1 = it took that (a change is cancelled), 0 = back to the row. May be NULL */
    int  (*tick)(long now);                      /* about 25 times a second: 1 = draw again, 2 = leave the page, as BACK does. May be NULL */
    void (*keys)(const char *words[3]);          /* what turn, push and BACK do now: "choose", "change", "return"; NULL = nothing */
    void (*draw)(const page_pen *p);             /* the whole ground, each time */
    int  (*shift_turn)(int d);                   /* TURN while a SHIFT is held, one a detent. NULL = as turn. 1 = draw again */
    int  (*deck)(int shift);                     /* DECK 1/2 pressed (shift: with SHIFT). NULL = the player's key. 1 = draw again */
    void (*whole)(uint16_t *px);                 /* not NULL: this page has the whole screen, 800 x 480, and nothing of the menu; draw and keys are not asked */
    void (*whole_new)(void);                     /* its next picture has nothing of the last one in it any more */
    const char *(*row)(void);                    /* bench: the line the cursor is on (menu_rows). May be NULL */
} menu_page;

typedef struct menu_under {                      /* a picture below the rows of an ordinary page, in the Professional look */
    int  (*tick)(long now);                      /* about 25 times a second: 1 = draw again */
    void (*draw)(const page_pen *p, int offer);  /* the ground between the rows and what the menu has below; offer: the choice under the knob in the page's value row, -1 = none */
} menu_under;

#endif
