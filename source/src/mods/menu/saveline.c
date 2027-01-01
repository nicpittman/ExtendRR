/* saveline.c -- ExtendRR: one setting of the menu kept in the DJ's own ExtendRR.txt.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What the menu changes counts until power off. "Test mode" is read at power-on, so it has to be on the stick or it does nothing.
 *
 * The file belongs to the DJ. Only the value itself is written over, where it stands, filled up with blanks; and if it does not fit there, or
 * there is no such line, one line is added behind the end. Everything else in the file stays as it is, byte for byte: no new file, no
 * shorter file, no copy that takes its place.
 *
 * Which line counts is not for this file to decide. The loader (autoexec.in.sh) cuts comments, drops characters no setting has and takes
 * the first XRR_CFG_LINES lines with a `=`; the core reads XRR_CFG_BYTES of that, and the last line with the key wins. as_read() does the same, so the line
 * that is changed is the one that counts, and a line that would not be read is never written: then the row says that the file is full.
 *
 * Afterwards the file is opened anew, by its name, and read again: it is saved when it is there, and not when write() said so. On a thread
 * of its own with the lowest claim to the stick. Not while the player records on it, and not for a while after USB STOP.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/stick.h"
#include "../../platform/stockui.h"
#include "../../ask/savelog.h"
#include "../../ask/saveline.h"
#include <errno.h>

/* ---- the text ---- */
#define LINES XRR_CFG_LINES
#define CORE  (XRR_CFG_BYTES - (int)sizeof "#for " XRR_BUILD "\n")      /* the loader's own first line takes some */
static int keeps(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c && strchr("_=,;. -", c)); }
struct seen { char text[CORE + 1]; uint32_t from[CORE + 1]; };      /* what the core gets, and where in the file each letter of it stands */
static void as_read(const char *b, size_t n, struct seen *s)
{
    int k = 0, lines = 0;
    for (size_t i = 0, e; i < n && lines < LINES && k < CORE; i = e + 1) {
        size_t note; int is = 0;
        for (e = i; e < n && b[e] != '\n'; e++) { }
        for (note = i; note < e && b[note] != '#'; note++) is |= b[note] == '=';
        if (!is) continue;
        lines++;
        for (size_t j = i; j < note && k < CORE; j++) if (keeps(b[j])) { s->from[k] = (uint32_t)j; s->text[k++] = b[j]; }
        if (k < CORE) { s->from[k] = (uint32_t)e; s->text[k++] = '\n'; }
    }
    s->text[k] = 0;
}
/* the last line with the key: its value, and where in the file it begins, right behind the `=`. 0 = there is none */
static int counts(const struct seen *s, const char *key, char *val, size_t n, size_t *at)
{
    const size_t kl = strlen(key); int found = 0;
    for (const char *p = s->text; *p; ) {
        const char *e = strchr(p, '\n'), *q = p;
        if (!e) e = p + strlen(p);
        while (q < e && *q == ' ') q++;
        if ((size_t)(e - q) > kl && !strncasecmp(q, key, kl)) {
            for (q += kl; q < e && *q == ' '; q++) { }
            if (q < e && *q == '=') {
                const char *to = e; size_t l;
                *at = s->from[q - s->text] + 1u;
                for (q++; q < to && *q == ' '; q++) { }
                while (to > q && to[-1] == ' ') to--;
                l = (size_t)(to - q) < n ? (size_t)(to - q) : n - 1;
                memcpy(val, q, l); val[l] = 0; found = 1;
            }
        }
        p = *e ? e + 1 : e;
    }
    return found;
}
static size_t applied(char *b, size_t n, const struct sl_edit *e)        /* b has room for SL_PUT more; how long it is then */
{
    memcpy(b + e->at, e->put, (size_t)e->len);
    return e->at + (size_t)e->len > n ? e->at + (size_t)e->len : n;
}
int sl_edit(const char *b, size_t n, const char *key, const char *val, struct sl_edit *e)
{
    struct seen *s = malloc(sizeof *s); char *then = malloc(n + SL_PUT + 1), now[96]; size_t at; int r = -1;
    const int v = (int)strlen(val);
    if (!s || !then || n > SL_MOST || strlen(key) + (size_t)v > 48) goto out;
    as_read(b, n, s);
    memset(e, 0, sizeof *e);
    if (counts(s, key, now, sizeof now, &at)) {
        size_t end = at; int room, blank;
        if (!strcasecmp(now, val)) { r = 0; goto out; }
        while (end < n && b[end] != '\n' && b[end] != '#') end++;
        while (end > at && b[end - 1] == '\r') end--;
        room = (int)(end - at < SL_PUT ? end - at : SL_PUT - 1);
        blank = room > v && b[at] == ' ';                         /* "key = value" stays that, and "key=value" too */
        if (room >= v) { e->at = at; e->len = room; memset(e->put, ' ', (size_t)room); memcpy(e->put + blank, val, (size_t)v); }
    }
    if (!e->len) {                                               /* a line of its own, behind the end; room in it for the longest value, for the next time */
        const char *first = memchr(b, '\n', n), *nl = first && first > b && first[-1] == '\r' ? "\r\n" : "\n";
        e->at = n;
        e->len = snprintf(e->put, sizeof e->put, "%s%s = %-9s%s", n && b[n - 1] != '\n' ? nl : "", key, val, nl);
    }
    memcpy(then, b, n);
    n = applied(then, n, e);
    if (n > SL_MOST) goto out;
    as_read(then, n, s);
    if (counts(s, key, now, sizeof now, &at) && !strcmp(now, val)) r = 1;
out:
    free(s); free(then);
    return r;
}

