/* mine_stick.c -- ExtendRR host tests: the saving of the DJ's own playlists (mine_file.c) as a thread of its own, on a stick that is
 * pulled at any call that changes it, and put in again. In place of mine_file.c; the hand beside it: mine_race.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A file that was not synced when the stick went is then empty, half there or whole. What was open stays dead, also when the stick is in again.
 */
#include "../src/mods/browse/mine_as_tags.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mine_stick.h"

static struct mine_seen Z; static char w_in[300], w_away[300];
static int w_left, w_dead, w_back, w_calm = 1;   /* pulled before so many more calls, 0 = no; it is out; for so many steps more; nobody pulls */
static unsigned w_kept; static int w_had;        /* what the DJ was told is saved */
static uint32_t w_x = 99;
static uint32_t w_rnd(uint32_t n) { w_x ^= w_x << 13; w_x ^= w_x >> 17; w_x ^= w_x << 5; return w_x % n; }
static struct { ino_t file; int fd; } w_raw[32]; static int w_nraw;      /* not synced since they were opened to be written */

static struct xrr_played w_song[2][TAG_MAX]; static char w_text[TAG_TEXT];
static int look(const char *root, int i, tag_set *f)             /* playlists.txt or its copy: 1 = whole */
{
    char p[400]; snprintf(p, sizeof p, "%s/ExtendRR_LOG/" TAG_FILE "%s.txt", root, i ? "-copy" : "");
    FILE *t = fopen(p, "r"); const size_t n = t ? fread(w_text, 1, sizeof w_text, t) : 0;
    if (t) fclose(t);
    *f = (tag_set){ .song = w_song[i] }; brw_tag_read(w_text, n, f);
    return f->whole;
}
static void check(void)                          /* what somebody who starts the player now would find */
{
    tag_set f[2]; const int a = look(w_away, 0, &f[0]), b = look(w_away, 1, &f[1]); unsigned best = 0;
    Z.cut_file += w_had && !a; Z.cut_copy += w_had && !b;
    if (!a && !b) { Z.both += w_had; return; }
    for (int i = 0; i < 2; i++) if (f[i].whole) {
        if (f[i].rev > best) best = f[i].rev;
        for (int k = 0; k < f[i].n; k++) { int named = 0; for (int j = 0; j < f[i].n && !named; j++) named = MY_NAME(&f[i].song[j]) && MY_LIST(&f[i].song[j]) == MY_LIST(&f[i].song[k]); Z.stray += !named; }
    }
    Z.older += best < w_kept; w_had = 1;
}
static void pull(void)
{
    struct stat s;
    while (w_nraw) { const int fd = w_raw[--w_nraw].fd, how = (int)w_rnd(3); if (how < 2 && !fstat(fd, &s) && ftruncate(fd, how ? s.st_size / 2 : 0)) Z.odd++; close(fd); }
    w_dead = 1; w_left = 0; w_back = (int)w_rnd(40); Z.pulls++;
    if (rename(w_in, w_away)) Z.odd++;
    check(); __atomic_store_n(&Z.out, 1, __ATOMIC_RELEASE);
}
static void back(void) { if (rename(w_away, w_in)) Z.odd++; w_dead = 0; __atomic_store_n(&Z.out, 0, __ATOMIC_RELEASE); }
static int gone(void) { if (!w_dead && w_left && !--w_left) pull(); if (w_dead) errno = EIO; return w_dead; }

