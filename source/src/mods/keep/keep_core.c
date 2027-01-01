/* keep_core.c -- ExtendRR: a deck's song in memory, the copy and who may touch it when. See keep_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "keep_core.h"
#include "keep.h"
#ifndef KP_REOPEN                                /* a test puts a stick of its own here */
#define KP_DUP(f)           dup(fileno((FILE *)(f)))              /* not fcntl: a new C library gives that a name the player's has not */
#define KP_REOPEN(fd)       reopen(fd)
#define KP_OPEN(path)       open(path, O_RDONLY | O_CLOEXEC)
#define KP_THERE(path)      (access(path, F_OK) == 0)
#define KP_READ(fd, p, n)   read(fd, p, n)
#define KP_CLOSE(fd)        close(fd)
#define KP_FCLOSE(f)        fclose(f)
#define KP_LIBC
#define KP_SEEK(fd, to)     lseek(fd, (off_t)(to), SEEK_SET)
#define KP_END(fd)          lseek(fd, 0, SEEK_END)
/* What was read would stay in the system's file cache a second time: posix_fadvise(DONTNEED), the kernel call, the same on every libc */
#define KP_UNCACHE(fd, from, n) syscall(270, fd, 4, from, 0, n, 0)
#define KP_DROP(p)          madvise(p, KP_PIECE, MADV_DONTNEED)      /* the memory is the system's again, the addresses stay ours */
#endif
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define ADD(x, n) __atomic_store_n(&(x), __atomic_load_n(&(x), __ATOMIC_RELAXED) + (n), __ATOMIC_RELAXED)      /* one writer */
#define POS(s)    (*(volatile int64_t *)(uintptr_t)((s) + LIS_POS))
#define LEN(s)    (*(volatile int64_t *)(uintptr_t)((s) + LIS_LEN))
#define SPAN(lo, hi) ((uint32_t)(lo) << 16 | (uint32_t)(hi))
#define LO(w)       ((w) >> 16)
#define HI(w)       ((w) & 0xffffu)
#define NONE        0xffffffffu
#ifndef FIRST
#define FIRST     128u                           /* so much ahead of what the player has read comes before the hot cues: 8 MB, 45 s of WAV */
#endif
#define WORST_MS  1500                           /* 64 KB in this time: this stick has no room for us now */

struct kp_song kp_songs[KP_SONGS];
void (*kp_wake)(void);
int (*kp_hears)(int deck, uint32_t page);
int (*kp_hold)(struct kp_song *k);
static unsigned g_closed;                        /* streams deleted so far */
static uint8_t *g_store;                         /* place n of it: g_store + (n - 1) * KP_PIECE */
static uint8_t g_taken[KP_STORE + 1];            /* the reader sets it, whoever has given the memory back clears it */
/* Only the poll side takes this lock. Never wait for a file, reader or
 * borrower while holding the player's stream lock. */
static pthread_mutex_t g_lifetime = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
/* The reader gets only idle time (SCHED_IDLE). Whoever waits for a lock it holds would wait for idle time, too. So it is an ordinary thread for the
 * few lines that it has g_mx: only the reader calls these */
static int g_idle;
static void hurry(int on)
{
#ifdef SYS_sched_getscheduler                    /* Studio's player has one thread and no classes */
    struct { int prio; } p = { 0 };
    if (on) g_idle = syscall(SYS_sched_getscheduler, 0) == SCHED_IDLE;
    if (g_idle) syscall(SYS_sched_setscheduler, 0, on ? SCHED_OTHER : SCHED_IDLE, &p);
#else
    (void)on; (void)g_idle;
#endif
}
static void reader_lock(void) { hurry(1); pthread_mutex_lock(&g_mx); }
static void reader_unlock(void) { pthread_mutex_unlock(&g_mx); hurry(0); }

const char *kp_word(int why)
{
    static const char *const W[] = { "ok", "the file did not open", "the file has another size", "a file of more than 1 GB", "not the same as the player read", "switched off", "the stick went first", "the next song is there" };
    return why >= 0 && why < (int)(sizeof W / sizeof *W) ? W[why] : "?";
}
#ifdef KP_LIBC
/* The very file the player has open, with a place of its own in it. Not by its name: another stick with a song of the same name and size
 * may be in that socket by now. In two steps: held (KP_DUP) under g_mx, which asks no stick, and opened without it, as a dying stick may take
 * its time to answer and the player's threads want that lock */