/* ---- the file ---- */
#define SETTLE_MS 800                            /* the knob goes on to the next value: one of them is written, the last */
#define USB_MS 6000                              /* after USB STOP: as tests_save.c */
#define REC_MS 2000
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct { char key[24], val[24], was[24]; long at; unsigned nr; int alive, st; char said[104]; } L;      /* under g_mx */
static long g_usb;
#ifndef SL_WRITE
#define SL_WRITE pwrite
#endif

static long all_of(int fd, char *b, size_t most)      /* -1 = it cannot be read */
{
    size_t n = 0;
    while (n < most) {
        ssize_t k = pread(fd, b + n, most - n, (off_t)n);
        if (k > 0) n += (size_t)k; else if (!k) break; else if (errno != EINTR) return -1;
    }
    return (long)n;
}
static int puts_at(int fd, const char *b, size_t n, size_t at)
{
    while (n) {
        ssize_t k = SL_WRITE(fd, b, n, (off_t)at);
        if (k > 0) { b += k; n -= (size_t)k; at += (size_t)k; } else if (!k || errno != EINTR) { if (!k) errno = EIO; return -1; }
    }
    return 0;
}
static int which(int fd, struct rrp_fst *o)      /* what the open file is; not 0 = no plain file */
{
    char p[40]; snprintf(p, sizeof p, "/proc/self/fd/%d", fd);
    return rrp_file_stat(p, o);
}
#define TOO_LONG (-2)
#define RECORDS  (-3)
static int write_it(const char *key, const char *val, char *stick, size_t sn)      /* 0 = it is on the stick; an errno; TOO_LONG; RECORDS */
{
    const int root = savelog_stick(stick, sn);
    int fd = -1, r = 0, d; long n = 0, n2; struct sl_edit e = { 0 }; struct rrp_fst a = { 0 }, z;
    char *b = NULL, *again = NULL;
    if (root < 0) return ENODEV;
    if (rrp_media_kind(stick) == 3 && rrp_stock_records() > 0) { close(root); return RECORDS; }
    const char *file = xrr_stick_file(xrr_stick_is(root));
    if ((fd = openat(root, file, O_RDWR | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)) < 0) r = errno;
    else if (which(fd, &a)) r = EIO;
    else if (!(b = malloc(SL_MOST + SL_PUT + 1)) || !(again = malloc(SL_MOST + SL_PUT + 1))) r = ENOMEM;
    else if ((n = all_of(fd, b, SL_MOST + 1)) < 0) r = errno;
    else if ((d = sl_edit(b, (size_t)n, key, val, &e)) < 0) r = TOO_LONG;
    else if (d) {
        const size_t had = e.at < (size_t)n ? (size_t)e.len : 0;
        char old[SL_PUT];
        memcpy(old, b + e.at, had);
        if (puts_at(fd, e.put, (size_t)e.len, e.at) || fsync(fd)) {
            r = errno;                           /* back to what it was, as far as the stick still lets us */
            if (had ? puts_at(fd, old, had, e.at) : ftruncate(fd, (off_t)n)) xrr_log("SAVELINE and what was there cannot be put back: %s", strerror(errno));
            fsync(fd);
        }
        n = (long)applied(b, (size_t)n, &e);
        posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);          /* the next look is at the stick, not at the memory */
    }
    if (fd >= 0 && close(fd) && !r) r = errno;
    if (!r) {                                    /* by its name, from the start: is it there? */
        if ((fd = openat(root, file, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)) < 0) r = errno;
        else {
            if (which(fd, &z) || z.ino != a.ino || z.dev != a.dev || (n2 = all_of(fd, again, SL_MOST + SL_PUT)) != n || memcmp(b, again, (size_t)n)) r = EIO;
            close(fd);
        }
    }
    close(root);
    free(b); free(again);
    if (!r) xrr_log("SAVELINE %s = %s is in %s/%s, %s", key, val, stick, file, !e.len ? "it was already" : e.put[e.len - 1] == '\n' ? "as a new line" : "in its place");
    return r;
}
static const char *why(int r)
{
    switch (r) {
    case ENODEV: case ENOENT:            return "Not saved: insert the stick with ExtendRR.txt, then choose again";
    case ENOSPC:                         return "Not saved: the stick is full";
    case EROFS: case EACCES: case EPERM: return "Not saved: the stick is write protected";
    case TOO_LONG:                       return "Not saved: ExtendRR.txt is full. Delete lines you do not need, on a computer";
    case ENOMEM:                         return "Not saved: too little memory is free";
    }
    return "Not saved: the stick does not answer";
}
static void says(int st, const char *t) { pthread_mutex_lock(&g_mx); L.st = st; snprintf(L.said, sizeof L.said, "%s", t); pthread_mutex_unlock(&g_mx); }