static int w_openat(int dir, const char *name, int flags, ...)
{
    va_list a; va_start(a, flags); const int mode = flags & O_CREAT ? va_arg(a, int) : 0; va_end(a); struct stat s;
    if (flags & O_CREAT ? gone() : w_dead) { errno = EIO; return -1; }
    if (flags & O_CREAT && !w_calm && (!strcmp(name, TAG_FILE ".txt") || !strcmp(name, TAG_FILE "-copy.txt")) && !w_rnd(3)) w_left = 1 + (int)w_rnd(8);      /* in the middle of this one, or of the next */
    const int fd = openat(dir, name, flags, mode);
    if (fd >= 0 && flags & O_CREAT && w_nraw < 32 && !fstat(fd, &s)) { w_raw[w_nraw].file = s.st_ino; w_raw[w_nraw++].fd = dup(fd); }
    return fd;
}
static ssize_t w_read(int fd, void *p, size_t n) { if (w_dead) { errno = EIO; return -1; } return read(fd, p, n); }
static ssize_t w_write(int fd, const void *p, size_t n) { return gone() ? -1 : write(fd, p, n > 3000 ? 1 + w_rnd((uint32_t)n) : n); }
static int w_fsync(int fd)
{
    struct stat s;
    if (gone()) return -1;
    if (!fstat(fd, &s)) for (int i = 0; i < w_nraw; i++) if (w_raw[i].file == s.st_ino) { close(w_raw[i].fd); w_raw[i--] = w_raw[--w_nraw]; }
    return 0;                                    /* the disk of the bench has nothing to do with it */
}
static int w_unlinkat(int d, const char *n, int f) { return gone() ? -1 : unlinkat(d, n, f); }
static int w_mkdirat(int d, const char *n, mode_t m) { return gone() ? -1 : mkdirat(d, n, m); }
static int w_loads(void) { return __atomic_load_n(&Z.loads, __ATOMIC_ACQUIRE); }
#define openat w_openat
#define read w_read
#define write w_write
#define fsync w_fsync
#define unlinkat w_unlinkat
#define mkdirat w_mkdirat
#define xrr_browse_loads w_loads
#include "../src/mods/browse/mine_file.c"
#undef openat
#undef read
#undef write
#undef fsync
#undef unlinkat
#undef mkdirat

/* ---------------------------------- the thread --------------------------------- */
static pthread_t w_th; static int w_stop; static long w_t;
static void one(void)
{
    const unsigned was = S.on.rev;
    brw_my_step(w_t += 250);
    if (S.on.rev != was && S.on.rev) Z.saves++;
    if (!w_dead && brw_tag_state() == TAGS_SAVED && S.on.rev) { w_kept = S.on.rev; w_had = 1; }
}
static void *saver(void *arg)                    /* as taglist_file.c worker(), only faster */
{
    (void)arg;
    while (!__atomic_load_n(&w_stop, __ATOMIC_ACQUIRE)) {
        if (w_dead) { if (--w_back <= 0) back(); } else if (!w_left && !w_rnd(9)) w_left = 1 + (int)w_rnd(24);
        one(); usleep(100);
    }
    w_left = 0; w_calm = 1; if (w_dead) back();
    for (int i = 0; i < 400; i++) one();         /* 100 s in peace */
    return NULL;
}
struct mine_seen *mine_stick_start(const char *in, const char *away, long clock, uint32_t seed)
{
    snprintf(w_in, sizeof w_in, "%s", in); snprintf(w_away, sizeof w_away, "%s", away); w_t = clock; w_x = seed | 1; w_stop = w_had = w_calm = 0; w_kept = 0;
    return pthread_create(&w_th, NULL, saver, NULL) ? NULL : &Z;
}
long mine_stick_stop(void) { __atomic_store_n(&w_stop, 1, __ATOMIC_RELEASE); pthread_join(w_th, NULL); return w_t; }
int mine_stick_same(void)                        /* both files are what the player has */
{
    static struct xrr_played song[TAG_MAX]; tag_set f, m = { .song = song }; int ok = 1;
    brw_tag_get(&m);
    for (int i = 0; i < 2; i++) { ok &= look(w_in, i, &f) && f.n == m.n && f.rev == m.rev && f.id == m.id; for (int k = 0; ok && k < m.n; k++) ok = brw_tag_alike(&f.song[k], &m.song[k]) && !strcmp(f.song[k].title, m.song[k].title); }
    return ok;
}