static int reopen(int held)
{
    char p[32]; if (held < 0) return -1;
    snprintf(p, sizeof p, "/proc/self/fd/%d", held);
    int fd = open(p, O_RDONLY | O_CLOEXEC); close(held); return fd;
}
#endif
int kp_open_store(void)
{
    if (g_store) return 0;
    void *p = mmap(NULL, KP_STORE * KP_PIECE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return -1;
    g_store = p; return 0;
}
/* ---- pieces ---- */
/* After a jump the player reads ahead of the new place and behind it in turns. So what counts is the range it reads in, not the last read */
static void range(struct kp_song *k, uint32_t *low, uint32_t *top)
{
    uint32_t a = GET(k->span), b = GET(k->span0);
    *low = LO(a) < LO(b) ? LO(a) : LO(b); *top = HI(a) > HI(b) ? HI(a) : HI(b);
}
static void reads_at(struct kp_song *k, uint32_t n)          /* the page thread */
{
    uint32_t low, top; long now = xrr_now_ms();
    if (n >= GET(k->pieces)) return;
    range(k, &low, &top);
    if (n + KP_BACK + KP_NEAR < low || n > top + KP_BACK + KP_NEAR) { SET(k->span, SPAN(n, n)); SET(k->span0, SPAN(n, n)); k->turn = now; SET(k->over, 0); }
    else if (now - k->turn > 2000) { SET(k->span0, GET(k->span)); SET(k->span, SPAN(n, n)); k->turn = now; SET(k->over, 0); }
    else { uint32_t w = GET(k->span); if (n < LO(w)) SET(k->span, SPAN(n, HI(w))); else if (n > HI(w)) SET(k->span, SPAN(LO(w), n)); }
}
static uint32_t near_end(struct kp_song *k, uint32_t top) { uint32_t n = top + 1 + KP_NEAR, all = GET(k->pieces); return n < all ? n : all; }
static int pinned(struct kp_song *k, uint32_t n) { for (int i = 0; i < KP_PINS; i++) { uint32_t w = GET(k->pin[i]); if (w && n >= LO(w) && n <= HI(w)) return 1; } return 0; }
/* The next piece it should have. A deck that stands: from the last place the player has read to a little ahead, then the others it reads in.
 * One that plays: then a little behind, then some way on, its hot cues, on to the end, then what is before. NONE = there is nothing more */
static uint32_t wanted(struct kp_song *k)
{
    uint32_t low, top, n, all = GET(k->pieces); range(k, &low, &top);
    uint32_t near = near_end(k, top), back = low > KP_BACK ? low - KP_BACK : 0;
    for (n = top; n < near; n++) if (!GET(k->at[n])) return n;
    for (n = low; n < top && n < all; n++) if (!GET(k->at[n])) return n;
    if (!GET(k->all)) return NONE;
    for (n = low; n-- > back; ) if (!GET(k->at[n])) return n;
    for (n = near; n < all && n < near + FIRST; n++) if (!GET(k->at[n])) return n;
    for (int i = 0; i < KP_PINS; i++) { uint32_t w = GET(k->pin[i]); if (w) for (uint32_t p = LO(w); p <= HI(w) && p < all; p++) if (!GET(k->at[p])) return p; }
    for (; n < all; n++) if (!GET(k->at[n])) return n;
    for (n = back; n-- > 0; ) if (!GET(k->at[n])) return n;
    return NONE;
}
static void take_out(struct kp_song *k, uint32_t n)          /* one piece, by any of our threads */
{
    unsigned c = __atomic_exchange_n(&k->at[n], (uint16_t)0, __ATOMIC_SEQ_CST);
    if (!c) return;
    while (GET(k->inside) || GET(k->looks)) usleep(200);         /* it may copy just this one: 12 KB, then it is out */
    KP_DROP(g_store + (size_t)(c - 1) * KP_PIECE);
    __atomic_sub_fetch(&k->held, 1, __ATOMIC_SEQ_CST);
    SET(g_taken[c], 0);
}
/* The least useful piece, the other way round than in wanted, if piece for_n is worth more than that one. NONE = it is not */
static uint32_t least(struct kp_song *k, uint32_t for_n)
{
    uint32_t low, top, n, all = GET(k->pieces); range(k, &low, &top);
    uint32_t near = near_end(k, top), back = low > KP_BACK ? low - KP_BACK : 0; int close = for_n >= low && for_n < near, pin = pinned(k, for_n);
    for (n = 0; n < back; n++) if (GET(k->at[n]) && !pinned(k, n)) { if (for_n > n || pin) return n; break; }
    for (n = all; n-- > near; ) if (GET(k->at[n]) && !pinned(k, n)) { if (close || (pin ? n >= near + FIRST : for_n >= back && for_n < n)) return n; break; }
    if (close) for (n = all; n-- > 0; ) if ((n < back || n >= near) && GET(k->at[n])) return n;      /* then the hot cues, the last one first */
    if (close) for (n = back; n < low; n++) if (GET(k->at[n])) return n;
    if (close && for_n >= top) for (n = low; n < top; n++) if (GET(k->at[n])) return n;      /* the player has read those already */
    return NONE;
}
/* In the same order, until so many are left. A song that is over goes first: then this waits for the next turn */
static int alone(struct kp_song *k) { return GET(k->gone) && GET(k->back) <= 0; }      /* its stick is gone: there is nothing to read it from */
static int enough(struct kp_song *k, uint32_t pieces, unsigned mark) { return GET(k->held) <= pieces || alone(k) || GET(g_closed) != mark; }
static void shrink(struct kp_song *k, uint32_t pieces)
{
    unsigned mark = GET(g_closed); uint32_t low, top, n, all = GET(k->pieces); range(k, &low, &top);
    uint32_t near = near_end(k, top), back = low > KP_BACK ? low - KP_BACK : 0;
    for (int pins = 0; pins < 2; pins++) {       /* the hot cues after the rest */
        for (n = 0; n < back && !enough(k, pieces, mark); n++) if (GET(k->at[n]) && (pins || !pinned(k, n))) take_out(k, n);
        for (n = all; n > near && !enough(k, pieces, mark); ) { n--; if (GET(k->at[n]) && (pins || !pinned(k, n))) take_out(k, n); }
    }
    for (n = back; n < low && !enough(k, pieces, mark); n++) if (GET(k->at[n])) take_out(k, n);
    for (n = near; n > low && !enough(k, pieces, mark); ) if (GET(k->at[--n])) take_out(k, n);
}
static void all_out(struct kp_song *k) { for (uint32_t n = 0, all = GET(k->pieces); n < all; n++) if (GET(k->at[n])) take_out(k, n); }

/* ---- the keeper ---- */
unsigned kp_mark(void) { return GET(g_closed); }
struct kp_song *kp_find(uint32_t stream)
{
    for (int i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].used) && GET(kp_songs[i].stream) == stream) return &kp_songs[i];
    return NULL;
}
uint32_t kp_held(void) { uint32_t n = 0; for (int i = 0; i < KP_SONGS; i++) if (!GET(kp_songs[i].share)) n += GET(kp_songs[i].held); return n; }
static void let_go_file(struct kp_song *k) { int fd = __atomic_exchange_n(&k->fd, -1, __ATOMIC_SEQ_CST); if (fd >= 0) KP_CLOSE(fd); }      /* once, whoever comes first */
static int sweep(struct kp_back *b)
{
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i];
        if (!GET(k->used)) continue;
        int closed = !GET(k->stream);
        if (!closed && GET(k->state) != KP_FAILED) continue;         /* an active owner or borrower is untouched */
        if (GET(k->share)) {
            if (GET(k->busy) || GET(k->here)) continue;
            struct kp_song *o = GET(k->share);
            __atomic_sub_fetch(&o->borrowers, 1, __ATOMIC_SEQ_CST);
            for (uint32_t n = 0; n < GET(k->pieces); n++) SET(k->at[n], 0);
            SET(k->share, NULL); SET(k->shared, 0); SET(k->check, 0); SET(k->held, 0);
        }
        if (GET(k->borrowers)) continue;                   /* a closed one goes when the last borrower has released it */
        if (closed && GET(k->state) != KP_FAILED && !GET(k->check) && GET(k->held) && kp_hold && kp_hold(k)) { if (!GET(k->busy)) let_go_file(k); continue; }
        uint32_t held = GET(k->held);
        all_out(k);                              /* the reader puts nothing in any more: it asks under g_mx whether the song is still the same */
        int busy = GET(k->busy); if (!busy) let_go_file(k);
        if (closed && !busy && !GET(k->here) && !GET(k->held)) SET(k->used, 0);
        if (held) { *b = (struct kp_back){ k->deck, GET(k->why), held, closed ? xrr_now_ms() - GET(k->closed) : 0 }; return 1; }
    }
    return 0;
}
int kp_sweep(struct kp_back *b)
{
    pthread_mutex_lock(&g_lifetime);
    int freed = sweep(b);
    pthread_mutex_unlock(&g_lifetime);
    return freed;
}
void kp_allow(struct kp_song *k, uint32_t pieces, int all)
{
    if (GET(k->share)) { SET(k->cap, GET(k->pieces)); return; }
    if (GET(k->borrowers)) pieces = GET(k->pieces);
    SET(k->all, all); SET(k->cap, pieces);
    if (alone(k)) return;
    if (GET(k->held) > pieces) { int whole = KP_WHOLE; __atomic_compare_exchange_n(&k->state, &whole, KP_COPY, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
    shrink(k, pieces);
}
uint32_t kp_needs(struct kp_song *k) { uint32_t low, top; range(k, &low, &top); return near_end(k, top) - low; }
uint32_t kp_rest(struct kp_song *k) { uint32_t low, top; range(k, &low, &top); return GET(k->pieces) - (low > KP_BACK ? low - KP_BACK : 0); }
void kp_fail(struct kp_song *k, int why)
{
    pthread_mutex_lock(&g_mx);
    if (!GET(k->borrowers) && GET(k->state) != KP_FAILED && (!GET(k->gone) || why == KP_W_NEXT)) { SET(k->why, why); SET(k->state, KP_FAILED); SET(k->closed, xrr_now_ms()); }
    pthread_mutex_unlock(&g_mx);
}
void kp_forget(struct kp_song *k) { if (GET(k->state) == KP_FAILED && !GET(k->gone)) { SET(k->closed, xrr_now_ms()); SET(k->stream, 0); } }
static void begin(struct kp_song *k, int deck, int kind)      /* nobody has it: used and stream come last */
{
    SET(k->state, KP_NONE); SET(k->drop, 0); SET(k->gone, 0); SET(k->leave, 0); SET(k->same, 0); SET(k->served, 0); SET(k->rescued, 0); SET(k->share, NULL); SET(k->shared, 0);
    SET(k->deck, deck); SET(k->page, 0); SET(k->kind, kind); SET(k->cap, 0); SET(k->all, 0); SET(k->span, 0); SET(k->span0, 0); k->turn = 0; k->wait_at = ~0u; SET(k->dry, 0); SET(k->over, 0); SET(k->closed, 0);
    SET(k->back, 0); SET(k->seen, 0); SET(k->went, 0); SET(k->away, 0); SET(k->got, 0); SET(k->looks, 0); for (int i = 0; i < KP_PINS; i++) SET(k->pin[i], 0);
    SET(k->slow, 0); SET(k->again, 0); SET(k->read_ms, 0); SET(k->worst_ms, 0); SET(k->wait_ms, 0); k->since = xrr_now_ms(); k->told = k->played = k->other = k->woken = 0; k->began = 0;
}
/* The player's place in its file: it has read up to there before we came, and has as much behind it. Under g_mx */
static void reads_from(struct kp_song *k, uint32_t stream, uint64_t size)
{
    uint32_t pos = __atomic_load_n((uint32_t *)(uintptr_t)(stream + LIS_POS), __ATOMIC_RELAXED), top = pos < size ? pos / KP_PIECE : 0;      /* its low word: the page thread may be writing it */
    SET(k->span, SPAN(top > KP_BACK ? top - KP_BACK : 0, top)); SET(k->span0, GET(k->span)); k->turn = xrr_now_ms();
}
int kp_again_waits(int deck, int kind, uint64_t size)
{
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *o = &kp_songs[i];
        if (GET(o->used) && !GET(o->share) && !GET(o->borrowers) && !GET(o->stream) && !GET(o->busy) && !GET(o->here) && !GET(o->check) && (GET(o->state) == KP_COPY || GET(o->state) == KP_WHOLE) && GET(o->held) && GET(o->deck) == deck && GET(o->kind) == kind && GET(o->size) == size) return 1;
    }
    return 0;
}
struct kp_song *kp_again(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size)
{
    struct kp_song *k = NULL; int held = -1, fd = -1;
    for (int i = 0; i < KP_SONGS && !k; i++) {
        struct kp_song *o = &kp_songs[i];
        if (GET(o->used) && !GET(o->share) && !GET(o->borrowers) && !GET(o->stream) && !GET(o->busy) && !GET(o->here) && !GET(o->check) && (GET(o->state) == KP_COPY || GET(o->state) == KP_WHOLE) && GET(o->held) && GET(o->deck) == deck && GET(o->kind) == kind && GET(o->size) == size) k = o;
    }
    if (!k || !stream || size < KP_SMALL) return NULL;
    pthread_mutex_lock(&g_mx);                   /* as in kp_take */
    void *f = GET(g_closed) == mark && k->path[0] == '/' && !strncmp(k->path, (const char *)(uintptr_t)(stream + LIS_PATH), KP_PATH - 1) ? __atomic_load_n((void **)(uintptr_t)(stream + LIS_FILE), __ATOMIC_SEQ_CST) : NULL;
    if (f && (held = KP_DUP(f)) >= 0) { begin(k, deck, kind); reads_from(k, stream, size); }
    pthread_mutex_unlock(&g_mx);
    if (held < 0) return NULL;
    SET(k->check, 1);                            /* from here on it is one that is being copied, and nobody gets a byte of it before the reader has looked */
    if ((fd = KP_REOPEN(held)) >= 0 && (uint64_t)KP_END(fd) != size) { KP_CLOSE(fd); fd = -1; }
    let_go_file(k); SET(k->fd, fd); SET(k->why, KP_OK);
    if (fd < 0) { SET(k->why, KP_W_OPEN); SET(k->state, KP_FAILED); return NULL; }      /* kp_sweep gives it back, and kp_take tries for itself */
    SET(k->state, KP_COPY); SET(k->stream, stream);
    if (GET(g_closed) != mark) { SET(k->closed, xrr_now_ms()); SET(k->stream, 0); return NULL; }
    return k;
}
static struct kp_song *take(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size, struct kp_song *owner)
{
    struct kp_song *k = NULL; int why = KP_OK, fd = -1, held = -1;
    for (int i = 0; i < KP_SONGS && !k; i++) if (!GET(kp_songs[i].used)) k = &kp_songs[i];
    if (!k || !stream) return NULL;
    begin(k, deck, kind); SET(k->held, 0); SET(k->check, 0);
    if (size < KP_SMALL) why = KP_W_SIZE;
    else if (size > (uint64_t)KP_MOST * KP_PIECE) why = KP_W_BIG;
    else {
        /* as long as we have the lock and none was deleted since kp_mark, the stream is there */
        pthread_mutex_lock(&g_mx);
        void *f = GET(g_closed) == mark ? __atomic_load_n((void **)(uintptr_t)(stream + LIS_FILE), __ATOMIC_SEQ_CST) : NULL;
        if (!f || (held = KP_DUP(f)) < 0) why = KP_W_OPEN;
        else {
            reads_from(k, stream, size);
            memcpy(k->path, (const char *)(uintptr_t)(stream + LIS_PATH), KP_PATH - 1); k->path[KP_PATH - 1] = 0;
        }
        pthread_mutex_unlock(&g_mx);
        if (held >= 0 && (fd = KP_REOPEN(held)) < 0) why = KP_W_OPEN;
        if (!why && (uint64_t)KP_END(fd) != size) why = KP_W_SIZE;
    }
    if (why && fd >= 0) { KP_CLOSE(fd); fd = -1; }
    SET(k->fd, fd); SET(k->size, why ? 0 : (uint32_t)size); SET(k->pieces, why ? 0 : ((uint32_t)size + KP_PIECE - 1u) / KP_PIECE);
    if (owner && !why) { SET(k->share, owner); SET(k->check, 1); }
    SET(k->used, 1); SET(k->why, why); SET(k->state, why ? KP_FAILED : KP_COPY);
    SET(k->stream, stream);
    /* A stream that was deleted between kp_mark and here: kp_closed did not find it. Its address may already be another song's */
    if (GET(g_closed) != mark) { SET(k->share, NULL); SET(k->check, 0); SET(k->closed, xrr_now_ms()); SET(k->stream, 0); return NULL; }         /* kp_share gives its borrowing back, so sweep() must not do it once more */
    return k;
}

struct kp_song *kp_take(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size)
{
    return take(mark, stream, deck, kind, size, NULL);
}

struct kp_song *kp_share(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size)
{
    if (!stream || size < KP_SMALL) return NULL;
    struct kp_song *from = NULL;
    pthread_mutex_lock(&g_lifetime);
    pthread_mutex_lock(&g_mx);
    if (GET(g_closed) == mark) {
        const char *path = (const char *)(uintptr_t)(stream + LIS_PATH);
        for (int i = 0; i < KP_SONGS; i++) {
            struct kp_song *o = &kp_songs[i];
            if (!GET(o->used) || GET(o->share) || !GET(o->stream) || GET(o->deck) == deck ||
                GET(o->kind) != kind || GET(o->size) != size || !kp_whole(o) ||
                GET(o->gone) || GET(o->drop) || strncmp(o->path, path, KP_PATH)) continue;
            from = o;
            __atomic_add_fetch(&from->borrowers, 1, __ATOMIC_SEQ_CST);
            break;
        }
    }
    pthread_mutex_unlock(&g_mx);
    if (!from) {
        pthread_mutex_unlock(&g_lifetime);
        return NULL;
    }
    struct kp_song *k = take(mark, stream, deck, kind, size, from);
    pthread_mutex_unlock(&g_lifetime);
    if (!k || GET(k->state) == KP_FAILED) {
        if (!k || !GET(k->share)) __atomic_sub_fetch(&from->borrowers, 1, __ATOMIC_SEQ_CST);
        return NULL;
    }
    return k;
}

/* ---- the reader ---- */
int kp_wants(struct kp_song *k)
{
    if (GET(k->shared)) return 0;
    if (GET(k->share)) return GET(k->stream) && !GET(k->leave) && GET(k->state) == KP_COPY ? 1 : 0;
    if (GET(k->state) != KP_COPY || GET(k->leave) || !GET(k->stream) || !GET(k->cap)) return 0;
    if (GET(k->check)) return 1;
    uint32_t low, top, n = wanted(k); range(k, &low, &top);
    if (n == NONE || (GET(k->held) >= GET(k->cap) && least(k, n) == NONE)) return 0;
    uint32_t near = near_end(k, top), back = low > KP_BACK ? low - KP_BACK : 0;
    return n >= low && n < near ? 1 : n >= back && n < near + FIRST ? 2 : GET(k->cap) >= GET(k->pieces) ? 3 : 4;
}
static int file_of(struct kp_song *k, uint32_t s)            /* a song that was whole has closed its file, and now it needs it again */
{
    int fd = GET(k->fd), held = -1;
    if (fd >= 0) return fd;
    reader_lock();
    void *f = GET(k->stream) == s && !GET(k->leave) ? __atomic_load_n((void **)(uintptr_t)(s + LIS_FILE), __ATOMIC_SEQ_CST) : NULL;
    if (f) held = KP_DUP(f);
    reader_unlock();
    if (held >= 0) { fd = KP_REOPEN(held); SET(k->fd, fd); }      /* we are busy: if the stick has gone meanwhile, kp_piece closes it on its way out */
    if (fd >= 0 && (uint64_t)KP_END(fd) != GET(k->size)) { let_go_file(k); fd = -1; }
    return fd;
}
static int from_stick(struct kp_song *k, int fd, uint32_t n, uint8_t *to, uint32_t len, int went)      /* went: as it was before, it has to stay so */
{
    long t0 = xrr_now_ms(); uint32_t from = n * KP_PIECE;
    if (KP_SEEK(fd, from) < 0) return 0;
    for (uint32_t done = 0; done < len; ) {
        if (GET(k->went) != went) return 0;
        ssize_t r = KP_READ(fd, to + done, len - done);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return 0;
        done += (uint32_t)r;
    }
    KP_UNCACHE(fd, from, len);
    uint32_t ms = (uint32_t)(xrr_now_ms() - t0);
    ADD(k->read_ms, ms); if (ms > GET(k->worst_ms)) SET(k->worst_ms, ms);
    if (ms > WORST_MS) SET(k->again, xrr_now_ms() + 5000);
    return 1;
}
static uint8_t buf[KP_PIECE];                    /* the reader's */
static int look_at(struct kp_song *k, int fd, uint32_t n, int went)      /* 1 = piece n of that file is what is here, 0 = cannot tell, -1 = it is not */
{
    uint32_t size = GET(k->size), len = size - n * KP_PIECE < KP_PIECE ? size - n * KP_PIECE : KP_PIECE; int r = 0;
    if (!from_stick(k, fd, n, buf, len, went)) return 0;
    SET(k->looks, 1);
    unsigned c = GET(k->at[n]);
    if (c) r = memcmp(buf, g_store + (size_t)(c - 1) * KP_PIECE, len) ? -1 : 1;
    SET(k->looks, 0);
    return r;
}
static int same_file(struct kp_song *k, int fd, int went)      /* the same, of up to KP_LOOKS pieces: where the player reads, and all over the song */
{
    struct kp_song *o = GET(k->share); if (o) k = o;
    uint32_t low, top, all = GET(k->pieces), n[KP_LOOKS], was = NONE; int r = 1; range(k, &low, &top);
    for (uint32_t i = 0; i < KP_LOOKS; i++) n[i] = !i ? top : (all - 1) / (KP_LOOKS - 2) * (i - 1);
    for (int i = 0; i < KP_LOOKS && r > 0; i++) {            /* the next one that is here from there */
        uint32_t p = n[i] < all ? n[i] : all - 1, k0 = 0; while (k0 < all && !GET(k->at[(p + k0) % all])) k0++;
        p = (p + k0) % all; if (k0 == all) r = 0; else if (p != was) r = look_at(k, fd, was = p, went);
    }
    return r;
}
/* The copy from before, for the same song loaded again: is it that file? No: all of it goes, and it is copied anew */
static int share_checked(struct kp_song *k, int is)
{
    struct kp_song *o = GET(k->share);
    if (!o) return 1;
    if (is <= 0) { __atomic_sub_fetch(&o->borrowers, 1, __ATOMIC_SEQ_CST); SET(k->share, NULL); SET(k->check, 0); return 1; }
    reader_lock();
    int one = 1, ok = __atomic_compare_exchange_n(&k->check, &one, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    if (ok && kp_whole(o) && !GET(o->gone) && !GET(o->drop)) {
        for (uint32_t n = 0; n < GET(k->pieces); n++) SET(k->at[n], GET(o->at[n]));
        SET(k->held, GET(k->pieces)); SET(k->shared, 1); SET(k->state, KP_WHOLE);
    }
    reader_unlock();
    if (!GET(k->shared)) { __atomic_sub_fetch(&o->borrowers, 1, __ATOMIC_SEQ_CST); SET(k->share, NULL); SET(k->check, 0); return 1; }
    return 0;
}
static int checked(struct kp_song *k, uint32_t s, int went)
{
    int fd, is = GET(k->check) < 0 ? -1 : (fd = file_of(k, s)) < 0 ? 0 : same_file(k, fd, went);
    if (GET(k->share)) {
        if (!is) { SET(k->slow, GET(k->slow) + 1); SET(k->again, xrr_now_ms() + 500); return 3; }
        return share_checked(k, is);
    }
    if (!is && GET(k->held)) { SET(k->slow, GET(k->slow) + 1); SET(k->again, xrr_now_ms() + 500); return 3; }
    if (is <= 0) all_out(k);
    SET(k->slow, 0); SET(k->got, xrr_now_ms());
    reader_lock();
    int sure = 1, ok = is < 0 || __atomic_compare_exchange_n(&k->check, &sure, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);      /* the page thread may have found another byte just now: once more, then */
    if (is < 0) SET(k->check, 0);
    int all = ok && is > 0 && GET(k->stream) == s && GET(k->state) == KP_COPY && GET(k->held) == GET(k->pieces); if (all) SET(k->state, KP_WHOLE);
    reader_unlock();
    if (all) let_go_file(k);
    return all ? 0 : 1;
}
static int one_piece(struct kp_song *k, uint32_t s, int went)
{
    uint32_t n = wanted(k), all = GET(k->pieces), size = GET(k->size); int fd, r = 2;
    if (n == NONE || n >= all) return 2;
    while (GET(k->held) >= GET(k->cap)) { uint32_t old = GET(k->cap) ? least(k, n) : NONE; if (old == NONE) return 2; take_out(k, old); }
    uint32_t len = size - n * KP_PIECE < KP_PIECE ? size - n * KP_PIECE : KP_PIECE;
    if ((fd = file_of(k, s)) < 0 || !from_stick(k, fd, n, buf, len, went)) {
        int bad = GET(k->slow) + 1; SET(k->slow, bad);
        if (GET(k->gone)) { SET(k->back, 0); SET(k->leave, 1); }     /* it was in again, and does not answer: looked for anew */
        SET(k->again, xrr_now_ms() + (bad < 20 ? 500 : 10000));      /* what is here stays: the stick may be on its way out */
        return 3;
    }
    SET(k->slow, 0); SET(k->got, xrr_now_ms());
    unsigned c = 1; while (c <= KP_STORE && GET(g_taken[c])) c++;
    if (c > KP_STORE) return 2;
    /* Into a place that is nobody's yet, and without the lock: this thread has the lowest priority of all, and the player's must not wait for it */
    uint8_t *p = g_store + (size_t)(c - 1) * KP_PIECE;
    SET(g_taken[c], 1); memcpy(p, buf, len);
    reader_lock();
    if (GET(k->stream) == s && GET(k->state) == KP_COPY && !GET(k->at[n])) {
        __atomic_add_fetch(&k->held, 1, __ATOMIC_SEQ_CST); SET(k->at[n], (uint16_t)c); r = 1;
        if (GET(k->held) == all) { SET(k->state, KP_WHOLE); r = 0; }
    }
    reader_unlock();
    if (r == 2) { KP_DROP(p); SET(g_taken[c], 0); }      /* the deck has another song by now */
    if (!r) let_go_file(k);
    return r;
}
int kp_piece(struct kp_song *k)
{
    SET(k->busy, 1);                             /* before the look at stream and leave: either they see us, or we see it */
    uint32_t s = GET(k->stream); int went = GET(k->went);        /* before leave: one that goes counts first */
    int r = s && !GET(k->leave) && GET(k->state) == KP_COPY ? GET(k->check) ? checked(k, s, went) : one_piece(k, s, went) : 2;
    SET(k->busy, 0);
    if (GET(k->leave) && GET(k->stream) == s) let_go_file(k);
    return r;
}

int kp_away(struct kp_song *k)
{
    SET(k->busy, 1);                             /* so the place stays this song's, see kp_sweep */
    int went = GET(k->went), r = GET(k->away) == went;
    if (!r && GET(k->stream) && k->path[0] == '/' && !KP_THERE(k->path)) { SET(k->away, went); r = 1; }      /* if it went again just now, this is one behind */
    SET(k->busy, 0); return r;
}
int kp_look_back(struct kp_song *k)
{
    SET(k->busy, 1);
    uint32_t s = GET(k->stream); int went = GET(k->went), r = 0, fd = -1, whole = GET(k->state) == KP_WHOLE;
    if (s && GET(k->gone) && !GET(k->back) && !GET(k->seen) && GET(k->away) == went && GET(k->held)) fd = KP_OPEN(k->path);
    if (fd >= 0) {
        r = (uint64_t)KP_END(fd) == GET(k->size) ? same_file(k, fd, went) : -1;
        reader_lock();
        if (GET(k->stream) != s || GET(k->went) != went) r = 0;      /* another song, or it went again */
        if (r > 0) SET(k->check, 0);                 /* it had not been compared yet when the stick went */
        if (r > 0 && !whole) { SET(k->fd, fd); fd = -1; SET(k->slow, 0); SET(k->got, xrr_now_ms()); SET(k->leave, 0); }
        if (r && whole) SET(k->seen, r); else if (r) SET(k->back, r); else SET(k->again, xrr_now_ms() + 5000);
        reader_unlock();
        if (fd >= 0) KP_CLOSE(fd);
    }
    SET(k->busy, 0);
    if (GET(k->leave) && GET(k->stream) == s) let_go_file(k);
    return r;
}

/* ---- the player's threads ---- */
static void close_file(uint32_t s)               /* once, whoever comes first */
{
    void *f = __atomic_exchange_n((void **)(uintptr_t)(s + LIS_FILE), NULL, __ATOMIC_SEQ_CST);
    if (f) KP_FCLOSE((FILE *)f);
}
static int copy_out(struct kp_song *k, int64_t pos, void *buf, int want, int only_look)      /* 1 = done, or the same is in buf; 0 = not all of it is here; -1 = it is, and not the same */
{
    uint8_t *b = buf; int r = 1;
    if (pos < 0 || want <= 0 || !buf || GET(k->state) == KP_FAILED || (GET(k->check) && !only_look)) return 0;
    SET(k->inside, 1);
    for (int left = want; left > 0 && r > 0; ) {
        uint32_t n = (uint32_t)(pos / KP_PIECE), off = (uint32_t)(pos % KP_PIECE); int len = KP_PIECE - off < (uint32_t)left ? (int)(KP_PIECE - off) : left;
        unsigned c = n < GET(k->pieces) ? GET(k->at[n]) : 0; const uint8_t *p = g_store + (size_t)(c - 1) * KP_PIECE + off;
        if (!c) r = 0; else if (!only_look) memcpy(b, p, (size_t)len); else if (memcmp(b, p, (size_t)len)) r = -1;
        b += len; pos += len; left -= len;
    }
    SET(k->inside, 0);
    return r;
}
/* The streams the player reads right now. Not by the place of a song: a read may be older than the place, when the stick is slow and the song was
 * taken in, or taken in again, while it hung there. Nobody else closes that FILE as long */
#define READERS 8
static uint32_t rd_in[READERS]; static int rd_more;
static int begins(uint32_t s)
{
    for (int i = 0; i < READERS; i++) { uint32_t none = 0; if (__atomic_compare_exchange_n(&rd_in[i], &none, s, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return i; }
    __atomic_add_fetch(&rd_more, 1, __ATOMIC_SEQ_CST); return -1;
}
static int reads_now(uint32_t s) { for (int i = 0; i < READERS; i++) if (GET(rd_in[i]) == s) return 1; return GET(rd_more) > 0; }
static uint32_t g_shut[2];                       /* kp_shut: the stream of that deck, 0 = none */
static void ends(int i, uint32_t s)              /* kp_gone either sees us in there and leaves the FILE to us, or we see drop */
{
    if (i >= 0) SET(rd_in[i], 0); else __atomic_sub_fetch(&rd_more, 1, __ATOMIC_SEQ_CST);
    for (i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].stream) == s && GET(kp_songs[i].drop)) close_file(s);
    if (s && (GET(g_shut[0]) == s || GET(g_shut[1]) == s)) close_file(s);
}
void kp_shut(int deck, unsigned mark, uint32_t s)
{
    pthread_mutex_lock(&g_mx);                   /* as in kp_take: none was deleted since, so it is there */
    if (s && GET(g_closed) == mark) { SET(g_shut[deck & 1], s); if (!reads_now(s)) close_file(s); }
    pthread_mutex_unlock(&g_mx);
}
static struct kp_song *enter(uint32_t s)         /* from here to here = 0 the place stays this song's */
{
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i];
        if (GET(k->stream) != s) continue;
        SET(k->here, 1);
        if (GET(k->stream) == s) return k;
        SET(k->here, 0);
    }
    return NULL;
}
int kp_read(uint32_t s, void *buf, int n, kp_stock stock)
{
    int in = begins(s), r = 0; struct kp_song *k = s ? enter(s) : NULL;
    if (!k) { r = stock((void *)(uintptr_t)s, buf, n); ends(in, s); return r; }
    int64_t pos = POS(s), left = LEN(s) - pos;
    int want = left < n ? (int)left : n, drop = GET(k->drop), whole = GET(k->state) == KP_WHOLE;
    if (pos >= 0) reads_at(k, (uint32_t)(pos / KP_PIECE));
    int have = (drop || whole) && copy_out(k, pos, buf, want, 0) > 0;
    if (have) ADD(k->served, (uint32_t)want);
    else if (!whole || want > 0) {
        drop = GET(k->drop); if (!drop) r = stock((void *)(uintptr_t)s, buf, n);      /* the FILE stays open for it: see begins */
        if (want > 0 && r == want) {             /* both have it: a test of the copy that costs next to nothing */
            int same = copy_out(k, pos, buf, want, 1);
            if (same > 0) ADD(k->same, (uint32_t)want); else if (same < 0) { int one = 1; if (!__atomic_compare_exchange_n(&k->check, &one, -1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) && !one) kp_fail(k, KP_W_DIFF); }
        } else if (want > 0 && (have = copy_out(k, pos, buf, want, 0) > 0)) ADD(k->rescued, (uint32_t)want);
        else if (want > 0 && drop) SET(k->dry, 1);           /* the player hears what a dead stick says */
    }
    if (have) { __atomic_store_n(&POS(s), pos + want, __ATOMIC_RELAXED); *(volatile uint8_t *)(uintptr_t)(s + LIS_SEEK) = 1; r = want; }
    if (r > 0 && r == left) SET(k->over, 1);     /* the player has the end of the song now */
    SET(k->here, 0); ends(in, s);
    return r;
}
void kp_closed(uint32_t s)
{
    int found = 0;
    pthread_mutex_lock(&g_mx);
    __atomic_add_fetch(&g_closed, 1, __ATOMIC_SEQ_CST);
    for (int i = 0; i < KP_SONGS; i++) if (GET(kp_songs[i].stream) == s) { SET(kp_songs[i].closed, xrr_now_ms()); SET(kp_songs[i].stream, 0); found = 1; }
    for (int d = 0; d < 2; d++) if (GET(g_shut[d]) == s) SET(g_shut[d], 0);
    pthread_mutex_unlock(&g_mx);
    if (found && kp_wake) kp_wake();
}
uint32_t kp_end(struct kp_song *k)
{
    uint32_t low, n, all = GET(k->pieces); range(k, &low, &n);
    if (GET(k->state) == KP_FAILED) return 0;
    if (GET(k->over)) return all;
    while (n < all && !GET(k->check) && GET(k->at[n])) n++;
    return n;
}
int kp_here(struct kp_song *k, uint32_t from, uint32_t to)
{
    uint32_t all = GET(k->pieces); if (!all || GET(k->state) == KP_FAILED || GET(k->check)) return 0;
    for (uint32_t n = from / KP_PIECE; n < all && n * KP_PIECE < to; n++) if (!GET(k->at[n])) return 0;
    return 1;
}
static int how_much(struct kp_song *k)           /* as kp_ready */
{
    uint32_t low, top, end = kp_end(k), all = GET(k->pieces); range(k, &low, &top);
    if (!all || GET(k->state) == KP_FAILED || GET(k->check)) return 0;
    for (; low < top && low < all; low++) if (!GET(k->at[low])) return 0;      /* it may ask for that again: after a jump it reads behind the new place, too */
    return end >= all ? 1 : end > top + KP_ENOUGH ? 2 : 0;
}
struct kp_song *kp_of(int deck, int kind)
{
    struct kp_song *f = NULL;                    /* two may be there for a moment after a load: the one that is kept */
    for (int i = 0; i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i];
        if (GET(k->stream) && GET(k->deck) == deck && (!kind || GET(k->kind) == kind) && (!f || GET(f->state) == KP_FAILED)) f = k;
    }
    return f;
}
int kp_whole(struct kp_song *k) { return GET(k->state) == KP_WHOLE && GET(k->held) == GET(k->pieces) && !GET(k->check); }
int kp_ready(int deck, int kind) { struct kp_song *k = kp_of(deck, kind); return !k ? 0 : how_much(k); }
int kp_gone(int deck, int kind, int anyway)
{
    pthread_mutex_lock(&g_mx);
    struct kp_song *k = kp_of(deck, kind);
    int stay = k && (anyway || GET(k->gone) || how_much(k));
    if (stay) {
        SET(k->gone, 1); SET(k->drop, 1); SET(k->leave, 1); SET(k->back, 0); SET(k->seen, 0); __atomic_add_fetch(&k->went, 1, __ATOMIC_SEQ_CST);
        if (!GET(k->busy)) let_go_file(k);       /* else the reader does it, as soon as its 64 KB are read */
        if (!reads_now(GET(k->stream))) close_file(GET(k->stream));      /* else the page thread does it on its way out */
    }
    pthread_mutex_unlock(&g_mx);
    return stay;
}
void kp_leave(int deck, int kind)
{
    pthread_mutex_lock(&g_mx);
    struct kp_song *k = kp_of(deck, kind);
    if (k) {
        SET(k->leave, 1); SET(k->back, 0); __atomic_add_fetch(&k->went, 1, __ATOMIC_SEQ_CST);
        if (GET(k->state) != KP_FAILED && !GET(k->gone)) { SET(k->why, KP_W_LEFT); SET(k->state, KP_FAILED); SET(k->closed, xrr_now_ms()); }
        if (!GET(k->busy)) let_go_file(k);
    }
    pthread_mutex_unlock(&g_mx);
    if (k && kp_wake) kp_wake();
}
/* The word is taken back only while the decoder sleeps. Awake it may be in the player's read() 0x3691c: that signals the page thread once and then looks every
 * 10 ms whether the page is there or the word is -1. Were it 0 again before that look, the page thread would wait for a signal and the decoder for a page,
 * for ever, and the deck would fall silent at the next way back (26 December, caught in the emulator). Should it happen all the same, -1 frees it.
 * how_: 1 = the deck has just jumped: a decoder that sleeps does not hear of the new place, and PBS_AT is where it fell asleep, which says nothing about what is
 * needed now. It is woken in any case, and falls asleep again if there is nothing. 2 = the deck plays and stands still: the same, and nothing is waited for */
