/* chip.c -- ExtendRR platform: the one thread that asks the player's graphics chip, and all that keeps it harmless (chip.h has the rules).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Setting: graphics_chip = on (default) | off, followed live. No thread, no memory and no call before a view asks for the double.
 * Threads: the library on a thread of our own only (it ties a handle to the thread that opened it, CODE); rrp_chip_double, _copy and _prove on the
 *   view's thread; chip_poll on the poll thread. The player asks for its covers with a handle of its own beside ours (two at once MEASURED, test16).
 * State: no lock, only words that change hands (g_job.is, g_pic): nothing can stay locked when the thread is lost.
 * Failure: ONE order that is late, refused or wrong (or five in a row that never began), and the chip is off until power off; one line CHIP_OFF says why. What the lost
 *   thread had stays where it is, on purpose.
 * Evidence: the speeds, and that copies come out right, on a player (test16, test17), all off the screen. That the chip may write on the plane: host test
 *   and emulator only, *unconfirmed* on a player.
 */
#include "../core/xrr.h"
#include "chip.h"
#include "display.h"
#include "nap.h"
#include <sys/resource.h>

#define GET(x)      __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v)   __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define SWAP(x, a, b) ({ int was_ = (a); __atomic_compare_exchange_n(&(x), &was_, (b), 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); })
#define ADD(x, v)   __atomic_fetch_add(&(x), (uint32_t)(v), __ATOMIC_RELAXED)
#define TAKE(x)     __atomic_exchange_n(&(x), 0, __ATOMIC_RELAXED)
#define BYTES       (CHIP_DOTS * 2)
#define PAD         4096                     /* before and behind the double, with a mark that nobody may change */
#define MARK        0xa5c35a3cu
#define SILENT_MS   2000                     /* a call to the library without an answer for so long: said in the log */
#define STAT_MS     30000
#ifdef __arm__
#define WRITTEN() __asm__ volatile ("dsb" ::: "memory")      /* not only in order: done. The chip does not see what this processor still holds */
#else
#define WRITTEN() __sync_synchronize()
#endif

#if defined(__arm__)
struct when { int32_t s, ns; };
static void ask_clock(int own, struct when *t) { syscall(263 /* clock_gettime, as in core/xrr_core.c */, own ? 3 : 1, t); }
#else
#include <time.h>
struct when { long s, ns; };
static void ask_clock(int own, struct when *t) { struct timespec v; if (!clock_gettime(own ? CLOCK_THREAD_CPUTIME_ID : CLOCK_MONOTONIC, &v)) { t->s = (long)v.tv_sec; t->ns = (long)v.tv_nsec; } }
#endif
static uint32_t clock_us(int own) { struct when t = { 0, 0 }; ask_clock(own, &t); return (uint32_t)t.s * 1000000u + (uint32_t)t.ns / 1000u; }
static uint32_t wall_us(void) { return clock_us(0); }
uint32_t rrp_chip_own_us(void) { return clock_us(1); }

/* ---- the state ---- */
enum { CS_ASLEEP, CS_READY, CS_GONE };       /* ASLEEP: nobody asked yet; GONE: until power off */
enum { PIC_NONE, PIC_WANTED, PIC_THERE, PIC_BACK };
static int g_is, g_want, g_pic;              /* the state; the setting; the double */
static struct rrp_chip_lib L; static void *g_handle;
static struct g2d_buf *g_buf; static uint16_t *g_px; static uint32_t g_at;       /* the double: its memory, where we see it, where the chip sees it */
static rrp_nap_t g_bell, g_done;             /* there is something to do; the order is done */
static struct { uint32_t chip, cpu, own, cpu_own, wall, worker, longest; } g_n;          /* since the last line, us */
static long g_asked; static const char *g_call;      /* a question to the library that has no answer yet: since when (ms), and which */

static void gone(const char *why)            /* any thread; the first one counts */
{
    if (__atomic_exchange_n(&g_is, CS_GONE, __ATOMIC_ACQ_REL) != CS_GONE) xrr_log("CHIP_OFF %s: the processor draws, until power off", why);
}
#define ASK(name, f) ({ SET(g_call, name); const long now_ = xrr_now_ms(); SET(g_asked, now_ ? now_ : 1); __typeof__(f) rc_ = (f); SET(g_asked, 0); rc_; })

