/* shot_file.c -- ExtendRR: a screenshot goes to the stick as a picture that every computer opens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * probe.c puts the screen's pixels into the memory (XRR_DIR/shot-N.raw). From there this file's own thread writes them to the stick with
 * ExtendRR.txt: ExtendRR_LOG/screenshots/shot-N.png, N one more than the highest that is there. The sign on the screen says the name.
 *
 * The songs come from the stick, and a recording goes to it, so both are first:
 *   - the thread takes idle time only, comes last at the stick, and waits while a deck loads;
 *   - while the player records, which it does to USB2 and nowhere else, nothing is written there: the picture stays in the memory until the
 *     recording has ended. One that begins in the middle ends the writing at once. Not known whether it records: as if it did;
 *   - a stick that was just put in is left alone for 12 s: the player is still busy with it (E-8307, see src/loader/autoexec.in.sh).
 * Without a stick the pictures wait in the memory too. The sign says once why, and again when they are saved. The file has another name until
 * it is whole; what is left of one that was broken off goes with the next. Nothing of anybody else is touched.
 */
#include "shot.h"
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/settle.h"
#include "../../platform/stockui.h"
#include "../../ask/logusb.h"
#include "../../ask/savelog.h"
#include "../../ask/warn.h"
#include "../../ui/say.h"
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
XRR_MAY_LACK(xrr_warn_say);
XRR_MAY_LACK(savelog_stick);
XRR_MAY_LACK(xrr_say);

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define FOLDER    "ExtendRR_LOG/screenshots"
#define HALF      "shot.tmp"
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
enum { LEAST_MB = 16, HOLD_MS = 5000 };
static int g_taken, g_done, g_alive;     /* 1 .. taken are in the memory or saved, 1 .. done are saved */
static int g_look_ms = 5000, g_new_ms = 12000;           /* the test makes them shorter */
enum why { W_FINE, W_NO_STICK, W_RECORDS, W_NOT_KNOWN, W_NO_ROOM, W_TROUBLE };

int shot_waiting(void) { return GET(g_taken) - GET(g_done); }

/* ---- the sign ---- */
static void sign(const char *words, const char *plain, const char *brief)
{
    const struct xrr_warn w = { "shot", XRR_WARN_INFO, 0, words, plain, 6000 };
    if (!(xrr_warn_say && xrr_warn_say(&w)) && xrr_say) xrr_say(brief);
}
static void waits(enum why why, int e)   /* once for each reason, and for each picture that comes to it */
{
    static enum why was; static int at;
    const int n = GET(g_taken);
    if (why == was && (n == at || why == W_FINE)) return;
    was = why; at = n;
    if (why == W_FINE) return;
    char t[64] = "The stick cannot be written to";
    if (why == W_TROUBLE && e != EROFS) snprintf(t, sizeof t, "The stick: %.40s", strerror(e));
    xrr_log("SHOT_WAITS %d in memory: %s", shot_waiting(), why == W_NO_STICK ? "no stick with ExtendRR.txt" : why == W_RECORDS ? "the player records to that stick" :
            why == W_NOT_KNOWN ? "not known whether the player records to that stick" : why == W_NO_ROOM ? "less than 16 MB left on the stick" : strerror(e));
    sign("SCREENSHOT IN MEMORY", why == W_NO_STICK ? "Saved when you insert the ExtendRR stick" : why == W_RECORDS ? "USB2 is recording. Saved after the recording" :
         why == W_NOT_KNOWN ? "USB2 may be recording. Saved later" : why == W_NO_ROOM ? "The stick is full. Saved when there is space" : t, "SHOT WAITS");
}
static void saved(int nr)                /* several that waited: one sign, with the last */
{
    static int n;
    char w[32], p[64], b[16];
    n++;
    if (shot_waiting()) return;
    snprintf(b, sizeof b, "SHOT %d", nr);
    if (n == 1) { snprintf(w, sizeof w, "SCREENSHOT %d", nr); snprintf(p, sizeof p, "Saved: " FOLDER "/shot-%d.png", nr); }
    else { snprintf(w, sizeof w, "%d SCREENSHOTS", n); snprintf(p, sizeof p, "Saved: " FOLDER ", up to shot-%d", nr); }
    n = 0;
    sign(w, p, b);
}

