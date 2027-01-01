/* savenow.c -- ExtendRR: the one call with which every test puts its result on the stick. See savenow.h.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The files are savelog.c's (saved_log-N.txt) and the telemetry's (session-N.rrt). Here is only the order: one after the other, and the
 * words for a person. A thread of its own that ends when nothing is left to do; the caller never waits.
 */
#include "../../core/xrr.h"
#include "../../ask/savelog.h"
#include "../../ask/savenow.h"
#include <errno.h>

#define WAIT_MS 60000                    /* somebody else's save, or a stick that does not answer */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_asked, g_alive;             /* under g_mx */
static const char *g_said = "";
static int g_state;

const char *xrr_save_said(void) { return __atomic_load_n(&g_said, __ATOMIC_ACQUIRE); }
int xrr_save_state(void) { return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE); }
static void result(int state, const char *said) { __atomic_store_n(&g_said, said, __ATOMIC_RELEASE); __atomic_store_n(&g_state, state, __ATOMIC_RELEASE); }

static const char *why(int e)
{
    switch (e) {
    case ENOSPC:                      return "NOT SAVED: THE STICK IS FULL";
    case EROFS: case EACCES: case EPERM: return "NOT SAVED: THE STICK IS WRITE PROTECTED";
    case EEXIST:                      return "NOT SAVED: 99 LOGS ARE ON THE STICK";
    case EIO: case ENODEV: case ENXIO: return "NOT SAVED: THE STICK DOES NOT ANSWER";
    }
    return "NOT SAVED: SEE THE LOG";
}
static int busy(void) { return !strcmp(savelog_text(), "SAVING"); }
static int wait_for(void)                /* 0 = it is done */
{
    long t = xrr_now_ms();
    while (busy()) { if (xrr_now_ms() - t > WAIT_MS) return -1; usleep(50000); }
    return 0;
}
static void once(void)
{
    for (int i = 0; i < 20; i++) {       /* between the two somebody may have pressed Save log */
        if (wait_for()) break;
        if (savelog_start()) { usleep(50000); continue; }
        if (wait_for()) break;
        const char *t = savelog_text();
        if (!strcmp(t, "NO STICK")) result(-1, "NOT SAVED: NO STICK WITH ExtendRR.TXT");
        else if (!strcmp(t, "FAILED")) result(-1, why(savelog_error()));
        else result(2, "SAVED TO USB");
        return;
    }
    result(-1, "NOT SAVED: THE STICK DOES NOT ANSWER");
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("savenow", "xrr-savenow");
    for (;;) {
        pthread_mutex_lock(&g_mx);
        int go = g_asked;
        g_asked = 0;
        if (!go) g_alive = 0; else result(1, "SAVING TO USB");
        pthread_mutex_unlock(&g_mx);
        if (!go) return NULL;
        once();
    }
}
int xrr_save_now(const char *who)
{
    int rc = 0;
    xrr_log("SAVE_NOW %s", who);
    pthread_mutex_lock(&g_mx);
    g_asked = 1;
    result(1, "SAVING TO USB");
    if (!g_alive) {
        pthread_t th; pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&at, 64 * 1024);
        g_alive = 1;
        rc = pthread_create(&th, &at, worker, NULL);
        pthread_attr_destroy(&at);
        if (rc) { g_alive = g_asked = 0; result(-1, "NOT SAVED: NO MEMORY FOR IT"); xrr_log("SAVE_NOW no thread (%d)", rc); }
    }
    pthread_mutex_unlock(&g_mx);
    return rc ? -1 : 0;
}
