/* injaudit.h -- ExtendRR: MODS menu > More > Tests > "Injector audit": how well could a library be brought into this player? What its files share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * IT ONLY READS. No ptrace, no second injection, no other program, nothing written but the log. It reads /proc, our own memory, the player's
 * program and its libraries, and the loader's log on the stick.
 *
 *   ia_rules.c   what the numbers mean: no system call, no player (tests/host_injaudit_test.c)
 *   ia_read.c    the thread that reads: cpu 1, only idle time, small pieces with pauses, two minutes at most, gone afterwards
 *   injaudit.c   the poll thread's part: setting, box, what the decks do
 */
#ifndef INJAUDIT_H
#define INJAUDIT_H
#include <stddef.h>
#include <stdint.h>

/* the known libdl of firmware 1.08 and where dlopen lies in it: the same as in src/loader/rbp_inject.c (build.sh compares) */
#define IA_LIBDL_SHA1 "700c14efe86238f6cd1dcb1fa969e9f78b32e824"
#define IA_DLOPEN 0xae4u
#define IA_PATH_ROOM 0x10000u                    /* so much stack an injected dlopen may need, with a lot to spare: 2 KB down, the path, then the linker's own */

/* ---- ia_rules.c ---- */
struct ia_stat { char name[20], state; unsigned long ticks; uint32_t sp, pc; int cpu, prio, rt, policy; };
int ia_stat_of(const char *text, struct ia_stat *o);              /* a line of /proc/.../stat. 0 = read */
struct ia_map { uint32_t from, to, off; char perms[5]; const char *name; int len; };        /* name lies in the line, len long; 0 = none */
const char *ia_map_line(const char *l, struct ia_map *o);         /* a line of /proc/.../maps -> the next one, NULL = none was there */
const char *ia_value(const char *text, const char *key);          /* what stands behind key at the start of a line; NULL = no such line */
unsigned long ia_num(const char *p, int base);                    /* 10, 8 or 16; blanks before it are passed */
/* w[0 .. n-1] are the words before pc, w[n] is the one at it. The number of the system call the thread stands at, -1 = at none, -2 = at one with an unknown number */
int ia_call_nr(const uint32_t *w, int n);
const char *ia_call_name(int nr);
int ia_call_memory(int nr);                                       /* 1 = one that malloc makes while it holds its lock: a dlopen there would wait for itself */

enum { IA_IDLE, IA_SONGS, IA_LOADS, IA_OTHER, IA_SCENES };        /* both decks stopped; two songs play; a song loads; anything else */
extern const char *const ia_scene_name[IA_SCENES];
#define IA_ATS 8
struct ia_at { int nr; uint32_t pc; unsigned n; };
struct ia_seen {
    unsigned n, waits, memory;                   /* looks; it waited at a system call; at one of ia_call_memory */
    unsigned on[2];                              /* on processor 0, 1 */
    long ms, wakes; unsigned long ticks;         /* watched so long, it woke up so often, and worked so many 1/100 s */
    long longest;                                /* ms without a wait, at least so long */
    struct ia_at at[IA_ATS];
    long last_ms, open_ms, last_wakes; unsigned long last_ticks; int going, open;       /* of the look before */
};
void ia_add(struct ia_seen *s, long ms, const struct ia_stat *t, int nr, long wakes);
void ia_break(struct ia_seen *s);                /* another scene came between: nothing is counted across it */
int  ia_bad10(const struct ia_seen *s);          /* of 1000 looks so many were at a bad moment; -1 = too few */

struct ia_facts {
    struct ia_seen seen[IA_SCENES];
    int files, changed, strange, unread;         /* files compared; words that are not as on the disk; of those nobody's; pages that could not be read */
    int tracer, libdl, zero;                     /* pid that traces us; 1 the known libdl, 0 another, -1 not looked at; 1 = nothing lies at address 0 */
    uint32_t room;                               /* bytes of stack below the main thread */
    int held_ms, tries;                          /* of the start, from the loader's log; -1 = not found */
    const char *why;                             /* it stopped early, NULL = not */
};
enum { IA_YES, IA_LIMITS, IA_NO, IA_UNKNOWN };
int ia_verdict(const struct ia_facts *f, char *head, size_t n, char *why, size_t m);       /* plain words: feasible or not; and why */

/* ---- ia_read.c. Any thread ---- */
struct ia_show { int32_t runs, phase, left_s, need; };            /* phase 0 = it watches the main thread, 1 = it compares. need: bits 1 << IA_, what it has not seen yet */
int  ia_start(int brief, int quick);             /* 0 = begun. brief: 15 s of whatever the player does, no long lists. quick: thousandths of every time */
void ia_stop(const char *why);
void ia_scene(int scene);                        /* what the decks do now */
int  ia_state(struct ia_show *o);                /* 1 = it runs */
const struct ia_facts *ia_result(void);          /* after the end */

/* For the Tests page */
int  xrr_ia_offered(void) __attribute__((weak));
#endif
