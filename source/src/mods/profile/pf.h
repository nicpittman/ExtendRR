/* pf.h -- ExtendRR: the performance profile. What its files share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   profile.c   the setting, the box, the keys, the DJ's own settings afterwards, the file on the stick (poll thread)
 *   pf_run.c    the steps, one after the other, on a thread of their own that only gets idle time
 *   pf_proc.c   reads what the player's system says about itself
 *   pf_mem.c    once, before the steps: every thread, every process, who holds the memory
 *   pf_where.c  on three of the screens: where in the program the busiest threads are
 *   pf_cal.c    pieces of work whose size is known, the effects on made-up sound, the memory
 *   pf_save.c   "Find savings", on the same thread instead of the steps of pf_run.c: pf_save.h
 *
 * It opens files below /proc and no other: /sys and the processor's own counters belong to drivers, and opening them can switch something
 * on that the player itself never uses (CODE: it reads neither the clock nor the heat). So the clock is worked out from work of a known
 * length, and the heat and those counters are "not measured".
 *
 * The lines (all begin with PROFILE_, one fact a line, below 380 letters, words after the first are name=value, a value with a space
 * stands in "quotes"; studio/js/diagnostics-profile.js and tools/profile_read.py read them): README, "Performance profile".
 */
#ifndef XRR_PF_H
#define XRR_PF_H
#include <stddef.h>
#include <stdint.h>

/* ---- pf_proc.c: text in, numbers out. What is missing stays 0 (or -1 where it says so), never a guess ---- */
#define PF_TASKS 160
#define PF_IRQS  64
struct pf_cores { int n; uint32_t user[2], sys[2], irq[2], soft[2], idle[2], all[2]; uint32_t switches, interrupts, wants, stuck; };      /* hundredths of a second; since power on; how many threads want to run this moment, and how many wait for a disk */
struct pf_task {
    int32_t tid, core, prio;                     /* prio: 1 to 99 a real-time place, 0 none */
    char state, name[20];
    uint32_t user, sys;                          /* hundredths of a second */
    uint32_t free_, forced;                      /* it went to sleep; it had to make room */
    uint64_t us;                                 /* its time to the microsecond, 0 = the system does not say */
};
struct pf_irq { char id[8], what[24]; uint32_t n[2]; };

int  pf_read(const char *path, char *to, size_t n);              /* begins with /proc/, or it is refused; below profile_root (bench). Its length, or -1 */
int  pf_stat(const char *t, struct pf_cores *o);                 /* /proc/stat. 1 = there is something in it */
int  pf_task_stat(const char *t, struct pf_task *o);             /* /proc/self/task/N/stat. 1 = good */
void pf_task_more(const char *t, struct pf_task *o);             /* .../sched, or .../status where that is missing */
int  pf_irqs(const char *t, struct pf_irq *o, int most);         /* /proc/interrupts: how many */
int  pf_tasks(struct pf_task *o, int most);                      /* all threads of the player: how many */
void pf_word(const char *t, const char *key, char *o, size_t n); /* what stands behind "key" and a colon, "" = not there */
long pf_number(const char *path, long unknown);                  /* a file that is one number */

/* ---- pf_run.c ---- */
enum { PF_WAITS, PF_LOOKS, PF_PIECES, PF_MEMORY, PF_STICK, PF_OVER };      /* what it is at */
enum { PF_DONE, PF_STOPPED, PF_SONG, PF_LATE, PF_AWAY };         /* how it ended: by itself, by hand, nobody brought two songs, the sound came close to a gap, the DJ was somewhere else */
struct pf_show { int32_t part, step, steps, done_s, all_s, waits; char what[48], now[56]; };     /* now: which one of them, in the parts after the screens. waits: PN_ */
/* Why this is no moment to measure. A box says what it waits for, the log and the result say why a piece was measured again */
enum { PN_NOW, PN_STANDS, PN_LOADS, PN_AWAY, PN_STOP, PN_UNREAD, PN_ENDED, PN_EMPTY, PN_CHANGED, PN_NO_WAY, PN_N };      /* it is one; a deck stands still; a song loads; the menu, a list or a message; both decks have to stop (graphics chip); the decks cannot be read; a song has ended; a deck is empty; another song; no way back to the same place */
#define PF_LINES 8
/* say: the whole of it in one line, for the list of tests: what was good, and what was not */
struct pf_result { int32_t how, measured, of; char say[72]; struct { int32_t bad; char text[80]; } line[PF_LINES]; int32_t lines; };
int  pf_start(int quick, int parts);             /* 0 = begun. quick: thousandths of every time (bench), 1000. parts: 0 = the profile, else PA_ of pf_save.h */
void pf_stop(void);                              /* at once: from now on it changes nothing any more */
int  pf_busy(void);                              /* its thread still lives */
int  pf_takes(int *steps);                       /* the profile: s, from its start to its end; steps (may be NULL): so many screens */
void pf_look(struct pf_show *o);
int  pf_take(struct pf_result *r, char **text);  /* 1, once: it is over. text: the PROFILE_ lines for the stick, to be freed, or NULL */
/* profile.c's, for the steps: a setting of the DJ's, put back at the end whatever happens. val NULL: put back now. 0 = done, -1 = it
 * was stopped meanwhile and nothing may be changed any more. PF_WAVE: the player's waveform, "stock" or "3-band" */
#define PF_WAVE "*waveform"
int  pf_set(const char *key, const char *val);

/* ---- for the steps ---- */
int  pf_wait(int ms);                            /* real time, looks after the sound and the stop meanwhile. Not 0 = give up */
int  pf_go_on(void);                             /* the same without waiting: between two pieces */
void pf_now(const char *what, int i, int of, const char *name);      /* "Effect 14 of 34: VOWEL", for the screen: the screens are done, and nothing else moves */
void pf_say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));       /* a PROFILE_ line: log and file */
long pf_own_ns(void);                            /* this thread's own time; starts anew every 2 s */
static inline long pf_since_ns(long t) { long d = pf_own_ns() - t; return d < 0 ? d + 2000000000l : d; }
struct pf_found { int mhz, column_ns, ram_ns, copy_mb; char effect[24]; int effect_us, effect_longest; };       /* what the summary needs of them */
int  pf_mhz(void);                               /* the clock of this moment, from work of a known length: a fifth of a millisecond. 0 = unknown */
void pf_pieces(struct pf_found *f);
void pf_effects(struct pf_found *f);
void pf_memory(struct pf_found *f);
void pf_inventory(void);                         /* pf_mem.c */
int  pf_where(const char *screen, const struct pf_task *busy, int n, int ms);      /* pf_where.c: where those threads are, looked at for so long. Not 0 = give up */

#endif
