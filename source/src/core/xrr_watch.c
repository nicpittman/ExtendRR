/* xrr_watch.c -- ExtendRR core: does the poll thread still go round, and if not, who goes on?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every module's switches and poll run on one thread (xrr_core.c), one after the other. In December 2026 it stood still for good on the
 * player, and the log could not say where: all else went on, but nothing was switched off any more, no test and no game began.
 *
 * So it counts its steps, and others look at the count: a spare thread that does nothing else, the menu's and CDJ View's. If it has not
 * moved for STUCK_MS the log says where it stands: the module, what the kernel says of the thread, and who called whom on its stack. Then
 * the spare thread takes its place: settings, switches and every other module's poll go on. The step the old one stands in is left out
 * for as long as it stands, whoever asks for it hears that (xrr_poll_lost). The old thread is not ended, woken or sent a signal. If it ever comes
 * back it asks before it writes anything (xrr_watch_go), hears that it is not wanted any more, lets its step in again and sleeps from then on.
 *
 * MOST times until power off; and not without a spare thread. After that it stands for good (xrr_poll_stuck), as it did before.
 *
 * STUCK_MS. MEASURED on the player: of 3592 times that the CPU line was due, 28 hours of play and tests with two to four decks, the
 * latest came 2.2 s late, the next 1.6 s; the longest single round had 0.78 s. A slow stick and a heavy load are in that.
 *
 * No lock of ours anywhere in here: the thread that stands may have any of them.
 */
#include <signal.h>
#include "xrr.h"
#include "xrr_guard.h"
#include "../platform/nap.h"

#define LOOK_MS  200
#define STUCK_MS 5000
#define GAP_MS   3000                            /* nobody has looked for so long: then the whole player may have stood, and it is counted anew */
#define MOST     4                               /* two modules that share a lock, each with its poll and its switch */
#define AGAIN_MS 10000                           /* no thread to be had for a spare one: so long until it is tried again */
#define SAYS     8                               /* so often until power off */
#define DEEP     65536                           /* so much of the stack is looked through */

#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define PUT(v, x) __atomic_store_n(&(v), x, __ATOMIC_RELEASE)

/* One word says all: which step (8 bits), how many before it (20), and the how-manieth poll thread it is (4). It is changed in one go, by the
 * poll thread from step to step, by who gives it up to the next thread's number. So exactly one of the two gets its way. */
#define STEP(w)   ((int)((w) & 0xff))
#define COUNT(w)  ((w) & 0x0fffff00u)
#define THREAD(w) ((w) & 0xf0000000u)
static unsigned g_at;
static int g_tid;                                /* the poll thread's, 0 = none has begun */
static struct { const char *who; int step; unsigned thread; int back; } g_gone[MOST]; static int g_ngone;      /* given up */
static int g_spare; static unsigned g_next; static rrp_nap_t g_nap;                 /* there is a spare thread; what it begins with, 0 = not needed yet; it sleeps here */
static long g_tried;
static const char *g_task = "/proc/self/task";   /* the tests have one of their own */
static long g_looked; static int g_busy;         /* one looks at a time */
static struct { unsigned at; long since; int told, says; } W;            /* of the one that looks */
static int g_stuck;                              /* s */
static const char *name_of(int step, const char **part) { *part = ""; return xrr_step_name ? xrr_step_name(step, part) : "core"; }

#ifdef XRR_FAULTS                                /* only in the library of the tests: a step that stands until it is let go */
static const char *g_order; static int g_order_poll, g_short = STUCK_MS;
__attribute__((used, noinline)) static int xrr_stand_order(const char *who, int poll) { g_order_poll = poll; PUT(g_order, who); return 0; }
__attribute__((used, noinline)) static int xrr_stand_after(int ms) { g_short = ms; return 0; }
__attribute__((used, noinline)) static int xrr_stand_again(void) { PUT(g_ngone, 0); return 0; }      /* as after power off */
static void ordered(int step)
{
    const char *part, *who = name_of(step, &part), *o = GET(g_order);
    while (o && step >= 16 && (step & 1) == g_order_poll && !strcmp(o, who)) { usleep(5000); o = GET(g_order); }
}
#undef STUCK_MS
#define STUCK_MS g_short
#else
#define ordered(step) (void)0
#endif

