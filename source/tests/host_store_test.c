/* host_store_test.c -- ExtendRR kept in a folder (src/loader/store/store.c), on a file system that is only played here: what was not synced may be on
 * the flash or not, in any mix, and the power can go at every single call. The last part does it once more on this computer's real one.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifndef POSIX_FADV_DONTNEED
#define POSIX_FADV_DONTNEED 4
#endif

/* ---- the flash ---- */
enum { MAXF = 40, MAXN = 40, MAXP = 64, SIZE = 24000, FDS = 16 };
struct ino { int used, dir, link; long n, dn; unsigned char d[SIZE], dd[SIZE]; };      /* what programs see, and what is on the flash for certain */
struct ent { char path[96]; int ino; };
struct op { int kind; char a[96], b[96]; int ino; };                                    /* a change of names that is not on the flash yet: '+' '-' 'r' */
static struct ino I[MAXF];
static struct ent now_[MAXN], sure[MAXN];
static struct op pend[MAXP]; static int npend;
static struct { int used, ino; long at; char path[96]; } F[FDS];
static int locked_by_other, real; static long cap, claims;
static int calls, at_call, how; static jmp_buf cut; static void *mem;
enum { NONE_, FAIL, CUT, BADFLASH, SHORT };
static int fail_errno;
static const char *last_call = "";
static int gate(const char *what) { last_call = what; if (!how || ++calls != at_call) return 0; if (how == CUT) longjmp(cut, 1); if (how == FAIL) { errno = fail_errno; return 1; } return 0; }
static struct ent *find(struct ent *m, const char *p) { for (int i = 0; i < MAXN; i++) if (m[i].path[0] && !strcmp(m[i].path, p)) return &m[i]; return NULL; }
static void apply(struct ent *m, const struct op *o)
{
    struct ent *e = find(m, o->a), *t;
    if (o->kind == '+') { if (!e) { for (e = m; e->path[0]; e++) ; strcpy(e->path, o->a); } e->ino = o->ino; }
    else if (o->kind == '-') { if (e) e->path[0] = 0; }
    else if (e) { if ((t = find(m, o->b))) t->path[0] = 0; strcpy(e->path, o->b); }
}
static void change_name(int kind, const char *a, const char *b, int ino) { struct op *o = &pend[npend++]; o->kind = kind; snprintf(o->a, 96, "%s", a); snprintf(o->b, 96, "%s", b ? b : ""); o->ino = ino; apply(now_, o); if (npend == MAXP) abort(); }
static int new_ino(int dir) { for (int i = 0; i < MAXF; i++) { int in_use = I[i].used && 0; for (int k = 0; k < MAXN; k++) if ((now_[k].path[0] && now_[k].ino == i) || (sure[k].path[0] && sure[k].ino == i)) in_use = 1; for (int k = 0; k < npend; k++) if (pend[k].kind == '+' && pend[k].ino == i) in_use = 1; for (int k = 0; k < FDS; k++) if (F[k].used && F[k].ino == i) in_use = 1; if (!in_use) { I[i].used = 1; I[i].dir = dir; I[i].link = 0; I[i].n = I[i].dn = 0; return i; } } abort(); }
static void parent(const char *p, char out[96]) { strcpy(out, p); *strrchr(out, '/') = 0; }
static long used_room(void) { long s = 0; for (int i = 0; i < MAXN; i++) if (now_[i].path[0]) s += I[now_[i].ino].n; return s; }
static int fd_of(int ino, const char *p) { for (int i = 3; i < FDS; i++) if (!F[i].used) { F[i].used = 1; F[i].ino = ino; F[i].at = 0; snprintf(F[i].path, 96, "%s", p); return i; } abort(); }

