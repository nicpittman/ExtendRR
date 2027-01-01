/* li_read.c -- ExtendRR: Look inside, the thread that reads (see li.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One reader for the page. It has the lowest place at the processor and at the stick, reads in small pieces, and waits while a
 * deck loads. Every answer has an end: 2 s and 3000 names for a folder, 4 KB for a file and the
 * heads of its parts, 48 at most. If the system does not come back from a
 * read (a dead stick), the page leaves that reader behind after STUCK_MS and takes another one; the old one ends itself when it
 * comes back. There are never more than three. Its thread and its memory are there only while a page is open.
 */
#include "../../core/xrr.h"
#include "li.h"
#include "li_size.h"
#include "li_what.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/vfs.h>

#ifndef O_NOATIME
#define O_NOATIME 0
#endif
#define READERS   3
#define STUCK_MS  3000
#define LIST_MS   2000                           /* reading, not waiting for a deck */
#define HOLD_MS   10000                          /* a deck that seems to load for ever does not lock the page */
#define COUNT_MAX 50000

/* ---- what a thing is, without the C library's stat (the player's is older than the build's) ---- */
struct node { uint64_t dev, ino; int64_t size; uint32_t mode, mtime; };
#define N_TYPE(m) ((m) & 0170000)
enum { N_FIFO = 0010000, N_CHAR = 0020000, N_DIR = 0040000, N_BLOCK = 0060000, N_FILE = 0100000, N_LINK = 0120000, N_SOCKET = 0140000 };
#ifdef __arm__
struct kstat { uint64_t dev; uint8_t p0[4]; uint32_t ino32, mode, nlink, uid, gid; uint64_t rdev; uint8_t p1[4]; int64_t size; uint32_t blksize; uint64_t blocks;
               uint32_t atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns; uint64_t ino; };
_Static_assert(sizeof(struct kstat) == 104, "kernel stat64 (ARM EABI)");
#define FSTATAT(d, name, k) syscall(327, d, name, k, 0x100 /* AT_SYMLINK_NOFOLLOW */)
#define FSTAT(fd, k)        syscall(197, fd, k)
#define KF(k, f)            ((k).f)
#else
#include <sys/stat.h>
#define kstat stat
#define FSTATAT(d, name, k) fstatat(d, name, k, AT_SYMLINK_NOFOLLOW)
#define FSTAT(fd, k)        fstat(fd, k)
#define KF(k, f)            ((k).st_##f)
#endif
static int look_at(int dir, const char *name, struct node *o)          /* name NULL: dir itself, which is open. A link is a link */
{
    struct kstat k;
    if (name ? FSTATAT(dir, name, &k) : FSTAT(dir, &k)) return -1;
    o->dev = KF(k, dev); o->ino = KF(k, ino); o->size = KF(k, size); o->mode = KF(k, mode); o->mtime = (uint32_t)KF(k, mtime);
    return 0;
}

/* Opened for reading, and the disk is told not to write down that somebody read it: without that, looking at a file may change the disk it is on */
static int quietly(int dir, const char *name, int flags)
{
    for (int no = O_NOATIME;; no = 0) {
        const int how = O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC | flags | no, fd = dir == AT_FDCWD ? open(name, how) : openat(dir, name, how);
        if (fd >= 0 || errno != EPERM || !no) return fd;
    }
}

/* ---- which disks, which files ---- */
enum { FS_OTHER, FS_DISK, FS_PROC, FS_NAMES };   /* NAMES: its folders are shown, its files are not opened */
static int disk(int fd)
{
    static const uint32_t DISK[] = { 0xef53 /* ext2 to 4 */, 0x4d44 /* FAT */, 0x482b, 0x4244 /* HFS */, 0x2011bab0 /* exFAT */, 0x01021994 /* tmpfs */, 0x858458f6 /* ramfs */,
                                     0x72b6 /* jffs2 */, 0x24051905 /* ubifs */, 0x73717368 /* squashfs */, 0x28cd3d45 /* cramfs */, 0x7275 /* romfs */, 0x5941ff53 /* yaffs */, 0x794c7630 /* overlay */ };
    struct statfs64 s;
    if (fstatfs64(fd, &s)) return FS_OTHER;
    uint32_t t = (uint32_t)s.f_type;
    for (unsigned i = 0; i < sizeof DISK / sizeof *DISK; i++) if (t == DISK[i]) return FS_DISK;
    return t == 0x9fa0 ? FS_PROC : t == 0x62656572 /* sysfs */ || t == 0x1cd1 /* devpts */ ? FS_NAMES : FS_OTHER;
}
/* What of /proc is only a short text that is made when it is read. Not in here: kmsg (waits for ever), kcore (all of the memory) and so on */
static int proc_ok(const char *name)
{
    static const char *const OK[] = { "cmdline", "cpuinfo", "devices", "diskstats", "filesystems", "interrupts", "loadavg", "meminfo", "modules", "partitions", "stat", "swaps", "uptime", "version", "vmstat" };
    for (unsigned i = 0; i < sizeof OK / sizeof *OK; i++) if (!strcmp(name, OK[i])) return 1;
    return 0;
}