/* ---- the double, our thread ---- */
static int marks(uint16_t *px, int set)      /* set 0: are they still there? */
{
    uint32_t *front = (uint32_t *)(void *)((char *)px - PAD), *back = (uint32_t *)(void *)((char *)px + BYTES); int ok = 1;
    for (int i = 0; i < PAD / 4; i++) if (set) front[i] = back[i] = MARK; else ok &= front[i] == MARK && back[i] == MARK;
    return ok;
}
static struct g2d_buf *memory(void)
{
    struct g2d_buf *b = ASK("g2d_alloc", L.alloc(BYTES + 2 * PAD, 0));
    if (b && (!b->at || !b->chip || b->chip & 63 || b->size < BYTES + 2 * PAD)) { ASK("g2d_free", L.free(b)); b = NULL; }
    if (b) marks((uint16_t *)(void *)((char *)b->at + PAD), 1);
    return b;
}
static uint16_t *px_of(const struct g2d_buf *b) { return (uint16_t *)(void *)((char *)b->at + PAD); }
static int blit(uint32_t from, uint32_t from_at, uint32_t from_bytes, uint32_t to, uint32_t to_at, uint32_t to_bytes, int first, int end, int *unsure)
{
    struct g2d_surface f = rrp_chip_rows(from, first, end), t = rrp_chip_rows(to, first, end);
    if (!rrp_chip_inside(&f, from_at, from_bytes) || !rrp_chip_inside(&t, to_at, to_bytes)) return -1;
    const int rc = ASK("g2d_blit", L.blit(g_handle, &f, &t)), waited = ASK("g2d_finish", L.finish(g_handle));
    *unsure = waited != 0;                      /* it did not wait: nobody knows whether the chip is at it still */
    return rc ? rc : waited;
}
static uint16_t dot(int i) { return (uint16_t)(((uint32_t)i * 2654435761u) >> 15); }
static const char *try_it(struct g2d_buf *b) /* a picture from the double into memory of our own, every dot another one. NULL = it came out right */
{
    struct g2d_buf *a = memory(); uint16_t row[CHIP_W]; int unsure = 0, bad = 0;
    if (!a) return "no memory for the test picture";
    for (int y = 0; y < CHIP_H; y++) { for (int x = 0; x < CHIP_W; x++) row[x] = dot(y * CHIP_W + x); memcpy(px_of(b) + y * CHIP_W, row, sizeof row); }
    memset(px_of(a), 0x5a, BYTES); WRITTEN();
    const uint32_t from = (uint32_t)b->chip + PAD, to = (uint32_t)a->chip + PAD;
    const int rows = CHIP_H - 15, rc = blit(from, from, BYTES, to, to, BYTES, 15, rows, &unsure);         /* the first and the last rows have to stay */
    if (unsure) return "the chip gave no end to the test picture";      /* both stay where they are */
    __sync_synchronize();
    for (int y = 0; y < CHIP_H && !rc; y++) { memcpy(row, px_of(a) + y * CHIP_W, sizeof row); for (int x = 0; x < CHIP_W; x++) bad += row[x] != (y >= 15 && y < rows ? dot(y * CHIP_W + x) : 0x5a5a); }
    const int kept = marks(px_of(a), 0) && marks(px_of(b), 0);
    ASK("g2d_free", L.free(a));
    return rc ? "the chip refused the test picture" : !kept ? "the chip wrote outside its picture" : bad ? "the chip's test picture was wrong" : NULL;
}
static void wake_up(void)                    /* once: the library, a handle */
{
    static char t[72];
    if (rrp_chip_lib(&L, t, sizeof t)) { gone(t); return; }
    if (ASK("g2d_open", L.open(&g_handle)) || !g_handle) { gone("the chip cannot be opened"); return; }
    if (ASK("g2d_make_current", L.make_current(g_handle, 0))) { gone("the chip cannot be opened"); return; }
    (void)SWAP(g_is, CS_ASLEEP, CS_READY);
}
static void fetch(void)                      /* somebody wants the double */
{
    static int proved; const uint32_t from = wall_us(); const char *no;
    if (GET(g_is) == CS_ASLEEP) wake_up();
    if (GET(g_is) != CS_READY) { (void)SWAP(g_pic, PIC_WANTED, PIC_NONE); return; }
    struct g2d_buf *b = memory();
    if (!b) { gone("no memory left"); (void)SWAP(g_pic, PIC_WANTED, PIC_NONE); return; }
    if (!proved && (no = try_it(b))) { gone(no); (void)SWAP(g_pic, PIC_WANTED, PIC_NONE); return; }        /* what it wrote wrong into is not given to anybody again */
    if (!proved) xrr_log("CHIP_READY after %u ms: it copied a test picture right", (unsigned)((wall_us() - from) / 1000));
    proved = 1; g_buf = b; g_px = px_of(b); g_at = (uint32_t)b->chip + PAD;
    (void)SWAP(g_pic, PIC_WANTED, PIC_THERE);        /* else it was given back meanwhile */
}
static void put_back(void)
{
    if (g_buf) {
        if (!marks(g_px, 0)) gone("somebody wrote beside the double");
        ASK("g2d_free", L.free(g_buf));
    }
    g_buf = NULL; g_px = NULL; g_at = 0;
    SET(g_pic, PIC_NONE);
}

