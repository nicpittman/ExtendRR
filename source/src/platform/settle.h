/* settle.h -- ExtendRR platform: a file on the stick that was written under another name and has just got its own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On FAT the length of a file stands in its folder entry. A rename makes a new entry, and Linux writes the length into it with the
 * file's own next sync, up to half a minute later: not with the folder's. Test11 on the player: the recording was synced, renamed, "saved",
 * the stick came out three seconds later, and the file was there with 0 bytes. So the file is synced once more under its new name.
 */
#ifndef RRP_SETTLE_H
#define RRP_SETTLE_H
#include <fcntl.h>
#include <unistd.h>
static inline int rrp_settle(int dir, const char *name)      /* after renameat(..., dir, name). 0 = it may come out now */
{
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC), bad = fd < 0 || fsync(fd);
    if (fd >= 0) close(fd);
    return fsync(dir) || bad ? -1 : 0;
}
#endif
