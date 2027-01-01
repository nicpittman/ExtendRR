/* fc_stick.c -- ExtendRR: Full check, how fast the sticks answer (see fullcheck.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For each stick (<root>/usbN/<partition>) it reads at most 4 MB, or for 2 s, of a file that is there anyway: the library
 * rekordbox put there, or the loader of the mods. In steps of 64 KB, as the decks read, and past the player's file cache where the
 * system allows it (O_DIRECT), else it would measure the memory. It only ever opens for reading, writes nothing, and names no song.
 *
 * A thread of its own with the lowest place at the stick: while a deck loads it waits. A stick that does not answer keeps
 * that thread and nobody else: after WAIT_MS the answer says so, and the next check leaves this part out as long as it hangs.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "fullcheck.h"
#include <dirent.h>
#include <errno.h>

#define STEP     (64 * 1024)
#define MOST     (4 * 1024 * 1024)
#define LEAST    (256 * 1024)                    /* less than this says nothing */
#define TIME_MS  2000
#define WAIT_MS  15000
#define SLOW     30                              /* MB/s x 10: four WAV decks need 0.8, and a load should not take for ever */
#define STUCK_MS 700                             /* one step that long: the decks have a few seconds in store, but not for many of these */
#define STICKS   2
#ifndef O_DIRECT
#define O_DIRECT 0
#endif

static struct { int usb, mb10, worst_ms, kb; } g_found[STICKS];      /* the thread's, until g_st says DONE */
enum { REST, BUSY, DONE };
static volatile int g_st, g_stop, g_seen;                /* g_seen: a stick is there, whatever it could tell */
static long g_since;

static long clock_us(void)                        /* starts anew every 1000 s; as xrr_now_ms, by hand for glibc 2.13 */
{
    struct { int32_t sec, nsec; } t = { 0, 0 };
    syscall(263, 1 /* CLOCK_MONOTONIC */, &t);
    return (long)(t.sec % 1000) * 1000000 + t.nsec / 1000;
}
static int loading(void)
{
    uint32_t st, id; int kind;
    for (int d = 0; d < 2; d++) if (!rrp_deck_rec(d, &st, &kind, &id) && st == RRP_DECK_LOADING) return 1;
    return 0;
}
/* A file of this stick that is big enough; -1 = none. A link is not followed, and only a plain file is taken */
static int pick(const char *dir)
{
    static const char *const FILES[] = { "PIONEER/rekordbox/export.pdb", ".PIONEER/rekordbox/export.pdb", "autoexec.bin" };
    char path[560];
    struct rrp_fst st;
    for (int direct = O_DIRECT; ; direct = 0) {
        for (unsigned i = 0; i < sizeof FILES / sizeof *FILES; i++) {
            snprintf(path, sizeof path, "%.500s/%s", dir, FILES[i]);
            if (rrp_file_stat(path, &st) || st.size < LEAST) continue;
            int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC | direct);
            if (fd < 0) continue;
            if (!direct) posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
            return fd;
        }
        if (!direct) return -1;
    }
}
static void measure(int fd, uint8_t *b, int k)
{
    long spent = 0, worst = 0, all = 0;
    while (all < MOST && spent < TIME_MS * 1000l && !g_stop) {
        for (int i = 0; loading() && i < 200 && !g_stop; i++) usleep(50 * 1000);
        long t = clock_us();
        ssize_t n = read(fd, b, STEP);
        t = clock_us() - t;
        if (t < 0) t += 1000000000l;
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        all += n; spent += t; if (t > worst) worst = t;
        usleep(2000);                                    /* the player goes first */
    }
    g_found[k].kb = (int)(all / 1024); g_found[k].worst_ms = (int)(worst / 1000);
    g_found[k].mb10 = all < LEAST ? 0 : (int)(all * 10ll * 1000 / 1024 * 1000 / 1024 / (spent > 0 ? spent : 1));
}
static void sticks(void)
{
    const char *root = rrp_media_root();
    uint8_t *mem = malloc(STEP + 4096), *b = mem ? mem + (4096 - ((uintptr_t)mem & 4095)) % 4096 : NULL;
    DIR *m = mem ? opendir(root) : NULL;
    int k = 0;
    for (struct dirent *u; m && k < STICKS && !g_stop && (u = readdir(m));) {
        char usb[256], part[400];
        if (strncmp(u->d_name, "usb", 3) || u->d_name[3] < '1' || u->d_name[3] > '9') continue;
        snprintf(usb, sizeof usb, "%.127s/%.64s", root, u->d_name);
        DIR *d = opendir(usb);
        int fd = -1;
        for (struct dirent *p; d && fd < 0 && (p = readdir(d));) {
            if (p->d_name[0] == '.' || !strcmp(p->d_name, "mfi") || !strcmp(p->d_name, "mtp")) continue;      /* as media.c */
            g_seen = 1;
            snprintf(part, sizeof part, "%.250s/%.100s", usb, p->d_name);
            fd = pick(part);
        }
        if (d) closedir(d);
        if (fd < 0) continue;
        measure(fd, b, k);
        close(fd);
        g_found[k++].usb = u->d_name[3] - '0';
    }
    if (m) closedir(m);
    free(mem);
}
static void *stick_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("fullcheck stick", "xrr-fullcheck");
    xrr_thread_io_low();
    sticks();
    __atomic_store_n(&g_st, DONE, __ATOMIC_RELEASE);
    return NULL;
}

