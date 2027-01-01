/* savelog.c -- ExtendRR: the log so far, as a new file on the stick with the mods.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The loader copies the log to the stick only when that is put in again. This writes it now, once per press, and after a
 * test (savenow.c): ExtendRR_LOG/saved_log-N.txt on the stick that has ExtendRR.txt in its root (both sticks are
 * looked at, the first one that has it is taken).
 *
 * A thread of its own, so nothing waits for the stick. It only ever makes a new file (O_EXCL), follows no link, and
 * takes a half-written one away again. The file is open for as short as can be: USB STOP waits for it. Every
 * folder is held while it is used, so a stick pulled out and another one put in cannot get half of it each.
 */
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/stick.h"
#include "../../ask/savelog.h"
#include "../../ask/rows.h"
#pragma weak fp_sheet
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>

#define N_FILES 99
enum { REST, BUSY, DONE, NO_STICK, FAILED };
static volatile int g_st, g_err;
static const char *const TEXT[] = { "SAVE", "SAVING", "SAVED", "NO STICK", "FAILED" };

const char *savelog_text(void) { return TEXT[__atomic_load_n(&g_st, __ATOMIC_ACQUIRE)]; }
int savelog_error(void) { return g_err; }
void savelog_rest(void) { if (g_st != BUSY) g_st = REST; }

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
/* The stick's root folder, and its name for the log; -1 = no stick has ExtendRR.txt or the older RRMODS.txt. One with ExtendRR.txt goes first */
static int find_stick(char *name, size_t n)
{
    const char *root = rrp_media_root();
    int at = -1, best = 0;
    DIR *m = opendir(root);
    for (struct dirent *u; m && best < XRR_STICK_NEW && (u = readdir(m));) {
        char usb[256], one[320];
        if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(usb, sizeof usb, "%.127s/%.64s", root, u->d_name);
        DIR *d = opendir(usb);
        for (struct dirent *p; d && best < XRR_STICK_NEW && (p = readdir(d));) {
            if (p->d_name[0] == '.' || !strcmp(p->d_name, "mfi") || !strcmp(p->d_name, "mtp")) continue;      /* as media.c */
            snprintf(one, sizeof one, "%.200s/%.100s", usb, p->d_name);
            int dir = open(one, DIR_FLAGS), is = xrr_stick_is(dir);
            if (is > best) { if (at >= 0) close(at); at = dir; best = is; snprintf(name, n, "%s", one); } else if (dir >= 0) close(dir);
        }
        if (d) closedir(d);
    }
    if (m) closedir(m);
    return at;
}
int savelog_stick(char *where, size_t n) { return find_stick(where, n); }
long savelog_read(const char *file, void *to, size_t most, char *where, size_t n)
{
    size_t all = 0;
    int root = find_stick(where, n), fd;
    if (root < 0) return -1;
    if (!strcmp(file, "ExtendRR.txt") && xrr_stick_is(root) > 0) file = xrr_stick_file(xrr_stick_is(root));      /* a stick from before the new name */
    fd = openat(root, file, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    close(root);
    if (fd < 0) return -2;
    while (all < most) {
        ssize_t k = read(fd, (char *)to + all, most - all);
        if (k > 0) all += (size_t)k; else if (!k || errno != EINTR) { if (k) most = 0; break; }
    }
    close(fd);
    return most ? (long)all : -3;
}

static int copy(int from, int to, unsigned *kb)     /* 0 = all of it is on the stick */
{
    char b[4096];
    ssize_t n;
    unsigned long all = 0;
    char *top = fp_sheet ? malloc(6000) : NULL;                                  /* what this player is, before the first line */
    if (top) { const int k = fp_sheet(top, 6000); for (int at = 0; at < k;) { const ssize_t w = write(to, top + at, (size_t)(k - at)); if (w > 0) at += (int)w; else if (!w || errno != EINTR) { free(top); return -1; } } free(top); }
    while (all < 9 * 1024 * 1024 && ((n = read(from, b, sizeof b)) > 0 || (n < 0 && errno == EINTR))) {      /* the core ends the log at 8 MB */
        for (ssize_t at = 0; at < n;) {
            ssize_t k = write(to, b + at, (size_t)(n - at));
            if (k > 0) at += k; else if (k == 0 || errno != EINTR) return -1;
        }
        if (n > 0) all += (unsigned long)n;
        if (n > 0 && !(all & 0xffff)) { if (fdatasync(to)) return -1; usleep(20000); }      /* every 64 KB: a song may play from this stick, it gets time for it */
    }
    *kb = (unsigned)(all / 1024);
    return n < 0 || !all || fsync(to) ? -1 : 0;
}

static int save(void)
{
    char stick[320], name[32];
    unsigned kb = 0;
    int root = find_stick(stick, sizeof stick), dir = -1, from = -1, to = -1, bad = 1, e, tele = 0;
    g_err = 0;
    if (root < 0) { xrr_log("SAVELOG no stick with ExtendRR.txt under %s", rrp_media_root()); return NO_STICK; }
    xrr_log("SAVELOG to %s/ExtendRR_LOG", stick);      /* before the copy, so the file says so too */
    if ((mkdirat(root, "ExtendRR_LOG", 0755) == 0 || errno == EEXIST) && (dir = openat(root, "ExtendRR_LOG", DIR_FLAGS)) >= 0
        && ((tele = xrr_tele_save(dir)) >= 0 || (g_err = errno, 1)) && (from = open(XRR_LOG, O_RDONLY | O_CLOEXEC)) >= 0) {
        for (int i = 1; i <= N_FILES && to < 0; i++) {
            snprintf(name, sizeof name, "saved_log-%d.txt", i);
            to = openat(dir, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
            if (to < 0 && errno != EEXIST) break;
        }
    }
    e = errno;
    if (to >= 0) {
        bad = copy(from, to, &kb); e = errno;
        if (close(to) && !bad) { bad = 1; e = errno; }
        if (bad) unlinkat(dir, name, 0);             /* ours, and only half of it */
        else fsync(dir);
    }
    if (from >= 0) close(from);
    if (dir >= 0) close(dir);
    close(root);
    if (bad) g_err = e;
    if (bad) xrr_log("SAVELOG failed: %s", strerror(e)); else xrr_log("SAVELOG wrote %s/ExtendRR_LOG/%s, %u KB", stick, name, kb);
    return bad || tele < 0 ? FAILED : DONE;
}

static void *saver(void *arg)
{
    (void)arg;
    xrr_thread_tag("savelog", "xrr-savelog");
    xrr_thread_io_low();
    __atomic_store_n(&g_st, save(), __ATOMIC_RELEASE);
    return NULL;
}
static int begin_saving(void *(*fn)(void *), volatile int *st)
{
    pthread_t th; pthread_attr_t at;
    if (__atomic_exchange_n(st, BUSY, __ATOMIC_ACQ_REL) == BUSY) return -1;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 64 * 1024);
    int rc = pthread_create(&th, &at, fn, NULL);
    pthread_attr_destroy(&at);
    if (rc) { *st = FAILED; xrr_log("SAVELOG no thread (%d)", rc); }
    return rc ? -1 : 0;
}
int savelog_start(void) { return begin_saving(saver, &g_st); }

/* A text of somebody else's (Full check's result), the same way: a new file each time, or none */
static struct { const char *name; char *text; char file[40]; volatile int st; } g_put;
static int save_text(void)
{
    char stick[320];
    int root = find_stick(stick, sizeof stick), dir = -1, to = -1, bad = 1, e;
    if (root < 0) return NO_STICK;
    if ((mkdirat(root, "ExtendRR_LOG", 0755) == 0 || errno == EEXIST) && (dir = openat(root, "ExtendRR_LOG", DIR_FLAGS)) >= 0)
        for (int i = 1; i <= N_FILES && to < 0; i++) {
            snprintf(g_put.file, sizeof g_put.file, "%.24s-%d.txt", g_put.name, i);
            to = openat(dir, g_put.file, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
            if (to < 0 && errno != EEXIST) break;
        }
    e = errno;
    if (to >= 0) {
        size_t all = strlen(g_put.text), at = 0;
        while (at < all) { ssize_t k = write(to, g_put.text + at, all - at); if (k > 0) at += (size_t)k; else if (!k || errno != EINTR) break; }
        bad = at < all || fsync(to); e = errno;
        if (close(to) && !bad) { bad = 1; e = errno; }
        if (bad) unlinkat(dir, g_put.file, 0); else fsync(dir);
    }
    if (dir >= 0) close(dir);
    close(root);
    if (bad) xrr_log("SAVELOG failed: %s", strerror(e)); else xrr_log("SAVELOG wrote %s/ExtendRR_LOG/%s", stick, g_put.file);
    return bad ? FAILED : DONE;
}
static void *text_saver(void *arg)
{
    (void)arg;
    xrr_thread_tag("savelog", "xrr-savelog");
    int st = save_text();
    free(g_put.text); g_put.text = NULL;
    __atomic_store_n(&g_put.st, st, __ATOMIC_RELEASE);
    return NULL;
}
int savelog_put(const char *name, const char *text)
{
    if (__atomic_load_n(&g_put.st, __ATOMIC_ACQUIRE) == BUSY) return -1;
    free(g_put.text);                            /* a thread that could not start left it */
    g_put.name = name;
    if (!(g_put.text = strdup(text))) return -1;
    return begin_saving(text_saver, &g_put.st);
}
const char *savelog_put_said(int *state)
{
    static const int SAID[] = { 0, 0, 1, -1, -2 };
    int st = __atomic_load_n(&g_put.st, __ATOMIC_ACQUIRE);
    *state = SAID[st];
    return st == DONE ? g_put.file : "";
}