/* ---- the poll thread's part: no clock, no file ---- */
int xrr_watch_gone(int step)
{
    for (int i = 0, n = GET(g_ngone); i < n; i++) if (g_gone[i].step == step && !GET(g_gone[i].back)) return 1;
    return 0;
}
int xrr_watch_go(unsigned *my, int step)
{
    unsigned was = *my; const unsigned to = THREAD(was) | COUNT(was + 0x100u) | (unsigned)step;
    if (step && xrr_watch_gone(step)) return 0;
    if (!__atomic_compare_exchange_n(&g_at, &was, to, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return -1;
    *my = to;
    ordered(step);
    return GET(g_at) == to ? 1 : -1;
}
int  xrr_watch_wants(void) { return !GET(g_spare) && GET(g_ngone) < MOST && (!g_tried || xrr_now_ms() - g_tried >= AGAIN_MS); }
void xrr_watch_spare(int rc)
{
    static int said;
    g_tried = xrr_now_ms(); if (!g_tried) g_tried = 1;
    if (rc && !said++) xrr_log("POLL_SPARE no spare thread for the poll thread (%d): tried again every %d s", rc, AGAIN_MS / 1000);
}
void xrr_watch_begin(unsigned *my, int spare)
{
    if (spare) {
        if (__atomic_exchange_n(&g_spare, 1, __ATOMIC_ACQ_REL)) for (;;) pause();      /* never two */
        for (;;) {
            const unsigned seen = rrp_nap_seen(&g_nap);
            if (GET(g_next)) break;
            if (!rrp_nap(&g_nap, seen, LOOK_MS + 5)) usleep(LOOK_MS * 1000);
            xrr_watch_look();
        }
        *my = g_next; PUT(g_next, 0); g_tried = 0;
        syscall(SYS_prctl, 15 /* PR_SET_NAME */, (unsigned long)"xrr-mem", 0UL, 0UL, 0UL);
    } else *my = GET(g_at);
    PUT(g_tid, (int)syscall(SYS_gettid));
    if (spare) { PUT(g_spare, 0); xrr_log("POLL_NEW thread %d goes on with the settings and all other modules (%d of %d times)", g_tid, GET(g_ngone), MOST); }
}
/* The thread that was given up is through with its step after all (a stick that did not answer for so long, for example): the step may be entered
 * again, by the thread that goes round now. This one sleeps from here on. It may be here before the entry is: it was in that very moment */
void xrr_watch_late(unsigned my)
{
    const char *part, *who = name_of(STEP(my), &part); int in = 0;
    for (int k = 0; k < 200 && !in; k++) {
        for (int i = 0, n = GET(g_ngone); i < n && !in; i++) if (g_gone[i].thread == THREAD(my)) { PUT(g_gone[i].back, 1); in = 1; }
        if (!in) usleep(10000);
    }
    xrr_log("POLL_LATE %s%s came back after all%s", who, part, in ? ": it works again" : ", and stays off until power off");
    for (;;) pause();
}

/* ---- for everybody ---- */
int xrr_poll_stuck(void) { return GET(g_stuck); }
int xrr_poll_lost(const char *module)
{
    const int n = GET(g_ngone);
    if (GET(g_stuck)) return 1;
    for (int i = 0; i < n; i++) if (!GET(g_gone[i].back) && (!module || !strcmp(g_gone[i].who, module))) return 1;
    return 0;
}

/* ---- where does it stand ---- */
static const char *told(int tid, const char *what, char *b, size_t cap)      /* a line of /proc, or a word for "it is not there" */
{
    char path[160]; snprintf(path, sizeof path, "%s/%d/%s", g_task, tid, what);
    const int fd = open(path, O_RDONLY | O_CLOEXEC); const ssize_t n = fd < 0 ? -1 : read(fd, b, cap - 1);
    if (fd >= 0) close(fd);
    if (n <= 0) return "not told";
    b[n] = 0;
    for (char *p = b; *p; p++) if (*p == '\n') { *p = 0; break; }
    return *b ? b : "not told";
}
static uintptr_t number(const char *s, int field)       /* the n-th word from 0, decimal or 0x.. */
{
    uintptr_t v = 0; int hex;
    for (; field; field--) { while (*s && *s != ' ') s++; while (*s == ' ') s++; }
    if ((hex = s[0] == '0' && s[1] == 'x')) s += 2;
    for (int d; (d = *s >= '0' && *s <= '9' ? *s - '0' : hex && *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : -1) >= 0; s++) v = v * (hex ? 16u : 10u) + (unsigned)d;
    return v;
}
static size_t name(char *o, size_t cap, const struct xrr_place *p)
{
    const int n = p->end ? snprintf(o, cap, " %s+0x%lx", p->file, (unsigned long)(p->at - p->start + p->off)) : snprintf(o, cap, " 0x%lx", (unsigned long)p->at);
    return n < 0 ? 0 : (size_t)n < cap ? (size_t)n : cap - 1;
}
/* The return addresses on its stack, the innermost first: in the player, in us, in the C library. Some are left over from calls before */
__attribute__((no_sanitize_address, no_sanitize_thread))
static void calls(const char *tag, uintptr_t sp, uintptr_t pc)
{
    char room[1024]; char o[420]; size_t at = 0; int n = 0;
    struct xrr_place p[6]; memset(p, 0, sizeof p);
    p[0].at = pc; p[1].at = sp; p[2].at = (uintptr_t)xrr_called; p[3].at = A_MM_CALLONMSG; p[4].at = (uintptr_t)pthread_mutex_lock; p[5].at = (uintptr_t)usleep;
    xrr_where(p, 6, room, sizeof room);
    at = name(o, sizeof o, &p[0]);
    if (!(p[1].can & 1)) { xrr_log("%s at%s; its stack cannot be read", tag, o); return; }
    uintptr_t s = sp & ~(uintptr_t)(sizeof s - 1), end = p[1].end - s > DEEP ? s + DEEP : p[1].end;
    for (; s + sizeof s <= end && n < 14 && at < sizeof o - 60; s += sizeof s) {
        uintptr_t w; memcpy(&w, (const void *)s, sizeof w);
        for (int i = 2; i < 6; i++) if (p[i].can & 2 && w >= p[i].start + 4 && w < p[i].end && xrr_called(w)) {
            struct xrr_place q = p[i]; q.at = w; at += name(o + at, sizeof o - at, &q); n++; break;
        }
    }
    xrr_log("%s at%s", tag, o);
}
/* For any thread that does not go on: also the sound guard's (mods/sound/sound.c). tag: the first word of its lines */
void xrr_stands_at(const char *tag, int tid, const char *story)
{
    char wchan[64], call[160], stat[400]; const char *c = told(tid, "syscall", call, sizeof call), *s = told(tid, "stat", stat, sizeof stat), *r = strrchr(s, ')');
    s = r && r[1] ? r + 2 : s;                   /* from the state on: field 3 */
    xrr_log("%s thread %d %s: the kernel waits in %s, system call %s", tag, tid, story, told(tid, "wchan", wchan, sizeof wchan), c);
    xrr_log("%s stat from its state on: %.200s.", tag, s);
    const int there = c[0] >= '0' && c[0] <= '9';      /* "nr six arguments sp pc"; else fields 29 and 30 of stat, if the kernel tells them */
    const uintptr_t sp = there ? number(c, 7) : r ? number(s, 26) : 0, pc = there ? number(c, 8) : r ? number(s, 27) : 0;
    if (sp) calls(tag, sp, pc); else xrr_log("%s where its stack is, the kernel does not tell", tag);
}
static void say(unsigned at, long ms)
{
    char story[160]; const char *part, *in = name_of(STEP(at), &part);
    snprintf(story, sizeof story, "has not gone on for %ld ms, in %s%s", ms, in, part);
    xrr_stands_at("POLL_STUCK", GET(g_tid), story);
}
/* The spare thread takes its place. 0 = there is none, or it was the last time: it stands for good */
static int give_up(unsigned at)
{
    const int n = GET(g_ngone); const char *part, *who = name_of(STEP(at), &part); const unsigned to = THREAD(at) + 0x10000000u;
    if (n >= MOST || !GET(g_spare) || GET(g_next)) return 0;
    if (!__atomic_compare_exchange_n(&g_at, &at, to, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;      /* it goes on in this very moment */
    g_gone[n].who = who; g_gone[n].step = STEP(at) ? STEP(at) : -1; g_gone[n].thread = THREAD(at); PUT(g_gone[n].back, 0); PUT(g_ngone, n + 1);
    xrr_log("POLL_LOST %s%s is given up until it comes back", who, part);
    PUT(g_next, to); rrp_nap_end(&g_nap);
    return 1;
}

void xrr_watch_look(void)
{
    long now = xrr_now_ms(), was = GET(g_looked);
    if (!GET(g_tid) || (was && now - was < LOOK_MS) || __atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQ_REL)) return;
    const unsigned at = GET(g_at);
    if (at != W.at || !W.since || (was && now - was > GAP_MS)) {
        if (W.told && at != W.at) { if (THREAD(at) == THREAD(W.at)) xrr_log("POLL_BACK the poll thread goes on after %ld s", (now - W.since) / 1000); W.told = 0; }
        if (!W.told) W.since = now ? now : 1;
        W.at = at;
        if (!W.told) PUT(g_stuck, 0);
    } else if (now - W.since >= STUCK_MS) {
        if (!W.told) { W.told = 1; if (W.says++ < SAYS) say(at, now - W.since); }
        if (!give_up(at)) {
            if (!GET(g_stuck)) xrr_log("POLL_STUCK for good: nobody can take its place. What needs it does not work any more: modules on and off, tests, games, films");
            PUT(g_stuck, (int)((now - W.since) / 1000));
        }
    }
    PUT(g_looked, now ? now : 1); PUT(g_busy, 0);
}
