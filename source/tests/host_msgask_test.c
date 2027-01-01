/* host_msgask_test.c -- ExtendRR: src/platform/msgask.c, nobody of ours waits for the player's message thread without an end. See tests/host.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in is a real thread that takes one call after the other, as the player's does. It can be held before it takes a call and in
 * the middle of one. Then everybody asks: a poll thread, a menu, one with an array on its stack that is gone when the answer comes.
 */
#include "host.h"
#include "../src/abi/rr108.h"
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
static void *t_mm;
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg);
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_onmsg)
static pthread_t t_msg; static int t_is_there, t_ends;
int xrr_is_msg_thread(void) { return t_is_there && pthread_equal(pthread_self(), t_msg); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
#include "../src/platform/msgask.c"

/* ---- the player's message thread ---- */
static pthread_mutex_t q_mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t q_cv = PTHREAD_COND_INITIALIZER;
static struct { void *(*fn)(void *); void *arg; int full, done; } Q;
static int q_held, q_refuses;                    /* it does not come round; it is ending and takes nothing more */
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg)
{
    (void)mm;
    if (__atomic_load_n(&q_refuses, __ATOMIC_SEQ_CST)) return NULL;
    pthread_mutex_lock(&q_mx);
    Q.fn = fn; Q.arg = arg; Q.full = 1; Q.done = 0; pthread_cond_broadcast(&q_cv);
    while (!Q.done) pthread_cond_wait(&q_cv, &q_mx);           /* without an end, as the player's */
    pthread_mutex_unlock(&q_mx);
    return NULL;
}
static void *th_msg(void *arg)
{
    pthread_mutex_lock(&q_mx);
    for (;;) {
        while ((!Q.full || q_held) && !t_ends) pthread_cond_wait(&q_cv, &q_mx);
        if (t_ends) break;
        Q.full = 0; pthread_mutex_unlock(&q_mx); Q.fn(Q.arg); pthread_mutex_lock(&q_mx);
        Q.done = 1; pthread_cond_broadcast(&q_cv);
    }
    pthread_mutex_unlock(&q_mx);
    return arg;
}
static void hold(int on) { pthread_mutex_lock(&q_mx); q_held = on; pthread_cond_broadcast(&q_cv); pthread_mutex_unlock(&q_mx); }

/* ---- what is asked ---- */
static int n_ran, n_wrong, n_order[64], n_in, n_let;
static int ran(void) { return __atomic_load_n(&n_ran, __ATOMIC_SEQ_CST); }
static void *count(void *arg)
{
    if (!pthread_equal(pthread_self(), t_msg)) __atomic_add_fetch(&n_wrong, 1, __ATOMIC_SEQ_CST);
    const int n = ran(); if (n < 64) n_order[n] = (int)(intptr_t)arg;
    __atomic_add_fetch(&n_ran, 1, __ATOMIC_SEQ_CST);
    return NULL;
}
static void *in_the_middle(void *arg)            /* it begins and stays there until it is let go */
{
    __atomic_store_n(&n_in, 1, __ATOMIC_SEQ_CST);
    while (!__atomic_load_n(&n_let, __ATOMIC_SEQ_CST)) usleep(1000);
    return count(arg);
}
struct few { int a, b, sum; };
static void *add(void *arg) { struct few *f = arg; f->sum = f->a + f->b; count(NULL); return NULL; }
static void *add_late(void *arg) { in_the_middle(NULL); return add(arg); }
static void *again(void *arg) { (void)arg; return (void *)(intptr_t)(rrp_ask("from in there", count, (void *)77, RRP_ASK_MS) == RRP_DONE ? 1 : 2); }
static void *again_in(void *arg) { *(int *)arg = (int)(intptr_t)again(NULL); return NULL; }
static int g_again;
static int wait_for(int n) { for (int i = 0; i < 3000 && ran() < n; i++) usleep(1000); return ran() == n; }
static int all_free(void) { for (int t = 0; t < 2000; t++) { int n = 0; for (int i = 0; i < JOBS; i++) n += GET(g_j[i].state) == FREE; if (n == JOBS) return 1; usleep(1000); } return 0; }
static int lines(void) { pthread_mutex_lock(&h_mx); const int n = h_nlog; pthread_mutex_unlock(&h_mx); return n; }
static long took(long from) { return xrr_now_ms() - from; }

/* many at once */
static int n_yes[4], n_no[4];
static void *th_asks(void *arg)
{
    const int me = (int)(intptr_t)arg;
    for (int i = 0; i < 200; i++) {
        struct few f = { me * 1000, i, -1 };
        const int r = me == 3 ? rrp_ask("again and again", count, NULL, 0) : rrp_ask_with("a sum", add, &f, sizeof f, RRP_ASK_MS);
        if (me == 3) { if (r != RRP_LATER && r != RRP_NO_ANSWER) n_no[me]++; else n_yes[me]++; usleep(200); }
        else if (r == RRP_DONE && f.sum == me * 1000 + i) n_yes[me]++; else n_no[me]++;
    }
    return NULL;
}
static void on_a_stack_that_goes(int late)       /* what it asked with is overwritten before the answer comes */
{
    struct few f = { 20, 22, -1 };
    const int r = rrp_ask_with("somebody who gave up", late ? add_late : add, &f, sizeof f, 150);
    CHECK(r == (late ? RRP_UNSURE : RRP_NO_ANSWER) && f.sum == -1, late ? "A9 it had begun: not sure, and nothing is written" : "A5 no answer in time: said so, and nothing is written");
    memset(&f, 0x55, sizeof f); __asm__ volatile("" : : "r"(&f) : "memory");
}

