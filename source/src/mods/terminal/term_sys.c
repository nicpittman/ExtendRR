/* term_sys.c -- ExtendRR: what the terminal asks the system: threads, programs, disks, its messages (see term.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On Look inside's reader thread, which has the lowest place at the processor and waits while a deck loads. Only texts that the
 * system makes as they are read, and only these: /proc/stat, /proc/self/task/N/stat, /proc/N/stat, /proc/self/mounts. Not how a program
 * was started (cmdline): that is nobody's business. The system's messages are read in the way that takes nothing away from them.
 */
#include "../../core/xrr.h"
#include "term.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <sys/vfs.h>

#ifndef TT_PROC
#define TT_PROC "/proc"                          /* a test has its own */
#endif
#ifndef TT_MESSAGES
#define TT_MESSAGES(to, n) syscall(SYS_syslog, 3 /* read all, change nothing */, to, n)
#endif
#define PROGRAMS 400

static int read_text(const char *path, char *to, size_t n)
{
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC); size_t k = 0; ssize_t got = 0;
    if (fd < 0) { to[0] = 0; return -1; }
    while (k + 1 < n && ((got = read(fd, to + k, n - 1 - k)) > 0 || (got < 0 && errno == EINTR))) if (got > 0) k += (size_t)got;
    close(fd);
    to[k] = 0;
    return (int)k;
}
static void add(struct li_answer *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void add(struct li_answer *a, const char *fmt, ...)
{
    int room = LI_TEXT - a->got; va_list ap;
    va_start(ap, fmt); int n = vsnprintf(a->text + a->got, (size_t)room, fmt, ap); va_end(ap);
    if (n >= room) { a->text[a->got] = 0; a->more = 1; } else if (n > 0) a->got += n;      /* a line comes whole or not at all */
}
static unsigned long number(const char *p) { unsigned long v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned)(*p++ - '0'); return v; }

