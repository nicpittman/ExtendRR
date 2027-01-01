/* autosave.c -- ExtendRR: log and telemetry are saved by themselves while nothing plays.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   log_autosave = on | off     only with telemetry = on, and then on when nothing is said. Followed live.
 *
 * A player that crashes or is switched off takes the log with it: it is in memory. So when no deck has played, no key was pressed and no
 * song was loaded for 30 s, and there is something new, both go to the stick with ExtendRR.txt, at most every 5 minutes:
 *   ExtendRR_LOG/auto_log-N.txt and auto_session-N.rrt, one pair for each time the player is switched on.
 * With log_usb = on (logusb.c) the log is on the stick already: then only the telemetry, as log-N.rrt beside log-N.txt.
 * It is written beside the old one, which is replaced only when the new one is whole. A key or a deck that starts ends it at once, and
 * the old one stays. The thread takes only idle time and is gone afterwards.
 * N is kept as long as that file on the stick begins as our log does (its first lines have this start's times), so another stick, or
 * one that was in another player, never loses a file.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/settle.h"
#include "../../ask/savelog.h"
#include "../../ask/logusb.h"
#include "telemetry.h"
#include "autosave.h"
#include <errno.h>
#include <sys/stat.h>

enum { NUMBERS = 99, HEAD = 2048, LOG_NEW = 2048 };
static int g_quiet_ms = 30000, g_every_ms = 300000;      /* the bench makes them shorter: autosave_quiet_ms, autosave_every_ms */
static int g_halt, g_busy;                               /* busy: 1 = it is being written, 2 = it was given up */
static int g_n;                                          /* our number; 0 = none yet. The thread's */
static long g_had_log;                                   /* so many bytes of the log are on the stick */

static int halted(void) { return __atomic_load_n(&g_halt, __ATOMIC_RELAXED); }
void xrr_autosave_halt(void) { if (__atomic_load_n(&g_busy, __ATOMIC_RELAXED)) __atomic_store_n(&g_halt, 1, __ATOMIC_RELAXED); }

