/* cover.c -- ExtendRR: covers for INFO. See cover.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One thread, started when the first cover is asked for. It takes only idle time, like the library's reader
 * (xrr_thread_background), and reads the stick only for a song that has been asked for since REST ms: while the
 * knob turns, nothing is read. When somebody asks for another song, it stops halfway.
 *
 * The last KEEP covers stay in memory. One that cannot be shown (damaged, another size, not baseline) is kept as
 * such while it is asked for, so it is read once each time the cursor comes to it.
 *
 * That thread may be put aside for long while it holds g_mx. So nobody else ever waits for g_mx: they try, and
 * come back at their next tick.
 *
 * USB STOP waits for a file that is open on the stick. So the file is read in one go and closed; the work after that
 * needs no stick. The reading too gets only idle time: the sound comes first (xrr_cpu.c, d33).
 *
 * The file comes from outside: at most MAX_FILE bytes of it are read, and the decoder (third_party/tjpgd) works in
 * g_pool only.
 */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../../third_party/tjpgd/tjpgd.h"
#include "browse_more.h"
#include "cover.h"
#include "preview.h"

#define REST     200
#define KEEP     8
#define MAX_FILE (256 * 1024)
#define PIXELS   (COVER_PX * COVER_PX)
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif

#ifndef BRW_LIB_MORE
__attribute__((weak)) int xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap) { (void)dir; (void)cover; (void)out; (void)cap; return -1; }
#endif

/* ------------------------------ a file to pixels --------------------------- */
static uint32_t g_pool[6 * 1024 / 4];            /* a usual one takes 4 KB */
static uint8_t g_buf[MAX_FILE];                  /* only as much of it is ever touched as a file is long */
static struct { size_t at, n; uint16_t *px; int (*go_on)(void); } g_file;

static int fetch(const char *file, int (*go_on)(void))
{
    size_t n = 0;
    int fd = open(file, O_RDONLY | O_NONBLOCK);  /* a pipe with that name must not hold us */
    while (fd >= 0 && n < MAX_FILE && (!go_on || go_on())) {
        ssize_t r = read(fd, g_buf + n, MAX_FILE - n < 65536 ? MAX_FILE - n : 65536);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        n += (size_t)r;
    }
    if (fd >= 0) close(fd);
    g_file.at = 0; g_file.n = n;
    return fd < 0 ? -1 : 0;
}

static size_t on_read(JDEC *jd, uint8_t *to, size_t n)
{
    (void)jd;
    if (g_file.go_on && !g_file.go_on()) return 0;
    if (n > g_file.n - g_file.at) n = g_file.n - g_file.at;
    if (to) memcpy(to, g_buf + g_file.at, n);
    g_file.at += n;
    return n;
}
static int on_pixels(JDEC *jd, void *px, JRECT *r)
{
    const uint16_t *from = px; int w = r->right - r->left + 1;
    (void)jd;
    if (r->right >= COVER_PX || r->bottom >= COVER_PX || w <= 0) return 0;
    for (int y = r->top; y <= r->bottom; y++, from += w) memcpy(g_file.px + y * COVER_PX + r->left, from, (size_t)w * 2);
    return 1;
}
int cover_read(const char *file, uint16_t *px, int (*go_on)(void))
{
    JDEC jd; int rc;
    if (fetch(file, go_on)) return -1;
    g_file.px = px; g_file.go_on = go_on;
    memset(g_pool, 0, sizeof g_pool);
    rc = jd_prepare(&jd, on_read, g_pool, sizeof g_pool, NULL);
    if (rc == JDR_OK) rc = jd.width == COVER_PX && jd.height == COVER_PX ? jd_decomp(&jd, on_pixels, 0) : 100;
    return rc;
}

/* -------------------------------- who wants what --------------------------- */
struct ask { unsigned nr; long at; char dir[512], path[256]; };
static struct ask g_ask[COVER_ASKERS];           /* each is its asker's own */
static unsigned g_want[COVER_ASKERS];            /* atomic; 0 = nothing */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;      /* the rest */
static struct ask g_post[COVER_ASKERS];          /* what the thread was told */
static struct { unsigned nr, used; int bad; uint16_t px[PIXELS]; } g_keep[KEEP];
static unsigned g_clock;

