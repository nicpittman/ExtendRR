/* li.h -- ExtendRR: Look inside, a file browser that only reads: what the reader and the page say to each other.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MODS menu > More > Logs and tests > Look inside. The page (li_page.c) never touches a file: it asks, and a thread of its own
 * answers (li_read.c), because some files of a system never end, and a dead stick does not answer at all.
 *
 * What the reader does: it lists folders and reads plain files. It writes nothing, not even that a file was read (O_NOATIME), starts
 * nothing, follows no link and copies nothing. It looks at what a thing is before it opens it, and again when it is open. Never opened: devices, pipes, sockets, the
 * files of /sys, anything on another kind of disk (one over the network can hang), and all of /proc but a short list.
 */
#ifndef XRR_LI_H
#define XRR_LI_H
#include <stddef.h>
#include <stdint.h>
#include "li_parts.h"

#define LI_PATH  1024
#define LI_NAMES 3000                            /* names kept of one folder */
#define LI_TEXT  (72 * 1024)                     /* room for them */
#define LI_CHUNK 4096                            /* of a file at a time */
#define LI_LONG_CHUNK (64 * 1024)                /* the same for LI_LONG, in pieces of LI_CHUNK */
#define LI_STATS 300                             /* sizes and dates of one folder */
#define LI_SIZES 2                               /* LIST with at = this, or this + 1: also those */
#define LI_STICKS 4                              /* LIST with this in at: the folder of the sticks. usb1 and usb2, the two sockets, and of the
                                                  * others only what has a stick; st[i].size is 1 for a place with one, else 0 */
#define LI_END   0xffffffffu                     /* FILE and LONG with at = this: the last piece of it */

/* what to read: a folder, a piece of a file, processor and memory; and for the terminal a longer piece, and what its own part asks the system (li_sys) */
enum { LI_LIST, LI_FILE, LI_LIVE, LI_NOTHING, LI_LONG, LI_SYS, LI_FIRST /* FILE from 0 on, and which parts it has; the answer says FILE */ };
enum { LI_OK, LI_GONE, LI_CANNOT, LI_IS_LINK, LI_SPECIAL, LI_SYSTEM, LI_OTHER_DISK, LI_CHANGED, LI_TOO_DEEP };
enum { LT_DIR, LT_FILE, LT_LINK, LT_OTHER };

struct li_answer {
    int      what, word;                         /* LI_OK, or why not */
    char     path[LI_PATH];                      /* a start place has its real name here */
    int      n, all, more;                       /* LIST: names kept, how many there are, 1 = and then it stopped counting */
    int      parts;                              /* FIRST: so many in part, at the end */
    uint32_t name[LI_NAMES];                     /* where in text; the byte before a name is its LT_ */
    int      nst;                                /* LIST with sizes: so many names have one, and of links where they go (li_leads) */
    struct { int64_t size; uint32_t mtime; } st[LI_STATS];
    int64_t  disk, room;                         /* LIST with sizes: bytes of the whole disk it is on, and of them free; 0 = not known */
    int64_t  size; uint32_t mtime;               /* FILE */
    uint32_t at; int got, end, binary;           /* text has got bytes from at on; end: nothing comes after them */
    char     text[LI_TEXT];
    struct li_part part[LI_PARTS];
};
static inline const char *li_name(const struct li_answer *a, int i) { return a->text + a->name[i]; }
static inline int li_type(const struct li_answer *a, int i) { return a->text[a->name[i] - 1]; }
/* Where a link goes, "" = not asked (LIST with sizes): its st.size is the place of that in text */
static inline const char *li_leads(const struct li_answer *a, int i) { return li_type(a, i) == LT_LINK && i < a->nst && a->st[i].size > 0 && a->st[i].size < LI_TEXT ? a->text + a->st[i].size : ""; }

/* LIVE: text has these, each LI_LIVE_EACH long and ended with 0 */
enum { LV_STAT, LV_LOAD, LV_UPTIME, LV_MEMINFO, LV_STATUS, LV_FILES, LV_OWN = LV_FILES /* no file: "Program: 2310 kB", "Fixed:", "Sum:", see li_size.h. Empty = it cannot be measured */ };
#define LI_LIVE_EACH 2048
static inline const char *li_live(const struct li_answer *a, int f) { return a->text + f * LI_LIVE_EACH; }

/* Menu thread */
int  li_ask(int what, const char *path, uint32_t at);    /* the newest question counts. LIST with at = 1: a start place, which may be a link. -1 = no reader left */
int  li_take(struct li_answer *out);             /* 1 = the answer to the newest question; once */
long li_waits(int *deck);                        /* ms since the question that has no answer yet, 0 = none. *deck = 1: it lets a deck load first */
void li_forget(void);                            /* no answer is wanted any more; the reader stays for the next question */
void li_leave(void);                             /* the page is closed: whatever it does, it stops */

/* The terminal's part (terminal/term_sys.c), on the reader's thread: fills text with a finished text, got long. which: at of the
 * question. gone(who): nobody wants the answer any more. */
void li_sys(struct li_answer *a, int which, int (*gone)(const void *who), const void *who) __attribute__((weak));

/* The player's side of it (li_page.c), replaced in tests */
int  li_deck_loads(void);
void li_thread_begins(void);

/* li_live.c, pure */
struct li_cpu { unsigned long busy, all; };
int  li_cpu(const char *stat, int core, struct li_cpu *o);               /* 1 = there is such a core */
int  li_percent(const struct li_cpu *was, const struct li_cpu *now);     /* busy since then, -1 = nothing to say yet */
void li_date(uint32_t t, char *out, size_t n);                           /* "2026-12-24 12:45" */
unsigned long li_kb(const char *text, const char *name);                 /* "VmRSS:" -> 41234 */
#endif
