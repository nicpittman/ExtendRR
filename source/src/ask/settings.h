/* settings.h -- ExtendRR: every row of the MODS menu, as one table (settings.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A row is a setting of ExtendRR.txt, or something a module is asked for (live.h), or a door to another page. A change
 * counts at once and until power off; ExtendRR.txt is never written. This file knows nothing of keys or drawing.
 *
 * What PUSH does follows from what a row has, never from the row itself (set_kind), so no row can behave in its own way:
 *   OFF and ON            a switch: PUSH flips it
 *   any other values      also only two: PUSH opens the chooser, turning offers, PUSH takes it, BACK leaves it as it was
 *   a page                PUSH opens it
 *   something to do       PUSH does it
 * Turning always moves by one row or one value and stops at the ends; BACK always goes one step back.
 */
#ifndef XRR_SETTINGS_H
#define XRR_SETTINGS_H
#include <stddef.h>

typedef struct {
    const char *group, *label;       /* group: the page it is on */
    const char *key;                 /* its name in ExtendRR.txt; "" = a live row, or a door: the page of that name */
    const char *choices;             /* as in ExtendRR.txt, "a|b|c"; the first is the player without it. "off|1-100": off, or a percentage */
    const char *def;                 /* a line missing from the file; NULL: the module's own default */
    const char *module;              /* needs this module running; its own name: switches that module */
    const char *help;                /* at most two lines of about 45 characters */
    int  (*fixed)(void);             /* not NULL: only ExtendRR.txt sets it; gives the choice that counts now */
    int  live;                       /* LV_ of live.h: asked of a module, not a setting by name */
    int  menu_only;                  /* 1 = not in the short line a view shows of its own page */
} setting;

int set_count(void);
/* 1 = row i is on that page now. A row whose module is not in this build is on none. While All mods is off, the
 * first page has only what works then, and that is on no page while the mods are on. */
int set_on_page(int i, int page);
int set_page(const char *name);     /* the page of that name that another file fills (page.h), 0 = not in this build */
int set_door(int i);                 /* the page this row is the door of, 0 = none */
int set_looks(int i);                /* what it changes is seen in a view that is on in the settings: 1 CDJ View, 2 VJ View, 0 = not such a row, or another screen. tryout.h */
int set_see(int i);                  /* a choice that only a view shows (its layout, its picture): that view is on now. The row its line of settings is to show, -1 = not such a row */
int set_offer(int i, int k);         /* choice k of row i as the picture below the rows wants it (EQ and knobs: the EQ style), -1 = that row is not in it */
int set_opens(int i);                /* the page PUSH opens: a door's; 0 = none */
enum { ROW_SHOWN, ROW_SWITCH, ROW_CHOOSE, ROW_OPEN, ROW_DO };      /* SHOWN: nothing to do here now */
int set_kind(int i);
const char *set_takes(int i, int room);      /* the same while a value is chosen: "set and save", "set until power off", without room for that "set" */
const char *set_push(int i);         /* what PUSH does on it, for the line with the keys: "switch on", "choose"; NULL = nothing */
const char *set_title(int page);
int set_lists(int i);                /* 1 = this door's help line is just the names of its rows: something behind it is left out (core/features.h) */
const char *set_module(const char *module);        /* what the menu calls this module: its switch, else its page, else its first row, else its own name */
/* The numbers of the menu's rows stay below this; who has rows of its own beside them (mods/setups) numbers them from here on. No row number is ever
 * saved: a profile has the names */
#define SET_MOST 512
const setting *set_at(int i);
int set_club(void);                 /* Lock settings is on */
int set_locked(int i);              /* 1 = it is, and this row is not one of those that stay free: nothing changes it */
const char *set_heading(int page);  /* set_title, and that it is locked. For drawing only */
int  set_page_state(int page);      /* beside the title: 0 = nothing, 1 = OFF, 2 = ON. For a page whose rows are together one thing that is on or off: Radio and Automix */
int set_now(int i);                  /* which choice counts now, -1 = another value */
int set_default(int i);              /* which choice we ship (core/shipped.h, made from config/defaults.txt); -1 = none to name: a page, something to do, a setting of the player's own */
int set_choices(int i);              /* 1 = something to do: PUSH does it */
/* A row whose third choice stands in a setting of its own: OFF = both off, the second = row on, the third = both on. alone: more counts
 * also while row is off */
typedef struct { const char *row, *more; int alone; } set_pair;
enum { SET_PAIRS = 2 };
extern const set_pair SET_PAIR[SET_PAIRS];
const set_pair *set_pair_of(int i);  /* NULL = an ordinary row */
int set_begin(int i);                /* where its chooser starts */
void set_text(int i, int k, char *out, size_t n);       /* choice k, or with k < 0 what counts now, in capitals */
int set_usable(int i);               /* 1 = can be changed here, 0 = not now, or only in ExtendRR.txt; -1 = its module was refused */
enum { SET_PLAIN, SET_ON, SET_OFF, SET_STOCK, SET_NA, SET_RUN };
int set_state(int i, int k);         /* what choice k (k < 0: now) is: ours, off, the player's own, or just one of several. RUN, only for now: ours, and it does something at this moment (green) */
int set_shown(int i);                   /* the same as the menu draws it: what reads ON is green in every row, a choice only while it does something */
static inline int set_is_on(int i) { int st = set_state(i, -1); return st == SET_ON || st == SET_RUN; }
int set_max(int i);                  /* a number to dial, choice k = k %, 0 = off: the largest; 0 = not such a row */
int  set_brings(int i, int page, char *out, size_t n); /* the rows another value of this one would bring on that page, in words; 0 = none */
const char *set_help(int i, char *buf, size_t n);       /* its help, or what is wrong */
struct menu_bank;
int  set_bank(int i, int k, struct menu_bank *o);       /* what is in bank k of that row, k < 0: in the one that counts now (live.h); 0 = it has none */
int set_apply(int i, int k);         /* 0 = taken */
enum { SET_ASKS = 9 };               /* set_choose(): not done yet, the row asks, and the same choice again does it */
int set_choose(int i, int k);        /* the same, by a hand with PUSH: choosing 3 or 4 reveals the extra decks. A setup uses set_apply instead */
int set_way(int i);                 /* after a choice that could not be: the row that has to change first, -1 = none */
void set_forget(void);               /* what a row said about a choice that could not be: no longer */

#endif