/* ---- an order ---- */
enum { JB_FREE, JB_WAITS, JB_RUNS, JB_DONE, JB_REFUSED, JB_LEFT };       /* LEFT: whoever asked has gone on without it */
static struct { int is, from, to, looks; uint32_t at, bytes; } g_job;        /* looks: from the plane into the double. at, bytes: the plane's memory */
static void run(void)
{
    if (!SWAP(g_job.is, JB_WAITS, JB_RUNS)) return;
    const uint32_t t = wall_us(), own = rrp_chip_own_us(); int unsure = 0;
    const int rc = g_job.looks ? blit(g_job.at, g_job.at, g_job.bytes, g_at, g_at, BYTES, g_job.from, g_job.to, &unsure) :
                                 blit(g_at, g_at, BYTES, g_job.at, g_job.at, g_job.bytes, g_job.from, g_job.to, &unsure);
    if (unsure) { gone("the chip did not say when it was done"); for (;;) pause(); }       /* as one that never answers: whoever asked goes on after his time */
    const uint32_t us = wall_us() - t; ADD(g_n.wall, us); ADD(g_n.worker, rrp_chip_own_us() - own);
    if (us > g_n.longest) __atomic_store_n(&g_n.longest, us, __ATOMIC_RELAXED);
    if (!SWAP(g_job.is, JB_RUNS, rc ? JB_REFUSED : JB_DONE)) {           /* late */
        xrr_log("CHIP_LATE its answer came after %u ms", (unsigned)(us / 1000));
        if (!g_job.looks) rrp_fb1_landed();
        SET(g_job.is, JB_FREE);
    }
    rrp_nap_end(&g_done);
}
#define MISSED 5                             /* so many in a row */
static int order(const struct rrp_chip_screen *s, int first, int end, int looks)   /* the view's thread */
{
    static int missed; const uint32_t from = wall_us(); const char *no = rrp_chip_screen_no(s); int is;
    if (GET(g_is) != CS_READY || GET(g_pic) != PIC_THERE || GET(g_job.is) != JB_FREE || first < 0 || end <= first || end > CHIP_H) return CHIP_NO;
    if (!no && s->at < (uint64_t)g_at + BYTES && g_at < (uint64_t)s->at + s->bytes) no = "the plane's memory is the double's";       /* one of the two is wrong */
    if (no) { gone(no); return CHIP_NO; }
    g_job.from = first; g_job.to = end; g_job.looks = looks; g_job.at = s->at; g_job.bytes = s->bytes;
    WRITTEN();                               /* the picture is in the memory before anybody is told */
    SET(g_job.is, JB_WAITS); rrp_nap_end(&g_bell);
    for (;;) {
        const unsigned seen = rrp_nap_seen(&g_done);
        if ((is = GET(g_job.is)) == JB_DONE || is == JB_REFUSED) break;
        const int left = (is == JB_WAITS ? CHIP_BEGIN_MS : CHIP_WAIT_MS) - (int)((wall_us() - from) / 1000);
        if (left > 0) { if (!rrp_nap(&g_done, seen, left)) usleep(200); continue; }
        if (is == JB_WAITS) {                /* not begun, so nothing is on its way: the processor is too busy for this. Now and then is no harm */
            if (!SWAP(g_job.is, JB_WAITS, JB_FREE)) continue;
            if (++missed >= MISSED) gone("its thread got no time");
            return CHIP_NO;
        }
        if (SWAP(g_job.is, JB_RUNS, JB_LEFT)) { gone(looks ? "late with the proof" : "late with a picture"); return CHIP_LATE; }
    }
    SET(g_job.is, JB_FREE); missed = 0;
    if (is == JB_REFUSED) { gone("the chip refused a picture"); return CHIP_NO; }
    return CHIP_DONE;
}
int rrp_chip_copy(const struct rrp_chip_screen *s, int from, int to) { return order(s, from, to, 0); }

#define LOOKS 32                             /* rows that are compared, the first and the last among them */
int rrp_chip_prove(const struct rrp_chip_screen *s, const uint16_t *fb)
{
    uint16_t a[CHIP_W], b[CHIP_W], was[CHIP_W] = { 0 }; int same = 0, rich = 0;
    if (GET(g_is) != CS_READY || GET(g_pic) != PIC_THERE) return 0;
    #define ROW(i) ((i) * (CHIP_H - 1) / (LOOKS - 1) * CHIP_W)
    for (int i = 0; i < LOOKS; i++) {        /* a screen with hardly anything on it proves nothing */
        int colours = 0; memcpy(a, fb + ROW(i), sizeof a);
        for (int x = 1; x < CHIP_W; x++) colours += a[x] != a[x - 1];
        rich += colours >= 8 && memcmp(a, was, sizeof a); memcpy(was, a, sizeof was);
        memset(g_px + ROW(i), 0x5a, sizeof a);
    }
    if (rich < LOOKS / 4) return 0;
    if (order(s, 0, CHIP_H, 1) != CHIP_DONE) return -1;
    __sync_synchronize();
    for (int i = 0; i < LOOKS; i++) { memcpy(a, fb + ROW(i), sizeof a); memcpy(b, g_px + ROW(i), sizeof b); same += !memcmp(a, b, sizeof a); }
    #undef ROW
    xrr_log("CHIP_SCREEN %s: %d of %d rows are the same, seen by the chip and by the processor; address=0x%08x bytes=%u", same == LOOKS ? "proved" : "another picture",
            same, LOOKS, (unsigned)s->at, (unsigned)s->bytes);
    if (same < LOOKS) gone("the chip sees another screen");
    return same == LOOKS ? 1 : -1;
}