int main(void)
{
    int n; long t; struct few f = { 3, 4, 0 };
    CHECK(rrp_ask("nobody there", count, NULL, 100) == RRP_NO_ANSWER && !ran(), "A0 the player has no message thread yet: no, and nothing is run");
    t_mm = &t_mm; pthread_create(&t_msg, NULL, th_msg, NULL); t_is_there = 1;
    CHECK(rrp_ask("a menu row", count, (void *)1, RRP_ASK_MS) == RRP_DONE && ran() == 1 && !n_wrong, "A1 done, on the message thread");
    CHECK(rrp_ask_with("a sum", add, &f, sizeof f, RRP_ASK_MS) == RRP_DONE && f.sum == 7, "A2 a few words there and back");
    CHECK(rrp_ask("a menu row", again_in, &g_again, RRP_ASK_MS) == RRP_DONE && g_again == 1 && !n_wrong, "A3 asked from the message thread itself: at once, it does not wait for itself");
    CHECK(!lines() && all_free(), "A4 no line about any of this, and every place is given back");

    /* it does not come round: nobody hangs, the log says who asked */
    hold(1); n = ran(); t = xrr_now_ms();
    on_a_stack_that_goes(0);
    CHECK(took(t) >= 140 && took(t) < 1000, "A6 it waited as long as it said, no longer");
    for (int i = 0; i < 40 && !log_has("MSG_STANDS"); i++) { rrp_ask("the poll", count, (void *)5, 0); usleep(50000); }
    CHECK(log_has("MSG_STANDS") && log_has("asked by: somebody who gave up."), "A7 the log says that it stands and who asked");
    t = xrr_now_ms(); int no = 0;
    for (int i = 0; i < 100; i++) no += rrp_ask("the menu", count, (void *)6, RRP_ASK_MS) == RRP_NO_ANSWER && rrp_ask("the poll", count, (void *)5, 0) == RRP_NO_ANSWER;
    CHECK(no == 100 && took(t) < 1000 && lines() == 1, "A7 while it stands everybody else has a no at once, without a line for each");
    t = xrr_now_ms(); no = 0;
    for (int i = 0; i < 20; i++) no += rrp_ask("off", count, (void *)8, RRP_ASK_MS + RRP_LATE) == RRP_LATER;
    CHECK(no == 20 && took(t) < 1000 && ran() == n, "A8 what may come late is taken once, and nobody waits for it either");
    hold(0);
    CHECK(wait_for(n + 2) && n_order[n] == 5 && n_order[n + 1] == 8 && all_free(), "A8 it comes back: what was given up is not run, the poll's one question and the late one are, once and in order");
    usleep(50000);
    CHECK(ran() == n + 2 && lines() == 2 && log_has("MSG_BACK"), "A8 and the log says that it goes on");
    CHECK(rrp_ask("a menu row", count, (void *)1, RRP_ASK_MS) == RRP_DONE, "A8 and all is as before");

    /* it stands in the middle of one */
    n_let = 0; n_in = 0; n = ran();
    on_a_stack_that_goes(1);
    CHECK(__atomic_load_n(&n_in, __ATOMIC_SEQ_CST) == 1, "A9 it was really in there");
    __atomic_store_n(&n_let, 1, __ATOMIC_SEQ_CST);
    CHECK(wait_for(n + 2) && all_free(), "A10 it ends late: its answer is written nowhere but in its own place, and that is free again");

    /* it is ending: the player's call comes back without having run it */
    __atomic_store_n(&q_refuses, 1, __ATOMIC_SEQ_CST); n = ran(); t = xrr_now_ms();
    CHECK(rrp_ask("too late", count, NULL, RRP_ASK_MS) == RRP_NO_ANSWER && ran() == n && took(t) < 1000 && all_free(), "A11 the player does not take it any more: no, at once");
    __atomic_store_n(&q_refuses, 0, __ATOMIC_SEQ_CST);

    /* four at once */
    pthread_t th[4]; for (int i = 0; i < 4; i++) pthread_create(&th[i], NULL, th_asks, (void *)(intptr_t)i);
    for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
    CHECK(!n_no[0] && !n_no[1] && !n_no[2] && !n_no[3] && n_yes[0] + n_yes[1] + n_yes[2] + n_yes[3] == 800 && all_free() && !n_wrong, "A12 four ask at the same time: each has its own answer");
    CHECK(lines() == 2, "A13 and no more lines");
    pthread_mutex_lock(&q_mx); t_ends = 1; pthread_cond_broadcast(&q_cv); pthread_mutex_unlock(&q_mx); pthread_join(t_msg, NULL);
    RESULT();
}
