/* setups.h -- ExtendRR: MENU > More > Profiles: many settings with one push, and back (what the files here share).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   setups.c       what is in a profile, what it would change now, setting it and taking it back      (menu thread)
 *   setups_own.c   the DJ's own profiles, as many as SU_OWN_MOST, and the names for them               (menu thread)
 *   setups_file.c  the folder ExtendRR_PROFILES on the stick, one small text file for each of them       (a thread for each job)
 *   setups_page.c  the page: its rows and its keys;  setups_draw.c  its picture, from struct su_page    (menu thread)
 *
 * The folder is not called profile: src/mods/profile measures the player.
 */
#ifndef XRR_SETUPS_H
#define XRR_SETUPS_H
#include <stddef.h>
#include "../../ui/ui_write.h"
#include "../../ask/settings.h"
#include <stdint.h>

#define SU_OWN_MOST 12                           /* so many files are read */
enum { SU_DEFAULT, SU_STOCK, SU_CLUB, SU_MINIMAL, SU_OWN, SU_N = SU_OWN + SU_OWN_MOST + 1 };      /* SU_OWN: MY OWN, always there, also when nothing is saved in it; behind it the DJ's others in the order of their names */
#define SU_NAME 24                               /* a name as it is shown, with its end */

/* ---- setups.c ---- */
#define SU_RAW 255
#define SU_ITEMS (SET_MOST + 16)                 /* more than there are settings: the menu's rows and setups.c's own */
typedef struct { uint16_t row; uint8_t k; char raw[24]; } su_item; /* 16-bit row keeps public rows apart from setups.c's own from SU_MORE on; k: the choice, SU_RAW = raw's own word */

void xrr_setups_start(int menu);                 /* the menu's thread, all the time: when the start is over it takes down how everything is, that is DEFAULT. menu 1 = the menu opens, so at once */
const char *su_name(int who);
const char *su_for(int who);                     /* one line about it */
const char *su_ready(int who);                   /* CLUB and MINIMAL as text, "name = value" lines; "" for the others */
int  su_parse(const char *t, size_t n, su_item *it, int *strange);      /* such a text: so many settings of it are known here; *strange: so many lines are not */
int  su_opens_lock(const su_item *it, int n);    /* 1 = these changes (su_changes) unlock the settings */
int  su_changes(int who, su_item *it);           /* what that profile would change now, in the order of the menu: 0 = nothing, it is set like that */
int  su_back(su_item *it);                       /* what "back to what it was" would change now; -1 = there is nothing to take back */
/* Menu thread. Summarise changes to rescue and warnings, including settings that follow a module turning on. */
void su_protection(int who, const su_item *it, int n, char *out, size_t size);
const char *su_back_name(void);                  /* which profile that takes back */
void su_say(const su_item *it, char *o, size_t n);       /* "Sections ON" */
int  su_set(int who, int *bad);                  /* sets it: how many settings it changed; *bad: so many could not be */
int  su_undo(int *bad);                          /* the last one that was set is taken back: how many settings went back */
size_t su_write(char *o, size_t n, int *rows);   /* everything that is set now, as the text of a file */
int  su_a_deck_plays(void);
void su_look(int on);                            /* 1 = how things are is looked up once from now on; 0 = that is over */

/* ---- setups_file.c ---- one job at a time; the menu thread asks and looks, a thread of its own does it. After each job the folder is read again */
#define SU_DIR  "ExtendRR_PROFILES"
#define SU_TEXT 16384                            /* so much of a file is looked at: twice what a profile of SET_MOST rows takes */
#define SU_FILE 256
struct su_files { int n, more; struct { char file[SU_FILE]; size_t len; } f[SU_OWN_MOST]; char text[SU_OWN_MOST][SU_TEXT]; };      /* MY OWN first, then by name; more: so many others there was no room for */
enum { SUF_NEVER, SUF_BUSY, SUF_HERE, SUF_NO_STICK, SUF_TWO, SUF_BAD };
int  su_file_ask(void);                          /* read the folder. This and the next three: 0 = begun */
int  su_file_save(const char *file, int over, const char *t, size_t n);      /* over 1 = in the place of the one that is there; 0 = only if there is none */
int  su_file_rename(const char *from, const char *to);
int  su_file_delete(const char *file);
int  su_file_state(void);                        /* SUF_HERE = the folder was read, also when there is none yet */
int  su_file_did(void);                          /* the last job: 1 = saved, renamed or deleted; 0 = it only read; -1 = it could not */
const char *su_file_why(void);                   /* then: a few words */
struct su_files *su_file_take(void);             /* once after each job: what is in the folder, to be given to free(); NULL = not known */

/* ---- setups_own.c ---- */
#define SU_NAMES 12
#define SU_FIRST "MY OWN"
void su_own_fill(const struct su_files *f);      /* these are the own ones from now on; NULL = none */
int  su_own_n(void);                             /* so many rows: MY OWN counts also when there is no file */
int  su_own_saved(void);                         /* so many files */
int  su_own_more(void);
int  su_own_is(int i);                           /* 1 = there is a file for it */
int  su_own_items(int i, su_item *it);           /* the settings in it */
int  su_own_strange(int i);
const char *su_own_file(int i);
const char *su_own_name(int i);
int  su_own_find(const char *file);              /* -1 = there is none with that file */
int  su_free_names(const char *o[SU_NAMES]);     /* the names of the list that none of them has yet */
const char *su_file_of(const char *name);        /* "BAR.txt" */

/* ---- setups_page.c, for setups_draw.c ---- */
enum { SL_TOP, SL_NEW, SL_PICK, SL_ONE, SL_NAME, SL_WRITE, SU_LEVELS };          /* the page; a name for a new one; which one to change; what to do with it; its new name; that name, letter by letter */
enum { R_SAVE = SU_N, R_NEW, R_CHANGE, R_BACK, SU_ROWS };              /* below the profiles, on the page itself */
enum { R1_SAVE, R1_NAME, R1_DELETE, R1_ROWS };
struct su_page {
    int level, cur[SU_LEVELS], top[SU_LEVELS];   /* the row under the cursor. SL_TOP: a profile or R_, not its place */
    int armed;                                   /* PUSH was pressed once, the next one does it */
    char protection[64];                         /* selected profile or undo, empty when no confirmation is needed for these settings */
    int wait;                                    /* the stick is asked, and its answer not looked at yet */
    int file;                                    /* what it said (SUF_) */
    int n[SU_ROWS];                              /* so many settings that row would change; R_BACK: -1 = there is nothing to take back */
    int plays, club, opens;                      /* opens: DEFAULT would unlock the settings */
    const char *names[SU_NAMES]; int nnames;     /* the free ones; above them stands "Write a name" */
    struct ui_write w; int from;                 /* SL_WRITE: what is written so far; the list it was opened from */
    char one[SU_FILE];                           /* the file of the one that is being changed */
    char said[96]; int good;                     /* what the last PUSH did: until the knob is turned */
};
extern struct su_page su_p;
int  su_rows(void);                              /* so many rows this level has */
int  su_row(void);                               /* the place of the cursor in them */
int  su_id(int place);                           /* SL_TOP: which row that is */
int  su_shut(int id);                            /* SL_TOP: Lock settings keeps it */
const char *su_does(void);                       /* what PUSH does now, NULL = nothing */
const char *su_name_bad(void);                   /* SL_WRITE: why that name cannot be, NULL = it can */
const char *su_one(void);                        /* the name of the one that is being changed */
struct page_pen;
void su_draw(const struct page_pen *p);
const char *su_label(int place);                 /* a row of this level */

#endif