/* ---- the thread ---- */
static void *chip_thread(void *arg)          /* never ends: what the library does when a thread ends is not proven */
{
    (void)arg; xrr_thread_tag("chip", "xrr-chip");
#ifdef __arm__
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);            /* below all of the player's. Not "idle time only": while it holds the library's lock a cover waits for it */
#endif
    if (xrr_thread_set_affinity(2)) xrr_log("CHIP the thread stays on both cores");
    for (;;) {
        const unsigned seen = rrp_nap_seen(&g_bell); const int pic = GET(g_pic);
        run();
        if (pic == PIC_WANTED) fetch(); else if (pic == PIC_BACK) put_back(); else if (!rrp_nap(&g_bell, seen, 60000)) usleep(2000);
    }
    return NULL;
}
static int start(void)                       /* the view's thread */
{
    static int made; pthread_t th; pthread_attr_t a;
    if (made) return 0;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
    made = !pthread_create(&th, &a, chip_thread, NULL);
    pthread_attr_destroy(&a);
    if (!made) gone("no thread");
    return made ? 0 : -1;
}
uint16_t *rrp_chip_double(void)
{
    if (!GET(g_want) || GET(g_is) == CS_GONE) return NULL;
    if (GET(g_pic) == PIC_THERE) return g_px;
    if (GET(g_pic) == PIC_NONE && !start()) { SET(g_pic, PIC_WANTED); rrp_nap_end(&g_bell); }
    return NULL;
}
void rrp_chip_double_back(void)
{
    if (SWAP(g_pic, PIC_THERE, PIC_BACK) || SWAP(g_pic, PIC_WANTED, PIC_BACK)) rrp_nap_end(&g_bell);
}

/* ---- for the log, poll thread ---- */
void rrp_chip_count(int by_chip, uint32_t own_us) { if (by_chip) { ADD(g_n.chip, 1); ADD(g_n.own, own_us); } else { ADD(g_n.cpu, 1); ADD(g_n.cpu_own, own_us); } }
static void say(long s)
{
    const uint32_t chip = TAKE(g_n.chip), cpu = TAKE(g_n.cpu), own = TAKE(g_n.own), cpu_own = TAKE(g_n.cpu_own), wall = TAKE(g_n.wall), worker = TAKE(g_n.worker), longest = TAKE(g_n.longest);
    if (!chip) return;
    xrr_log("CHIP_PICTURES s=%ld by_chip=%u by_processor=%u chip_us=%u longest_us=%u thread_us=%u view_us=%u view_without_us=%u", s, (unsigned)chip, (unsigned)cpu,
            (unsigned)(wall / chip), (unsigned)longest, (unsigned)(worker / chip), (unsigned)(own / chip), (unsigned)(cpu ? cpu_own / cpu : 0));
}
static void chip_poll(void)
{
    static long told; static int dead; const long now = xrr_now_ms(), at = GET(g_asked); const int want = xrr_cfg_on("graphics_chip", 1) && xrr_mods_on();
    if (want != GET(g_want)) { SET(g_want, want); xrr_log("CHIP %s", want ? "on: the graphics chip copies VJ View to the screen" : "off: the processor does all of it"); }
    if (at && now - at > SILENT_MS && GET(g_asked) == at && !dead) { dead = 1; xrr_log("CHIP_DEAD no answer to %s for %ld ms", GET(g_call), now - at); gone("no answer"); }
    if (now - told < STAT_MS) return;
    say((now - told) / 1000); told = now;
}
static int chip_init(void) { return 0; }     /* whether the library is the one we know is looked at when a view asks: the start costs nothing */
static void chip_live(int on) { (void)on; }  /* that there is one lets the menu switch it; chip_poll does it, right after this on the same thread */
/* def_on as chip_poll reads it. Dynamic: always started, follows its setting itself */
const xrr_module xrr_mod_graphics_chip = { "graphics_chip", 1, chip_init, chip_poll, 1, chip_live, NULL };