/* ---- questions and answers: everything here under g_mx, which nobody holds while it reads ---- */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static struct { int what; uint32_t at; char path[LI_PATH]; } g_q;
static unsigned g_seq, g_answered;               /* the newest question; the newest one whose answer was taken */
static long g_asked_at;
static int g_open;
static struct reader { int alive, left, holds; unsigned at_work, ready; long since; struct li_answer *a; } R[READERS];      /* since: its last sign of life */
static struct reader *g_reader;

static int stale(const struct reader *r, unsigned seq)      /* nobody wants this answer any more */
{ return __atomic_load_n(&g_seq, __ATOMIC_ACQUIRE) != seq || !__atomic_load_n(&g_open, __ATOMIC_ACQUIRE) || __atomic_load_n(&r->left, __ATOMIC_ACQUIRE); }
static void hold(struct reader *r, unsigned seq)            /* a deck that loads goes first */
{
    for (int i = 0; i < HOLD_MS / 50 && li_deck_loads() && !stale(r, seq); i++) { __atomic_store_n(&r->holds, 1, __ATOMIC_RELEASE); usleep(50 * 1000); }
    __atomic_store_n(&r->since, xrr_now_ms(), __ATOMIC_RELEASE);
    __atomic_store_n(&r->holds, 0, __ATOMIC_RELEASE);
}

