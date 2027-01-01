/* xd_file.c -- ExtendRR, extra decks: a whole song file in memory. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real decks read from the same stick, so this one goes in pieces of 64 KB, at the lowest best-effort level of
 * the disk queue, and the caller asks between two pieces whether a real deck needs the stick (xd_real_deck). With all of
 * it in memory a jump to anywhere costs no reading, and the song goes on when the stick is pulled.
 */
#include "xd_int.h"
#if __has_include("../../platform/meminfo.h")
#include "../../platform/meminfo.h"
#endif

#if __has_include("../keep/keep.h")
#include "../keep/keep.h"
XRR_MAY_LACK(xrr_keep_room);
#endif

#define SLOW_MS 700                              /* 64 KB in this time is 90 KB/s: less than two decks play */
#define SLOW_N  3

int xd_mem_left_mb(void)                         /* -1 = cannot tell */
{
#ifdef RRP_MEMINFO_H
    char b[2048];
    int fd = open("/proc/meminfo", O_RDONLY);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    if (n <= 0) return -1;
    b[n] = 0;
    return (int)rrp_mem_left_mb(b, NULL);
#else
    return -1;
#endif
}
/* The player reads the same file: what is still in the system's cache would make our copy look fast, and would stay there
 * a second time. posix_fadvise(DONTNEED); the kernel call, whose arguments are the same on every libc. */
static void uncache(int fd, uint32_t from, uint32_t n) { syscall(270, fd, 4, from, 0, n, 0); }

int xd_file_open(struct xd_file *f, const char *path)
{
    memset(f, 0, sizeof *f);
    f->fd = open(path, O_RDONLY | O_CLOEXEC);
    if (f->fd < 0) return XD_W_NO_SONG;
    off_t n = lseek(f->fd, 0, SEEK_END);
#ifdef XRR_KEEP_H
    if (xrr_keep_room && n >= 1024 && (uint64_t)n <= XD_MAX_MB * 1048576ull) xrr_keep_room((int)(n / 1048576) + 2);      /* the songs of the other decks make room for it */
#endif
    int left = xd_mem_left_mb(), why = XD_OK;
    if (n < 1024 || lseek(f->fd, 0, SEEK_SET) != 0) why = XD_W_NO_SONG;
    else if ((uint64_t)n > XD_MAX_MB * 1048576ull) why = XD_W_TOO_BIG;
    else if (left >= 0 && left < (int)(n / 1048576) + (int)XD_LEAVE_MB) why = XD_W_MEMORY;
    if (why == XD_OK) {
        f->size = (uint32_t)n; f->room = (f->size + 4095u) & ~4095u;
        f->p = mmap(NULL, f->room, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);      /* given back to the system at once by close */
        if (f->p == MAP_FAILED) { f->p = NULL; why = XD_W_MEMORY; }
    }
    if (why != XD_OK) { xd_file_close(f); return why; }
    uncache(f->fd, 0, f->size);
    return XD_OK;
}
int xd_file_piece(struct xd_file *f)
{
    if (f->fd < 0 || !f->p) return -1;
    uint32_t at = f->got, n = f->size - at < XD_PIECE ? f->size - at : XD_PIECE;
#ifdef XD_TEST_HOOKS
    while (xd_grow_hold && at >= 12 * XD_PIECE) usleep(10000);
#endif
    long t0 = xrr_now_ms();
    for (uint32_t done = 0; done < n; ) {
        ssize_t k = read(f->fd, f->p + at + done, n - done);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return -1;                   /* also a file that became shorter */
        done += (uint32_t)k;
    }
    uint32_t ms = (uint32_t)(xrr_now_ms() - t0);
    f->read_ms += ms; if (ms > f->worst_ms) f->worst_ms = ms;
    f->slow = ms > SLOW_MS ? f->slow + 1 : 0;
    if (at >= 4 * XD_PIECE) uncache(f->fd, at - 4 * XD_PIECE, 4 * XD_PIECE);
    __atomic_store_n(&f->got, at + n, __ATOMIC_RELEASE);
    if (f->got < f->size) return f->slow >= SLOW_N ? -2 : 1;
    uncache(f->fd, 0, f->size);
    close(f->fd); f->fd = -1;
    return 0;
}
void xd_file_drop(struct xd_file *f)
{
    if (f->fd >= 0) close(f->fd);
    if (f->p) munmap(f->p, f->room);
    f->p = NULL; f->room = 0; f->fd = -1;
}
void xd_file_close(struct xd_file *f) { xd_file_drop(f); memset(f, 0, sizeof *f); f->fd = -1; }
