/* loglive.c -- ExtendRR: follows our own log while it is written (see loglive.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../ask/loglive.h"

#ifndef LOGLIVE_FILE
#define LOGLIVE_FILE XRR_LOG                     /* a test has its own */
#endif
#define BACK  (64 * 1024)                        /* without a word: this much of what is there already */
#define PIECE 4096
#define A_CALL (32 * 1024)

struct loglive {
    int  fd, cut;                                /* cut: the line at hand is longer than fits, or it began before we came */
    long at, last;                               /* read up to here; the number of the newest line */
    long floor;                                  /* lines up to this number are dropped */
    int  n;                                      /* letters in now */
    char word[48], now[LOGLIVE_WIDE], line[LOGLIVE_LINES][LOGLIVE_WIDE];
};

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int has(const char *t, const char *word)
{
    if (!word[0]) return 1;
    for (; *t; t++) { int i = 0; while (word[i] && low((unsigned char)t[i]) == low((unsigned char)word[i])) i++; if (!word[i]) return 1; }
    return 0;
}
static void begin(struct loglive *l)
{
    long end = (long)lseek(l->fd, 0, SEEK_END);
    l->at = l->word[0] || end <= BACK ? 0 : end - BACK;
    l->n = 0; l->cut = l->at > 0 ? 2 : 0;        /* 2: the rest of a line whose beginning we do not have */
}
struct loglive *loglive_open(const char *word)
{
    int fd = open(LOGLIVE_FILE, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return NULL;
    struct loglive *l = mmap(NULL, sizeof *l, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);      /* pages come with their first line */
    if (l == MAP_FAILED) { close(fd); return NULL; }
    l->fd = fd;
    loglive_word(l, word);
    return l;
}
void loglive_close(struct loglive *l) { if (l) { close(l->fd); munmap(l, sizeof *l); } }
void loglive_word(struct loglive *l, const char *word)
{
    snprintf(l->word, sizeof l->word, "%s", word ? word : "");
    l->floor = l->last;
    begin(l);
}
static int line_end(struct loglive *l)           /* 1 = it is held */
{
    int keep = l->cut != 2;
    l->now[l->n] = 0;
    if (l->cut == 1) memcpy(l->now + LOGLIVE_WIDE - 4, "...", 4);
    keep = keep && has(l->now, l->word);
    if (keep) memcpy(l->line[++l->last % LOGLIVE_LINES], l->now, (size_t)(l->cut ? LOGLIVE_WIDE : l->n + 1));
    l->n = l->cut = 0;
    return keep;
}
int loglive_poll(struct loglive *l, long *behind)
{
    char b[PIECE];
    long end = (long)lseek(l->fd, 0, SEEK_END);
    int took = 0;
    if (end < l->at) begin(l);                   /* it is shorter than it was: another log */
    for (int left = A_CALL; left > 0 && l->at < end; left -= PIECE) {
        ssize_t got = pread(l->fd, b, sizeof b, l->at);
        if (got <= 0) break;                     /* also when a signal came in between: the next call has it */
        l->at += got;
        for (ssize_t i = 0; i < got; i++) {
            unsigned char c = (unsigned char)b[i];
            if (c == '\n') {
                if ((took += line_end(l)) < LOGLIVE_LINES) continue;
                l->at -= got - i - 1;            /* no more than it can hold: the rest of this piece is for the next call */
                left = 0; break;
            }
            if (l->cut) continue;
            if (l->n == LOGLIVE_WIDE - 1) { l->cut = 1; continue; }
            l->now[l->n++] = c == '\t' ? ' ' : c < 32 || c == 127 ? '?' : (char)c;
        }
    }
    if (behind) *behind = end > l->at ? end - l->at : 0;
    return took;
}
long loglive_last(const struct loglive *l) { return l->last; }
long loglive_first(const struct loglive *l) { long f = l->last - LOGLIVE_LINES + 1; return f > l->floor ? f : l->floor + 1; }
const char *loglive_line(const struct loglive *l, long nr) { return nr < loglive_first(l) || nr > l->last ? "" : l->line[nr % LOGLIVE_LINES]; }

static const char *number(const char *p, long *v)
{
    long n = 0; const char *s = p;
    while (*p >= '0' && *p <= '9' && n < 200000000L) n = n * 10 + (*p++ - '0');
    if (v) *v = p > s ? n : -1;
    return p;
}
const char *loglive_split(const char *line, long *ms, long *tid)
{
    const char *p = number(line, ms), *q;
    if (tid) *tid = -1;
    if (p == line || strncmp(p, " tid=", 5)) { if (ms) *ms = -1; return line; }
    q = number(p + 5, tid);
    return *q == ' ' ? q + 1 : q;
}
