/* preview.c -- ExtendRR: the small waveform of one song for INFO. See preview.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Works like cover.c and in its thread: idle time only, nothing is read while the knob turns (REST) or while a deck
 * loads, nobody but that thread ever waits for g_mx, and what could not be read is asked for once each time the
 * cursor comes to it.
 *
 * rekordbox writes the waveform into the song's analysis file: a row of parts, each with its name, the length of its
 * head and its own length. Only the heads are read, up to the part PWAV: some 1 KB of a file of 10 to 60 KB. The file
 * comes from outside, so every length is checked, and it is closed before anything else is done: USB STOP waits for a
 * file that is open.
 */
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "browse_more.h"
#include "cover.h"
#include "preview.h"

#define REST     200
#define KEEP     16
#define PARTS    32                              /* a file has about ten */
#define MOST     (8u << 20)
#define HEAD     20                              /* bytes of a part's head that say all we ask */
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif

static uint32_t be(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
/* The head of the part called name (20 bytes) to h, and where it begins; 0 = the file has none */
static uint32_t part(int fd, const char *name, uint8_t *h)
{
    if (pread(fd, h, 12, 0) == 12 && !memcmp(h, "PMAI", 4)) {
        uint32_t at = be(h + 4);
        for (int k = 0; k < PARTS && at >= 12 && at < MOST && pread(fd, h, HEAD, (off_t)at) == HEAD; k++) {
            const uint32_t head = be(h + 4), len = be(h + 8);
            if (head < 12 || len < head || len > MOST) break;
            if (!memcmp(h, name, 4)) return at;
            at += len;
        }
    }
    return 0;
}
int preview_read(const char *file, uint8_t *to)
{
    uint8_t h[HEAD] = { 0 }; int rc = -1;
    const int fd = open(file, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    const uint32_t at = part(fd, "PWAV", h), head = be(h + 4);
    if (at && head >= HEAD && be(h + 12) == PREVIEW_W && be(h + 8) - head >= PREVIEW_W && pread(fd, to, PREVIEW_W, (off_t)(at + head)) == PREVIEW_W) rc = 0;
    close(fd);
    return rc;
}
/* PWV4: 1,200 columns of 6 bytes, the last three are red, green and blue as heights. Three of them are one of ours */
int preview_read_rgb(const char *file, uint8_t (*to)[3])
{
    static uint8_t all[PREVIEW_W * 3 * 6];        /* one thread reads */
    uint8_t h[HEAD] = { 0 }; char ext[1024]; int rc = -1; const size_t n = strlen(file);
    if (n < 4 || n >= sizeof ext || strcasecmp(file + n - 4, ".DAT")) return -1;
    memcpy(ext, file, n + 1); memcpy(ext + n - 3, "EXT", 3);
    const int fd = open(ext, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    const uint32_t at = part(fd, "PWV4", h), head = be(h + 4);
    if (at && head >= HEAD && be(h + 12) == 6 && be(h + 16) == PREVIEW_W * 3 && be(h + 8) - head >= sizeof all && pread(fd, all, sizeof all, (off_t)(at + head)) == (ssize_t)sizeof all) rc = 0;
    close(fd);
    for (int c = 0; !rc && c < PREVIEW_W; c++) {
        unsigned sum[3] = { 0, 0, 0 }, top = 0;
        for (int k = 0; k < 9; k++) sum[k % 3] += all[(c * 3 + k / 3) * 6 + 3 + k % 3];
        for (int k = 0; k < 3; k++) if (sum[k] > top) top = sum[k];
        for (int k = 0; k < 3; k++) to[c][k] = top ? (uint8_t)(sum[k] * 255 / top) : 255;
    }
    return rc;
}

/* ------------------------------- what is wanted --------------------------- */
struct ask { unsigned nr; long at; char dir[512], path[256]; };
static struct ask g_ask[PREVIEW_ASKERS];                         /* the asker's own */
static unsigned g_want[PREVIEW_ASKERS];                          /* atomic; 0 = nothing */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;      /* the rest */
static struct ask g_post[PREVIEW_ASKERS];                        /* what the thread was told */
static struct { unsigned nr, used; int bad, rgb; uint8_t col[PREVIEW_W], tint[PREVIEW_W][3]; } g_keep[KEEP];
static unsigned g_clock;

static int kept(unsigned nr) { for (int k = 0; k < KEEP; k++) if (g_keep[k].nr == nr) return k; return -1; }
static unsigned want(int who) { return __atomic_load_n(&g_want[who], __ATOMIC_ACQUIRE); }
static int wanted(unsigned nr) { for (int w = 0; w < PREVIEW_ASKERS; w++) if (want(w) == nr) return 1; return 0; }

static int look(int who)
{
    static struct ask a; static uint8_t col[PREVIEW_W], tint[PREVIEW_W][3];
    const unsigned nr = want(who); char file[1024]; int to = 0;
    if (!nr) return 0;
    pthread_mutex_lock(&g_mx);
    for (int i = 0; i < KEEP; i++) if (g_keep[i].bad && !wanted(g_keep[i].nr)) { g_keep[i].nr = g_keep[i].used = 0; g_keep[i].bad = 0; }      /* tried again when the cursor comes back to it */
    const int k = kept(nr); a = g_post[who];
    pthread_mutex_unlock(&g_mx);
    if (k >= 0) return 0;
    if (a.nr != nr || xrr_now_ms() - a.at < REST || xrr_browse_loads()) return 1;
    int rc = xrr_browse_preview(a.dir, a.path, file, sizeof file);
    if (!rc) rc = preview_read(file, col);
    const int rgb = !rc && !preview_read_rgb(file, tint);
    pthread_mutex_lock(&g_mx);
    for (int i = 1; i < KEEP; i++) if (g_keep[i].used < g_keep[to].used) to = i;
    g_keep[to].nr = nr; g_keep[to].bad = rc != 0; g_keep[to].used = ++g_clock;
    if (!rc) memcpy(g_keep[to].col, col, sizeof col);
    if ((g_keep[to].rgb = rgb)) memcpy(g_keep[to].tint, tint, sizeof tint);
    pthread_mutex_unlock(&g_mx);
    return 0;
}
int preview_look(void) { int r = 0; for (int w = 0; w < PREVIEW_ASKERS; w++) r |= look(w); return r; }

static uint32_t mixed(uint32_t h, const char *t) { for (; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u; return (h ^ 0xff) * 16777619u; }
unsigned preview_ask(int who, const char *dir, const char *path)
{
    struct ask *q = &g_ask[who];
    unsigned nr = mixed(mixed(2166136261u, dir), path);
    if (!path[0] || strlen(dir) >= sizeof q->dir || strlen(path) >= sizeof q->path) { preview_drop(who); return 0; }
    if (!nr) nr = 1;
    if (q->nr != nr || !want(who)) q->at = xrr_now_ms();
    q->nr = nr; strcpy(q->dir, dir); strcpy(q->path, path);
    __atomic_store_n(&g_want[who], nr, __ATOMIC_RELEASE);
    cover_thread();
    return nr;
}
void preview_drop(int who) { __atomic_store_n(&g_want[who], 0, __ATOMIC_RELEASE); }
int preview_get(int who, unsigned nr, uint8_t *to)
{
    const struct ask *q = &g_ask[who];
    if (!nr || q->nr != nr || pthread_mutex_trylock(&g_mx)) return 0;
    if (g_post[who].nr != nr || g_post[who].at != q->at) g_post[who] = *q;
    const int k = kept(nr), ok = k >= 0 && !g_keep[k].bad;
    if (ok) { memcpy(to, g_keep[k].col, PREVIEW_W); g_keep[k].used = ++g_clock; }
    pthread_mutex_unlock(&g_mx);
    return ok;
}
int preview_rgb(int who, unsigned nr, uint8_t (*to)[3])
{
    if (!nr || g_ask[who].nr != nr || pthread_mutex_trylock(&g_mx)) return 0;
    const int k = kept(nr), ok = k >= 0 && !g_keep[k].bad && g_keep[k].rgb;
    if (ok) memcpy(to, g_keep[k].tint, sizeof g_keep[k].tint);
    pthread_mutex_unlock(&g_mx);
    return ok;
}
