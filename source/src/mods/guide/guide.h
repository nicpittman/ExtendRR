/* guide.h -- ExtendRR: the guide on the player, MODS menu > More > Guide.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * guide_text.c has every word of it, guide.c knows what of it is in this build, guide_page.c shows it.
 */
#ifndef XRR_GUIDE_H
#define XRR_GUIDE_H
#include <stddef.h>

typedef struct { const char *name, *what; } guide_chapter;
typedef struct { const char *chapter, *title, *feature, *rows, *what, *use, *out; } guide_entry;      /* see guide_text.c */
extern const guide_chapter xrr_guide_chapters[];         /* both end with a line of NULL */
extern const guide_entry xrr_guide_text[];

/* 1 = the guide will open at what it says about row i of settings.c, and BACK there leaves it. 0 = it says nothing about it.
 * Menu thread, before the page is entered:  if (xrr_guide_at && xrr_guide_at(row)) -> the page PG_GUIDE, as PAGE_GO does it */
int xrr_guide_at(int row);

/* guide.c. e: a line of xrr_guide_text */
int  guide_there(int e);                                 /* it is about something that is in this build */
int  guide_for(int row);                                 /* the entry about that row of the menu, -1 = none */
int  guide_row(const char *list, int n);                 /* the n-th name in "Group/Label|Group/Label": its row of settings.c. -1 = the list ends, -2 = no such row now */
int  guide_path(int row, char *out, size_t n);           /* "MENU > More > Decks > Gate cue" */
/* The next line of a text: its words with {Group/Label} written out as the way there, and {=Search} as the button that does it (ask/btnnamed.h;
 * {=this|or that}: the first of them that works now). *t goes on, NULL = that was the last.
 * Returns 0 when it is not for this build ("[radio] ...") */
int  guide_line(const char **t, char *out, size_t n);
#endif
