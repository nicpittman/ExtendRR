/* movie_ring.c -- ExtendRR: the next seconds of a film, read ahead. See movie_ring.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "movie_ring.h"

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define TRIES 3                            /* reads in a row that failed: the stick is gone */

struct ring_place *ring_take(struct movie_ring *r, uint32_t piece)
{
    for (int i = 0; i < r->places; i++) {
        struct ring_place *s = &r->place[i];
        if (GET(s->piece) != (int)piece) continue;
        __atomic_fetch_add(&s->users, 1, __ATOMIC_SEQ_CST);
        if (GET(s->piece) == (int)piece) return s;
        ring_give(s);
    }
    return NULL;
}
struct ring_place *ring_take_first(struct movie_ring *r, uint32_t piece)
{
    for (int i = 0; i < r->places; i++) {
        struct ring_place *s = &r->place[i];
        if (GET(s->begun) != (int)piece) continue;
        __atomic_fetch_add(&s->users, 1, __ATOMIC_SEQ_CST);
        if (GET(s->begun) == (int)piece) return s;
        ring_give(s);
    }
    return NULL;
}
void ring_give(struct ring_place *s) { __atomic_fetch_sub(&s->users, 1, __ATOMIC_SEQ_CST); }
int ring_has(struct movie_ring *r, uint32_t piece)
{
    for (int i = 0; i < r->places; i++) if (GET(r->place[i].piece) == (int)piece) return 1;
    return 0;
}

/* pread64 and the numbers of lseek64: a film may have more than 2 GB */
static int all(int fd, uint8_t *p, uint32_t n, uint32_t from)
{
    for (uint32_t done = 0; done < n;) {
        ssize_t k = pread64(fd, p + done, n - done, (off64_t)from + done);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return -1;
        done += (uint32_t)k;
    }
    return 0;
}
static void uncache(int fd, uint32_t from, uint32_t n)        /* posix_fadvise(DONTNEED), by its number as in decks/xd_file.c */
{
#ifdef __arm__
    syscall(270, fd, 4, from, 0, n, 0);
#else
    (void)fd; (void)from; (void)n;
#endif
}

static const char *look_in(struct movie_ring *r, int left_mb, int keep_mb)
{
    uint8_t head[MOVIE_HEAD]; const char *bad;
    off64_t size = lseek64(r->fd, 0, SEEK_END);
    if (size < MOVIE_HEAD || all(r->fd, head, sizeof head, 0)) return "it cannot be read";
    if ((bad = memcmp(head, "RRCLIP", 6) ? movie_head(&r->f, head, (uint64_t)size) : movie_clip(&r->f, head, (uint64_t)size))) return bad;
    uint32_t room = (r->f.most + 4095) & ~4095u, n = movie_list_bytes(&r->f);
    r->places = (int)(RING_BYTES / room);
    r->places = r->f.clip ? 1 : r->places < RING_LEAST ? RING_LEAST : r->places > RING_PLACES ? RING_PLACES : r->places;
    r->bytes = (size_t)room * (size_t)r->places;
    if (left_mb >= 0 && left_mb < keep_mb + (int)(r->bytes >> 20) + 2) return "the player needs its memory itself";
    if (!r->f.clip) {
        if (!(r->list = malloc(n))) return "no memory for its list";
        if (all(r->fd, r->list, n, r->f.list)) return "it cannot be read";
        if ((bad = movie_list(&r->f, head, r->list))) return bad;
    }
    void *m = mmap(NULL, r->bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);      /* back at the system at once with ring_close */
    if (m == MAP_FAILED) return "no memory for its pieces";
    r->mem = m;
    for (int i = 0; i < r->places; i++) r->place[i].p = r->mem + (size_t)i * room;
    return NULL;
}
const char *ring_open(struct movie_ring *r, const char *path, int left_mb, int keep_mb)
{
    memset(r, 0, sizeof *r); r->fills = -1;
    for (int i = 0; i < RING_PLACES; i++) r->place[i].piece = r->place[i].begun = -1;
    r->fd = open64(path, O_RDONLY | O_CLOEXEC);
    const char *bad = r->fd < 0 ? "it is not there any more" : look_in(r, left_mb, keep_mb);
    if (bad) ring_close(r);
    return bad;
}
void ring_close(struct movie_ring *r)
{
    if (r->fd >= 0) close(r->fd);
    if (r->mem) munmap(r->mem, r->bytes);
    free(r->list);
    r->fd = -1; r->mem = r->list = NULL; r->places = 0;
}