static long log_size(void) { struct rrp_fst s; return rrp_file_stat(XRR_LOG, &s) ? 0 : (long)s.size; }
static int head(int dir, const char *name, char *to)     /* the first bytes of a file, or none */
{
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC), n = 0;
    if (fd < 0) return errno == ENOENT ? 0 : -1;
    for (ssize_t k; n < HEAD && (k = read(fd, to + n, (size_t)(HEAD - n))) > 0;) n += (int)k;
    close(fd);
    return n;
}
static int number(int dir)                               /* ours, or the first free one; 0 = there is none */
{
    static char a[HEAD], b[HEAD];
    char t[40], r[40];
    int have = head(AT_FDCWD, XRR_LOG, a);
    for (int i = g_n ? g_n : 1, first = 1; i <= NUMBERS; i = first && g_n ? 1 : i + 1, first = 0) {
        snprintf(t, sizeof t, "auto_log-%d.txt", i); snprintf(r, sizeof r, "auto_session-%d.rrt", i);
        int n = head(dir, t, b);
        if (first && g_n && n == HEAD && have == HEAD && !memcmp(a, b, HEAD)) return i;
        if (!n) { int fd = openat(dir, r, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC); if (fd < 0 && errno == ENOENT) return i; if (fd >= 0) close(fd); }
    }
    return 0;
}
static int beside(int dir)                               /* log-N.txt of logusb.c is on this very stick, and of this start: its number; else 0 */
{
    static char a[HEAD], b[HEAD];
    char t[40]; int nr = xrr_logusb_number ? xrr_logusb_number() : 0;
    if (!nr) return 0;
    snprintf(t, sizeof t, "log-%d.txt", nr);
    int have = head(AT_FDCWD, XRR_LOG, a), n = head(dir, t, b);
    return n > 200 && n <= have && !memcmp(a, b, (size_t)n) ? nr : 0;
}
static int put_log(int dir, int nr, long *bytes)         /* 0 = it is there, else the errno */
{
    char t[40], half[40], b[4096];
    int e = 0, from = open(XRR_LOG, O_RDONLY | O_CLOEXEC), to;
    snprintf(t, sizeof t, "auto_log-%d.txt", nr); snprintf(half, sizeof half, "auto_log-%d.tmp", nr);
    if (from < 0) return errno;
    unlinkat(dir, half, 0);                              /* the power went while it was written */
    if ((to = openat(dir, half, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644)) < 0) { e = errno; close(from); return e; }
    long all = 0;
    for (ssize_t n; !e && all < 9 * 1024 * 1024 && (n = read(from, b, sizeof b)) != 0;) {
        if (n < 0) { if (errno != EINTR) e = errno; continue; }
        for (ssize_t at = 0; at < n && !e;) { ssize_t k = write(to, b + at, (size_t)(n - at)); if (k > 0) at += k; else if (!k || errno != EINTR) e = k ? errno : EIO; }
        all += n;
        if (halted()) e = ECANCELED;
    }
    close(from);
    if (!e && fsync(to)) e = errno;
    if (close(to) && !e) e = errno;
    if (!e && halted()) e = ECANCELED;
    if (!e && renameat(dir, half, dir, t)) e = errno;
    if (e) unlinkat(dir, half, 0); else rrp_settle(dir, t);
    *bytes = all;
    return e;
}
static int save(void)                                    /* 0 = done, else the errno */
{
    char stick[320], t[40];
    int e = 0, root = savelog_stick(stick, sizeof stick), dir = -1, nr = 0;
    long bytes = 0;
    if (root < 0) return ENODEV;
    if ((mkdirat(root, "ExtendRR_LOG", 0755) && errno != EEXIST) || (dir = openat(root, "ExtendRR_LOG", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) < 0) e = errno;
    int own = e ? 0 : beside(dir);
    if (own) {
        snprintf(t, sizeof t, "log-%d", own);
        bytes = log_size();
        if (xrr_tele_save_over(dir, t, &g_halt) < 0) e = errno ? errno : EIO; else __atomic_store_n(&g_had_log, bytes, __ATOMIC_RELAXED);
    } else if (!e && !(nr = number(dir))) e = EEXIST;
    if (!e && !own) {
        snprintf(t, sizeof t, "auto_session-%d", nr);
        xrr_log("AUTOSAVE to %s/ExtendRR_LOG, number %d", stick, nr);
        e = put_log(dir, nr, &bytes);                    /* first: by it we know next time that this number is ours */
        if (!e) { g_n = nr; __atomic_store_n(&g_had_log, bytes, __ATOMIC_RELAXED); }
        if (!e && xrr_tele_save_over(dir, t, &g_halt) < 0) e = errno ? errno : EIO;
    }
    if (dir >= 0) close(dir);
    close(root);
    return e;
}
static void *worker(void *arg)
{
    static int said;                                     /* the same trouble is told once */
    (void)arg;
    xrr_thread_tag("autosave", "xrr-autosave");
    xrr_thread_background("AUTOSAVE");
    int e = save();
    if (e && e != said) xrr_log("AUTOSAVE not done: %s", e == ECANCELED ? "a key or a deck, later again" : e == ENODEV ? "no stick with ExtendRR.txt" : e == EEXIST ? "99 of them are on the stick" : strerror(e));
    said = e;
    __atomic_store_n(&g_busy, e == ECANCELED ? 2 : 0, __ATOMIC_RELEASE);
    return NULL;
}
static int number_of(const char *key, int def)
{
    char v[16]; int m = 0;
    if (!xrr_cfg(key, v, sizeof v)) return def;
    for (const char *c = v; *c >= '0' && *c <= '9' && m < 10000000; c++) m = m * 10 + (*c - '0');
    return m > 0 ? m : def;
}
void xrr_autosave_poll(long now, int plays, unsigned act, unsigned news)
{
    static long still, last; static unsigned was, had; static int ready;
    if (!ready) { ready = 1; still = now; was = act; g_quiet_ms = number_of("autosave_quiet_ms", g_quiet_ms); g_every_ms = number_of("autosave_every_ms", g_every_ms); }
    if (plays || act != was) { still = now; was = act; xrr_autosave_halt(); }
    int b = __atomic_load_n(&g_busy, __ATOMIC_ACQUIRE);
    if (b == 1) return;
    if (b == 2) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELAXED); last = 0; had = 0; }       /* given up: again as soon as it is quiet */
    if (now - still < g_quiet_ms || (last && now - last < g_every_ms) || !xrr_cfg_on("log_autosave", 1)) return;
    if (news == had && log_size() < __atomic_load_n(&g_had_log, __ATOMIC_RELAXED) + LOG_NEW) return;
    pthread_t th; pthread_attr_t at;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
    last = now; had = news + 1;                          /* the save itself is one record */
    __atomic_store_n(&g_halt, 0, __ATOMIC_RELAXED); __atomic_store_n(&g_busy, 1, __ATOMIC_RELEASE);
    if (pthread_create(&th, &at, worker, NULL)) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELAXED); xrr_log("AUTOSAVE no thread"); }
    pthread_attr_destroy(&at);
}
