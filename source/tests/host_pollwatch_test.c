/* host_pollwatch_test.c -- ExtendRR: the watch over the poll thread (src/core/xrr_watch.c). A thread stands in a module and never comes back:
 * is it said once, with the module and what the kernel says of it, is it said again when it goes on, and is nothing said without need.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include <signal.h>
#include <sys/stat.h>
#include "host.h"
static long t_ms = 1000;
static long t_now(void) { return t_ms; }
#define xrr_now_ms t_now
#include "../src/core/xrr_watch.c"
static const char *t_in; const char *xrr_step_name(int step, const char **part) { *part = ""; return step ? t_in : "core"; }
static unsigned t_my;
static void turn(const char *who) { static int first; if (!first++) xrr_watch_begin(&t_my, 0); t_in = who; xrr_watch_go(&t_my, who ? 17 : 0); }      /* the poll thread begins with this one */

static char T[100];
static uintptr_t t_deep[8];                       /* a stack with return addresses on it */
static int t_can = 3;
int xrr_called(uintptr_t at) { return !(at & 3); }
void xrr_where(struct xrr_place *p, int n, char *b, size_t cap)
{
    (void)b; (void)cap;
    for (int i = 0; i < n; i++) {
        p[i].start = i == 1 ? (uintptr_t)t_deep : p[i].at & ~(uintptr_t)4095; p[i].end = i == 1 ? (uintptr_t)(t_deep + 8) : p[i].start + 4096; p[i].can = (uint8_t)(i == 1 ? t_can & 1 : 3);
        snprintf(p[i].file, sizeof p[i].file, i == 3 ? "rbp" : i == 2 ? "ours.so" : "lib.so");
    }
}
static void file(const char *name, const char *text)
{
    char p[200]; snprintf(p, sizeof p, "%s/%d/%s", T, g_tid, name); FILE *f = fopen(p, "w"); if (f) { fputs(text, f); fclose(f); }
}
static int said(const char *w) { return log_has(w) > 0; }
static void go(int s) { for (int i = 0; i < s * 10; i++) { t_ms += 100; xrr_watch_look(); } }      /* somebody looks ten times a second */

int main(void)
{
    char b[300];
    snprintf(T, sizeof T, "/tmp/pollwatch-%d", (int)getpid()); mkdir(T, 0755); g_task = T;
    go(20);
    CHECK(!said("POLL_") && !xrr_poll_stuck(), "W1 before the poll thread has begun nothing is said: the modules may take their time to start");
    turn(NULL); snprintf(b, sizeof b, "%s/%d", T, g_tid); mkdir(b, 0755);
    for (int i = 0; i < 30; i++) { turn(i & 1 ? "tests" : NULL); go(1); }
    CHECK(!said("POLL_") && !xrr_poll_stuck(), "W2 while it goes round, however long, nothing");
    turn("tests"); go(4);
    CHECK(!said("POLL_") && !xrr_poll_stuck(), "W3 four seconds in one module are no reason");
    t_deep[1] = (uintptr_t)A_MM_CALLONMSG + 0x24; t_deep[3] = ((uintptr_t)xrr_called & ~(uintptr_t)4095) + 64; t_deep[4] = 12;
    file("wchan", "futex_wait_queue_me"); file("stat", "3087 (xrr) mem) S 1 2 3\n");
    snprintf(b, sizeof b, "240 0x1 0x80 0x1 0x0 0x0 0x0 0x%lx 0x%lx\n", (unsigned long)(uintptr_t)t_deep, (unsigned long)(uintptr_t)pthread_mutex_lock); file("syscall", b);
    go(3);
    CHECK(xrr_poll_stuck() >= 5 && xrr_poll_lost("tests") && xrr_poll_lost("sleep"), "W4 then it counts as stuck, for whoever asks: here there is no spare thread");
    CHECK(said("in tests: the kernel waits in futex_wait_queue_me, system call 240 0x1 0x80"), "W5 the log names the module, the kernel's place and the system call");
    CHECK(said("from its state on: S 1 2 3."), "W6 and its state, whatever its name looks like");
    snprintf(b, sizeof b, " rbp+0x%lx ours.so+0x40", (unsigned long)((A_MM_CALLONMSG + 0x24) & 4095));
    CHECK(said(b), "W7 and who called whom: the player's function first, then ours");
    int n = log_has("POLL_STUCK"); go(300);
    CHECK(n == 4 && log_has("POLL_STUCK") == n && xrr_poll_stuck() > 290, "W8 all that once, however long it stands");
    turn("ledtest"); go(2);
    CHECK(log_has("POLL_BACK") == 1 && !xrr_poll_stuck(), "W9 it goes on: said once, and it is not stuck any more");
    t_ms += 60000; xrr_watch_look(); go(3);
    CHECK(log_has("POLL_STUCK") == n, "W10 nobody has looked for a minute, so all of the player may have stood: counted anew");
    turn("sleep"); go(1); t_can = 0; go(8);
    CHECK(said("its stack cannot be read") && log_has("POLL_STUCK") == n + 4, "W11 a stack that cannot be read is not read");
    turn("x"); go(2);
    char del[260]; snprintf(del, sizeof del, "rm -rf '%s'", T); if (system(del)) return 3;
    go(8);
    CHECK(said("in x: the kernel waits in not told, system call not told") && said("the kernel does not tell"), "W12 a kernel that tells nothing: the module's name is there all the same");
    for (int i = 0; i < 20; i++) { turn("y"); go(9); }
    CHECK(log_has("in y: ") <= SAYS, "W13 a thread that stands again and again does not fill the log");
    RESULT();
}