/* The pieces that are wanted, the first one first: from `now` on; with a hand on the film now, one back, one on, two back, two on, and then on.
 * -1 = there is none. There are as many of them as places */
static int behind(const struct movie_ring *r, int hand) { return !hand ? 0 : r->places > 4 ? 2 : 1; }
static int64_t wanted(const struct movie_ring *r, uint32_t now, int hand, int k)
{
    int back = behind(r, hand); int64_t i = (int64_t)now + (k > 2 * back ? k - back : k & 1 ? -(k + 1) / 2 : k / 2);
    return i < 0 || i >= r->f.pieces ? -1 : i;
}
static int inside(const struct movie_ring *r, int piece, uint32_t now, int hand) { int64_t low = (int64_t)now - behind(r, hand); return piece >= 0 && piece >= low && piece < low + r->places; }
static int begin(struct movie_ring *r, uint32_t now, int hand)      /* 1 = there is a place that is being filled */
{
    for (int k = 0; k < r->places; k++) {
        int64_t i = wanted(r, now, hand, k);
        if (i < 0 || ring_has(r, (uint32_t)i)) continue;
        for (int j = 0; j < r->places; j++) {
            struct ring_place *s = &r->place[j];
            if (inside(r, s->piece, now, hand)) continue;
            SET(s->piece, -1); SET(s->begun, -1);
            if (GET(s->users)) continue;                      /* in a moment: they hold it for one block, or one picture */
            r->fills = j; r->piece = (uint32_t)i; r->got = 0; r->since = xrr_now_ms();
            return 1;
        }
        return 0;
    }
    return 0;
}
int ring_step(struct movie_ring *r, uint32_t now, int hand)
{
    if (r->fills >= 0 && (!inside(r, (int)r->piece, now, hand) || (r->piece != now && !ring_has(r, now)))) r->fills = -1;      /* a jump: that one is not wanted any more, or not first */
    if (r->fills < 0 && !begin(r, now, hand)) return RING_REST;
    struct ring_place *s = &r->place[r->fills];
    uint32_t from = movie_piece_from(&r->f, r->piece), n = movie_piece_from(&r->f, r->piece + 1) - from, k = n - r->got < RING_READ ? n - r->got : RING_READ;
    long t0 = xrr_now_ms();
    int bad = all(r->fd, s->p + r->got, k, from + r->got);
    r->read_ms += (uint32_t)(xrr_now_ms() - t0);
    if (bad) return ++r->tries < TRIES ? RING_REST : RING_GONE;
    r->tries = 0;
    uncache(r->fd, from + r->got, k);
    __atomic_fetch_add(&r->sum, k, __ATOMIC_SEQ_CST);
    r->got += k;
    if (s->begun != (int)r->piece && movie_piece_first(&r->f, r->piece, s->p, r->got, &s->one)) {
        SET(s->begun, (int)r->piece);
        if (hand) { uint32_t took = (uint32_t)(xrr_now_ms() - r->since); r->firsts++; r->first_ms += took; if (took > r->first_most) r->first_most = took; }
    }
    if (r->got < n) return RING_READS;
    const char *why = movie_piece(&r->f, r->piece, s->p, n, &s->f);
    uint32_t ms = (uint32_t)(xrr_now_ms() - r->since);
    if (ms > r->worst_ms) r->worst_ms = ms;
    r->pieces++;
    if ((s->bad = why != NULL) && !r->broken++) xrr_log("MOVIE piece %u is broken: %s", (unsigned)r->piece, why);
    SET(s->piece, (int)r->piece);
    r->fills = -1;
    return RING_READS;
}
