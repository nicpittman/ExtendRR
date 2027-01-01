/* loglive.h -- ExtendRR: follows our own log while it is written, for a page that shows its last lines.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The log is a file in the player's memory (XRR_LOG, at most 8 MB), so reading it waits for nothing: no thread, no lock. The page
 * that opens a follower asks it now and then (loglive_poll, from its tick) and closes it when it is left: until then it has 130 KB of
 * memory, afterwards nothing. One thread for each follower, any number of followers. It only reads.
 *
 * Lines have numbers, 1 for the first one it took, and keep them: a page that pauses remembers the number it stands on and goes on
 * polling. The last LOGLIVE_LINES are held.
 */
#ifndef XRR_LOGLIVE_H
#define XRR_LOGLIVE_H

#define LOGLIVE_LINES 320                        /* held at a time */
#define LOGLIVE_WIDE  400                        /* of a line, its 0 included; a longer one ends in "..." */

struct loglive;
/* word: only lines that have it, in small or capital letters; NULL or "" = every line. It begins with what is there already: with a
 * word from the start of the log, without one 64 KB before its end. NULL = there is no log, or no memory */
struct loglive *loglive_open(const char *word);
void loglive_close(struct loglive *l);           /* NULL is allowed */
/* Reads what is new, at most 32 KB and LOGLIVE_LINES lines a call: who looks at the new ones after each call misses none. Returns how
 * many lines it took; *behind (may be NULL) = the bytes it has not seen yet. (Every line from the start of the log: the word " tid=") */
int  loglive_poll(struct loglive *l, long *behind);
void loglive_word(struct loglive *l, const char *word);      /* another word: everything held is dropped, and it begins as after open. Numbers go on */
long loglive_first(const struct loglive *l);     /* the oldest line held, and the newest. first > last: none */
long loglive_last(const struct loglive *l);
/* A line without its end, "" when it is not held. Good until the next poll. Control letters are "?" already; a letter of UTF-8 may
 * be cut at the end */
const char *loglive_line(const struct loglive *l, long nr);
/* "123456 tid=789 MENU_OPEN ..." -> where its words begin; *ms, *tid (may be NULL): when, and which thread; -1 = the line has none */
const char *loglive_split(const char *line, long *ms, long *tid);

#endif
