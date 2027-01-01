/* tm_file.c -- ExtendRR: Track Memory: the file on the stick (see trackmem.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ExtendRR_NOTES.txt next to ExtendRR.txt: a first line with the number of the save, a song a line, and a last line with how many there are
 * and a sum over all of it. Without that last line, or with another sum, a file is not whole.
 *
 * A save, and the power may go at any place in it:
 *   1. what is on the stick is read again, and the changed songs are put into that: another stick's notes are never lost;
 *   2. all of it goes into a new file with a temporary name, to the end (fsync), and is read back and compared;
 *   3. the file that was there becomes ExtendRR_NOTES.old, the last good copy;
 *   4. the new one gets its name.
 * After each of these the folder is made sure of too. So at every moment one whole file is there, and reading takes the whole one with
 * the highest number, whatever it is called. A temporary file that is the newest whole one is not touched: the next save takes the
 * other temporary name. If a file is there and cannot be read, nothing is written at all.
 *
 * An older stick has them as RRMODS_NOTES. These are read when no ExtendRR_NOTES is whole, and stay as they are: the save makes new ones.
 */
#include "trackmem.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../platform/settle.h"

#define HEAD "ExtendRR song notes, version "
#define VERSION 1
#define MOST_LINE 700
enum { MAIN, OLD, NEW1, NEW2, FILES, WAS = FILES, ALL = 2 * FILES };      /* WAS + MAIN ...: the older names */
static const char *const NAME[ALL] = { "ExtendRR_NOTES.txt", "ExtendRR_NOTES.old", "ExtendRR_NOTES.new", "ExtendRR_NOTES.ne2",
                                       "RRMODS_NOTES.txt", "RRMODS_NOTES.old", "RRMODS_NOTES.new", "RRMODS_NOTES.ne2" };

/* ---- the text ---- */
static uint32_t sum(const char *t, size_t n) { uint32_t s = 2166136261u; while (n--) s = (s ^ (uint8_t)*t++) * 16777619u; return s; }
static int whole_number(const char *t, long lo, long hi, int *o) { char *e; long v; if (!*t) return 0; v = strtol(t, &e, 10); if (*e || v < lo || v > hi) return 0; *o = (int)v; return 1; }
static void words_of(struct tm_rec *r, char *t)          /* "long intro, peak time"; the ones we do not know stay in other */
{
    for (char *w = t, *next; w; w = next) {
        int i = 0; size_t have = strlen(r->other);
        if ((next = strstr(w, ", "))) { *next = 0; next += 2; }
        while (i < TM_WORDS && strcmp(w, tm_word[i])) i++;
        if (i < TM_WORDS) r->words |= 1u << i;
        else if (*w && have + strlen(w) + 9 < sizeof r->other) snprintf(r->other + have, sizeof r->other - have, "%swords %s", have ? "\t" : "", w);
    }
}
static int line_in(struct tm_set *s, char *line)         /* one song. 0 = taken */
{
    struct tm_rec r; char *f[24]; int n = 0, v;
    for (char *t = line; t && n < 24; ) { f[n++] = t; if ((t = strchr(t, '\t'))) *t++ = 0; }
    if (n < 3) return -1;
    tm_blank(&r, f[0], f[1]);
    for (int i = 2; i < n; i++) {
        char *x = strchr(f[i], ' '); size_t have = strlen(r.other);
        if (x) x++;
        if (x && !strncmp(f[i], "stars ", 6) && whole_number(x, 1, 5, &v)) r.stars = (uint8_t)v;
        else if (x && !strncmp(f[i], "trim ", 5) && whole_number(x, -TM_TRIM_MOST, TM_TRIM_MOST, &v)) r.trim = (int8_t)v;
        else if (x && !strncmp(f[i], "vocal ", 6) && whole_number(x, 0, 86400, &v)) r.vocal = v;
        else if (x && !strncmp(f[i], "out ", 4) && whole_number(x, 0, 86400, &v)) r.out = v;
        else if (x && !strncmp(f[i], "with ", 5)) tm_clean(r.with, sizeof r.with, x);
        else if (x && !strncmp(f[i], "words ", 6)) words_of(&r, x);
        else if (*f[i] && have + strlen(f[i]) + 2 < sizeof r.other) snprintf(r.other + have, sizeof r.other - have, "%s%s", have ? "\t" : "", f[i]);
    }
    return tm_is_blank(&r) ? 0 : tm_set_put(s, &r);
}
static int line_out(char *o, size_t n, const struct tm_rec *r)
{
    int k = snprintf(o, n, "%s\t%s", r->title, r->artist), first = 1;
    if (r->stars) k += snprintf(o + k, n - (size_t)k, "\tstars %d", r->stars);
    if (r->trim != TM_NO_TRIM) k += snprintf(o + k, n - (size_t)k, "\ttrim %d", r->trim);
    if (r->vocal >= 0) k += snprintf(o + k, n - (size_t)k, "\tvocal %d", r->vocal);
    if (r->out >= 0) k += snprintf(o + k, n - (size_t)k, "\tout %d", r->out);
    if (r->with[0]) k += snprintf(o + k, n - (size_t)k, "\twith %s", r->with);
    for (int i = 0; i < TM_WORDS; i++) if (r->words >> i & 1) { k += snprintf(o + k, n - (size_t)k, "%s%s", first ? "\twords " : ", ", tm_word[i]); first = 0; }
    if (r->other[0]) k += snprintf(o + k, n - (size_t)k, "\t%s", r->other);
    return k + snprintf(o + k, n - (size_t)k, "\n");
}
static char *text_of(const struct tm_set *s, unsigned number, size_t *len)
{
    size_t room = 400 + (size_t)s->n * MOST_LINE, k; char *t = malloc(room);
    if (!t) return NULL;
    k = (size_t)snprintf(t, room, HEAD "%d, save %u. Made by the player: do not change it by hand\n", VERSION, number);
    for (int i = 0; i < s->n; i++) k += (size_t)line_out(t + k, room - k, &s->r[i]);
    k += (size_t)snprintf(t + k, room - k, "end %d %08x\n", s->n, sum(t, k));
    *len = k;
    return t;
}

