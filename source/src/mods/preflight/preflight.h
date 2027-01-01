/* preflight.h -- ExtendRR: Set Preflight, a look through a stick or a playlist before the set.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MODS menu > More > Set Preflight. pre_page.c is the page, pre_run.c the thread behind it, which only ever reads. What it finds
 * is judged by one table, pre_rules.c. pre_audio.c looks at a song's file, pre_anlz.c at what rekordbox wrote about it (beat grid,
 * cues): both see only bytes, no player and no stick. Nothing is repaired, nothing on the stick is changed. The one thing that
 * writes is the row "Save as text": a new file next to the logs, by the menu's own savelog.c.
 */
#ifndef XRR_PREFLIGHT_H
#define XRR_PREFLIGHT_H
#include <stddef.h>
#include <stdint.h>

/* ---- pre_rules.c, pure ---- */
enum { PL_NOTE, PL_WARN, PL_SONG, PL_STOP };     /* good to know; it plays, but look at it; this song does not play, or not to its end; the stick itself */
enum { PW_READY, PW_WARNINGS, PW_DO_NOT };
enum { PR_READ_ERROR, PR_NO_ANSWER, PR_VERY_SLOW, PR_MANY, PR_SLOW, PR_PAUSES,          /* of the stick */
       PR_MISSING, PR_NOT_OPENED, PR_EMPTY, PR_DAMAGED, PR_CUT, PR_KIND, PR_FLAC_OFF,   /* of a song's file: at most one of them */
       PR_NOT_ANALYSED, PR_ANLZ_BAD, PR_NO_GRID, PR_BPM, PR_CUE_END, PR_LOOP_END, PR_NO_KEY, PR_TWICE, PR_N };
typedef struct { uint8_t level; const char *name, *what, *todo, *help; } pre_rule;      /* name: for the log and the tests; what is wrong and what to do about it: in one line; help: more words */
extern const pre_rule pre_rules[PR_N];
extern const char *const pre_word[3];            /* READY, WARNINGS, DO NOT USE */
int pre_verdict(const uint32_t by[PR_N]);        /* PW_, from how often each rule was met */
int pre_many(uint32_t dead, uint32_t looked);    /* 1 = so many songs do not play that the stick is not fit */
int pre_speed(int mb10, int worst_ms);           /* the rule it breaks, PR_N = none. mb10: MB/s x 10 */
int pre_bpm(uint32_t x100, uint32_t lo, uint32_t hi, char *why, size_t n);       /* 1 = cannot be right. lo, hi: the grid's, x 100; 0 = no grid */

/* ---- where bytes come from: 4 KB at a time ---- */
#define PRE_BLOCK 4096
struct pre_src {
    int64_t size;
    int (*block)(void *u, int64_t at, uint8_t *b, int n);    /* 0 = all n bytes are in b */
    void *u;
    int bad;                                     /* a block did not come: whoever looks stops */
    int64_t have; int got; uint8_t buf[PRE_BLOCK];
};
void pre_src_new(struct pre_src *s, int64_t size, int (*block)(void *, int64_t, uint8_t *, int), void *u);
int  pre_get(struct pre_src *s, int64_t at, void *b, int n);     /* 0 = here; -1: past the end, or bad is set */

/* ---- pre_audio.c, pure ---- */
struct pre_sound { int rule; char why[80]; uint32_t ms; };       /* PR_N = nothing wrong; ms: how long it is by its own header, 0 = that does not say */
/* secs: how long rekordbox says it is, 0 = not known; flac: 1 = FLAC files play here. No decoding: heads, sizes, and a few places in the middle */
void pre_audio(struct pre_src *s, uint32_t secs, int flac, struct pre_sound *o);
void pre_time(char *o, size_t n, uint32_t ms);   /* "5:12" */

/* ---- pre_anlz.c, pure ---- */
struct pre_cue { uint32_t ms; uint8_t hot, loop; };              /* hot: 0 = a memory cue, 1 .. 8 = A .. H */
struct pre_marks { int bad; uint32_t beats, lo, hi; int cues; struct pre_cue last, last_loop; };    /* lo, hi: the grid's slowest and fastest BPM x 100; last: the latest cue, or the latest start of a loop; last_loop: the latest end */
void pre_anlz(struct pre_src *s, struct pre_marks *o);           /* an ANLZ0000.DAT, or the .EXT after it: adds to o, which begins as 0 */

/* ---- pre_run.c: the thread. All of it on the menu thread ---- */
enum { PS_NONE, PS_RUNS, PS_DONE, PS_GONE, PS_STOPPED };         /* GONE: the stick was taken out */
enum { PWAIT_NO, PWAIT_LOAD, PWAIT_DECK1, PWAIT_DECK2, PWAIT_REC };      /* what it waits for */
struct pre_hit { uint8_t rule; uint32_t nr, id; char title[72], artist[48], why[80], file[132]; };    /* nr: its place in the list, from 1; 0 = the stick */
#define PRE_HITS 400                             /* kept; the least important ones go first. All are counted */
struct pre_state {
    int st, wait, kind, word;                    /* PS_, PWAIT_, 2 = USB 1 or 3 = USB 2, PW_ */
    uint32_t n, looked, dead;                    /* songs in all, done, and of those the ones that do not play */
    uint32_t by[PR_N];
    int hits, mb10, worst_ms;                    /* how fast it reads, 0 = not measured */
    long ms;                                     /* so far, without the waiting */
    int silent;                                  /* a read has not come back for some seconds */
    unsigned news;                               /* +1 with each change */
    char name[80];                               /* the playlist, "" = the whole stick */
};
#define PRE_STICK 0xffffffffu                    /* in place of a playlist: all songs */
int  pre_start(int kind, uint32_t list, const char *name);       /* list: the playlist's id. 0 = it runs; -1 = no such list, or no song on it; -2 = no memory or no thread; -3 = older ones still hang at their stick */
void pre_stop(void);                             /* at once: nothing more is read. What was found is forgotten */
int  pre_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key);         /* the player's keys: USB STOP halts it, so that no file is open when the player lets go of the stick. It takes no key */
void pre_halt(void);                             /* any thread: the same for one that runs, a result stays. The state is PS_STOPPED then */
int  pre_look(struct pre_state *o);              /* 1 = there is one, running or done */
void pre_line(const struct pre_hit *h, char *o, size_t n);     /* one line: which song, what is wrong, what to do */
int  pre_hit(int i, struct pre_hit *o);          /* the i-th, worst first once it is done; 0 = no such one */
char *pre_text(void);                            /* pre_text.c: the whole result, for free(); NULL = none, or no memory */

#endif
