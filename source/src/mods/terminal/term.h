/* term.h -- ExtendRR: a terminal that only reads. What its files say to each other.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MODS menu > More > Logs and tests > Terminal. It looks like a terminal, but there is no shell in it and it starts no program: the
 * commands are functions of ours, each of them only reads, and files are read by Look inside's reader (../lookinside/li.h) with its
 * list of what is never opened. The one thing it can write is its own text, as a new file on the stick with the mods, when it is asked to.
 *
 *   term_text.c   the text that scrolls                    term_cmd.c    the list of commands, how one runs, the small ones
 *   term_pick.c   typing without a keyboard                term_file.c   ls, cat, grep and what else looks at files
 *   term_draw.c   the picture                              term_show.c   top, free, df and what else has numbers of the system
 *   term_page.c   the page of the menu, the keys, save     term_mods.c   log, mods, hooks, profile, tour: what ExtendRR knows of itself
 *   term_files.c  files: the explorer, two panes           term_view.c   files: a file, opened
 *   li_what.c     what a file is (lookinside/)             term_keys.c   the picture of the keys, and what they do now
 *   term_sys.c    on the reader's thread: threads, disks, the system's own messages
 *
 * One set of rules everywhere: TURN moves, PUSH goes in or runs, BACK is one step back, SHIFT + TURN is faster or looks back in the text,
 * BACK held is out: from anything that runs to the empty line, from there to the menu.
 *
 * Everything but term_sys.c runs on the menu's thread. While the page is closed there is no memory (tt is NULL) and no thread.
 */
#ifndef XRR_TERM_H
#define XRR_TERM_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/dc_line.h"
#include "../lookinside/li.h"
#include "../../ask/loglive.h"
#include "../../ask/rows.h"          /* xrr_term_there */

/* ---- the text (term_text.c) ---- */
#define TT_COLS 79
#define TT_ROWS 24                               /* of the screen, above the line with the keys */
#define TT_KEEP 1000                             /* lines */
enum { TC_TEXT, TC_DIM, TC_WHITE, TC_GREEN, TC_CYAN, TC_BLUE, TC_AMBER, TC_RED, TC_N, TC_BAR = 16 };      /* + TC_BAR: black letters on it */
typedef struct { uint8_t ch, col; } tt_cell;
#define TT_WIDE 10                               /* a letter's cell */
#define TT_HIGH 19
extern const uint8_t tt_font[95][TT_HIGH][TT_WIDE / 2];      /* term_font.c: letters 32 .. 126 */

void tt_say(int col, const char *fmt, ...) __attribute__((format(printf, 2, 3)));      /* \n ends the line; a long one goes on in the next */
void tt_prose(int col, const char *fmt, ...) __attribute__((format(printf, 2, 3)));    /* the same, and a line ends between two words */
void tt_name(int col, const char *name);         /* a name of a file: whatever is in it stays on this line */
void tt_text(int col, const char *t, int n);     /* n letters of a file: tabs, odd letters */
int  tt_line(const char *t, int n, int wide, tt_cell *out, int col);     /* the first row of n letters of a file, wide cells of it into out (or NULL). Returns how many of them it took */
void tt_pad(int to);                             /* spaces up to that column, at least one */
void tt_fresh(void);                             /* at the beginning of a line */
long tt_mark(void);                              /* the line written now, for tt_cut: what was said after it is taken back */
void tt_cut(long mark);
void tt_clear(void);
void tt_row(long nr, tt_cell out[TT_COLS]);
long tt_end(void);                               /* the last line with something in it */
size_t tt_all(char *out, size_t n);              /* all of it, as a text file. Returns its length; out NULL: only that */
int  tt_plain(const char *t, char *out, size_t n);       /* UTF-8 -> one letter of ours for each. Returns how many */

