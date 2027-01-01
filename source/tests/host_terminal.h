/* host_terminal.h -- ExtendRR: goes before every file of host_terminal_test.c's program (cc -include): the terminal's sources with
 * made-up folders in /tmp and with a system that can be nasty (see there). Each is compiled by itself, as in the real build.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/vfs.h>
#include <unistd.h>
#undef XRR_DIR
#define XRR_DIR "/tmp/tt_home"
#define TT_PROC "/tmp/tt_proc"
#define TT_MESSAGES(to, n) t_messages(to, n)
long t_messages(char *to, int n);
int t_open(const char *p, int flags, ...), t_openat(int d, const char *p, int flags), t_munmap(void *a, size_t n);
ssize_t t_read(int fd, void *b, size_t n);
void *t_mmap(void *a, size_t n, int p, int f, int fd, off_t o);
#define open t_open
#define openat t_openat
#define read t_read
#define mmap t_mmap
#define munmap t_munmap