static int say(struct li_answer *a, int word) { a->word = word; return -1; }
static int no(void) { return errno == ENOENT || errno == ENODEV || errno == EIO || errno == ESTALE ? LI_GONE : errno == ELOOP ? LI_IS_LINK : LI_CANNOT; }
static int folder(struct li_answer *a, const char *path, int *kind)      /* opens it, and says what disk it is on */
{
    int d = quietly(AT_FDCWD, path, O_DIRECTORY);
    if (d < 0) return say(a, no());
    *kind = disk(d);
    if (*kind != FS_OTHER && (*kind != FS_PROC || !strcmp(path, "/proc"))) return d;
    close(d);
    return say(a, *kind == FS_PROC ? LI_SYSTEM : LI_OTHER_DISK);
}
static int before(const char *t, uint32_t x, uint32_t y)    /* folders first, then by letters */
{
    int dx = t[x - 1] == LT_DIR, dy = t[y - 1] == LT_DIR, c;
    if (dx != dy) return dx;
    c = strcasecmp(t + x, t + y);
    return c ? c < 0 : strcmp(t + x, t + y) < 0;
}
static void sort(struct li_answer *a)
{
    for (int gap = a->n / 2; gap > 0; gap = gap == 2 ? 1 : gap * 5 / 11)
        for (int i = gap; i < a->n; i++) {
            uint32_t v = a->name[i]; int j = i;
            for (; j >= gap && before(a->text, v, a->name[j - gap]); j -= gap) a->name[j] = a->name[j - gap];
            a->name[j] = v;
        }
}
/* usb1 to usb4 are always there; a stick is mounted in a folder in them. Is one in? A folder that was left behind, empty, is none */
static int stick_in(int d, const char *name)
{
    struct node up, me; int in = 0, k = quietly(d, name, O_DIRECTORY);
    if (k < 0) return 0;
    if (look_at(k, NULL, &me)) { close(k); return 0; }
    if (!look_at(d, NULL, &up) && up.dev != me.dev) { close(k); return 1; }
    DIR *dir = fdopendir(k), *sub;
    if (!dir) { close(k); return 0; }
    up = me;
    for (struct dirent *e; !in && (e = readdir(dir));) {
        if (e->d_name[0] == '.' || look_at(k, e->d_name, &me)) continue;
        if (me.dev != up.dev) { in = 1; break; }
        int s = quietly(k, e->d_name, O_DIRECTORY);
        if (s < 0) continue;
        if (!(sub = fdopendir(s))) { close(s); continue; }
        while (!in && (e = readdir(sub))) in = strcmp(e->d_name, ".") && strcmp(e->d_name, "..");
        closedir(sub);
    }
    closedir(dir);
    return in;
}
static int socket_nr(const char *name) { return !strncmp(name, "usb", 3) && name[3] >= '1' && name[3] <= '9' && !name[4] ? name[3] - '0' : 0; }
static void list(struct reader *r, unsigned seq, uint32_t how)
{
    struct li_answer *a = r->a;
    int kind, d; size_t used = 0; long t0, held = 0;
    if (how & 1) {                               /* only a place of ours: the player may have it as a link */
        char real[PATH_MAX];
        if (!realpath(a->path, real)) { a->word = no() == LI_IS_LINK ? LI_CANNOT : no(); return; }
        if (strlen(real) >= sizeof a->path) { a->word = LI_TOO_DEEP; return; }
        memcpy(a->path, real, strlen(real) + 1);
    }
    if ((d = folder(a, a->path, &kind)) < 0) return;
    struct statfs64 fs;                          /* folder() has asked the same just now: a stick counts what is free only the first time */
    if (kind == FS_DISK && (how & LI_SIZES) && !fstatfs64(d, &fs)) { a->disk = (int64_t)fs.f_blocks * (int64_t)fs.f_bsize; a->room = (int64_t)fs.f_bavail * (int64_t)fs.f_bsize; }
    DIR *dir = fdopendir(d);
    if (!dir) { close(d); a->word = LI_CANNOT; return; }
    t0 = xrr_now_ms();
    for (struct dirent *e; !stale(r, seq) && (e = readdir(dir));) {
        size_t len = strlen(e->d_name);
        if (e->d_name[0] == '.' && (len == 1 || (len == 2 && e->d_name[1] == '.'))) continue;
        if (kind == FS_PROC && !proc_ok(e->d_name)) continue;
        if ((how & LI_STICKS) && socket_nr(e->d_name) > 2 && !stick_in(d, e->d_name)) continue;      /* the player has two sockets */
        if (++a->all % 64 == 0) { long h = xrr_now_ms(); hold(r, seq); held += xrr_now_ms() - h; }
        if (a->all >= COUNT_MAX || xrr_now_ms() - t0 - held > LIST_MS) { a->more = 1; break; }
        if (a->n >= LI_NAMES || used + len + 2 > sizeof a->text) continue;
        int type = e->d_type == DT_DIR ? LT_DIR : e->d_type == DT_REG ? LT_FILE : e->d_type == DT_LNK ? LT_LINK : LT_OTHER;
        struct node s;
        if (e->d_type == DT_UNKNOWN && !look_at(d, e->d_name, &s)) type = N_TYPE(s.mode) == N_DIR ? LT_DIR : N_TYPE(s.mode) == N_FILE ? LT_FILE : N_TYPE(s.mode) == N_LINK ? LT_LINK : LT_OTHER;
        a->text[used] = (char)type; memcpy(a->text + used + 1, e->d_name, len + 1);
        a->name[a->n++] = (uint32_t)used + 1; used += len + 2;
    }
    sort(a);
    for (; (how & LI_STICKS) && a->nst < a->n && a->nst < LI_STATS && !stale(r, seq); a->nst++) { a->st[a->nst].size = stick_in(d, li_name(a, a->nst)); a->st[a->nst].mtime = 0; }
    for (; (how & LI_SIZES) && a->nst < a->n && a->nst < LI_STATS && !stale(r, seq); a->nst++) {
        struct node s;
        if (a->nst % 64 == 0) { long h = xrr_now_ms(); hold(r, seq); held += xrr_now_ms() - h; }
        if (xrr_now_ms() - t0 - held > LIST_MS) break;      /* a slow stick: the rest of them stand without a size */
        if (look_at(d, li_name(a, a->nst), &s)) s.size = s.mtime = 0;
        a->st[a->nst].size = s.size; a->st[a->nst].mtime = s.mtime;
        if (li_type(a, a->nst) != LT_LINK) continue;
        ssize_t n = used + 2 < sizeof a->text ? readlinkat(d, li_name(a, a->nst), a->text + used, sizeof a->text - used - 1 < 300 ? sizeof a->text - used - 1 : 300) : 0;
        a->st[a->nst].size = n > 0 ? (int64_t)used : 0;      /* li_leads */
        if (n > 0) { a->text[used + (size_t)n] = 0; used += (size_t)n + 1; }
    }
    closedir(dir);
}
struct at_file { struct reader *r; unsigned seq; int fd; };
static int piece(void *who, uint32_t at, void *to, int n)     /* a few bytes further on, for li_parts */
{
    struct at_file *f = who;
    hold(f->r, f->seq);
    if (stale(f->r, f->seq) || (off_t)at < 0) return 0;
    return (int)pread(f->fd, to, (size_t)n, (off_t)at);
}
static void file(struct reader *r, unsigned seq, uint32_t at, int most, int parts)
{
    struct li_answer *a = r->a;
    struct node was, is;
    char *slash = strrchr(a->path, '/');
    int kind, d, fd;
    if (!slash || !slash[1]) { a->word = LI_CANNOT; return; }
    *slash = 0; d = folder(a, slash == a->path ? "/" : a->path, &kind); *slash = '/';
    if (d < 0) return;
    if (look_at(d, slash + 1, &was)) { a->word = no(); close(d); return; }
    int type = N_TYPE(was.mode), ok = (kind == FS_DISK && strncmp(a->path, "/sys/", 5) && strncmp(a->path, "/proc/", 6)) || (kind == FS_PROC && proc_ok(slash + 1));
    a->size = was.size; a->mtime = was.mtime;
    if (type != N_FILE || !ok) {
        a->word = type == N_LINK ? LI_IS_LINK : type != N_FILE ? LI_SPECIAL : LI_SYSTEM;
        if (type == N_LINK) { ssize_t n = readlinkat(d, slash + 1, a->text, 1000); a->text[n > 0 ? n : 0] = 0; }
        close(d);
        return;
    }
    fd = quietly(d, slash + 1, 0);
    if (fd < 0) { a->word = no(); close(d); return; }
    close(d);
    if (look_at(fd, NULL, &is) || is.dev != was.dev || is.ino != was.ino || N_TYPE(is.mode) != N_FILE || disk(fd) != kind) { close(fd); a->word = LI_CHANGED; return; }
    if (at == LI_END) at = kind == FS_PROC || is.size <= most ? 0 : is.size - most < LI_END ? (uint32_t)(is.size - most) : LI_END;
    a->size = is.size; a->mtime = is.mtime; a->at = at;
    int off = lseek(fd, (off_t)at, SEEK_SET) == (off_t)at, tries = 0;
    while (off && a->got < most && !stale(r, seq) && tries++ < 64) {     /* a file of /proc comes in small pieces */
        if (tries % 4 == 0) hold(r, seq);
        ssize_t n = read(fd, a->text + a->got, (size_t)(most - a->got < LI_CHUNK ? most - a->got : LI_CHUNK));
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { a->word = no(); break; }
        if (!n) { a->end = 1; break; }
        a->got += (int)n;
    }
    a->binary = !li_is_text(a->text, a->got);
    if (parts && li_parts && a->binary && !a->word && kind == FS_DISK) a->parts = li_parts(piece, &(struct at_file){ r, seq, fd }, a->size, a->part, LI_PARTS);
    close(fd);
    if (kind == FS_PROC) a->size = -1;           /* it is made as it is read: it says 0 */
    else if ((int64_t)at + a->got >= a->size) a->end = 1;
}
static void live(struct li_answer *a)            /* the same files, always; and what we have ourselves */
{
    static const char *const F[LV_FILES] = { "/proc/stat", "/proc/loadavg", "/proc/uptime", "/proc/meminfo", "/proc/self/status" };
    for (int i = 0; i < LV_FILES; i++) {
        char *to = a->text + i * LI_LIVE_EACH;
        int fd = open(F[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        ssize_t n = fd < 0 ? 0 : read(fd, to, LI_LIVE_EACH - 1);
        if (fd >= 0) close(fd);
        to[n > 0 ? n : 0] = 0;
    }
    struct li_own o; char *own = a->text + LV_OWN * LI_LIVE_EACH; int kb = li_own ? li_own(&o) : 0;
    own[0] = 0;
    if (kb) snprintf(own, LI_LIVE_EACH, "Program: %u kB\nFixed: %u kB\nSum: %d kB\n", o.program_kb, o.fixed_kb, kb);
}

struct who { const struct reader *r; unsigned seq; };
static int gone(const void *w) { return stale(((const struct who *)w)->r, ((const struct who *)w)->seq); }

static void *reader(void *arg)
{
    struct reader *r = arg;
    li_thread_begins();
    pthread_mutex_lock(&g_mx);
    for (;;) {
        while (g_open && !r->left && r->at_work == g_seq) pthread_cond_wait(&g_cv, &g_mx);
        if (!g_open || r->left) break;
        unsigned seq = r->at_work = g_seq; int what = g_q.what; uint32_t at = g_q.at;
        struct li_answer *a = r->a;
        memset(a, 0, offsetof(struct li_answer, name)); a->disk = a->room = a->size = 0; a->mtime = a->at = 0; a->nst = a->got = a->end = a->binary = 0;
        a->what = what == LI_FIRST ? LI_FILE : what; memcpy(a->path, g_q.path, sizeof a->path); r->since = xrr_now_ms();
        pthread_mutex_unlock(&g_mx);
        if (what != LI_LIVE && what != LI_NOTHING) hold(r, seq);
        struct who me = { r, seq };
        if (what == LI_NOTHING || stale(r, seq)) ; else if (what == LI_LIST) list(r, seq, at); else if (what == LI_FILE) file(r, seq, at, LI_CHUNK, 0);
        else if (what == LI_FIRST) file(r, seq, 0, LI_CHUNK, 1); else if (what == LI_LONG) file(r, seq, at, LI_LONG_CHUNK, 0); else if (what == LI_LIVE) live(a); else if (li_sys) li_sys(a, (int)at, gone, &me); else a->word = LI_CANNOT;
        pthread_mutex_lock(&g_mx);
        r->ready = seq;
    }
    munmap(r->a, sizeof *r->a); r->a = NULL;
    r->alive = 0;
    if (g_reader == r) g_reader = NULL;
    pthread_mutex_unlock(&g_mx);
    return NULL;
}
static int another(void)                         /* under g_mx */
{
    pthread_t th; pthread_attr_t at; int rc = -1;
    for (int i = 0; i < READERS && rc; i++) {
        if (R[i].alive) continue;
        void *m = mmap(NULL, sizeof *R[i].a, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED) return -1;
        R[i].a = m; R[i].alive = 1; R[i].left = 0; R[i].at_work = R[i].ready = g_seq; R[i].holds = 0;
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
        rc = pthread_create(&th, &at, reader, &R[i]);
        pthread_attr_destroy(&at);
        if (rc) { munmap(m, sizeof *R[i].a); R[i].a = NULL; R[i].alive = 0; return -1; }
        g_reader = &R[i];
    }
    return rc ? -1 : 0;
}
int li_ask(int what, const char *path, uint32_t at)
{
    long now = xrr_now_ms(); int rc = 0;
    pthread_mutex_lock(&g_mx);
    __atomic_store_n(&g_open, 1, __ATOMIC_RELEASE);
    if (g_reader && g_reader->at_work != g_reader->ready && !__atomic_load_n(&g_reader->holds, __ATOMIC_ACQUIRE) && now - __atomic_load_n(&g_reader->since, __ATOMIC_ACQUIRE) > STUCK_MS) {
        xrr_log("LOOKINSIDE a reader does not come back: left behind");
        __atomic_store_n(&g_reader->left, 1, __ATOMIC_RELEASE); g_reader = NULL;
    }
    if (!g_reader) rc = another();
    if (!rc) {
        g_q.what = what; g_q.at = at; snprintf(g_q.path, sizeof g_q.path, "%s", path);
        if (g_answered == g_seq || !g_asked_at) g_asked_at = now;              /* else the reader is late since the one before */
        __atomic_store_n(&g_seq, g_seq + 1, __ATOMIC_RELEASE);
        pthread_cond_broadcast(&g_cv);
    }
    pthread_mutex_unlock(&g_mx);
    return rc;
}
int li_take(struct li_answer *out)
{
    int got = 0;
    pthread_mutex_lock(&g_mx);
    if (g_reader && g_answered != g_seq && g_reader->ready == g_seq && g_reader->at_work == g_seq) { *out = *g_reader->a; g_answered = g_seq; got = 1; }
    pthread_mutex_unlock(&g_mx);
    return got;
}
long li_waits(int *deck)
{
    long ms = 0;
    pthread_mutex_lock(&g_mx);
    *deck = g_reader && __atomic_load_n(&g_reader->holds, __ATOMIC_ACQUIRE);
    if (g_answered != g_seq && g_asked_at) { ms = xrr_now_ms() - g_asked_at; if (ms < 1) ms = 1; }
    pthread_mutex_unlock(&g_mx);
    return ms;
}
void li_forget(void)
{
    pthread_mutex_lock(&g_mx);
    g_q.what = LI_NOTHING;
    __atomic_store_n(&g_seq, g_seq + 1, __ATOMIC_RELEASE);
    g_answered = g_seq; g_asked_at = 0;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
}
void li_leave(void)
{
    pthread_mutex_lock(&g_mx);
    __atomic_store_n(&g_open, 0, __ATOMIC_RELEASE);
    g_answered = g_seq; g_asked_at = 0;
    pthread_cond_broadcast(&g_cv);
    pthread_mutex_unlock(&g_mx);
}