/* ---- commands ---- */
enum { TS_START, TS_ANSWER, TS_TICK, TS_PUSH, TS_TURN };      /* why it is called: the reader's answer is in tt->a; tt->turn */
#define TT_FAST 6                                /* so many rows for one detent of a quick turn */
enum { A_NONE, A_DIR, A_FILE, A_WORD, A_HIST, A_MODULE, A_TOPIC, A_MAY = 8 };   /* what it wants to know; A_MAY: or nothing */
struct tt_cmd {
    const char *name; uint8_t arg[2]; const char *form, *help;
    int (*go)(int why);                          /* 1 = it goes on, 0 = done */
    const char *push;                            /* what PUSH does while it runs; NULL = nothing */
};
extern const struct tt_cmd tt_cmds[];
extern const int tt_ncmds;
typedef int tt_go(int why);
extern tt_go go_ls, go_ll, go_cd, go_cat, go_head, go_tail, go_grep;      /* term_file.c */
extern tt_go go_top, go_ps, go_cpu, go_free, go_df, go_mount, go_usb, go_uptime, go_dmesg, go_temp, go_version;      /* term_show.c */
extern tt_go go_log, go_mods, go_hooks, go_profile, go_tour;      /* term_mods.c */
extern tt_go go_files;                           /* term_files.c */

/* ---- what there is while the page is open ---- */
#define TT_THREADS 160
enum { TP_ENTER, TP_HERE, TP_LOG, TP_UP, TP_HOME, TP_ROOT, TP_MEDIA, TP_ABC, TP_N };      /* what stands before the names */
struct tt_files {                                /* the explorer. Its names are in tt->names, what the cursor stands on is in tt->a */
    char dir[LI_PATH], to[LI_PATH], find[256];   /* the folder on the left; the one that is asked for; where the cursor goes in it */
    int cur, top, there, look;                   /* there: the names are; look: tt->a is about the cursor's */
    int ask, through, hunt; char facts[200];     /* what the question is for; a stick: on into its only folder; it looks for ExtendRR_LOG on stick 1, 2; a sound file's */
    long moved;
    int open, have, hex, acts, act;              /* a file is open; tt->a is a piece of it; no text; its row of actions is up */
    char file[LI_PATH]; uint32_t row, bottom;    /* the first letter on the screen, the first below it */
};
struct term {
    tt_cell line[TT_KEEP][TT_COLS]; uint8_t len[TT_KEEP];
    long first, last; int at, up;                /* the oldest line, the one written now, the next letter in it; so many lines are scrolled back */

    /* the line that is typed */
    int n; char arg[3][LI_PATH];                 /* arg[n] is chosen now */
    const struct tt_cmd *cmd;
    struct {
        int kind, letters, cur, top, n, nspec, per, wide, wait, word, first; uint8_t spec[TP_N];      /* wait: the names are asked for; word: why there are none (LI_); first: the cursor goes to the first name when they come */
        uint16_t idx[LI_NAMES]; char find[256];
    } p;
    struct li_answer names, a;                   /* to choose from; for the command that runs */
    int asked;                                   /* 1: names, 2: a */

    /* the command that runs */
    const struct tt_cmd *run;
    int step, turn, count, pause, carry, hit; long began, since, mark, nr; int64_t bytes;      /* began, mark: tt_run; the rest is the command's, 0 at its start */
    char path[LI_PATH], part[1024], module[32], why[160];
    struct { int tid; unsigned long t; } was[TT_THREADS]; int nwas; long was_ms; struct li_cpu cpu[2];
    struct tt_files fx; int came;                /* came: the explorer is one step back */
    int keys;                                    /* the picture of the keys is up, until the next key */
    struct loglive *log;

    long said_ms; char said[80]; int saving;      /* a line about the last save */
};
extern struct term *tt;
extern char tt_cwd[LI_PATH];                     /* stays when the page is left, as the last lines do */