static unsigned asked(void) { pthread_mutex_lock(&g_mx); unsigned nr = L.nr; pthread_mutex_unlock(&g_mx); return nr; }

static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("saveline", "xrr-saveline");
    xrr_thread_io_low();
    for (;;) {
        char key[24], val[24], was[24], now_[24], stick[320] = ""; unsigned nr; long at; int r;
        pthread_mutex_lock(&g_mx);
        memcpy(key, L.key, sizeof key); memcpy(val, L.val, sizeof val); memcpy(was, L.was, sizeof was); nr = L.nr; at = L.at;
        pthread_mutex_unlock(&g_mx);
        const long now = xrr_now_ms(), usb = __atomic_load_n(&g_usb, __ATOMIC_ACQUIRE);
        if (now - at < SETTLE_MS || (usb && now - usb < USB_MS)) { usleep(50000); continue; }
        r = write_it(key, val, stick, sizeof stick);
        if (r == RECORDS) {                      /* the stick is left alone: only the player is asked, now and then */
            says(SL_WAITS, "Saved when the recording ends. Leave the stick in");
            for (long t = xrr_now_ms(); (rrp_stock_records() > 0 || xrr_now_ms() - t < REC_MS) && nr == asked(); ) usleep(200000);
            continue;
        }
        pthread_mutex_lock(&g_mx);
        const int newer = nr != L.nr;
        if (!r) snprintf(L.was, sizeof L.was, "%s", val);        /* from here on this is what a failure goes back to */
        if (!newer) { L.st = r ? SL_NOT : SL_SAVED; snprintf(L.said, sizeof L.said, "%s", r ? why(r) : "Saved. Counts from the next power-on"); L.alive = 0; }
        pthread_mutex_unlock(&g_mx);
        if (newer) continue;
        if (!r && xrr_cfg(key, now_, sizeof now_) && strcmp(now_, val)) xrr_cfg_set(key, val);      /* one that failed a moment before may have put it back */
        if (r) {
            xrr_log("SAVELINE %s = %s NOT saved%s%s: %s", key, val, stick[0] ? " on " : "", stick, r == TOO_LONG ? "the player reads no more of this file" : strerror(r));
            if (was[0]) xrr_cfg_set(key, was);
        }
        return NULL;
    }
}
int savelog_line(const char *key, const char *val, const char *was)
{
    pthread_t th; pthread_attr_t at; int rc = 0;
    pthread_mutex_lock(&g_mx);
    if (!L.alive || strcmp(L.key, key)) snprintf(L.was, sizeof L.was, "%s", was ? was : "");      /* in one go, the value before the first of them */
    snprintf(L.key, sizeof L.key, "%s", key); snprintf(L.val, sizeof L.val, "%s", val);
    L.nr++; L.at = xrr_now_ms(); L.st = SL_AT_WORK; snprintf(L.said, sizeof L.said, "Saving to ExtendRR.txt. Leave the stick in");
    if (!L.alive) {
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&at, 64 * 1024);
        L.alive = 1;
        if ((rc = pthread_create(&th, &at, worker, NULL))) { L.alive = 0; L.st = SL_NOT; snprintf(L.said, sizeof L.said, "Not saved: the player is too busy. Choose again"); }
        pthread_attr_destroy(&at);
    }
    pthread_mutex_unlock(&g_mx);
    if (rc) { xrr_log("SAVELINE no thread (%d)", rc); if (was && was[0]) xrr_cfg_set(key, was); }
    return rc ? -1 : 0;
}
/* It is the row of Test mode that shows this: what the arcade keeps here (TAPRR's timing, the colours of the cars) is no news for it */
static int arcades(const char *k) { return !strcmp(k, "tap_timing") || !strcmp(k, "race_colours"); }
int savelog_line_busy(void) { pthread_mutex_lock(&g_mx); int b = L.alive; pthread_mutex_unlock(&g_mx); return b; }
int savelog_line_said(char *out, size_t n) { pthread_mutex_lock(&g_mx); int st = arcades(L.key) ? SL_NOTHING : L.st; snprintf(out, n, "%s", st ? L.said : ""); pthread_mutex_unlock(&g_mx); return st; }
void savelog_line_usbstop(void) { __atomic_store_n(&g_usb, xrr_now_ms(), __ATOMIC_RELEASE); }