int fc_stick_start(void)
{
    pthread_t th; pthread_attr_t at;
    if (__atomic_load_n(&g_st, __ATOMIC_ACQUIRE) == BUSY) return -1;       /* one from an earlier check still hangs at its stick */
    memset(g_found, 0, sizeof g_found); g_stop = g_seen = 0; g_since = xrr_now_ms(); g_st = BUSY;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 64 * 1024);
    int rc = pthread_create(&th, &at, stick_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc) g_st = REST;
    return rc ? -1 : 0;
}
void fc_stick_stop(void) { g_stop = 1; }
int fc_stick_found(int k, int *usb, int *mb10, int *longest_ms, int *kb)
{
    if (k < 0 || k >= STICKS || __atomic_load_n(&g_st, __ATOMIC_ACQUIRE) != REST || !g_found[k].usb) return 0;
    *usb = g_found[k].usb; *mb10 = g_found[k].mb10; *longest_ms = g_found[k].worst_ms; *kb = g_found[k].kb;
    return 1;
}
int fc_stick_done(struct fc_answer *a)
{
    int st = __atomic_load_n(&g_st, __ATOMIC_ACQUIRE), bad = 0;
    char t[sizeof a->text] = "";
    if (st == BUSY && xrr_now_ms() - g_since < WAIT_MS) return 0;
    if (st == BUSY) { g_stop = 1; fc_grade(a, FC_LOOK, "a stick does not answer"); return 1; }
    if (st == REST) { fc_grade(a, FC_OPEN, "could not start"); return 1; }
    g_st = REST;
    for (int k = 0; k < STICKS && g_found[k].usb; k++) {
        size_t at = strlen(t);
        int slow = g_found[k].mb10 < SLOW || g_found[k].worst_ms > STUCK_MS;
        if (!g_found[k].mb10) continue;
        bad |= slow;
        snprintf(t + at, sizeof t - at, "%sUSB %d %s%d.%d MB/s", at ? ", " : "", g_found[k].usb, slow ? "is slow: " : "", g_found[k].mb10 / 10, g_found[k].mb10 % 10);
        xrr_log("FULLCHECK_STICK usb%d %d.%d MB/s, slowest 64 KB %d ms, %d KB read", g_found[k].usb, g_found[k].mb10 / 10, g_found[k].mb10 % 10, g_found[k].worst_ms, g_found[k].kb);
    }
    if (t[0]) fc_grade(a, bad ? FC_LOOK : FC_GOOD, "%s", t);
    else fc_grade(a, FC_OPEN, "%s", g_seen ? "nothing on the stick to read" : "no stick");
    return 1;
}