static int t_open(const char *p, int fl, ...)
{
    va_list v; va_start(v, fl); int mode = fl & O_CREAT ? va_arg(v, int) : 0; va_end(v);
    if (real) return open(p, fl, mode);
    if (gate("open")) return -1;
    struct ent *e = find(now_, p);
    if (fl & O_CREAT) { if (e) { errno = EEXIST; return -1; } int i = new_ino(0); change_name('+', p, NULL, i); return fd_of(i, p); }
    if (!e) { errno = ENOENT; return -1; }
    if (I[e->ino].link) { errno = ELOOP; return -1; }
    if ((fl & O_DIRECTORY) && !I[e->ino].dir) { errno = ENOTDIR; return -1; }
    return fd_of(e->ino, p);
}
static int t_close(int fd) { if (real) return close(fd); F[fd].used = 0; return gate("close") ? -1 : 0; }
static ssize_t t_read(int fd, void *b, size_t n)
{
    if (real) return read(fd, b, n);
    if (gate("read")) return -1;
    struct ino *f = &I[F[fd].ino]; long k = f->n - F[fd].at; if (k > (long)n) k = (long)n; if (k > 4096) k = 4096;
    memcpy(b, f->d + F[fd].at, (size_t)k); F[fd].at += k; return k;
}
static ssize_t t_write(int fd, const void *b, size_t n)
{
    if (real) return write(fd, b, n);
    if (gate("write")) return -1;
    struct ino *f = &I[F[fd].ino]; if (n > 4096) n = 4096;
    if (how == SHORT && calls == at_call) n = 1;
    if (used_room() + (long)n > cap) { errno = ENOSPC; return -1; }
    memcpy(f->d + F[fd].at, b, n); F[fd].at += (long)n; if (F[fd].at > f->n) f->n = F[fd].at; return (ssize_t)n;
}
static int t_fsync(int fd)
{
    if (real) return fsync(fd);
    if (gate("fsync")) return -1;
    struct ino *f = &I[F[fd].ino];
    if (!f->dir) { memcpy(f->dd, f->d, (size_t)f->n); f->dn = f->n; if (how == BADFLASH && calls == at_call && f->n) f->dd[f->n / 2] ^= 4; return 0; }
    int k = 0; for (int i = 0; i < npend; i++) { char d[96]; parent(pend[i].a, d); if (!strcmp(d, F[fd].path)) apply(sure, &pend[i]); else pend[k++] = pend[i]; } npend = k; return 0;
}
static int t_fadvise(int fd, long a, long b, int w) { if (real) return 0; (void)a; (void)b; (void)w; gate("fadvise"); struct ino *f = &I[F[fd].ino]; memcpy(f->d, f->dd, (size_t)f->dn); return 0; }
static int t_unlink(const char *p) { if (real) return unlink(p); if (gate("unlink")) return -1; if (!find(now_, p)) { errno = ENOENT; return -1; } change_name('-', p, NULL, 0); return 0; }
static int t_rename(const char *a, const char *b) { if (real) return rename(a, b); if (gate("rename")) return -1; if (!find(now_, a)) { errno = ENOENT; return -1; } change_name('r', a, b, 0); return 0; }
static int t_mkdir(const char *p, mode_t m) { if (real) return mkdir(p, m); if (gate("mkdir")) return -1; if (find(now_, p)) { errno = EEXIST; return -1; } change_name('+', p, NULL, new_ino(1)); return 0; }
static int t_rmdir(const char *p)
{
    if (real) return rmdir(p);
    if (gate("rmdir")) return -1;
    if (!find(now_, p)) { errno = ENOENT; return -1; }
    for (int i = 0; i < MAXN; i++) if (now_[i].path[0] && !strncmp(now_[i].path, p, strlen(p)) && now_[i].path[strlen(p)] == '/') { errno = ENOTEMPTY; return -1; }
    change_name('-', p, NULL, 0); return 0;
}
static int fill(int i, struct stat *s) { memset(s, 0, sizeof *s); s->st_mode = I[i].dir ? S_IFDIR | 0700 : I[i].link ? S_IFLNK | 0777 : S_IFREG | 0600; s->st_size = I[i].n; return 0; }
static int t_fstat(int fd, struct stat *s) { if (real) return fstat(fd, s); return gate("fstat") ? -1 : fill(F[fd].ino, s); }
static int t_lstat(const char *p, struct stat *s) { if (real) return lstat(p, s); if (gate("lstat")) return -1; struct ent *e = find(now_, p); if (!e) { errno = ENOENT; return -1; } return fill(e->ino, s); }
static int t_fstatvfs(int fd, struct statvfs *v) { if (real) return fstatvfs(fd, v); if (gate("fstatvfs")) return -1; memset(v, 0, sizeof *v); v->f_frsize = 1; v->f_bavail = (unsigned)((claims ? claims : cap) - used_room()); return 0; }
static int t_flock(int fd, int op) { if (real) return flock(fd, op); if (gate("flock")) return -1; if (locked_by_other) { errno = EWOULDBLOCK; return -1; } return 0; }
static void *t_malloc(size_t n) { if (real) return malloc(n); if (gate("malloc")) return NULL; return mem = malloc(n); }
static void t_free(void *p) { if (!real) mem = NULL; free(p); }

