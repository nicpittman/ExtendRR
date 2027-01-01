/* ask_here.h -- ExtendRR: src/platform/msgask.c for the host tests of the modules that ask: no thread of its own and no time limit, the
 * test's own stand-in for the message thread is called at once. msgask.c itself: host_msgask_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * After A_MM_INSTANCE and A_MM_CALLONMSG are the test's own, before the module's .c.
 */
#include "../src/platform/msgask.h"
struct t_asked { void *(*fn)(void *); void *arg; int ran; };
static void *t_ask_run(void *p) { struct t_asked *a = p; a->ran = 1; return a->fn(a->arg); }
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int wait_ms)
{
    struct t_asked a = { fn, arg, 0 }; void *mm = *(void *volatile *)(uintptr_t)(A_MM_INSTANCE);
    (void)wait_ms;
    if (!who || !*who) abort();                  /* the log could not say who it was */
    if (mm) ((void *(*)(void *, void *(*)(void *), void *))(uintptr_t)(A_MM_CALLONMSG))(mm, t_ask_run, &a);
    return a.ran ? RRP_DONE : RRP_NO_ANSWER;
}
int rrp_ask_with(const char *who, void *(*fn)(void *), void *data, size_t n, int wait_ms) { if (n > 24) abort(); return rrp_ask(who, fn, data, wait_ms); }
