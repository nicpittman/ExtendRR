/* logusb.c -- ExtendRR: the log goes to the stick by itself, line by line, also while songs play.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   log_usb = on | off          MODS menu > More > Logs and tests > Log to USB. Followed live.
 *
 * On the stick with ExtendRR.txt: ExtendRR_LOG/log-N.txt, a new N for each time the player is switched on. Every 5 s what is new is
 * written behind what is there, whole lines only, so a player that is switched off or falls loses at most the last seconds. After
 * 1 MB it goes on in log-N-part2.txt and so on; each part begins with the player's sheet (tests/fingerprint.c) and the first lines of the start,
 * so it can be read by itself.
 * Nobody else's file is touched and none is written over.
 *
 * It asks little of the stick, as the songs may be on it too: about 1 KB each time, by a thread that comes last at the stick. The
 * file is open only while it is written: USB STOP has to wait for nothing. A stick that is taken out gets the rest when it is back;
 * another stick gets all of it. With less than 16 MB left on the stick nothing is written: a recording and the player's own files need
 * that more. It looks again every half minute. While the player records, which it does to USB2 and nowhere else, a log that goes to USB2 waits: the
 * recording has that stick. The log itself stays in the memory (xrr_core.c), so nothing is lost meanwhile. The screen says once
 * that it waits, and once that it goes on: the mods run on without their stick, so nobody would know (test11).
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/stockui.h"
#include "../../ask/savelog.h"
#include "../../ask/logusb.h"
#include "../../ask/rows.h"
#pragma weak fp_sheet
#include "../../ask/warn.h"
XRR_MAY_LACK(xrr_warn_say);
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

enum { EVERY_MS = 5000, MORE_MS = 300, PIECE = 32 * 1024, PART = 1024 * 1024, HEAD = 2048, SHEET = 6000, NUMBERS = 999, PARTS = 99, LEAST_MB = 16 };
static int g_want, g_alive, g_nr;                        /* g_nr: the number of this start, for others; 0 = nothing written yet */
static int g_every = EVERY_MS;
static struct { int nr, part; long at, size; } F;        /* the thread's: number, part, so much of the log is on the stick, so long is this part */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define NEW_FILE  (O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC)

