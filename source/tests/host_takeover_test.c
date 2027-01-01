/* host_takeover_test.c -- ExtendRR: a step of the poll thread stands for ever, and a spare thread goes on (src/core/xrr_watch.c with the real
 * src/core/xrr_core.c, real threads). Which modules go on, does OFF still work, does the old thread touch nothing when it comes back, and is
 * a step never in two threads at once. Each part is a process of its own: the core starts once. "Five seconds" are half a second here.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "host.h"
#include <sys/wait.h>
#undef XRR_LOG
#undef XRR_CONFIG
#define XRR_LOG "/dev/null"
#define XRR_CONFIG "/nowhere/config"
static void *t_nobody;
#undef A_MM_INSTANCE
#define A_MM_INSTANCE ((uintptr_t)&t_nobody)
#define GETC(v) __atomic_load_n(&(v), __ATOMIC_SEQ_CST)
#define SETC(v, x) __atomic_store_n(&(v), (x), __ATOMIC_SEQ_CST)
#define ADDC(v) __atomic_add_fetch(&(v), 1, __ATOMIC_SEQ_CST)

/* ---- six modules. in[]: how many threads are in this one's steps, together never more than one but for a step that was given up ---- */
enum { A, B, C, D, E, F, N };
static int n_poll[N], n_live[N], n_all[N], is_on[N], stands[N], stands_off[N], n_two, n_in, t_no_spare, t_made;
static pthread_mutex_t t_shared = PTHREAD_MUTEX_INITIALIZER;
static void in_step(int m, int *stand)
{
    if (GETC(*stand)) { while (GETC(*stand)) usleep(500); return; }
    if (ADDC(n_in) > 1) ADDC(n_two);
    __atomic_sub_fetch(&n_in, 1, __ATOMIC_SEQ_CST); (void)m;
}
#define MODULE(X) static void poll_##X(void) { ADDC(n_poll[X]); in_step(X, &stands[X]); }
static int init_ok(void) { return 0; }
MODULE(A) MODULE(B) MODULE(C)
static void poll_D(void) { ADDC(n_poll[D]); pthread_mutex_lock(&t_shared); in_step(D, &stands[D]); pthread_mutex_unlock(&t_shared); }
static void poll_E(void) { ADDC(n_poll[E]); pthread_mutex_lock(&t_shared); pthread_mutex_unlock(&t_shared); }
MODULE(F)
#define LIVE(X) static void live_##X(int on) { ADDC(n_live[X]); if (!on) in_step(X, &stands_off[X]); SETC(is_on[X], on); }
LIVE(A) LIVE(B) LIVE(D) LIVE(E) LIVE(F)
static void all_C(int on) { ADDC(n_all[C]); if (!on) in_step(C, &stands_off[C]); SETC(is_on[C], on); }
static const xrr_module m_a = { "a", 1, init_ok, poll_A, 1, live_A }, m_b = { "b", 1, init_ok, poll_B, 1, live_B }, m_c = { .name = "c", .def_on = 1, .init = init_ok, .poll = poll_C, .all = all_C },
    m_d = { "d", 1, init_ok, poll_D, 1, live_D }, m_e = { "e", 1, init_ok, poll_E, 1, live_E }, m_f = { "f", 1, init_ok, poll_F, 1, live_F };
#define HOST_MODULES &m_a, &m_b, &m_c, &m_d, &m_e, &m_f, NULL
static int core_stands; void xrr_storage_tick(void) { while (GETC(core_stands)) usleep(500); }      /* a step of the core's own */
void rrp_stocktext_read(void) {}
void xrr_at_ready(void) {}
static int t_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *x) { if (ADDC(t_made) > 1 && __atomic_load_n(&t_no_spare, __ATOMIC_ACQUIRE)) return EAGAIN; return pthread_create(t, a, f, x); }
#define pthread_create t_create
#include "host_core.h"
#undef pthread_create
#define XRR_FAULTS
#include "../src/core/xrr_watch.c"
int xrr_called(uintptr_t at) { (void)at; return 0; }
void xrr_where(struct xrr_place *p, int n, char *b, size_t cap) { (void)p; (void)n; (void)b; (void)cap; }