/* term_page.c */
int  tt_ask(int what, const char *path, uint32_t at);     /* for the command that runs. 0 = asked; else it has said why not: done */
int  tt_failed(const char *name);                /* tt->a is no answer: it says why. 1 = so */
int  tt_where(const char *typed, char out[LI_PATH]);      /* a typed name as a whole one; 0 = too long */
int  tt_lists(const char *path);                 /* how li_ask lists it: places of ours may be a link */
const char *tt_short(const char *path);          /* "~/x" */
void tt_save(void);
void tt_note(const char *t);                     /* in the last row, for five seconds */
/* term_cmd.c */
void tt_run(void);                               /* tt->cmd with what is in tt->arg */
void tt_start(const char *line);                 /* a whole line, its words apart by '\x1f' */
void tt_stop(void);
void tt_after(int goes_on);                      /* the command has returned that */
int  tt_history(int i, char *out, size_t n);     /* 0 = the newest. Returns 0 = no such line */
/* term_pick.c */
void tt_begin(void);                           /* the command */
void tt_names(void);                           /* the reader's answer is in tt->names */
int  tt_turn(int d, int fast);
int  tt_push(void);
int  tt_back(void);
void tt_item(int i, char *out, size_t n, int *col);
void tt_help(char *out, size_t n);
void tt_grep_in(const char *path);             /* "grep _ path": the word is asked for */
void tt_prompt(char *out, size_t n);           /* "extendrr:~$ " */
void tt_typed(char *out, size_t n);            /* what is typed so far */

/* term_files.c, term_view.c */
void tt_files_turn(int d);
int  tt_files_back(void);                        /* 0 = there is nothing above: the explorer is done */
void tt_files_again(void);                       /* one step back into it, as it was left */
void tt_files_leave(void);                       /* it is done: tt_after */
void tt_files_place(int k);                      /* SHIFT + a pad, 0 .. 7 */
const char *tt_reason(int word);                 /* why the reader has no answer, LI_ */
const char *tt_files_place_name(int k);          /* NULL = none on that pad */
void tt_files_draw(tt_cell (*to)[TT_COLS]);
void tt_view_open(void);                         /* the file fx.file */
void tt_view_answer(void);
void tt_view_turn(int d);
void tt_view_push(void);                         /* it may start another command, or be closed (fx.open) */
void tt_view_draw(tt_cell (*to)[TT_COLS]);
void tt_view_hex(tt_cell *to, const char *t, int n, int per, uint32_t at);
int  tt_put(tt_cell *row, int at, int to, int col, const char *t);       /* letters of ours up to a column. Returns where it ends */
/* term_keys.c */
int  tt_words(const char *w[12]);                /* key, what it does now, key, .. Returns how many of both */
void tt_keys_draw(tt_cell (*to)[TT_COLS]);

/* term_draw.c */
struct tt_look { int shift; char deck[DECKS_MOST][24]; int soon[DECKS_MOST]; };      /* a SHIFT is held; "1 -2:31" of each deck, "" = no song; under 30 s left */
extern const char *const tt_pads[2][4];
void tt_draw(uint16_t *px, const struct tt_look *l, int all);

void tt_match(int col, const char *line, const char *word);      /* term_file.c: the line, the word in it in red */

/* numbers in words */
const char *tt_kb(uint64_t kb);                  /* "58.2 GB". Four at a time */
void tt_bar(int pc, int wide);                   /* [|||||      42 %] */
const char *tt_thread_does(const char *name);    /* what is known about it, "" = nothing */
int  tt_threads(int by_core);                    /* tt->a is LS_THREADS: how busy each was since the last time. Returns how many */
void tt_thread_line(int i);                      /* of those, the busiest first */
int  tt_thread_share(const char *name);          /* of all whose name begins so, tenths of a percent of a core */

/* ---- term_sys.c, reader's thread: LI_SYS with at = one of these. Lines, their parts apart by a tab ----
 *   THREADS  "now MS", the cpu lines of /proc/stat, then for each thread of the player: number, core, ticks, state, name
 *   PROCS    for each program: number, state, ticks, KB of memory (0 = a part of the system itself), name
 *   DISKS    what, where, kind, KB in all, KB free
 *   MOUNTS   /proc/self/mounts as it is      MESSAGES  the end of the system's own messages */
enum { LS_THREADS, LS_PROCS, LS_DISKS, LS_MOUNTS, LS_MESSAGES };
#endif