/* ---- one picture ---- */
struct to { int fd, usb2, held; long bytes; };          /* held: so long it has waited for decks that load, of HOLD_MS for one picture */
static int loads(void) { return rrp_deck_loading(0) || rrp_deck_loading(1); }
static int put(void *arg, const void *b, size_t n)       /* 0, or why it ends */
{
    struct to *t = arg;
    for (; t->held < HOLD_MS && loads(); t->held += 50) usleep(50 * 1000);
    if (t->usb2 && rrp_stock_records()) return ECANCELED;
    for (size_t at = 0; at < n;) {
        ssize_t k = write(t->fd, (const char *)b + at, n - at);
        if (k > 0) at += (size_t)k; else if (!k || errno != EINTR) return k ? errno : EIO;
    }
    t->bytes += (long)n;
    return 0;
}
static int number(const char *name)      /* shot-N.png: N, anything else 0 */
{
    int n = 0; const char *p = name + 5;
    if (strncmp(name, "shot-", 5)) return 0;
    while (*p >= '0' && *p <= '9' && n < 100000) n = 10 * n + *p++ - '0';
    return p > name + 5 && !strcasecmp(p, ".png") ? n : 0;
}
static int next(int dir)                 /* one more than the highest that is there; -1 = it cannot be read */
{
    int most = 0, own = openat(dir, ".", DIR_FLAGS);
    DIR *d = own < 0 ? NULL : fdopendir(own);
    if (!d) { if (own >= 0) close(own); return -1; }
    for (struct dirent *e; (e = readdir(d));) { const int n = number(e->d_name); if (n > most) most = n; }
    closedir(d);
    return most + 1;
}
static int folder(int root)              /* open; -1 = errno */
{
    int up, dir = -1, e;
    if (mkdirat(root, "ExtendRR_LOG", 0755) && errno != EEXIST) return -1;
    if ((up = openat(root, "ExtendRR_LOG", DIR_FLAGS)) < 0) return -1;
    if (!mkdirat(up, "screenshots", 0755) || errno == EEXIST) dir = openat(up, "screenshots", DIR_FLAGS);
    e = errno; close(up); errno = e;
    return dir;
}
static int picture(int root, int usb2, int from, int *nr, long *bytes)           /* 0 = it is on the stick; -1 = the pixels are bad; else the errno */
{
    const int dir = folder(root); int e = 0; char name[32];
    struct to t = { -1, usb2, 0, 0 };
    if (dir < 0) return errno;
    if ((*nr = next(dir)) < 0) e = errno;
    snprintf(name, sizeof name, "shot-%d.png", *nr);
    if (!e && unlinkat(dir, HALF, 0) && errno != ENOENT) e = errno;
    if (!e && (t.fd = openat(dir, HALF, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644)) < 0) e = errno;
    if (!e) e = shot_png(from, put, &t);
    if (!e && usb2 && rrp_stock_records()) e = ECANCELED;
    if (!e && fsync(t.fd)) e = errno;
    if (t.fd >= 0 && close(t.fd) && !e) e = errno;
    if (!e && renameat(dir, HALF, dir, name)) e = errno;
    if (!e) rrp_settle(dir, name); else if (e != ECANCELED && t.fd >= 0) unlinkat(dir, HALF, 0);     /* it records now: not even that */
    close(dir);
    *bytes = t.bytes;
    return e;
}

/* ---- the thread ---- */
static int step(void)                    /* the first that waits; so many ms until the next look */
{
    static long gone;                    /* when there was no stick last */
    char stick[320], raw[80]; int nr = 0, e; long bytes = 0;
    const int n = GET(g_done) + 1, root = savelog_stick ? savelog_stick(stick, sizeof stick) : -1;
    if (root < 0) { gone = xrr_now_ms() | 1; waits(W_NO_STICK, 0); return g_look_ms; }
    if (gone && xrr_now_ms() - gone < g_new_ms) { close(root); return g_look_ms < 1000 ? g_look_ms : 1000; }
    gone = 0;
    const int usb2 = rrp_media_kind(stick) == 3, rec = usb2 ? rrp_stock_records() : 0;
    const long room = rec || !xrr_stick_room_mb ? -1 : xrr_stick_room_mb(root);
    if (rec || (room >= 0 && room < LEAST_MB)) { close(root); waits(rec > 0 ? W_RECORDS : rec ? W_NOT_KNOWN : W_NO_ROOM, 0); return g_look_ms; }
    snprintf(raw, sizeof raw, XRR_DIR "/shot-%d.raw", n);
    const int from = open(raw, O_RDONLY | O_CLOEXEC); const long t0 = xrr_now_ms();
    e = from < 0 ? -1 : picture(root, usb2, from, &nr, &bytes);
    if (from >= 0) close(from);
    close(root);
    if (e == ECANCELED) { waits(W_RECORDS, 0); return g_look_ms; }
    if (e > 0) { waits(W_TROUBLE, e); return 2 * g_look_ms; }
    unlink(raw); SET(g_done, n);
    if (e) { xrr_log("SHOT_LOST %s cannot be read", raw); return 0; }
    xrr_log("SHOT_SAVED %s/" FOLDER "/shot-%d.png: %ld bytes in %ld ms", stick, nr, bytes, xrr_now_ms() - t0);
    waits(W_FINE, 0); saved(nr);
    return 0;
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("screenshot", "xrr-shot"); xrr_thread_background("SHOT"); xrr_thread_io_low();
    do {
        while (shot_waiting()) for (int ms = step(); ms > 0; ms -= 100) usleep((unsigned)(ms < 100 ? ms : 100) * 1000);
        SET(g_alive, 0);
    } while (shot_waiting() && !__atomic_exchange_n(&g_alive, 1, __ATOMIC_SEQ_CST));                 /* one came just now, and saw this thread */
    return NULL;
}
int shot_new(int n)
{
    pthread_t th; pthread_attr_t at; int rc;
    SET(g_taken, n);
    if (__atomic_exchange_n(&g_alive, 1, __ATOMIC_SEQ_CST)) return 0;
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
    if ((rc = pthread_create(&th, &at, worker, NULL))) { SET(g_alive, 0); xrr_log("SHOT_WAITS no thread (%d)", rc); sign("SCREENSHOT IN MEMORY", "Saved with the next picture", "SHOT WAITS"); }
    pthread_attr_destroy(&at);
    return rc ? -1 : 0;
}