static int wanted(unsigned nr)
{
    for (int k = 0; k < COVER_ASKERS; k++) if (__atomic_load_n(&g_want[k], __ATOMIC_ACQUIRE) == nr) return 1;
    return 0;
}
static int kept(unsigned nr) { for (int k = 0; k < KEEP; k++) if (g_keep[k].nr == nr) return k; return -1; }

static unsigned g_now;                           /* the one being read */
static int still(void) { return wanted(g_now); }
static int look(void)                            /* 1 = somebody waits for one */
{
    static uint16_t px[PIXELS]; static struct ask a;
    int busy = 0;
    pthread_mutex_lock(&g_mx);
    for (int k = 0; k < KEEP; k++) if (g_keep[k].bad && !wanted(g_keep[k].nr)) g_keep[k].nr = g_keep[k].used = 0, g_keep[k].bad = 0;
    pthread_mutex_unlock(&g_mx);
    for (int who = 0; who < COVER_ASKERS; who++) {
        unsigned nr = __atomic_load_n(&g_want[who], __ATOMIC_ACQUIRE); char file[1024]; int k, to = -1;
        if (!nr) continue;
        pthread_mutex_lock(&g_mx);
        k = kept(nr); a = g_post[who];
        pthread_mutex_unlock(&g_mx);
        if (k >= 0) continue;
        busy = 1;
        if (a.nr != nr || xrr_now_ms() - a.at < REST || xrr_browse_loads()) continue;      /* a deck loads: the stick is the player's */
        g_now = nr;
        int rc = xrr_browse_cover(a.dir, a.path, file, sizeof file);
        if (!rc && still()) rc = cover_read(file, px, still);
        if (!still()) continue;
        pthread_mutex_lock(&g_mx);
        for (k = 0; k < KEEP; k++) {             /* the one not asked for the longest; there are more than askers */
            if (g_keep[k].nr && wanted(g_keep[k].nr)) continue;
            if (to < 0 || g_keep[k].used < g_keep[to].used) to = k;
        }
        if (to >= 0) {
            g_keep[to].nr = nr; g_keep[to].bad = rc != 0; g_keep[to].used = ++g_clock;
            if (!rc) memcpy(g_keep[to].px, px, sizeof px);
        }
        pthread_mutex_unlock(&g_mx);
    }
    return busy;
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("cvr", "xrr-cover");          /* CPU log */
    xrr_thread_io_low();
    xrr_thread_background("COVER");
    for (;;) {
        int busy = look() | preview_look();
        usleep(busy ? 50 * 1000 : 200 * 1000);
    }
    return NULL;
}
void cover_thread(void)
{
    static int done; pthread_t th; pthread_attr_t at;
    if (__atomic_exchange_n(&done, 1, __ATOMIC_ACQ_REL)) return;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, worker, NULL) != 0) xrr_log("COVER worker failed: no covers");
    pthread_attr_destroy(&at);
}

static uint32_t mixed(uint32_t h, const char *t) { for (; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u; return (h ^ 0xff) * 16777619u; }
unsigned cover_ask(int who, const char *dir, const char *path, const char *song)
{
    struct ask *a = &g_ask[who];
    unsigned nr = mixed(mixed(mixed(2166136261u, dir), path), song);
    if (!path[0] || strlen(dir) >= sizeof a->dir || strlen(path) >= sizeof a->path) { cover_drop(who); return 0; }
    if (!nr) nr = 1;
    if (a->nr != nr || !__atomic_load_n(&g_want[who], __ATOMIC_RELAXED)) a->at = xrr_now_ms();
    a->nr = nr; strcpy(a->dir, dir); strcpy(a->path, path);
    __atomic_store_n(&g_want[who], nr, __ATOMIC_RELEASE);
    cover_thread();
    return nr;
}
void cover_drop(int who) { __atomic_store_n(&g_want[who], 0, __ATOMIC_RELEASE); }
int cover_get(int who, unsigned nr, uint16_t *px)
{
    if (!nr || g_ask[who].nr != nr || pthread_mutex_trylock(&g_mx)) return 0;
    if (g_post[who].nr != nr || g_post[who].at != g_ask[who].at) g_post[who] = g_ask[who];
    int k = kept(nr), ok = k >= 0 && !g_keep[k].bad;
    if (ok) { memcpy(px, g_keep[k].px, sizeof g_keep[k].px); g_keep[k].used = ++g_clock; }
    pthread_mutex_unlock(&g_mx);
    return ok;
}
