/* host_taglist_test.c -- ExtendRR: the tag list (src/mods/browse/taglist.c, taglist_text.c, taglist_file.c with the real savelog.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A folder stands for the player's sticks. The power goes at every single call that changes the stick, and what a FAT stick has then is made up
 * as badly as it can be: a file that was not synced since it was written has no length, or half of it. The page and its keys:
 * host_tagpage_test.c.
 */
#define HOST_U32
#include "host.h"
#include <setjmp.h>
#include <sys/stat.h>
static char w_dir[200];
const char *rrp_media_root(void) { return w_dir; }
static int t_stock, t_loads;
int xrr_cfg(const char *k, char *o, size_t n) { if (strcmp(k, "tag_list")) return 0; snprintf(o, n, "%s", __atomic_load_n(&t_stock, __ATOMIC_RELAXED) ? "stock" : "ours"); return 1; }
int brw_tag_on(void) { return !__atomic_load_n(&t_stock, __ATOMIC_RELAXED); }
int xrr_browse_loads(void) { return __atomic_load_n(&t_loads, __ATOMIC_RELAXED); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_tele_save(int dir) { (void)dir; return 0; }

/* ------------------------- the stick, and the power ------------------------- */
static int w_calls, w_die, w_fail, w_err, w_short;       /* the power goes before call w_die; call w_fail and all after it fail; so many bytes at once */
static jmp_buf w_off;
static ino_t w_raw[64]; static int w_nraw;               /* files whose length is not on the stick yet */
static void raw(ino_t i, int on) { int k = 0; while (k < w_nraw && w_raw[k] != i) k++; if (on && k == w_nraw && k < 64) w_raw[w_nraw++] = i; else if (!on && k < w_nraw) w_raw[k] = w_raw[--w_nraw]; }
static int call(void)
{
    const int n = __atomic_add_fetch(&w_calls, 1, __ATOMIC_RELAXED);
    if (w_die && n == w_die) longjmp(w_off, 1);
    if (w_fail && n >= w_fail) { errno = w_err; return -1; }
    return 0;
}
static int w_openat(int dir, const char *name, int flags, ...)
{
    va_list a; va_start(a, flags); const int mode = flags & O_CREAT ? va_arg(a, int) : 0; va_end(a);
    if (flags & O_CREAT && call()) return -1;
    const int fd = openat(dir, name, flags, mode); struct stat s;
    if (fd >= 0 && flags & O_CREAT && !fstat(fd, &s)) raw(s.st_ino, 1);
    return fd;
}
static ssize_t w_write(int fd, const void *p, size_t n) { if (call()) return -1; return write(fd, p, w_short && n > (size_t)w_short ? (size_t)w_short : n); }
static int w_fsync(int fd) { struct stat s; if (call()) return -1; if (!fstat(fd, &s)) raw(s.st_ino, 0); return fsync(fd); }
static int w_unlinkat(int d, const char *n, int f) { if (call()) return -1; return unlinkat(d, n, f); }
static int w_mkdirat(int d, const char *n, mode_t m) { if (call()) return -1; return mkdirat(d, n, m); }

/* a library: song i of it has number base + i */
#include "../src/mods/browse/taglist.h"
struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen = 1;
static uint32_t t_base[4];
const struct lib *brw_lib_of(int kind) { return kind == 2 || kind == 3 ? g_lib[kind - 2] : NULL; }
int brw_lib_find(const struct lib *l, uint32_t id) { const uint32_t b = t_base[l->kind]; return id >= b && id - b < l->n ? (int)(id - b) : -1; }
const struct lib *brw_hist_where(const struct xrr_played *p, int *ti)            /* as browser_history.c */
{
    for (int k = 0; k < 2; k++) { const struct lib *l = brw_lib_of(k ? 5 - p->kind : p->kind); if (l && (*ti = brw_lib_find(l, p->id)) >= 0 && p->file == xrr_history_file(l->pool + l->t[*ti].path)) return l; }
    return NULL;
}
static uint32_t str(struct lib *l, const char *t) { const uint32_t at = (uint32_t)l->used; strcpy(l->pool + at, t); l->used += strlen(t) + 1; return at; }
static void lib_put_(int kind, uint32_t base, int n, int first)          /* songs first .. of the world */
{
    struct lib *l = calloc(1, sizeof *l); char x[200];
    l->kind = kind; l->n = (uint32_t)n; l->t = calloc((size_t)n + 1, sizeof *l->t); l->pool = malloc((size_t)n * 200 + 16); str(l, "");
    for (int i = 0; i < n; i++) {
        const int s = first + i; struct trk *t = &l->t[i];
        t->id = base + (uint32_t)i; t->secs = (uint16_t)(200 + s % 97); t->bpm_x100 = 12000 + (uint32_t)s;
        snprintf(x, sizeof x, "/Contents/X%d/file %d.mp3", kind, s / 2 * 2); t->path = str(l, x);              /* two songs each have the same file name */
        snprintf(x, sizeof x, "Song %d", s); t->title = str(l, x); snprintf(x, sizeof x, "Artist %d", s % 9); t->artist = str(l, x); t->key = str(l, "8A");
    }
    pthread_mutex_lock(&g_lib_mx);
    struct lib *old = g_lib[kind - 2]; g_lib[kind - 2] = l; t_base[kind] = base; __atomic_add_fetch(&g_lib_gen, 1, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_lib_mx);
    if (old) { free(old->t); free(old->pool); free(old); }
}
static void lib_out(int kind) { struct lib *o = g_lib[kind - 2]; pthread_mutex_lock(&g_lib_mx); g_lib[kind - 2] = NULL; g_lib_gen++; pthread_mutex_unlock(&g_lib_mx); if (o) { free(o->t); free(o->pool); free(o); } }

#include "../src/mods/browse/taglist.c"
#include "../src/mods/browse/taglist_text.c"
#define openat w_openat
#define write w_write
#define fsync w_fsync
#define unlinkat w_unlinkat
#define mkdirat w_mkdirat
void brw_fav_step(long now) { (void)now; }       /* favourites: host_songlist2_test.c */
void brw_my_step(long now) { (void)now; }        /* one's own playlists: host_mine_test.c */
#include "../src/mods/browse/taglist_file.c"
#undef openat
#undef write
#undef fsync
#undef unlinkat
#undef mkdirat

/* ---------------------------------- helpers --------------------------------- */
static uint32_t t_x = 7;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static int sh(const char *c) { char all[1400]; snprintf(all, sizeof all, "cd %s && %s", w_dir, c); return system(all) == 0; }
#define LOGS "usb2/sdb/ExtendRR_LOG/"
static long T;                                   /* the thread's clock */
static void run(long ms) { for (long t = 0; t < ms; t += 250) { T += 250; step(T); } }
static void again(void)                          /* power off and on */
{
    g_n = 0; g_nr = 0; g_id = 0; g_rev = 0; memset(g_known, 0, sizeof g_known); g_nk = 0; g_cn = 0; g_cgen = g_found = ~0u; news(); memset(&S, 0, sizeof S); T += 1000;
}
/* the power goes: w_nraw files have lost their length. kind 0: all is on the stick after all, 1: nothing of them, 2: half */
static void loss(int kind)
{
    DIR *d; char p[600]; struct stat s; struct dirent *e;
    snprintf(p, sizeof p, "%s/" LOGS, w_dir);
    if (kind && (d = opendir(p))) {
        while ((e = readdir(d))) {
            snprintf(p, sizeof p, "%s/" LOGS "%s", w_dir, e->d_name);
            if (lstat(p, &s) || !S_ISREG(s.st_mode)) continue;
            for (int i = 0; i < w_nraw; i++) if (w_raw[i] == s.st_ino && truncate(p, kind == 1 ? 0 : s.st_size / 2)) { }
        }
        closedir(d);
    }
    w_nraw = 0; w_die = w_fail = w_calls = 0;
    for (int fd = 3; fd < 40; fd++) if (fcntl(fd, F_GETFD) >= 0) close(fd);
    again();
}
/* one run of the thread; the power may go in it. 1 = it did */
static int until(int die, long ms) { w_calls = 0; w_die = die; if (setjmp(w_off)) { w_die = 0; return 1; } run(ms); w_die = 0; return 0; }
static void tag(int s) { brw_tag_song(2, 1000 + (uint32_t)s, 0); }       /* song s of the world, on stick 1 */
static void names(char *o)                       /* the list as numbers of the world's songs */
{
    pthread_mutex_lock(&g_mx); *o = 0;
    for (int i = 0; i < g_n; i++) o += sprintf(o, "%s ", g_q[i].title + 5);
    pthread_mutex_unlock(&g_mx);
}
static int is(const char *want) { static char o[8000]; names(o); return !strcmp(o, want); }
static int has(int s);
/* the list is before or after, or between them: all that is in both, and nothing that is in neither ("7 8 " ..; numbers of one digit) */
static int between(const char *before, const char *after)
{
    char o[8000]; names(o);
    for (const char *p = before; *p; p += 2) if (strchr(after, *p) && !strchr(o, *p)) return 0;
    for (const char *p = o; *p; p += 2) if (!strchr(before, *p) && !strchr(after, *p)) return 0;
    return strlen(o) >= strlen(before) - 2 || !*before;
}
static int has(int s) { for (int i = 0; i < g_n; i++) if (atoi(g_q[i].title + 5) == s) return 1; return 0; }
static void fresh(const char *more) { char c[600]; w_nraw = 0; w_fail = w_die = w_short = 0; snprintf(c, sizeof c, "rm -rf usb1 usb2 away && mkdir -p usb1/sda usb2/sdb && echo x > usb2/sdb/ExtendRR.txt%s", more); sh(c); again(); }
static struct xrr_played a_song[TAG_MAX], b_song[TAG_MAX];
static char t_text[TAG_TEXT + 1], t_hurt[TAG_TEXT + 1];
static int open_files(void) { int n = 0; for (int fd = 3; fd < 100; fd++) n += fcntl(fd, F_GETFD) >= 0; return n; }

/* ----------------------------------- the text ----------------------------------- */
static void text_tests(void)
{
    tag_set a = { 0x12345678, 77, 0, a_song, 1, 0 }, b = { .song = b_song }; int ok = 1;
    for (a.n = 0; a.n < TAG_MAX; a.n++) {
        struct xrr_played *s = &a_song[a.n];
        memset(s, 0, sizeof *s); s->id = rnd(1u << 30) * 4u + 3; s->file = rnd(1u << 30) + 1; s->at = rnd(4000); s->bpm_x10 = rnd(2500); s->kind = (uint8_t)(2 + rnd(2));
        for (unsigned i = 0, n = rnd(sizeof s->title); i < n; i++) s->title[i] = (char)(a.n % 5 ? 0x20 + rnd(90) : 1 + rnd(255));
        for (unsigned i = 0, n = a.n % 7 ? rnd(sizeof s->artist) : sizeof s->artist - 1; i < n; i++) s->artist[i] = (char)(0x20 + rnd(90));
        snprintf(s->key, sizeof s->key, "%s", a.n % 3 ? "11A" : "");
    }
    const size_t n = brw_tag_write(t_text, sizeof t_text, &a);
    CHECK(n && n < TAG_TEXT / 2, "X1 500 songs are text, with room to spare");
    CHECK(brw_tag_read(t_text, n, &b) == TAG_MAX && b.whole && !b.newer && b.id == a.id && b.rev == 77, "X2 and are read again, whole");
    for (int i = 0; i < TAG_MAX; i++) { ok &= brw_tag_alike(&a_song[i], &b_song[i]) && b_song[i].id == a_song[i].id && b_song[i].at == a_song[i].at && b_song[i].bpm_x10 == a_song[i].bpm_x10 && b_song[i].kind == a_song[i].kind && !strcmp(a_song[i].key, b_song[i].key) && !strcmp(a_song[i].artist, b_song[i].artist); }
    CHECK(ok, "X3 every song as it was, also with tabs, line ends and any bytes in its title");
    for (int i = 0; i < TAG_MAX; i++) { b_song[i].id++; ok &= brw_tag_alike(&a_song[i], &b_song[i]); }
    CHECK(ok, "X4 with another number it is the same song by file name, title and length");
    CHECK(brw_tag_write(t_hurt, n - 1, &a) == 0 && brw_tag_write(t_hurt, 300, &a) == 0, "X5 no room: none, and not half of it");
    a.n = 12; const size_t m = brw_tag_write(t_text, sizeof t_text, &a); int cut = 0, less = 0;
    for (size_t k = 0; k < m; k++) { char *p = malloc(k ? k : 1); memcpy(p, t_text, k); const int got = brw_tag_read(p, k, &b); cut += b.whole; less += got > 12; free(p); }
    CHECK(!cut && !less, "X6 cut off anywhere: never whole");
    int whole = 0, few = 0, newer = 0;
    for (size_t k = 0; k < m; k++) for (int t = 0; t < 8; t++) {
        char *p = malloc(m); memcpy(p, t_text, m); p[k] ^= (char)(1 << t);
        const int got = brw_tag_read(p, m, &b); whole += b.whole; few += got < 10; newer += b.newer; free(p);
    }
    CHECK(!whole && !newer && !few, "X7 any single bit wrong: seen, costs the songs on two lines at most, and is not taken for a later version");
    for (int r = 0; r < 20000; r++) {
        const size_t k = rnd(400); char *p = malloc(k ? k : 1);
        for (size_t i = 0; i < k; i++) p[i] = r & 1 ? t_text[(i + (size_t)r) % m] : (char)rnd(256);
        for (int i = 0; k && i < 4; i++) p[rnd((uint32_t)k)] = "\t\n0 E"[rnd(5)];
        brw_tag_read(p, k, &b); whole += b.whole; free(p);
    }
    CHECK(!whole, "X8 any bytes at all: no crash, and no list");
    CHECK(brw_tag_read("", 0, &b) == 0 && !b.whole && !b.newer, "X9 an empty file");
}

/* ----------------------------------- the file ----------------------------------- */
static void file_tests(void)
{
    lib_put_(2, 1000, 600, 0);
    fresh(""); run(8000);
    CHECK(sh("! [ -e usb2/sdb/ExtendRR_LOG ]") && brw_tag_state() == TAGS_SAVED, "F1 nothing tagged: nothing is written, not even a folder");
    tag(3); run(500); CHECK(sh("! [ -e usb2/sdb/ExtendRR_LOG ]") && brw_tag_state() == TAGS_WAIT, "F2 a song: it waits a moment");
    run(1500); CHECK(sh("[ -s " LOGS "taglist.txt ] && ! [ -e usb1/sda/ExtendRR_LOG ] && [ $(ls " LOGS " | wc -l) -eq 2 ] && cmp -s " LOGS "taglist.txt " LOGS "taglist-copy.txt") && brw_tag_state() == TAGS_SAVED, "F3 then it is on the stick with ExtendRR.txt, twice");
    tag(5); tag(1); tag(4); run(2000); again(); CHECK(g_n == 0, "F4 power off"); run(2000); CHECK(is("3 5 1 4 "), "F5 power on: the list is there, in its order");
    tag(5); run(2000); again(); run(2000); CHECK(is("3 1 4 "), "F6 one taken off stays off");
    w_calls = 0; run(60000); CHECK(!w_calls && !open_files(), "F7 a minute without a change: nothing is written, nothing stays open");
    for (int i = 0; i < 40; i++) { tag(10 + i); run(500); } run(2000); again(); run(1500); CHECK(g_n == 43, "F8 forty songs one after the other: all there");
    CHECK(brw_tag_clear() == 43, "F9 cleared"); run(2000); again(); run(1500); CHECK(g_n == 0 && g_id, "F10 and that stays too");
    for (int i = 0; i < 520; i++) tag(i); CHECK(g_n == TAG_MAX && brw_tag_song(2, 1550, 0) == TAG_FULL, "F11 500 songs, then it is full"); run(2000); again(); run(1500); CHECK(g_n == TAG_MAX && has(0) && has(499) && !has(500), "F12 all 500 come back");
    { const int k = brw_tag_move(g_q[499].nr, -9999); CHECK(k == 0 && atoi(g_q[0].title + 5) == 499 && atoi(g_q[1].title + 5) == 0 && atoi(g_q[499].title + 5) == 498, "F13 the last one moved to the top"); }
    CHECK(brw_tag_move(g_q[0].nr, 2) == 2 && atoi(g_q[2].title + 5) == 499 && brw_tag_move(g_q[3].nr, -1) == 2 && atoi(g_q[3].title + 5) == 499 && brw_tag_move(987654, 1) == -1, "F14 and down and up again");
    __atomic_store_n(&t_loads, 1, __ATOMIC_RELAXED); fresh(""); tag(1); run(6000); CHECK(sh("! [ -e usb2/sdb/ExtendRR_LOG ]"), "F15 the player reads a song: it goes first"); run(12000); CHECK(sh("[ -s " LOGS "taglist.txt ]"), "F16 but not for ever"); t_loads = 0;
}
static void power_tests(void)
{
    int bad = 0, runs = 0, lost = 0, none = 0;
    for (int kind = 0; kind < 3; kind++) for (int first = 0; first < 2; first++) for (int k = 1, off = 1; off && k < 60; k++) {
        fresh(""); w_short = 150;
        if (!first) { tag(1); tag(2); run(2000); tag(3); run(2000); }        /* there is a list, and the one before it */
        tag(7); tag(8);
        if (!first) tag(1);
        off = until(k, 3000); loss(kind); runs++;
        run(3000);
        const int before = is(first ? "" : "1 2 3 "), after = is(first ? "7 8 " : "2 3 7 8 ");
        if (!between(first ? "" : "1 2 3 ", first ? "7 8 " : "2 3 7 8 ")) { char o[300]; names(o); printf("   kind %d first %d call %d: %s\n", kind, first, k, o); bad++; }
        none += !off && !after; lost += before;
        tag(9); run(3000); again(); run(3000); bad += !has(9) || open_files();       /* and it goes on */
    }
    CHECK(!bad && runs > 60 && lost, "P1 the power goes at any call of a save: no song is lost that was there and stays, none comes from nowhere, and it goes on"); CHECK(!none, "P2 saved is saved");
    bad = runs = 0;
    for (int kind = 1; kind < 3; kind++) for (int k = 1, off = 1; off && k < 40; k++) for (int j = 1, off2 = 1; off2 && j < 40; j++) {
        fresh(""); tag(1); tag(2); run(2000); tag(3); run(2000); tag(7);
        off = until(k, 3000); loss(kind); off2 = until(j, 3000); loss(kind); runs++;
        run(3000); if (!is("1 2 3 ") && !is("1 2 3 7 ")) { char o[300]; names(o); printf("   kind %d call %d, then %d: %s\n", kind, k, j, o); bad++; }
    }
    CHECK(!bad && runs > 20, "P3 and once more while it is being put right");
}
static void trouble_tests(void)
{
    int bad = 0, runs = 0, saved = 0;
    for (int e = 0; e < 3; e++) for (int k = 1; k < 24; k++) {
        fresh(""); w_short = 100; tag(1); tag(2); run(2000); tag(3); run(2000); tag(7);
        w_calls = 0; w_err = (int[]){ ENOSPC, EIO, EROFS }[e]; w_fail = k; run(3000); const int hit = w_calls >= k; w_fail = 0;
        if (hit) { runs++; const int once = brw_tag_state() == TAGS_SAVED; saved += once; bad += !once && (brw_tag_state() != TAGS_STUCK || brw_tag_why() != (w_err == ENOSPC ? TAGW_FULL : w_err == EROFS ? TAGW_LOCKED : TAGW_ERROR)); bad += !is("1 2 3 7 "); if (once) { again(); run(3000); bad += !is("1 2 3 7 "); } }
        run(12000); bad += brw_tag_state() != TAGS_SAVED; again(); run(3000); if (!is("1 2 3 7 ")) { char o[300]; names(o); printf("   errno %d at call %d: %s\n", w_err, k, o); bad++; }
        bad += open_files();
    }
    CHECK(!bad && runs > 20 && saved && saved < runs, "E1 full, broken or locked at any call: said, nothing is lost, and saved when it works again");
    /* damaged */
    bad = 0; int whole = 0;
    for (int r = 0; r < 300; r++) {
        char p[400]; fresh(""); for (int i = 0; i < 8; i++) tag(i); run(2000); tag(8); run(2000);
        snprintf(p, sizeof p, "%s/" LOGS "taglist.txt", w_dir); FILE *f = fopen(p, "r+"); fseek(f, 0, SEEK_END); const long n = ftell(f);
        if (r % 3 == 0) { if (ftruncate(fileno(f), rnd((uint32_t)n))) { } } else for (int i = 0; i < (r % 3 == 1 ? 1 : 200); i++) { fseek(f, rnd((uint32_t)n), SEEK_SET); fputc((int)rnd(256), f); }
        fclose(f); again(); run(3000);
        for (int i = 0; i < 8; i++) bad += !has(i);
        whole += has(8); bad += brw_tag_state() != TAGS_SAVED; const int now = g_n; again(); run(3000); bad += g_n != now;
    }
    CHECK(!bad && whole == 300, "E2 a damaged file: everything is in the copy");
    fresh(""); for (int i = 0; i < 9; i++) tag(i); run(2000); sh("for f in taglist.txt taglist-copy.txt; do n=$(wc -c < " LOGS "$f); dd if=/dev/zero of=" LOGS "$f bs=1 count=9 seek=$((n / 2)) conv=notrunc 2>/dev/null; done"); again(); run(3000); CHECK(g_n >= 7 && brw_tag_state() == TAGS_SAVED, "E2b both damaged: the songs whose lines are good");
    fresh(""); tag(1); tag(2); run(2000); tag(3); run(2000); sh("echo junk > " LOGS "taglist.txt; : > " LOGS "taglist-copy.txt"); again(); run(3000); CHECK(g_n == 0 && brw_tag_state() == TAGS_SAVED, "E3 both of them junk: an empty list, no crash"); tag(4); run(2000); again(); run(3000); CHECK(is("4 "), "E4 and it works again");
    fresh(""); tag(1); run(2000); tag(2); run(2000); sh("rm " LOGS "taglist.txt"); again(); run(3000); CHECK(is("1 2 ") && sh("cmp -s " LOGS "taglist.txt " LOGS "taglist-copy.txt"), "E5 the file is gone: the copy, and there are two again");
    fresh("; mkdir -p usb2/sdb/ExtendRR_LOG/taglist.txt"); tag(1); run(9000); CHECK(brw_tag_state() == TAGS_STUCK && is("1 "), "E6 a folder by that name: said, the list stays in memory");
    fresh("; echo secret > other; mkdir -p usb2/sdb/ExtendRR_LOG; ln -s ../../../other usb2/sdb/ExtendRR_LOG/taglist.txt"); tag(1); run(9000); CHECK(sh("[ \"$(cat other)\" = secret ]"), "E7 a link is not followed"); sh("rm -f other");
    fresh("; echo x > usb2/sdb/ExtendRR_LOG"); tag(1); run(9000); CHECK(brw_tag_state() == TAGS_STUCK, "E8 the folder is a file: said"); sh("rm usb2/sdb/ExtendRR_LOG"); run(20000); CHECK(brw_tag_state() == TAGS_SAVED, "E9 and saved once it is not");
}
static void later_version(void)                  /* the file as a later version might write it */
{
    char p[400]; const char *t = "ExtendRR TAG LIST 2 something else\nwho knows\n"; FILE *f;
    snprintf(p, sizeof p, "%s/" LOGS "taglist.txt", w_dir); f = fopen(p, "w"); fprintf(f, "%sEND 9 %08x\n", t, (unsigned)sum(t, strlen(t))); fclose(f);
}
static void stick_tests(void)
{
    fresh(""); tag(1); tag(2); run(2000); sh("mv usb2/sdb away"); run(6000); CHECK(brw_tag_state() == TAGS_OUT && is("1 2 "), "S1 the stick with the mods is out: the list stays, and it says so");
    tag(3); tag(1); run(9000); CHECK(is("2 3 "), "S2 tagging goes on"); sh("mv away usb2/sdb"); run(6000); CHECK(brw_tag_state() == TAGS_SAVED, "S3 it is in again: saved"); again(); run(3000); CHECK(is("2 3 "), "S4 and song 1, taken off meanwhile, does not come back");
    /* another stick with the mods, with a list of its own */
    sh("mv usb2/sdb away; mkdir -p usb1/sda; echo x > usb1/sda/ExtendRR.txt"); again(); run(2000); CHECK(g_n == 0, "S5 another stick with the mods: its list, still empty"); tag(5); tag(3); run(2000);
    sh("mv usb1/sda second; mv away usb2/sdb"); run(9000); CHECK(is("5 3 2 "), "S6 the first one again while the player is on: the songs of both, none twice"); run(3000); again(); run(3000); CHECK(is("5 3 2 "), "S7 and saved there");
    sh("mv usb2/sdb away; mv second usb1/sda"); run(9000); CHECK(is("5 3 2 ") && brw_tag_state() == TAGS_SAVED, "S8 back to the second one: brought up to date"); again(); run(3000); CHECK(is("5 3 2 "), "S9 which has it now");
    tag(9); run(2000); sh("mv usb1/sda second; mv away usb2/sdb"); again(); run(3000); CHECK(is("5 3 2 "), "S10 an older copy after power on is what there is"); sh("mv usb2/sdb away; mv second usb1/sda"); run(9000); CHECK(is("5 3 2 9 "), "S11 the newer one of the same list is taken when it comes in"); run(2000);
    sh("mv usb1/sda second; rm -rf second away");
    fresh(""); sh("mv usb2/sdb away"); tag(6); tag(2); run(3000); sh("mkdir -p usb2/sdb && echo x > usb2/sdb/ExtendRR.txt"); run(3000); again(); run(3000); CHECK(is("6 2 "), "S12 tagged before any stick was in: saved when one comes");
    again(); tag(1); tag(6); run(3000); CHECK(is("6 2 1 "), "S13 tagged before the file was read: they come behind those that are on it"); again(); run(3000); CHECK(is("6 2 1 "), "S14 and that is saved");
    /* a copy of the stick, made on a computer, and then each of the two is changed on a night of its own */
    for (int how = 0; how < 3; how++) {          /* more changes on A than on B, as many, fewer; and no moment without a stick */
        fresh(""); sh("rm -rf A B"); tag(1); tag(2); run(3000); sh("cp -R usb2/sdb B; mv usb2/sdb A; mv B usb2/sdb"); again(); run(3000); tag(7); if (how == 2) { tag(8); tag(9); } run(3000);
        sh("mv usb2/sdb B; mv A usb2/sdb"); again(); run(3000); tag(4); if (!how) { tag(5); tag(6); } run(3000); sh("mv usb2/sdb A; mv B usb2/sdb"); run(12000);
        CHECK(has(1) && has(2) && has(4) && has(7) && (how || (has(5) && has(6))) && (how < 2 || (has(8) && has(9))) && brw_tag_state() == TAGS_SAVED, how == 1 ? "S18 two copies changed as often as each other: the songs of both" : how ? "S18 the one that comes in was changed more often: the songs of both" : "S18 the one that comes in was changed less often: the songs of both");
        const int n = g_n; tag(1); run(3000); sh("mv usb2/sdb B; mv A usb2/sdb"); run(12000); CHECK(g_n == n - 1 && !has(1) && has(4) && has(7), "S19 the first one again: it gets them all, and song 1, taken off meanwhile, stays off");
        sh("mv usb2/sdb A; mv B usb2/sdb"); again(); run(4000); CHECK(g_n == n - 1 && has(4) && has(7) && !has(1), "S20 and they are on both sticks"); sh("rm -rf A B");
    }
    /* both full */
    fresh(""); for (int i = 0; i < 500; i++) tag(i); run(3000); sh("mv usb2/sdb away; mkdir -p usb2/sdb && echo x > usb2/sdb/ExtendRR.txt"); again(); for (int i = 100; i < 600; i++) tag(i); run(3000); sh("mv usb2/sdb second; mv away usb2/sdb; cp " LOGS "taglist.txt before"); run(9000);
    CHECK(brw_tag_state() == TAGS_MANY && g_n == 500 && has(599) && !has(0) && sh("cmp -s before " LOGS "taglist.txt"), "S15 two full lists: neither gives way, and it says so");
    for (int i = 0; i < 100; i++) tag(599 - i); run(9000); CHECK(brw_tag_state() == TAGS_SAVED && g_n == 500 && has(0) && has(499) && !has(599), "S16 100 taken off: there is room for the other's, and it is saved"); sh("rm -rf second before away");
    /* a later version */
    fresh("; mkdir -p usb2/sdb/ExtendRR_LOG"); later_version(); sh("cp " LOGS "taglist.txt before"); tag(1); run(20000); CHECK(brw_tag_state() == TAGS_LATER && is("1 ") && sh("cmp -s before " LOGS "taglist.txt && [ $(ls " LOGS " | wc -l) -eq 1 ]"), "S17 a later version's file is left alone"); sh("rm before");
}
static void library_tests(void)
{
    fresh(""); tag(10); tag(11); tag(12); CHECK(is("10 11 12 "), "L1 two songs with the same file name are two songs");
    pthread_mutex_lock(&g_lib_mx); int n = brw_tag_here(), ti; int all = 1; for (int i = 0; i < n; i++) all &= brw_hist_where(brw_tag_at(i), &ti) == g_lib[0]; pthread_mutex_unlock(&g_lib_mx); CHECK(n == 3 && all, "L2 each one is found on its stick");
    lib_out(2); lib_put_(3, 5000, 50, 5); pthread_mutex_lock(&g_lib_mx); brw_tag_here(); all = 1; for (int i = 0; i < 3; i++) { const struct lib *l = brw_hist_where(brw_tag_at(i), &ti); all &= l == g_lib[1] && ti == 5 + i && brw_tag_at(i)->kind == 3; } pthread_mutex_unlock(&g_lib_mx);
    CHECK(all, "L3 the stick was made anew and is in the other slot: found by name, title and length"); CHECK(brw_tag_song(3, 5005, 0) == TAG_REMOVED && is("11 12 "), "L4 and it is the same song for TAG TRACK");
    run(3000); again(); run(3000); pthread_mutex_lock(&g_lib_mx); brw_tag_here(); all = brw_tag_at(0)->kind == 3 && brw_hist_where(brw_tag_at(0), &ti) != NULL; pthread_mutex_unlock(&g_lib_mx); CHECK(all, "L5 also after power off");
    lib_out(3); pthread_mutex_lock(&g_lib_mx); brw_tag_here(); all = !brw_hist_where(brw_tag_at(0), &ti) && brw_tag_count() == 2; pthread_mutex_unlock(&g_lib_mx); CHECK(all && is("11 12 "), "L6 no stick: the songs stay");
    lib_put_(2, 1000, 600, 0); CHECK(brw_tag_song(2, 1012, 1) == TAG_REMOVED && brw_tag_song(2, 1013, 1) == TAG_ADDED && brw_tag_song(2, 99999, 1) == TAG_NONE && is("11 12 13 "), "L7 a whole list only adds");
    CHECK(brw_tag_off(g_q[0].nr) && !brw_tag_off(4242) && is("12 13 "), "L8 taken off by its number in the list");
}
static void cut_tests(void)                      /* a save that is cut off behind its first line, by a stick that fails; the player goes on */
{
    int back = 0, lost = 0, cut = 0;
    for (int at = 1; at < 24; at++) {
        fresh(""); for (int i = 1; i < 7; i++) tag(i); run(3000);
        tag(2); brw_tag_move(g_q[4].nr, -9); w_calls = 0; w_short = 70; w_fail = at; w_err = EIO; run(1500); w_fail = w_short = 0; cut += !sh("cmp -s " LOGS "taglist.txt " LOGS "taglist-copy.txt");
        run(12000); back += has(2); lost += !is("6 1 3 4 5 "); again(); run(3000); lost += !is("6 1 3 4 5 ");
    }
    printf("     cut off %d times: %d times the song came back, %d times it was another list\n", cut, back, lost);
    CHECK(cut > 9 && !back && !lost, "C1 the stick fails in the middle of a save: a song that was taken off does not come back, the order stays");
}
static void thread_test(void)                    /* the real thread beside a hand that never rests */
{
    fresh(""); h_nlog = 0; brw_tag_start(); brw_tag_start(); char want[8000], got[8000];
    for (int r = 0; r < 4; r++) {
        for (int i = 0; i < 200; i++) { tag((int)rnd(80)); if (i % 9 == 0) brw_tag_move(rnd(900), 3); brw_tag_news(); brw_tag_state(); pthread_mutex_lock(&g_lib_mx); brw_tag_here(); pthread_mutex_unlock(&g_lib_mx); usleep(2000); }
        later(2500); usleep(700000);
    }
    for (int i = 0; i < 60 && brw_tag_state() != TAGS_SAVED; i++) { later(500); usleep(100000); }
    names(want); CHECK(brw_tag_state() == TAGS_SAVED && log_has("TAGLIST saved"), "R1 the thread saves while songs are tagged"); __atomic_store_n(&t_stock, 1, __ATOMIC_RELAXED); usleep(600000);
    tag_set f = { .song = b_song }; char p[400]; snprintf(p, sizeof p, "%s/" LOGS "taglist.txt", w_dir); FILE *t = fopen(p, "r"); const size_t n = t ? fread(t_text, 1, TAG_TEXT, t) : 0; if (t) fclose(t); brw_tag_read(t_text, n, &f); char *o = got; *o = 0; for (int i = 0; i < f.n; i++) o += sprintf(o, "%s ", f.song[i].title + 5);
    CHECK(f.whole && !strcmp(want, got), "R2 and the last thing it saved is the list");
}

int main(void)
{
    snprintf(w_dir, sizeof w_dir, "/tmp/taglist-%d", (int)getpid()); mkdir(w_dir, 0755);
    text_tests(); file_tests(); power_tests(); trouble_tests(); stick_tests(); library_tests(); cut_tests(); thread_test();
    sh("rm -rf usb1 usb2 away second"); rmdir(w_dir);
    RESULT();
}
