/* svc.h -- a system call of the player's kernel (Linux 3.0, ARM EABI) without a C library. For the two small parts of ExtendRR asleep.
 * Returns what the kernel returns: below 0 = -errno.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#ifndef EXTENDRR_SVC_H
#define EXTENDRR_SVC_H
#ifndef __arm__
#error "for the player's processor only"
#endif
static inline long svc4(long nr, long a, long b, long c, long d)
{
    register long r7 __asm__("r7") = nr, r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2), "r"(r3) : "memory", "cc");
    return r0;
}
enum { NR_exit = 1, NR_fork = 2, NR_read = 3, NR_write = 4, NR_open = 5, NR_close = 6, NR_link = 9, NR_unlink = 10, NR_execve = 11, NR_chdir = 12, NR_mknod = 14,
       NR_lseek = 19, NR_getpid = 20, NR_rename = 38, NR_dup2 = 63, NR_setsid = 66, NR_readlink = 85, NR_setitimer = 104, NR_wait4 = 114, NR_mprotect = 125,
       NR_nanosleep = 162, NR_poll = 168, NR_rt_sigaction = 174, NR_getdents64 = 217, NR_exit_group = 248, NR_clock_gettime = 263, NR_pipe2 = 359 };
#endif