#define STORE_TEST
#define open t_open
#define close t_close
#define read t_read
#define write t_write
#define fsync t_fsync
#define posix_fadvise t_fadvise
#define unlink t_unlink
#define rename t_rename
#define mkdir t_mkdir
#define rmdir t_rmdir
#define fstat(a, b) t_fstat(a, b)
#define lstat(a, b) t_lstat(a, b)
#define fstatvfs(a, b) t_fstatvfs(a, b)
#define flock(a, b) t_flock(a, b)
#define malloc t_malloc
#define free t_free
#include "../src/loader/store/store.c"
#undef open
#undef close
#undef read
#undef write
#undef fsync
#undef posix_fadvise
#undef unlink
#undef rename
#undef mkdir
#undef rmdir
#undef fstat
#undef lstat
#undef fstatvfs
#undef flock
#undef malloc
#undef free

static int fails, checks;
static void ok(int good, const char *what) { checks++; fails += !good; printf("%s %s\n", good ? "PASS" : "FAIL", what); fflush(stdout); }
static unsigned seed = 20261226;
static unsigned rnd(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }

#define ROOT "/flash"
#define DIR_ ROOT "/ExtendRR"
#define OTHERS ROOT "/pioneer.cfg"
static unsigned char LIB1[9000], LIB2[10100], SET1[300], SET2[333];
static void sync_all(void) { for (int i = 0; i < npend; i++) apply(sure, &pend[i]); npend = 0; for (int i = 0; i < MAXF; i++) { memcpy(I[i].dd, I[i].d, (size_t)I[i].n); I[i].dn = I[i].n; } }
static void put_file(const char *p, const void *d, long n) { struct ent *e = find(now_, p); int i = e ? e->ino : new_ino(0); if (!e) change_name('+', p, NULL, i); memcpy(I[i].d, d, (size_t)n); I[i].n = n; sync_all(); }
static void empty_flash(void)
{
    memset(now_, 0, sizeof now_); memset(sure, 0, sizeof sure); npend = 0; memset(F, 0, sizeof F); locked_by_other = 0; how = 0; cap = 3 << 20; claims = 0;
    change_name('+', ROOT, NULL, new_ino(1)); put_file(OTHERS, "the player's own", 16);
}
static int others_fine(void) { struct ent *e = find(now_, OTHERS); return e && I[e->ino].n == 16 && !memcmp(I[e->ino].d, "the player's own", 16); }
static int count(void) { int n = 0; for (int i = 0; i < MAXN; i++) n += now_[i].path[0] && !strncmp(now_[i].path, DIR_, strlen(DIR_)); return n; }      /* our folder and what is in it: 4 when tidy, 0 when gone */
static int open_files(void) { int n = 0; for (int i = 0; i < FDS; i++) n += F[i].used; return n; }
/* power off and on: what was not synced is there or not */
static void power(int mode, int keep)            /* mode 0: the first keep changes of names; 1: any mix */
{
    how = 0;
    for (int i = 0; i < npend; i++) if (mode ? (int)rnd(2) : i < keep) apply(sure, &pend[i]);
    npend = 0; memcpy(now_, sure, sizeof now_); memset(F, 0, sizeof F); locked_by_other = 0;
    for (int i = 0; i < MAXF; i++) {
        struct ino *f = &I[i]; if (f->dn == f->n && !memcmp(f->d, f->dd, (size_t)f->n)) continue;
        switch (rnd(4)) {
        case 0: break;                           /* nothing of it */
        case 1: memcpy(f->dd, f->d, (size_t)f->n); f->dn = f->n; break;
        case 2: f->dn = (long)rnd((unsigned)f->n + 1); memcpy(f->dd, f->d, (size_t)f->dn); break;      /* the front of it */
        default: memset(f->dd, 0, (size_t)f->n); f->dn = f->n; if (f->n) memcpy(f->dd, f->d, rnd((unsigned)f->n)); break;      /* the right length, zeros behind */
        }
    }
    for (int i = 0; i < MAXF; i++) { I[i].n = I[i].dn; memcpy(I[i].d, I[i].dd, (size_t)I[i].dn); }
}
enum { IS_NONE, IS_1, IS_2, IS_1SET2, IS_2SET1, IS_DAMAGED, IS_ODD };
static int looks_wrote;
static int is_what(void)
{
    const int before = npend, names = count();
    static unsigned char l[SIZE], s[SIZE]; struct store_info i; int h = how; how = 0;
    enum store_result r = store_read(ROOT, &i, l, SIZE, s, SIZE); how = h;
    if (npend != before || count() != names ) looks_wrote++;
    if (r == STORE_NONE) return IS_NONE;
    if (r == STORE_DAMAGED) return IS_DAMAGED;
    if (r) return IS_ODD;
    int l1 = i.lib_size == sizeof LIB1 && !memcmp(l, LIB1, sizeof LIB1) && !strcmp(i.version, "1.2.0"), l2 = i.lib_size == sizeof LIB2 && !memcmp(l, LIB2, sizeof LIB2) && !strcmp(i.version, "1.2.1");
    int s1 = i.set_size == sizeof SET1 && !memcmp(s, SET1, sizeof SET1), s2 = i.set_size == sizeof SET2 && !memcmp(s, SET2, sizeof SET2);
    return l1 && s1 ? IS_1 : l2 && s2 ? IS_2 : l1 && s2 ? IS_1SET2 : l2 && s1 ? IS_2SET1 : IS_ODD;
}
static enum store_result put1(void) { return store_put(ROOT, "1.2.0", "v1.2.0", LIB1, sizeof LIB1, SET1, sizeof SET1); }
static enum store_result put2(void) { return store_put(ROOT, "1.2.1", "v1.2.1", LIB2, sizeof LIB2, SET2, sizeof SET2); }
static enum store_result put2_keep(void) { return store_put(ROOT, "1.2.1", "v1.2.1", LIB2, sizeof LIB2, NULL, 0); }
static enum store_result set2(void) { return store_settings(ROOT, SET2, sizeof SET2); }
static enum store_result gone(void) { return store_remove(ROOT); }
static void nothing(void) { empty_flash(); }
static void with1(void) { empty_flash(); put1(); sync_all(); }
static void damaged1(void) { with1(); I[find(now_, DIR_ "/lib-a")->ino].d[77] ^= 1; sync_all(); }
static const struct { const char *name; void (*before)(void); enum store_result (*act)(void); int was, is; } W[] = {
    { "the first install", nothing, put1, IS_NONE, IS_1 }, { "an update", with1, put2, IS_1, IS_2 }, { "an update that keeps the settings", with1, put2_keep, IS_1, IS_2SET1 },
    { "new settings", with1, set2, IS_1, IS_1SET2 }, { "taking it out", with1, gone, IS_1, IS_NONE }, { "a new one over a damaged one", damaged1, put2, IS_DAMAGED, IS_2 }, { "taking a damaged one out", damaged1, gone, IS_DAMAGED, IS_NONE },
};

