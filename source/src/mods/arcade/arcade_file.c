/* arcade_file.c -- ExtendRR: RR Arcade, the scores on the stick with the mods.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * ExtendRR_LOG/scores.txt on the stick that has ExtendRR.txt in its root, as menu/savelog.c finds it (platform/stick.h has the rule for
 * an older stick; its scores in RRMODS_LOG are read, and saved in ExtendRR_LOG, and the old file stays); with two such sticks
 * or none nothing is read or written. Written only when SAVE SCORES is pressed: into a new file first, which then takes
 * the old one's place in one step, so a stick that is pulled out leaves the old scores or the new ones, never half of
 * them. Every folder is held while it is used, and no link is followed.
 */
#include "arc_small.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "../../core/xrr.h"
#include "../../platform/media.h"
#include "../../platform/stick.h"
#include "../../platform/settle.h"
#include "arcade_int.h"

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

static int stick(const char **why)        /* the root folder of the one stick with ExtendRR.txt; -1 = there is not one */
{
    const char *root = rrp_media_root(); int at = -1, n = 0, best = 1; char name[320]; DIR *m = opendir(root);
    for (struct dirent *u; m && (u = readdir(m));) {
        if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(name, sizeof name, "%.127s/%.64s", root, u->d_name);
        DIR *d = opendir(name); int up = d ? dirfd(d) : -1;
        for (struct dirent *v; d && (v = readdir(d));) {
            if (v->d_name[0] == '.' || !strcmp(v->d_name, "mfi") || !strcmp(v->d_name, "mtp")) continue;      /* as platform/media.c */
            int dir = openat(up, v->d_name, DIR_FLAGS), is = xrr_stick_is(dir);
            if (is > best) { best = is; n = 0; if (at >= 0) close(at); }      /* ExtendRR.txt goes before an older stick */
            if (is == best && !n++) { at = dir; continue; }
            if (dir >= 0) close(dir);
        }
        if (d) closedir(d);
    }
    if (m) closedir(m);
    if (n > 1) { close(at); at = -1; }
    *why = n ? "two sticks with ExtendRR.txt" : "no stick with ExtendRR.txt";
    return at;
}
int arcade_file_read(char *text, size_t cap)
{
    const char *why; size_t n = 0; int root = stick(&why), fd = xrr_stick_saved(root, "scores.txt");
    while (fd >= 0 && n < cap) { ssize_t k = read(fd, text + n, cap - n); if (k > 0) n += (size_t)k; else if (k == 0 || errno != EINTR) break; }
    if (fd >= 0) { close(fd); xrr_log("ARCADE scores read, %u bytes", (unsigned)n); }
    if (root >= 0) close(root);
    return (int)n;
}
int arcade_file_save(const char *text, size_t n)
{
    const char *why; char tmp[24] = ""; size_t at = 0; int root = stick(&why), dir = -1, fd = -1, bad = 1, e;
    if (root < 0) { xrr_log("ARCADE scores not saved: %s", why); return why[0] == 't' ? -3 : -2; }
    if ((!mkdirat(root, "ExtendRR_LOG", 0755) || errno == EEXIST) && (dir = openat(root, "ExtendRR_LOG", DIR_FLAGS)) >= 0)
        for (int i = 1; i < 10 && fd < 0; i++) {          /* a name nobody has: a file that is there is never opened for writing */
            snprintf(tmp, sizeof tmp, "scores.new%d", i);
            fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
            if (fd < 0 && errno != EEXIST) break;
        }
    if (dir >= 0 && fd < 0 && errno == EEXIST && !unlinkat(dir, "scores.new1", 0)) {      /* nine halves of ours, from sticks pulled while they were written: the first makes room */
        strcpy(tmp, "scores.new1");
        fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    }
    e = errno;
    if (fd >= 0) {
        while (at < n) { ssize_t k = write(fd, text + at, n - at); if (k > 0) at += (size_t)k; else if (k == 0 || errno != EINTR) break; }
        bad = at < n || fsync(fd); e = errno;
        if (close(fd) && !bad) { bad = 1; e = errno; }
        if (!bad && renameat(dir, tmp, dir, "scores.txt")) { bad = 1; e = errno; }
        if (bad) unlinkat(dir, tmp, 0); else rrp_settle(dir, "scores.txt");  /* ours, and only half of it; or the new name, too */
    }
    if (dir >= 0) close(dir);
    close(root);
    if (bad) xrr_log("ARCADE scores not saved: %s", strerror(e)); else xrr_log("ARCADE scores saved, %u bytes", (unsigned)n);
    return bad ? -1 : 0;
}