static int until(int *v, int least, int ms) { for (; ms > 0 && GETC(*v) < least; ms -= 2) usleep(2000); return GETC(*v) >= least; }
static int rounds(int m, int n) { return until(&n_poll[m], GETC(n_poll[m]) + n, 8000); }        /* so many more polls of it */
static int off_is(int m, int is, int ms) { for (; ms > 0 && GETC(is_on[m]) != is; ms -= 2) usleep(2000); return GETC(is_on[m]) == is; }
static int logged(const char *w, int ms) { for (; ms > 0 && !log_has(w); ms -= 5) usleep(5000); return log_has(w); }
static void *menu(void *x) { for (;;) { usleep(15000); xrr_watch_look(); } return x; }      /* the menu's thread looks, too */
static void begin(void) { pthread_t th; pthread_create(&th, NULL, menu, NULL); for (int i = 0; i < N; i++) SETC(is_on[i], 1); xrr_stand_after(500); xrr_init(); rounds(F, 2); }

static void one_stands(void)
{
    begin();
    CHECK(rounds(A, 3) && !log_has("POLL_") && !xrr_poll_lost(NULL), "T1 all goes round: nothing is said, nothing is given up");
    SETC(stands[B], 1);
    CHECK(logged("POLL_LOST b (its poll)", 4000) && rounds(A, 2) && rounds(F, 2), "T2 one module's poll stands: the others before and behind it go on");
    CHECK(xrr_poll_lost("b") && !xrr_poll_lost("a") && xrr_poll_lost(NULL) && !xrr_poll_stuck(), "T3 whoever asks hears which one it is, and that the rest goes round");
    int b = GETC(n_poll[B]);
    xrr_cfg_set("a", "off"); xrr_cfg_set("f", "off");
    CHECK(off_is(A, 0, 3000) && off_is(F, 0, 3000), "T4 other modules are switched off as ever");
    xrr_cfg_set("b", "off");
    CHECK(off_is(B, 0, 3000), "T5 so is the one that stands: its switch is another step");
    xrr_cfg_set("a", "on"); xrr_cfg_set("mods", "off");
    CHECK(off_is(C, 0, 3000) && off_is(D, 0, 3000) && off_is(E, 0, 3000), "T6 all mods off reaches everybody");
    xrr_cfg_set("mods", "on");
    CHECK(off_is(C, 1, 3000) && off_is(A, 1, 3000) && !GETC(is_on[F]), "T7 and on again, each as it was set");
    CHECK(GETC(n_poll[B]) == b, "T8 the step that stands is not entered again");
    SETC(stands[B], 0);
    CHECK(logged("POLL_LATE", 3000) && rounds(A, 3) && !GETC(n_two), "T9 it comes back late: the old thread does nothing more, never two of them at work");
    CHECK(rounds(B, 3) && !xrr_poll_lost("b") && !xrr_poll_lost(NULL) && !GETC(n_two), "T10 and its module works again, by the new one");
    SETC(stands[B], 1); for (int i = 0; i < 800 && log_has("POLL_LOST b (its poll)") < 2; i++) usleep(5000);
    CHECK(log_has("POLL_LOST b (its poll)") >= 2 && rounds(A, 2) && xrr_poll_lost("b"), "T10b it stands once more: given up once more"); SETC(stands[B], 0);
}
static void switch_stands(void)
{
    begin();
    SETC(stands_off[B], 1); SETC(stands_off[C], 1); xrr_cfg_set("mods", "off");
    CHECK(logged("POLL_LOST b (its switch)", 4000) && logged("POLL_LOST c (its switch)", 4000), "T11 all mods off, and two modules stand in just that");
    CHECK(off_is(A, 0, 3000) && off_is(D, 0, 3000) && off_is(F, 0, 3000), "T12 all others are off");
    SETC(stands_off[B], 0); SETC(stands_off[C], 0); logged("POLL_LATE", 3000); rounds(A, 2);
    xrr_cfg_set("mods", "on");
    CHECK(off_is(A, 1, 3000) && off_is(F, 1, 3000) && off_is(B, 1, 3000) && off_is(C, 1, 3000) && !GETC(n_two), "T13 and come back, those two as well once they were through");
}
static void core_step(void)
{
    begin(); SETC(core_stands, 1);
    CHECK(logged("POLL_LOST core: STORAGE line", 4000) && rounds(A, 2) && !xrr_poll_lost("a"), "T25 a step of the core's own stands: every module goes on");
    xrr_cfg_set("mods", "off");
    CHECK(off_is(A, 0, 3000) && off_is(C, 0, 3000), "T26 and all mods off reaches them");
}
static void a_lock(void)
{
    begin();
    SETC(stands[D], 1);
    CHECK(logged("POLL_LOST d (its poll)", 4000) && logged("POLL_LOST e (its poll)", 4000) && rounds(A, 2) && rounds(F, 2), "T14 it stands with a lock in its hand, the next one waits for it: both are given up, the rest goes on");
    xrr_cfg_set("mods", "off");
    CHECK(off_is(D, 0, 3000) && off_is(E, 0, 3000) && off_is(A, 0, 3000), "T15 and all mods off reaches everybody");
}
static void too_many(void)
{
    begin();
    SETC(stands[A], 1); logged("POLL_LOST a", 4000); SETC(stands[B], 1); logged("POLL_LOST b", 4000); SETC(stands[C], 1); logged("POLL_LOST c", 4000); SETC(stands_off[A], 1); xrr_cfg_set("a", "off"); logged("POLL_LOST a (its switch)", 4000);
    CHECK(log_has("POLL_NEW") >= 3 && rounds(F, 2) && !xrr_poll_stuck(), "T16 four times another thread goes on");
    SETC(stands[F], 1);
    CHECK(logged("POLL_STUCK for good", 4000) && xrr_poll_stuck() >= 0 && xrr_poll_lost("a"), "T17 not a fifth time: then it stands for good, and that is said");
    for (int i = 0; i < 700 && !xrr_poll_stuck(); i++) usleep(5000);
    CHECK(xrr_poll_stuck() && xrr_poll_lost("nobody"), "T18 whoever asks hears it, for every module");
    SETC(stands[F], 0);
    CHECK(rounds(F, 2) && logged("POLL_BACK", 3000) && !xrr_poll_stuck(), "T19 it goes on after all: said, and nobody is stuck");
}
static void no_thread(void)
{
    __atomic_store_n(&t_no_spare, 1, __ATOMIC_RELEASE); begin();
    CHECK(log_has("POLL_SPARE") == 1 && rounds(A, 2), "T20 no spare thread to be had: said once, all works");
    SETC(stands[B], 1);
    CHECK(logged("POLL_STUCK for good", 4000), "T21 then a step that stands is the end of it, as before");
    SETC(stands[B], 0); rounds(A, 2); __atomic_store_n(&t_no_spare, 0, __ATOMIC_RELEASE); later(11000);
    CHECK(until(&g_spare, 1, 8000) && rounds(A, 2), "T22 it is tried again later");
    SETC(stands[B], 1);
    CHECK(logged("POLL_LOST b", 4000) && rounds(A, 2), "T23 and from then on somebody can take over");
}
/* It comes back in the very moment in which it is given up, again and again: one of the two gets its way, never both */
static void at_once(void)
{
    begin();
    static unsigned r = 1; int late = 0;
    for (int i = 0; i < 24; i++) {
        const int l = log_has("POLL_LOST b");
        SETC(stands[B], 1); for (int k = 0; k < 4000 && STEP(GET(g_at)) != ST_POLL + 2 * B; k++) usleep(500);
        r = r * 1103515245u + 12345u; usleep(480000 + (r >> 16) % 32768 * 12);
        SETC(stands[B], 0); rounds(A, 1);
        if (log_has("POLL_LOST b") > l) { late++; xrr_stand_again(); }
    }
    printf("     given up %d times of 24\n", late);
    CHECK(late && late < 24, "T24a some of the 24 times it was given up, some not");
    CHECK(!GETC(n_two) && rounds(F, 3), "T24 it comes back in the moment in which it is given up: never two threads at work, and one always goes on");
}
static void part(void (*f)(void))
{
    fflush(stdout); int st = 0; const pid_t p = fork();
    if (!p) { alarm(120); checks = fails = 0; f(); printf("PART %d %d\n", checks, fails); fflush(stdout); _exit(fails ? 1 : 0); }
    waitpid(p, &st, 0); checks++; if (!WIFEXITED(st) || WEXITSTATUS(st)) { fails++; printf("FAIL a part ended with %d\n", st); }
}
int main(void) { part(one_stands); part(switch_stands); part(core_step); part(a_lock); part(too_many); part(no_thread); part(at_once); RESULT(); }