static void name_of(char *to, size_t n, int nr, int part)
{
    if (part < 2) snprintf(to, n, "log-%d.txt", nr); else snprintf(to, n, "log-%d-part%d.txt", nr, part);
}
static int whole(const char *b, int n) { while (n > 0 && b[n - 1] != '\n') n--; return n; }      /* up to the end of the last whole line */
static int from_log(char *b, int n, long at)
{
    int fd = open(XRR_LOG, O_RDONLY | O_CLOEXEC), k;
    if (fd < 0) return -1;
    while ((k = (int)pread(fd, b, (size_t)n, at)) < 0 && errno == EINTR) { }
    close(fd);
    return k < 0 ? -1 : whole(b, k);
}
static int put(int fd, const char *b, int n, long *done)         /* done counts what is really there, also when the rest fails */
{
    for (int at = 0; at < n;) {
        ssize_t k = write(fd, b + at, (size_t)(n - at));
        if (k > 0) { at += (int)k; F.size += k; if (done) *done += k; } else if (!k || errno != EINTR) { if (!k) errno = EIO; return -1; }
    }
    return 0;
}
static void sheet(int fd)                                /* what this player is, before the first line of a file. Without it the log is as good */
{
    char *b = fp_sheet ? malloc(SHEET) : NULL;
    if (b) put(fd, b, fp_sheet(b, SHEET), NULL);
    free(b);
}
static int ours(int dir)                                 /* the file to go on with, open; else a new number and all of the log again */
{
    char t[40];
    if (F.nr) {
        name_of(t, sizeof t, F.nr, F.part);
        int fd = openat(dir, t, O_WRONLY | O_APPEND | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0 && lseek(fd, 0, SEEK_END) == F.size) return fd;
        if (fd >= 0) close(fd); else if (errno != ENOENT) return -1;
    }
    for (int i = 1; i <= NUMBERS; i++) {
        name_of(t, sizeof t, i, 1);
        int fd = openat(dir, t, NEW_FILE, 0644);
        if (fd < 0) { if (errno == EEXIST) continue; return -1; }
        F.nr = i; F.part = 1; F.at = F.size = 0; SET(g_nr, i);
        fsync(dir); xrr_log("LOGUSB goes to ExtendRR_LOG/%s by itself", t);
        sheet(fd);
        return fd;
    }
    errno = EEXIST; return -1;
}
static int next_part(int dir, int fd)                    /* fd is closed; the new one, or -1 */
{
    static char b[HEAD];
    char t[40]; int to = -1, n;
    if (close(fd)) return -1;
    for (int i = F.part + 1; i <= PARTS && to < 0; i++) {
        name_of(t, sizeof t, F.nr, i);
        if ((to = openat(dir, t, NEW_FILE, 0644)) >= 0) F.part = i; else if (errno != EEXIST) return -1;
    }
    if (to < 0) return -1;
    F.size = 0; fsync(dir); sheet(to);
    if ((n = from_log(b, sizeof b, 0)) < 0) n = 0;
    int k = snprintf(t, sizeof t, "LOGUSB_PART %d\n", F.part);
    if (put(to, b, n, NULL) || put(to, "0 tid=0 ", 8, NULL) || put(to, t, k, NULL)) { int e = errno; close(to); errno = e; return -1; }
    return to;
}
static void tell(int waits)
{
    static const struct xrr_warn OUT = { "log usb", XRR_WARN_INFO, 0, "LOG PAUSED", "The stick with ExtendRR.txt is out. Put it back to continue", 6000 },
                                 ON = { "log usb", XRR_WARN_INFO, 0, "LOG CONTINUES", NULL, 3000 };
    if (xrr_warn_say) xrr_warn_say(waits ? &OUT : &ON);
}
static void said(int e, const char *where)               /* the same trouble is told once */
{
    static int last;
    if (F.nr && (e == ENODEV) != (last == ENODEV) && (e == ENODEV || !e)) tell(e == ENODEV);
    if (e && e != last) xrr_log("LOGUSB not written: %s", e == ENODEV ? "no stick with ExtendRR.txt" : e == EEXIST ? "999 of them are on the stick" : e == EDQUOT ? "less than 16 MB left on the stick" : strerror(e));
    if (!e && last) xrr_log("LOGUSB goes on, %s", where);
    last = e;
}
#ifndef LOGUSB_ROOM
/* fstatfs64 on ARM, by its number and with its 84 bytes, as warn/warn_watch.c asks the same. -1 = not known */
static long room_mb(int dir)
{
    struct { uint32_t type, bsize; uint64_t blocks, bfree, bavail, files, ffree; uint32_t fsid[2], namelen, frsize, flags, spare[4]; } __attribute__((packed, aligned(4))) f;
    memset(&f, 0, sizeof f);
    if (syscall(267, dir, (long)84, &f) || !f.bsize) return -1;
    uint64_t mb = f.bavail * f.bsize >> 20;
    return mb > 0x7fffffff ? 0x7fffffff : (long)mb;
}
#else
static long room_mb(int dir) { return LOGUSB_ROOM(dir); }
#endif
long xrr_stick_room_mb(int dir) { return room_mb(dir); }
static int step(void)                                    /* what is new; so many ms until the next time */
{
    static char b[PIECE];
    char stick[320]; struct rrp_fst s; int e = 0, dir = -1, fd = -1, n = 0;
    if (rrp_file_stat(XRR_LOG, &s) || s.size <= F.at || !from_log(b, sizeof b, F.at)) return GET(g_every);       /* no new line that is whole: the stick is left alone */
    int root = savelog_stick(stick, sizeof stick);
    if (root < 0) { said(ENODEV, stick); return GET(g_every); }
    if (rrp_media_kind(stick) == 3 && rrp_stock_records() > 0) { close(root); return GET(g_every); }
    const long room = room_mb(root);
    if (room >= 0 && room < LEAST_MB) { close(root); said(EDQUOT, stick); return 6 * GET(g_every); }
    if ((mkdirat(root, "ExtendRR_LOG", 0755) && errno != EEXIST) || (dir = openat(root, "ExtendRR_LOG", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) < 0) e = errno;
    if (!e && (fd = ours(dir)) < 0) e = errno;
    if (!e && (n = from_log(b, sizeof b, F.at)) < 0) { n = 0; e = errno; }
    if (!e && n && F.size && F.size + n > PART && (fd = next_part(dir, fd)) < 0) e = errno;
    if (!e && n && (put(fd, b, n, &F.at) || fdatasync(fd))) e = errno;
    if (fd >= 0 && close(fd) && !e) e = errno;
    if (dir >= 0) close(dir);
    close(root);
    said(e, stick);
    return e ? 6 * GET(g_every) : n > PIECE - 1024 ? MORE_MS : GET(g_every);
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("logusb", "xrr-logusb");
    xrr_thread_io_low();
    while (GET(g_want)) for (int ms = step(); ms > 0 && GET(g_want); ms -= 100) usleep((ms < 100 ? ms : 100) * 1000);
    step();                                              /* off: what is there until now still goes out */
    SET(g_alive, 0);
    return NULL;
}
int xrr_logusb_number(void) { return GET(g_want) ? GET(g_nr) : 0; }

static int init(void) { SET(g_want, xrr_cfg_on("log_usb", 0)); return 0; }
static void live(int on) { SET(g_want, on); }
static void poll(void)
{
    pthread_t th; pthread_attr_t at;
    if (!GET(g_want) || GET(g_alive)) return;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
    SET(g_alive, 1);
    int rc = pthread_create(&th, &at, worker, NULL);
    pthread_attr_destroy(&at);
    if (rc) { static int told; SET(g_alive, 0); if (!told++) xrr_log("LOGUSB no thread (%d): it tries again", rc); }      /* the next poll */
}
const xrr_module xrr_mod_log_usb = { .name = "log_usb", .init = init, .poll = poll, .dynamic = 1, .live = live };