static __attribute__((noinline)) void act_until_cut(enum store_result (*act)(void)) { if (!setjmp(cut)) act(); how = 0; if (mem) { free(mem); mem = NULL; } }      /* a function of its own: no variable of the loops is changed around setjmp */
static void on_the_real_one(void);
int main(void)
{
    char w[200]; struct store_info i;
    for (unsigned k = 0; k < sizeof LIB1; k++) LIB1[k] = (unsigned char)rnd(256);
    for (unsigned k = 0; k < sizeof LIB2; k++) LIB2[k] = (unsigned char)rnd(256);
    for (unsigned k = 0; k < sizeof SET1; k++) SET1[k] = (unsigned char)(' ' + rnd(90));
    for (unsigned k = 0; k < sizeof SET2; k++) SET2[k] = (unsigned char)(' ' + rnd(90));

#ifdef __SANITIZE_THREAD__                       /* the race checker: only the part with two threads, the rest has one */
    on_the_real_one(); (void)w; (void)i;
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
#endif
    for (unsigned a = 0; a < sizeof W / sizeof *W; a++) {
        W[a].before(); how = SHORT; at_call = -1; calls = 0; enum store_result r = W[a].act(); const int all = calls; how = 0;
        snprintf(w, sizeof w, "S%u %s: done in %d calls, nothing left open, only what belongs there%s", a + 1, W[a].name, all, W[a].is == IS_NONE ? ", the folder is gone" : "");
        ok(r == STORE_OK && is_what() == W[a].is && open_files() == 0 && count() == (W[a].is == IS_NONE ? 0 : 4) && others_fine(), w);
        long runs = 0; int bad = 0, olds = 0, news = 0;
        for (int c = 1; c <= all; c++) for (int v = 0; v < 60; v++) {      /* the power goes at call c */
            W[a].before(); how = CUT; at_call = c; calls = 0;
            act_until_cut(W[a].act);
            const int pending = npend; if (v > pending && v < 20) continue;
            power(v >= 20, v); runs++;
            const int s = is_what(); olds += s == W[a].was; news += s == W[a].is;
            if ((s != W[a].was && s != W[a].is) || !others_fine()) { if (bad++ < 3) printf("     cut at call %d (%s), way %d: state %d\n", c, last_call, v, s); continue; }
            if (W[a].act() != STORE_OK && !(W[a].act == gone && s == IS_NONE)) bad++;      /* and the same once more goes through and leaves nothing behind */
            if (W[a].act == gone) gone();
            if (is_what() != W[a].is || count() != (W[a].is == IS_NONE ? 0 : 4) || !others_fine() || open_files()) { if (bad++ < 3) printf("     again after a cut at call %d: state %d, %d names\n", c, is_what(), count()); }
        }
        snprintf(w, sizeof w, "S%ub %s: the power gone at each call, %ld ways: the old one (%d) or the new one (%d), always whole; done again it goes through", a + 1, W[a].name, runs, olds, news); ok(!bad && olds && news, w);
        static const int ERR[] = { EIO, ENOSPC, EINTR, EROFS }; bad = 0; runs = 0; olds = news = 0;
        for (int c = 1; c <= all; c++) for (int e = 0; e < 4; e++) {      /* call c is refused */
            W[a].before(); how = FAIL; at_call = c; calls = 0; fail_errno = ERR[e];
            enum store_result q = W[a].act(); how = 0; runs++;
            const int s = is_what(); olds += s == W[a].was; news += s == W[a].is;
            if ((s != W[a].was && s != W[a].is) || (q == STORE_OK && s != W[a].is) || (q != STORE_OK && q != STORE_NOT_SURE && q != STORE_NONE && s != W[a].was) || open_files() || !others_fine()) { if (bad++ < 3) printf("     call %d (%s) refused: said %d, state %d\n", c, last_call, (int)q, s); }
            power(1, 0); { int t = is_what(); if (t != W[a].was && t != W[a].is) bad++; }
        }
        snprintf(w, sizeof w, "S%uc %s: each call refused, %ld ways: the old one (%d) or the new one (%d), and what it says is true", a + 1, W[a].name, runs, olds, news); ok(!bad, w);
        bad = 0; int told = 0;
        if (W[a].act != gone) { for (int c = 1; c <= all; c++) { W[a].before(); how = BADFLASH; at_call = c; calls = 0; enum store_result q = W[a].act(); how = 0; int s = is_what(); told += q == STORE_FAILED; if ((q == STORE_OK && s != W[a].is) || (q != STORE_OK && s != W[a].was)) bad++; }
            snprintf(w, sizeof w, "S%ud %s: the flash stores one bit wrong: found by reading back (%d times), the old one stays", a + 1, W[a].name, told); ok(!bad && told >= 2, w); }
    }
    with1(); locked_by_other = 1; ok(put2() == STORE_BUSY && gone() == STORE_BUSY && set2() == STORE_BUSY && is_what() == IS_1, "T1 somebody else is at it: refused, nothing changed, and looking still works");
    with1(); cap = used_room() + (long)sizeof LIB2 + (long)sizeof SET2 + 16384 + STORE_KEEP - 1; ok(put2() == STORE_NO_ROOM && is_what() == IS_1 && count() == 4, "T2 one byte too little room: refused before anything is written"); cap++; ok(put2() == STORE_OK && is_what() == IS_2, "T2b just enough: done");
    empty_flash(); cap = 200; ok(put1() == STORE_NO_ROOM && count() == 0, "T2c no room for the first install: not even the folder stays");
    int bad = 0; for (long room = 0; room < 12000; room += 97) { with1(); claims = 50 << 20; cap = used_room() + room; enum store_result r = put2(); if (is_what() != (r == STORE_OK ? IS_2 : IS_1) || count() != 4) bad++; } ok(!bad, "T3 the flash runs full in the middle, though it said there was room: the old one stays, nothing half is left");

    with1(); struct ino *cur = &I[find(now_, DIR_ "/current")->ino]; const long n = cur->n; bad = 0;
    for (long k = 0; k < n; k++) for (int b = 0; b < 8; b++) { with1(); cur = &I[find(now_, DIR_ "/current")->ino]; cur->d[k] ^= (unsigned char)(1 << b); if (is_what() != IS_DAMAGED) bad++; }
    for (long k = 0; k < n; k++) { with1(); cur = &I[find(now_, DIR_ "/current")->ino]; cur->n = k; if (is_what() != IS_DAMAGED) bad++; }
    with1(); cur = &I[find(now_, DIR_ "/current")->ino]; cur->d[cur->n++] = '\n'; if (is_what() != IS_DAMAGED) bad++;
    snprintf(w, sizeof w, "D1 every bit of the text's %ld bytes turned, every shorter length, one byte more: damaged, never anything else", n); ok(!bad, w);
    bad = 0; static const char *const FILES[] = { DIR_ "/lib-a", DIR_ "/set-a" };
    for (int f = 0; f < 2; f++) { for (int k = 0; k < 400; k++) { with1(); struct ino *x = &I[find(now_, FILES[f])->ino]; if (k & 1) x->d[rnd((unsigned)x->n)] ^= (unsigned char)(1 << rnd(8)); else x->n = (long)rnd((unsigned)x->n); if (is_what() != IS_DAMAGED) bad++; }
        with1(); change_name('-', FILES[f], NULL, 0); if (is_what() != IS_DAMAGED) bad++; with1(); I[find(now_, FILES[f])->ino].link = 1; if (is_what() != IS_DAMAGED) bad++; I[find(now_, FILES[f])->ino].link = 0; }
    ok(!bad, "D2 library or settings with a turned bit, too short, gone, or a link: damaged");
    bad = 0; for (int k = 0; k < 20000; k++) { char t[CUR_MAX]; long m = (long)rnd(CUR_MAX - 1); with1(); cur = &I[find(now_, DIR_ "/current")->ino]; memcpy(t, cur->d, (size_t)n); for (long q = n; q < m; q++) t[q] = (char)rnd(256); for (int q = 0; q < 1 + (int)rnd(9); q++) t[rnd((unsigned)(m ? m : 1))] = "0 -9a%\n"[rnd(7)]; memcpy(cur->d, t, (size_t)m); cur->n = m; if (is_what() == IS_ODD) bad++; } ok(!bad, "D3 20,000 texts of nonsense: never taken, never a crash");
    damaged1(); ok(store_settings(ROOT, SET2, sizeof SET2) == STORE_DAMAGED && put2_keep() == STORE_DAMAGED && is_what() == IS_DAMAGED, "D4 nothing is built upon a damaged one: only a whole new one, or out");
    with1(); put_file(DIR_ "/notes.txt", "mine", 4); ok(gone() == STORE_OTHER_FILES && is_what() == IS_NONE && find(now_, DIR_ "/notes.txt") && count() == 2, "D5 somebody else's file in our folder is never deleted");
    empty_flash(); ok(gone() == STORE_NONE && count() == 0, "D6 taking out what is not there: nothing happens");

    static const char *const NO[] = { "", "/", "flash", "/root", "/root/settings", "/root/", "/flash/", "/flash/../root", "//root", "/./root", "/nowhere", OTHERS, "/link" };
    empty_flash(); { int l = new_ino(0); I[l].link = 1; change_name('+', "/link", NULL, l); } bad = 0; for (unsigned k = 0; k < sizeof NO / sizeof *NO; k++) if (store_put(NO[k], "1.2.0", "b", LIB1, sizeof LIB1, SET1, sizeof SET1) != STORE_BAD_ROOT || store_remove(NO[k]) != STORE_BAD_ROOT || store_look(NO[k], NULL) != STORE_BAD_ROOT) bad++;
    ok(!bad && count() == 0 && store_put(NULL, "1.2.0", "b", LIB1, 9, SET1, 9) == STORE_BAD_ROOT, "R1 the player's own folder /root and all below it, ways around it, links: refused");
    empty_flash(); { int l = new_ino(0); I[l].link = 1; change_name('+', DIR_, NULL, l); ok(put1() == STORE_BAD_ROOT && gone() == STORE_BAD_ROOT && find(now_, DIR_), "R2 a link with our name: not followed, not deleted"); I[l].link = 0; }
    empty_flash(); ok(store_put(ROOT, "1.2 0", "b", LIB1, 9, SET1, 9) == STORE_BAD_INPUT && store_put(ROOT, "1.2.0", "b\nset", LIB1, 9, SET1, 9) == STORE_BAD_INPUT && store_put(ROOT, "1.2.0", "b", LIB1, 0, SET1, 9) == STORE_BAD_INPUT && store_put(ROOT, "1.2.0", "b", LIB1, STORE_LIB_MAX + 1, SET1, 9) == STORE_BAD_INPUT && store_put(ROOT, "1.2.0", "b", LIB1, 9, NULL, 0) == STORE_BAD_INPUT && count() == 0, "R3 names that would break the text, no library, too large, a first install without settings: refused");

    static const struct { const char *have, *stick; enum store_offer is; } V[] = { { "1.2.0", "1.2.1", STORE_UPDATE }, { "1.2.0-test16", "1.2.0", STORE_UPDATE }, { "1.2.0-test9", "1.2.0-test16", STORE_UPDATE }, { "1.2.0-test16", "1.2.0-rc1", STORE_UPDATE }, { "1.9.0", "1.10.0", STORE_UPDATE },
        { "1.2.0", "1.2.0-test16", STORE_OLDER }, { "2.0.0", "1.9.9", STORE_OLDER }, { "1.2.0", "1.2.0", STORE_SAME }, { "1.2.0-test16", "1.2.0-test16", STORE_SAME }, { "1.2.0", "", STORE_UNREADABLE }, { "1.2.0", "1.2", STORE_UNREADABLE }, { "1.2.0", "1.2.0-beta1", STORE_UNREADABLE }, { "1.2.0", "1.2.0-test", STORE_UNREADABLE }, { "1.2.0", "1.2.0 ", STORE_UNREADABLE }, { "1.2.0", "1.99999999999.0", STORE_UNREADABLE }, { "what", "1.2.0", STORE_UPDATE } };
    memset(&i, 0, sizeof i); strcpy(i.lib_sum, "aa"); bad = 0; for (unsigned k = 0; k < sizeof V / sizeof *V; k++) { snprintf(i.version, sizeof i.version, "%s", V[k].have); if (store_offers(&i, V[k].stick, "aa") != V[k].is) { bad++; printf("     %s against %s\n", V[k].have, V[k].stick); } }
    strcpy(i.version, "1.2.0"); ok(!bad && store_offers(NULL, "1.2.0", "aa") == STORE_INSTALL && store_offers(&i, "1.2.0", "bb") == STORE_UPDATE, "O1 INSTALL, UPDATE, up to date, older: test, release candidate and finished versions in the right order; the same number built again is an update");
    empty_flash(); store_look(ROOT, NULL); ok(!looks_wrote && npend == 0 && count() == 0, "O2 looking never wrote anything, in all the looks above and on an empty flash");
    on_the_real_one();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}