#define LOCK_MS 1000
int kp_go_on(struct kp_song *k, int how_)
{
    int on = 0; long now = xrr_now_ms();
    pthread_mutex_lock(&g_mx);                   /* as long as it has a stream its page stream is there: see PBS_STATE */
    uint32_t p = GET(k->page), size = GET(k->size), by, at, last;
    if (p && size && GET(k->stream) && GET(k->gone)) {
        int32_t *how = (int32_t *)(uintptr_t)(p + PBS_STATE), is = __atomic_load_n(how, __ATOMIC_SEQ_CST), was = 0;
        int sleeps = !kp_hears || kp_hears(GET(k->deck), p);
        by = *(volatile uint32_t *)(uintptr_t)(p + PBS_PAGE); at = __atomic_load_n((uint32_t *)(uintptr_t)(p + PBS_AT), __ATOMIC_RELAXED);
        int went = at != k->wait_at, moved = went && k->wait_at != ~0u; if (is != 0 || sleeps || went) { k->wait_at = at; k->wait_since = now; }
        int known = by && by <= KP_PIECE && at < size, is_here = 0; if (known) { at -= at % by; last = size - at > by ? at + by - 1 : size - 1; is_here = !GET(k->check) && GET(k->at[at / KP_PIECE]) && GET(k->at[last / KP_PIECE]); }
        if (is != -1 && is != -3) {
            on = sleeps; if (is_here && moved) SET(k->dry, 0);      /* it reads somewhere else now, and that is here */
            if (!sleeps && is == 0 && kp_hears && (how_ == 2 || now - k->wait_since > LOCK_MS)) __atomic_compare_exchange_n(how, &was, -1, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
        } else if (known) {
            SET(k->dry, !is_here);
            if ((is_here || how_) && sleeps) { __atomic_store_n(how, 0, __ATOMIC_SEQ_CST); k->woken++; on = 1; }
        }
    }
    pthread_mutex_unlock(&g_mx);
    return on;
}
int xrr_keep_gone(const void *stream)
{
    for (int i = 0; stream && i < KP_SONGS; i++) if (GET(kp_songs[i].used) && GET(kp_songs[i].page) == (uint32_t)(uintptr_t)stream && GET(kp_songs[i].gone)) return 1;
    return 0;
}
#define PAGE_ 12288                              /* the player fetches whole pages: what lies before and behind the bytes that are read has to be here, too */
int64_t xrr_keep_near(const void *stream, int64_t at, int n)
{
    for (int i = 0; stream && at >= 0 && i < KP_SONGS; i++) {
        struct kp_song *k = &kp_songs[i]; if (!GET(k->used) || GET(k->page) != (uint32_t)(uintptr_t)stream) continue;
        const int64_t size = GET(k->size); if (GET(k->back) > 0) return at;      /* what is missing comes from the stick */
        for (int64_t off = 0; off < size + KP_PIECE; off += KP_PIECE) for (int up = 0; up < 2; up++) {
            const int64_t from = off ? up ? at / KP_PIECE * KP_PIECE + off + PAGE_ : (at / KP_PIECE + 1) * KP_PIECE - off - n - PAGE_ : at, to = from + n + PAGE_;
            if (from >= 0 && from < size && kp_here(k, (uint32_t)(from > PAGE_ ? from - PAGE_ : 0), (uint32_t)(to < size ? to : size))) return from;
        }
    }
    return -1;
}
int kp_is_gone(int deck) { struct kp_song *k = kp_of(deck, 0); return k && GET(k->gone) && GET(k->why) != KP_W_NEXT; }
