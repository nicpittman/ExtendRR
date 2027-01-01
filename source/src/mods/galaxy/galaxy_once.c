/* galaxy_once.c -- ExtendRR: the three things to know about the song map are said once. A small file beside the logs says that it was so.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ExtendRR_LOG/songmap.txt, on every stick with songs that has ExtendRR.txt in its root: one that says so is enough. What is in it does not
 * matter, that it is there does: so it is made in one step under its own name and never written again. No link is followed. Without such a stick
 * it is only remembered until power off. The map's own thread does it, the menu never waits.
 */
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include "../../core/xrr.h"
#include "../../platform/settle.h"
#include "../../platform/stick.h"
#include "../browse/browse.h"
#include "galaxy_in.h"

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
#define NAME "songmap.txt"
static const char TEXT[] = "The song map has said how it works. Without this file it says it once more.\r\n";
static int g_state, g_mark;                      /* 0 = not asked yet, 1 = it was said before, 2 = it was not; the menu: it is said now */

static int said(int root) { const int fd = xrr_stick_saved(root, NAME); if (fd >= 0) close(fd); return fd >= 0; }
static int mark(int root)                        /* 1 = it is there */
{
    int dir = -1, fd = -1, ok = 0, e;
    if (said(root)) return 1;
    if ((!mkdirat(root, "ExtendRR_LOG", 0755) || errno == EEXIST) && (dir = openat(root, "ExtendRR_LOG", DIR_FLAGS)) >= 0) fd = openat(dir, NAME, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    e = errno;
    if (fd >= 0) { ok = write(fd, TEXT, sizeof TEXT - 1) == (ssize_t)(sizeof TEXT - 1) && !fsync(fd); e = errno; if (close(fd)) ok = 0; if (rrp_settle(dir, NAME)) ok = 0; }
    if (dir >= 0) close(dir);
    if (!ok) xrr_log("GALAXY the first line not written down as seen: %s", strerror(e));
    return ok;
}
static int sticks(int save)                      /* so many say so */
{
    int had = 0;
    for (int kind = 2; kind <= 3; kind++) {
        char root[512] = "";
        pthread_mutex_lock(&g_lib_mx); const struct lib *l = brw_lib_of(kind); if (l) snprintf(root, sizeof root, "%s", l->dir); pthread_mutex_unlock(&g_lib_mx);
        const int dir = root[0] ? open(root, DIR_FLAGS) : -1;
        if (xrr_stick_is(dir)) had += save ? mark(dir) : said(dir);
        if (dir >= 0) close(dir);
    }
    return had;
}
void gal_once_look(void)                         /* the map's thread, now and then */
{
    const int st = __atomic_load_n(&g_state, __ATOMIC_ACQUIRE);
    if (!st) __atomic_store_n(&g_state, sticks(0) ? 1 : 2, __ATOMIC_RELEASE);
    else if (__atomic_exchange_n(&g_mark, 0, __ATOMIC_ACQ_REL)) sticks(1);
}
int  gal_once_new(void) { return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE) == 2; }
void gal_once_said(void) { __atomic_store_n(&g_state, 1, __ATOMIC_RELEASE); __atomic_store_n(&g_mark, 1, __ATOMIC_RELEASE); }