static char top[256]; static int odd;
static void *worker(void *x)                     /* two at once on the real one: each time done or refused, and what is there is always whole */
{
    for (int k = 0; k < 60; k++) {
        const int two = (k + (x != NULL)) & 1;
        enum store_result r = store_put(top, two ? "1.2.1" : "1.2.0", "b", two ? LIB2 : LIB1, two ? (long)sizeof LIB2 : (long)sizeof LIB1, SET1, sizeof SET1);
        if (r != STORE_OK && r != STORE_BUSY) __atomic_add_fetch(&odd, 1, __ATOMIC_RELAXED);
    }
    return NULL;
}
static void on_the_real_one(void)
{
    const char *t = getenv("TMPDIR"); char raw[256], f[300]; struct store_info i; struct stat st; pthread_t a, b;
    snprintf(raw, sizeof raw, "%s/store.XXXXXX", t && *t ? t : "/tmp"); real = 1; how = 0;
    char *whole_path = mkdtemp(raw) ? realpath(raw, NULL) : NULL;
    if (!whole_path || strlen(whole_path) >= sizeof top) { ok(0, "no temp folder"); return; }
    strcpy(top, whole_path); (free)(whole_path);
    ok(store_look(top, &i) == STORE_NONE && store_put(top, "1.2.0", "v1.2.0", LIB1, sizeof LIB1, SET1, sizeof SET1) == STORE_OK && store_look(top, &i) == STORE_OK && !strcmp(i.version, "1.2.0") && store_put(top, "1.2.1", "v1.2.1", LIB2, sizeof LIB2, NULL, 0) == STORE_OK && store_look(top, &i) == STORE_OK && i.set_size == sizeof SET1 && i.lib_size == sizeof LIB2, "F1 on a real file system: in, looked at, updated");
    snprintf(f, sizeof f, "cd '%s/ExtendRR' && { sha1sum lib-b 2>/dev/null || shasum lib-b; }", top); char s[41] = ""; FILE *p = popen(f, "r"); if (p) { if (fscanf(p, "%40s", s) != 1) s[0] = 0; pclose(p); } ok(!strcmp(s, i.lib_sum), "F2 the checksum is the one of sha1sum");
    pthread_create(&a, NULL, worker, NULL); pthread_create(&b, NULL, worker, &odd); pthread_join(a, NULL); pthread_join(b, NULL); ok(!odd && store_look(top, &i) == STORE_OK, "F3 two at once, 120 times: done or refused, whole in the end");
    snprintf(f, sizeof f, "%s/ExtendRR", top); ok(store_remove(top) == STORE_OK && lstat(f, &st) && store_look(top, NULL) == STORE_NONE && rmdir(top) == 0, "F4 out: the folder above is as empty as before");
}