/* ---- the files ---- */
enum { ABSENT, DAMAGED, WHOLE, LATER };                  /* LATER: a newer version's, whole. The last line has to stay as it is in every version */
struct look { int is; unsigned number; char *text; size_t n; };
static int look_at(int dir, const char *name, struct look *o)            /* 0, or TM_: it is there and cannot be read */
{
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC), version = 0, n = 0, lines = 0; size_t room = 0; unsigned s = 0;
    memset(o, 0, sizeof *o);
    if (fd < 0) return errno == ENOENT ? 0 : TM_READ_ERR;
    for (ssize_t k = 1; k > 0 || (k < 0 && errno == EINTR); ) {
        if (o->n + 4097 > room) { char *t = room > TM_BYTES ? NULL : realloc(o->text, room += 65536); if (!t) { close(fd); free(o->text); o->text = NULL; return room > TM_BYTES ? TM_READ_ERR : TM_NO_MEMORY; } o->text = t; }
        k = read(fd, o->text + o->n, 4096);
        if (k > 0) o->n += (size_t)k; else if (k < 0 && errno != EINTR) { close(fd); free(o->text); o->text = NULL; return TM_READ_ERR; }
    }
    close(fd);
    o->text[o->n] = 0; o->is = DAMAGED;
    const char *h = strstr(o->text, HEAD + 8);      /* " song notes, version ": before it stands the name the mods had when it was saved */
    if (strlen(o->text) != o->n || !h || h - o->text > 8 || sscanf(h + sizeof HEAD - 1 - 8, "%d, save %u", &version, &o->number) != 2) return 0;
    char *end = o->n > 1 && o->text[o->n - 1] == '\n' ? o->text + o->n - 1 : NULL;
    while (end && end > o->text && end[-1] != '\n') end--;
    for (char *l = o->text; l < end && (l = strchr(l, '\n')) && l + 1 < end; l++) lines++;        /* the songs: without the first line and the last */
    if (end && end > o->text && sscanf(end, "end %d %8x", &n, &s) == 2 && n == lines && s == sum(o->text, (size_t)(end - o->text))) o->is = version > VERSION ? LATER : WHOLE;
    return 0;
}
static int look_all(int dir, struct look *f, int *best)                  /* best: the newest whole one, -1 = none */
{
    int rc = 0; *best = -1;
    for (int i = 0; i < ALL; i++) memset(&f[i], 0, sizeof f[i]);
    for (int i = 0; i < ALL && !rc && (i != WAS || *best < 0); i++) {      /* the older names only when the new ones have nothing whole */
        rc = look_at(dir, NAME[i], &f[i]);
        if (!rc && f[i].is == LATER) rc = TM_NEWER;
        if (!rc && f[i].is == WHOLE && (*best < 0 || f[i].number > f[*best].number)) *best = i;
    }
    return rc;
}
static void let_go(struct look *f) { for (int i = 0; i < ALL; i++) { free(f[i].text); f[i].text = NULL; } }
static int read_in(struct look *f, int best, struct tm_set *s)
{
    int from = best >= 0 ? best : f[MAIN].is == DAMAGED ? MAIN : f[OLD].is == DAMAGED ? OLD : f[WAS].is == DAMAGED ? WAS : f[WAS + OLD].is == DAMAGED ? WAS + OLD : -1, rc = 0;
    if (from < 0) return TM_NO_FILE;
    s->number = f[from].number;
    char *t = strchr(f[from].text, '\n');
    for (t = t ? t + 1 : NULL; t && *t && !rc; ) {
        char *e = strchr(t, '\n');
        if (!e) break;                                   /* cut off in it */
        *e = 0;
        if (strncmp(t, "end ", 4) || strchr(t, '\t')) { int k = line_in(s, t); if (k == TM_NO_MEMORY) rc = k; }
        t = e + 1;
    }
    return rc ? rc : best == MAIN || best == WAS ? TM_OK : best >= 0 ? TM_COPY : s->n ? TM_PARTS : TM_NO_FILE;
}
int tm_load(int dir, struct tm_set *s)
{
    struct look f[ALL]; int best, rc;
    memset(s, 0, sizeof *s);
    rc = look_all(dir, f, &best);
    if (!rc) rc = read_in(f, best, s);
    let_go(f);
    if (rc < 0) tm_free(s);
    return rc;
}
static int why(int e) { return e == ENOSPC ? TM_FULL : e == EROFS || e == EACCES || e == EPERM ? TM_LOCKED : TM_WRITE_ERR; }
static int put_file(int dir, const char *name, const char *t, size_t n)  /* all of it on the stick, and it reads the same; else it is gone again */
{
    struct look back; int e = 0, same, fd = openat(dir, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) return why(errno);
    for (size_t at = 0; at < n && !e; ) {
        ssize_t k = write(fd, t + at, n - at > 4096 ? 4096 : n - at);
        if (k > 0) at += (size_t)k; else if (!k) e = EIO; else if (errno != EINTR) e = errno;
    }
    if (!e && fsync(fd)) e = errno ? errno : EIO;
    if (close(fd) && !e) e = errno ? errno : EIO;
    if (!e) { same = !look_at(dir, name, &back) && back.is == WHOLE && back.n == n && !memcmp(back.text, t, n); free(back.text); if (!same) e = EIO; }
    if (e) unlinkat(dir, name, 0);
    return e ? why(e) : 0;
}
static int folder_sure(int dir) { return fsync(dir) && errno != EINVAL ? why(errno) : 0; }        /* EINVAL: this file system has no such thing */
int tm_save(int dir, const struct tm_set *changes, struct tm_set *all)
{
    struct look f[ALL]; int best, rc, tmp; char *t = NULL; size_t n = 0; unsigned number = 0;
    memset(all, 0, sizeof *all);
    rc = look_all(dir, f, &best);
    for (int i = 0; i < ALL; i++) if (f[i].number > number) number = f[i].number;
    if (!rc && (rc = read_in(f, best, all)) > 0) rc = 0;
    let_go(f);
    for (int i = 0; i < changes->n && !rc; i++) if (changes->r[i].changed) { struct tm_rec r = changes->r[i]; r.changed = 0; tm_fill(&r, tm_find(all, r.title, r.artist)); rc = tm_set_put(all, &r); }
    for (int i = 0; i < all->n; ) if (tm_is_blank(&all->r[i])) all->r[i] = all->r[--all->n]; else i++;
    if (!rc && !(t = text_of(all, all->number = number + 1, &n))) rc = TM_NO_MEMORY;
    if (!rc && n >= TM_BYTES) rc = TM_MANY;
    if (rc) goto out;
    tmp = best == NEW1 ? NEW2 : NEW1;
    if (f[tmp].is != ABSENT && unlinkat(dir, NAME[tmp], 0)) { rc = why(errno); goto out; }
    if ((rc = put_file(dir, NAME[tmp], t, n)) || (rc = folder_sure(dir))) goto out;
    if (f[MAIN].is == WHOLE || (f[MAIN].is == DAMAGED && f[OLD].is != WHOLE)) {
        if (renameat(dir, NAME[MAIN], dir, NAME[OLD])) { rc = why(errno); goto out; }
        rrp_settle(dir, NAME[OLD]);
        if ((rc = folder_sure(dir))) goto out;
    }
    if (renameat(dir, NAME[tmp], dir, NAME[MAIN])) { rc = why(errno); goto out; }
    if (rrp_settle(dir, NAME[MAIN])) { rc = why(errno); goto out; }
    if ((rc = folder_sure(dir))) goto out;
    tmp = NEW1 + NEW2 - tmp;                             /* the other one is older now */
    if (f[tmp].is != ABSENT) unlinkat(dir, NAME[tmp], 0);
out:
    free(t);
    if (rc) tm_free(all);
    return rc;
}
