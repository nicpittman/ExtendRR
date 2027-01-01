/* peek.c -- ExtendRR platform: fault-safe reads of the player's memory.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../core/xrr.h"
#include "peek.h"

/* Several pipes, and each call takes a free one: a background thread that is held up in the middle of a read (they
 * only get the time cpu1 has left) must not make a key or a pad wait for it. Opened when first needed. */
#define LANES 4
static struct lane { pthread_mutex_t mx; int fd[2]; } g_lane[LANES] = {
    { PTHREAD_MUTEX_INITIALIZER, { -1, -1 } }, { PTHREAD_MUTEX_INITIALIZER, { -1, -1 } }, { PTHREAD_MUTEX_INITIALIZER, { -1, -1 } }, { PTHREAD_MUTEX_INITIALIZER, { -1, -1 } } };
static struct lane *take(void)
{
    for (int i = 0; i < LANES; i++) if (pthread_mutex_trylock(&g_lane[i].mx) == 0) return &g_lane[i];
    pthread_mutex_lock(&g_lane[0].mx);
    return &g_lane[0];
}

int rrp_peek(uint32_t a, void *out, size_t n)
{
    if (a < 0x1000 || n > 4096) return -1;
    int result = -1;
    struct lane *l = take();
    if (l->fd[0] >= 0 || pipe(l->fd) == 0) {
        ssize_t written = write(l->fd[1], (const void *)(uintptr_t)a, n);
        if (written >= 0) {
            ssize_t got;
            do { got = read(l->fd[0], out, (size_t)written); } while (got < 0 && errno == EINTR);
            if (got == (ssize_t)n) result = 0;
            else if (got != written) {           /* bytes may be left in the pipe: start a fresh one */
                close(l->fd[0]); close(l->fd[1]); l->fd[0] = l->fd[1] = -1;
            }
        }
    }
    pthread_mutex_unlock(&l->mx);
    return result;
}
