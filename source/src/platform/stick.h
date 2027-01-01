/* stick.h -- ExtendRR: the names on the stick with the mods.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The settings are in ExtendRR.txt. A stick from before that name has RRMODX.txt or RRMODS.txt, which count, in this order, when there is no   OLD_NAME
 * ExtendRR.txt: the loader (src/loader/autoexec.in.sh) has the same rule. What we write goes to ExtendRR_LOG. What somebody saved before is
 * still read from RRMODX_LOG and RRMODS_LOG (the loader gives the first one its new name, see there). Nothing is deleted.   OLD_NAME
 * Only system calls, no lock, no allocation: the handler of a crash runs this too (xrr_last.c).
 */
#ifndef XRR_STICK_H
#define XRR_STICK_H
#include <fcntl.h>
#include <unistd.h>

static inline const char *xrr_stick_file(int is) { return is == 3 ? "ExtendRR.txt" : is == 2 ? "RRMODX.txt" : "RRMODS.txt"; }      /* OLD_NAME */
enum { XRR_STICK_NEW = 3 };                      /* none goes before it: the search can end */
/* An open folder is the stick with the mods: 3 = it has ExtendRR.txt, 2 or 1 = only one with an older name, 0 = it is not. dir may be -1 */
static inline int xrr_stick_is(int dir)
{
    int fd = -1, is = 4;
    while (dir >= 0 && fd < 0 && --is) fd = openat(dir, xrr_stick_file(is), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd >= 0) close(fd);
    return fd < 0 ? 0 : is;
}
/* A file that was saved on that stick, to read: ExtendRR_LOG/name, else that of an older name; -1 = none */
static inline int xrr_stick_saved(int root, const char *name)
{
    int fd = -1;
    for (int i = 0; root >= 0 && fd < 0 && i < 3; i++) {
        int dir = openat(root, !i ? "ExtendRR_LOG" : i == 1 ? "RRMODX_LOG" : "RRMODS_LOG" /* OLD_NAME */, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (dir < 0) continue;
        fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        close(dir);
    }
    return fd;
}
#endif
