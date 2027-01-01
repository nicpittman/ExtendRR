/* host_testpage_fast.h -- ExtendRR: before every file of host_testpage_run_test.c (tools/test_host.sh, -include): time goes by twenty
 * times as fast, and the player's raw system calls, which have other numbers here, are not made.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define _GNU_SOURCE
#include <sys/syscall.h>
#include <unistd.h>
#ifndef FAST
#define FAST 20
#endif
#define syscall(...) (-1L)
static inline void host_usleep(useconds_t us) { usleep(us / FAST + 1); }
#define usleep host_usleep
#ifdef FINDSAVE                                  /* after fcntl.h, not with -D: there the name belongs to another function on Linux */
#include <fcntl.h>
int t_open(const char *path, int how, ...);
#define open t_open
#endif
