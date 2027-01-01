/* msgask.c -- ExtendRR platform: work for the player's message thread, without an endless wait. See msgask.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A place in g_j goes FREE -> MADE (who asks fills it in) -> WAITS -> RUNS (the message thread has it) -> DONE; or WAITS -> GONE: not
 * run, and it never will be. Two hold it, who asks and our thread, and the second one to let go gives it back: so what is in it stays
 * where it is until the player's call has really returned, however late. No lock: the message thread is the player's.
 */
#include "../core/xrr.h"
#include "msgask.h"
#include "nap.h"

#define JOBS      16
#define STANDS_MS 1500                           /* so long out, and it counts as standing */
#define SAYS      20                             /* pairs of lines until power off */

#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define PUT(v, x) __atomic_store_n(&(v), x, __ATOMIC_RELEASE)
static int turn(int *v, int from, int to) { return __atomic_compare_exchange_n(v, &from, to, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); }

enum { FREE, MADE, WAITS, RUNS, DONE, GONE };
static struct job {
    int state, held; unsigned nr;                /* nr: from 1, in this order they are asked */
    const char *who; void *(*fn)(void *); void *arg;
    uint64_t data[3];
    rrp_nap_t nap;                               /* who asks sleeps here */
} g_j[JOBS];
static unsigned g_nr;
static rrp_nap_t g_work;
static const char *g_who; static long g_since;   /* the one that is out: since when (0 = none), below 0 = the log has said that it stands */

static void let_go(struct job *j) { if (!__atomic_sub_fetch(&j->held, 1, __ATOMIC_ACQ_REL)) PUT(j->state, FREE); }

static void *run(void *p)                        /* the message thread */
{
    struct job *j = p;
    if (!turn(&j->state, WAITS, RUNS)) return NULL;       /* nobody wants it any more */
    j->fn(j->arg);
    PUT(j->state, DONE);
    rrp_nap_end(&j->nap);
    return NULL;
}

/* ---- our thread ---- */
static void out(struct job *j)
{
    static unsigned n; void *mm = *(void *volatile *)(uintptr_t)A_MM_INSTANCE; const long now = xrr_now_ms();
    PUT(g_who, j->who); PUT(g_since, now > 0 ? now : 1);
    if (mm) CALL(fn_callonmsg, A_MM_CALLONMSG)(mm, run, j);        /* waits for it, however long */
    if (__atomic_exchange_n(&g_since, 0, __ATOMIC_ACQ_REL) < 0 && n++ < SAYS) xrr_log("MSG_BACK the player's message thread goes on after %ld ms (%s)", xrr_now_ms() - now, j->who);
    if (turn(&j->state, WAITS, GONE)) rrp_nap_end(&j->nap);        /* it came back and did not take it: it is ending */
}
static void *asker(void *arg)
{
    (void)arg;
    xrr_thread_tag("msgask", "xrr-msgask");
    for (unsigned next = 1;;) {
        const unsigned seen = rrp_nap_seen(&g_work); struct job *j = NULL;
        for (int i = 0; i < JOBS && !j; i++) if (GET(g_j[i].nr) == next) j = &g_j[i];
        const int s = j ? GET(j->state) : MADE;
        if (s == WAITS || s == GONE) { if (s == WAITS) out(j); let_go(j); next++; continue; }
        if (!rrp_nap(&g_work, seen, 60000)) usleep(1000);
    }
    return NULL;
}
static int there(void)
{
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER; static int up, said; pthread_t t; pthread_attr_t a;
    if (GET(up)) return 1;
    pthread_mutex_lock(&one);
    if (!up) {
        pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 64 * 1024);
        if (!pthread_create(&t, &a, asker, NULL)) PUT(up, 1); else if (!said++) xrr_log("MSG_REFUSED no thread to ask the player's message thread");
        pthread_attr_destroy(&a);
    }
    pthread_mutex_unlock(&one);
    return GET(up);
}
void rrp_ask_ready(void) { there(); }

/* ---- who asks ---- */
static int stands(void)                          /* 1 = the one that is out has been for too long. The first who sees it says so */
{
    static unsigned n; long since = GET(g_since);
    if (since < 0) return 1;
    if (!since || xrr_now_ms() - since < STANDS_MS) return 0;
    const char *who = GET(g_who); const long from = since;
    if (!__atomic_compare_exchange_n(&g_since, &since, -from, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return since < 0;      /* back in this moment, or somebody else says it */
    if (n++ < SAYS) xrr_log("MSG_STANDS the player's message thread has not answered for %ld ms, asked by: %s. ExtendRR does not wait for it", xrr_now_ms() - from, who);
    return 1;
}
/* The same question is there and has not been asked yet. WAITS is put there once more in place of only read: so fn sees what its owner has
 * written before it came here */
static int queued(void *(*fn)(void *), void *arg)
{
    for (int i = 0; i < JOBS; i++) if (GET(g_j[i].fn) == fn && GET(g_j[i].arg) == arg && turn(&g_j[i].state, WAITS, WAITS)) return 1;
    return 0;
}
static int ask(const char *who, void *(*fn)(void *), void *arg, void *data, size_t n, int wait)
{
    if (xrr_is_msg_thread() > 0) { fn(data ? data : arg); return RRP_DONE; }
    const int late = wait >= RRP_LATE, no = stands(); struct job *j = NULL;
    if (late) wait -= RRP_LATE;
    if (no && !late) return RRP_NO_ANSWER;
    if (no) wait = 0;
    if (!wait && !data && queued(fn, arg)) return RRP_LATER;
    if (n > sizeof j->data || !there()) return RRP_NO_ANSWER;
    for (int i = 0; i < JOBS && !j; i++) if (turn(&g_j[i].state, FREE, MADE)) j = &g_j[i];
    if (!j) return RRP_NO_ANSWER;
    if (data) memcpy(j->data, data, n);
    PUT(j->who, who); PUT(j->fn, fn); PUT(j->arg, data ? (void *)j->data : arg); PUT(j->held, wait ? 2 : 1);
    PUT(j->nr, __atomic_add_fetch(&g_nr, 1, __ATOMIC_ACQ_REL));
    PUT(j->state, WAITS); rrp_nap_end(&g_work);
    if (!wait) return RRP_LATER;
    const long end = xrr_now_ms() + wait; int s, is;
    for (;;) {
        const unsigned seen = rrp_nap_seen(&j->nap); s = GET(j->state);
        const long left = end - xrr_now_ms();
        if (s == DONE || s == GONE || left <= 0) break;
        if (!rrp_nap(&j->nap, seen, (int)left)) usleep(1000);
    }
    if (s != DONE && s != GONE) {
        stands();                                /* says it, if it is this one or the one before it that stands */
        if (!late && turn(&j->state, WAITS, GONE)) s = GONE; else s = GET(j->state);
    }
    is = s == DONE ? RRP_DONE : s == GONE ? RRP_NO_ANSWER : late ? RRP_LATER : RRP_UNSURE;
    if (data && is == RRP_DONE) memcpy(data, j->data, n);
    let_go(j);
    return is;
}
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int wait_ms) { return ask(who, fn, arg, NULL, 0, wait_ms); }
int rrp_ask_with(const char *who, void *(*fn)(void *), void *data, size_t n, int wait_ms) { return ask(who, fn, NULL, data, n, wait_ms); }