/* "12 (a name) S 1 ...": the name may have anything in it, so its end is the last ')'. field: 3 = the state */
struct stat_line { char name[20], state; const char *rest; };
static int stat_line(char *t, struct stat_line *o)
{
    char *a = strchr(t, '('), *z = strrchr(t, ')');
    if (!a || !z || z < a || z[1] != ' ' || !z[2]) return 0;
    *z = 0; snprintf(o->name, sizeof o->name, "%s", a + 1);
    for (char *p = o->name; *p; p++) if ((unsigned char)*p < 32 || *p == 127) *p = '?';
    o->state = z[2]; o->rest = z + 2;
    return 1;
}
static unsigned long field(const struct stat_line *s, int nr)
{
    const char *p = s->rest;
    for (int i = 3; i < nr && *p; p++) if (*p == ' ') i++;
    return number(p);
}
static void threads(struct li_answer *a, int (*gone)(const void *), const void *who)
{
    char t[4096], path[64]; struct stat_line s;
    read_text(TT_PROC "/stat", t, sizeof t);
    add(a, "now %ld\n", xrr_now_ms());
    for (char *p = t; !strncmp(p, "cpu", 3); p++) {
        char *e = strchr(p, '\n');
        if (!e) break;
        add(a, "%.*s\n", (int)(e - p), p); p = e;
    }
    DIR *d = opendir(TT_PROC "/self/task");
    if (!d) { a->word = LI_CANNOT; return; }
    for (struct dirent *e; a->n < TT_THREADS && (e = readdir(d));) {
        unsigned long tid = number(e->d_name);
        if (!tid) continue;
        if (a->n % 16 == 15 && gone(who)) break;
        snprintf(path, sizeof path, TT_PROC "/self/task/%lu/stat", tid);
        if (read_text(path, t, 1024) <= 0 || !stat_line(t, &s)) continue;      /* it has just ended */
        add(a, "%lu\t%lu\t%lu\t%c\t%lu\t%s\n", tid, field(&s, 39), field(&s, 14) + field(&s, 15), s.state, field(&s, 40), s.name);
        a->n++;
    }
    closedir(d);
}
static void programs(struct li_answer *a, int (*gone)(const void *), const void *who)
{
    char t[1024], path[64]; struct stat_line s;
    DIR *d = opendir(TT_PROC);
    if (!d) { a->word = LI_CANNOT; return; }
    for (struct dirent *e; a->n < PROGRAMS && (e = readdir(d));) {
        unsigned long pid = number(e->d_name);
        if (!pid) continue;
        if (a->n % 16 == 15 && gone(who)) break;
        snprintf(path, sizeof path, TT_PROC "/%lu/stat", pid);
        if (read_text(path, t, sizeof t) <= 0 || !stat_line(t, &s)) continue;
        add(a, "%lu\t%c\t%lu\t%lu\t%s\n", pid, s.state, field(&s, 14) + field(&s, 15), field(&s, 24) * 4, s.name);
        a->n++;
    }
    closedir(d);
}
/* The next word of a line of /proc/self/mounts; a space in a name is written \040 there. NULL = no more */
static char *word(char **p)
{
    char *s = *p, *o = s, *w = s;
    if (!*s || *s == '\n') return NULL;
    for (; *s && *s != ' ' && *s != '\n'; s++)
        if (s[0] == '\\' && s[1] >= '0' && s[1] <= '3' && s[2] >= '0' && s[2] <= '7' && s[3] >= '0' && s[3] <= '7') { *o++ = (char)((s[1] - '0') * 64 + (s[2] - '0') * 8 + s[3] - '0'); s += 3; }
        else *o++ = *s;
    if (*s == ' ') s++;
    *o = 0; *p = s;
    return w;
}
static void disks(struct li_answer *a, int (*gone)(const void *), const void *who)
{
    static const char *const KIND[] = { "ext2", "ext3", "ext4", "vfat", "msdos", "hfs", "hfsplus", "exfat", "tmpfs", "jffs2", "ubifs", "squashfs", "cramfs", "romfs", "yaffs2", "overlay" };
    char t[8192];
    if (read_text(TT_PROC "/self/mounts", t, sizeof t) <= 0) { a->word = LI_CANNOT; return; }
    for (char *line = t, *next; line && *line && !gone(who); line = next) {
        char *p = line, *what, *where, *kind; struct statfs64 s; unsigned known = 0;
        next = strchr(line, '\n'); if (next) *next++ = 0;
        what = word(&p); where = word(&p); kind = word(&p);
        if (!what || !where || !kind) continue;
        for (const char *q = where; *q; q++) if ((unsigned char)*q < 32) kind = "";
        while (known < sizeof KIND / sizeof *KIND && strcmp(kind, KIND[known])) known++;
        if (known == sizeof KIND / sizeof *KIND || statfs64(where, &s)) continue;      /* nothing that could make us wait: no disk over a network */
        add(a, "%s\t%s\t%s\t%llu\t%llu\n", what, where, kind, (unsigned long long)s.f_blocks * (unsigned long)s.f_bsize / 1024, (unsigned long long)s.f_bavail * (unsigned long)s.f_bsize / 1024);
        a->n++;
    }
}
void li_sys(struct li_answer *a, int which, int (*gone)(const void *), const void *who)
{
    a->text[0] = 0; a->got = 0; a->end = 1; a->size = -1;
    if (which == LS_THREADS) threads(a, gone, who);
    else if (which == LS_PROCS) programs(a, gone, who);
    else if (which == LS_DISKS) disks(a, gone, who);
    else if (which == LS_MOUNTS) { a->got = read_text(TT_PROC "/self/mounts", a->text, LI_LONG_CHUNK); if (a->got < 0) { a->got = 0; a->word = LI_CANNOT; } }
    else if (which == LS_MESSAGES) { long n = TT_MESSAGES(a->text, LI_LONG_CHUNK); a->got = n > 0 ? (int)n : 0; a->text[a->got] = 0; if (n < 0) a->word = LI_CANNOT; }
    else a->word = LI_CANNOT;
}
