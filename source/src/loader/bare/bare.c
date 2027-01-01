/* bare.c -- the few functions of a C library that asleep.c and sha1.h use, straight on the player's kernel (Linux 3.0, ARM EABI).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Why not glibc: a program that waits all evening should be small (some 10 KB against 600), and nothing in it should need a kernel that is
 * newer than the player's. The names and what they do are the usual ones, so the host tests build asleep.c with the C library of the
 * computer and test the same source. Only what is used is here, and only as far as it is used. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "svc.h"

static int g_errno;
int *__errno_location(void) { return &g_errno; }
static long done(long r) { if (r < 0 && r > -4096) { g_errno = (int)-r; return -1; } return r; }

int open(const char *path, int flags, ...) { va_list a; va_start(a, flags); int mode = flags & O_CREAT ? va_arg(a, int) : 0; va_end(a); return (int)done(svc4(NR_open, (long)path, flags, mode, 0)); }
int close(int fd) { return (int)done(svc4(NR_close, fd, 0, 0, 0)); }
ssize_t read(int fd, void *b, size_t n) { return done(svc4(NR_read, fd, (long)b, (long)n, 0)); }
ssize_t write(int fd, const void *b, size_t n) { return done(svc4(NR_write, fd, (long)b, (long)n, 0)); }
off_t lseek(int fd, off_t at, int from) { return (off_t)done(svc4(NR_lseek, fd, (long)at, from, 0)); }
int unlink(const char *p) { return (int)done(svc4(NR_unlink, (long)p, 0, 0, 0)); }
int link(const char *a, const char *b) { return (int)done(svc4(NR_link, (long)a, (long)b, 0, 0)); }
int rename(const char *a, const char *b) { return (int)done(svc4(NR_rename, (long)a, (long)b, 0, 0)); }
ssize_t readlink(const char *p, char *b, size_t n) { return done(svc4(NR_readlink, (long)p, (long)b, (long)n, 0)); }
int mkfifo(const char *p, mode_t m) { return (int)done(svc4(NR_mknod, (long)p, (long)(m | S_IFIFO), 0, 0)); }
pid_t fork(void) { return (pid_t)done(svc4(NR_fork, 0, 0, 0, 0)); }
pid_t getpid(void) { return (pid_t)svc4(NR_getpid, 0, 0, 0, 0); }
pid_t waitpid(pid_t p, int *st, int how) { return (pid_t)done(svc4(NR_wait4, p, (long)st, how, 0)); }
int execve(const char *p, char *const v[], char *const e[]) { return (int)done(svc4(NR_execve, (long)p, (long)v, (long)e, 0)); }
int dup2(int a, int b) { return (int)done(svc4(NR_dup2, a, b, 0, 0)); }
pid_t setsid(void) { return (pid_t)done(svc4(NR_setsid, 0, 0, 0, 0)); }
int chdir(const char *p) { return (int)done(svc4(NR_chdir, (long)p, 0, 0, 0)); }
int poll(struct pollfd *p, nfds_t n, int ms) { return (int)done(svc4(NR_poll, (long)p, (long)n, ms, 0)); }
void _exit(int rc) { for (;;) svc4(NR_exit_group, rc, 0, 0, 0); }

int clock_gettime(clockid_t c, struct timespec *t)
{
    int32_t k[2] = { 0, 0 };                     /* the kernel's has 32 bits, whatever the headers say */
    long r = done(svc4(NR_clock_gettime, c, (long)k, 0, 0));
    t->tv_sec = k[0]; t->tv_nsec = k[1];
    return (int)r;
}
unsigned alarm(unsigned s)
{
    int32_t in[4] = { 0, 0, (int32_t)s, 0 }, was[4] = { 0, 0, 0, 0 };
    svc4(NR_setitimer, 0, (long)in, (long)was, 0);
    return (unsigned)was[2];
}
int sigaction(int sig, const struct sigaction *to, struct sigaction *was)      /* handler and flags only, no mask; the old one is not told */
{
    struct { __sighandler_t fn; unsigned long flags; void *restorer; uint32_t mask[2]; } a = { to->sa_handler, (unsigned long)to->sa_flags, 0, { 0, 0 } };      /* the kernel's own shape */
    (void)was;
    return (int)done(svc4(NR_rt_sigaction, sig, (long)&a, 0, 8));
}
__sighandler_t signal(int sig, __sighandler_t fn)
{
    struct sigaction a;
    a.sa_handler = fn; a.sa_flags = 0;
    return sigaction(sig, &a, 0) ? SIG_ERR : SIG_DFL;
}

void *memcpy(void *d, const void *s, size_t n) { unsigned char *a = d; const unsigned char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { unsigned char *a = d; while (n--) *a++ = (unsigned char)c; return d; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) if (*a != *b || !*a) return (unsigned char)*a - (unsigned char)*b; return 0; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
char *strrchr(const char *s, int c) { char *at = NULL; for (;; s++) { if (*s == (char)c) at = (char *)s; if (!*s) return at; } }
char *strstr(const char *s, const char *w) { size_t n = strlen(w); for (;; s++) { if (!strncmp(s, w, n)) return (char *)s; if (!*s) return NULL; } }

/* one file at a time, for sha1.h */
static struct { int fd, bad; } g_file;
FILE *fopen(const char *p, const char *how) { (void)how; g_file.bad = 0; g_file.fd = open(p, O_RDONLY | O_CLOEXEC); return g_file.fd < 0 ? NULL : (FILE *)&g_file; }
size_t fread(void *b, size_t one, size_t n, FILE *f)      /* pieces of one byte, as sha1.h asks */
{
    size_t got = 0;
    (void)f;
    if (one != 1) _exit(99);
    while (got < n) {
        ssize_t r = read(g_file.fd, (char *)b + got, n - got);
        if (r < 0 && g_errno == EINTR) continue;
        if (r < 0) g_file.bad = 1;
        if (r <= 0) break;
        got += (size_t)r;
    }
    return got;
}
int ferror(FILE *f) { (void)f; return g_file.bad; }
int fgetc(FILE *f) { unsigned char c; return fread(&c, 1, 1, f) == 1 ? c : EOF; }
int fclose(FILE *f) { (void)f; return close(g_file.fd); }
int snprintf(char *b, size_t n, const char *fmt, ...)      /* knows "%08x" and nothing else */
{
    va_list a;
    if (n < 9 || strcmp(fmt, "%08x")) _exit(99);
    va_start(a, fmt); unsigned v = va_arg(a, unsigned); va_end(a);
    for (int i = 0; i < 8; i++) b[i] = "0123456789abcdef"[v >> (28 - 4 * i) & 15];
    b[8] = 0;
    return 8;
}

/* one folder at a time */
static struct { int fd; long n, at; struct dirent d; long long buf[256]; } g_dir;
DIR *opendir(const char *p) { g_dir.n = g_dir.at = 0; g_dir.fd = open(p, O_RDONLY | O_DIRECTORY | O_CLOEXEC); return g_dir.fd < 0 ? NULL : (DIR *)&g_dir; }
struct dirent *readdir(DIR *d)
{
    (void)d;
    if (g_dir.at >= g_dir.n) { g_dir.at = 0; g_dir.n = done(svc4(NR_getdents64, g_dir.fd, (long)g_dir.buf, sizeof g_dir.buf, 0)); if (g_dir.n <= 0) return NULL; }
    const char *e = (const char *)g_dir.buf + g_dir.at;      /* ino 8, off 8, reclen 2, type 1, name */
    g_dir.at += *(const uint16_t *)(e + 16);
    size_t n = strlen(e + 19);
    if (n >= sizeof g_dir.d.d_name) n = sizeof g_dir.d.d_name - 1;
    memcpy(g_dir.d.d_name, e + 19, n); g_dir.d.d_name[n] = 0;
    return &g_dir.d;
}
int closedir(DIR *d) { (void)d; return close(g_dir.fd); }

int main(int, char **);
__attribute__((used)) static void begin(long *sp) { _exit(main((int)sp[0], (char **)(sp + 1))); }
__asm__(".text\n.arm\n.globl _start\n.type _start, %function\n_start:\n mov fp, #0\n mov lr, #0\n mov r0, sp\n bic sp, sp, #7\n bl begin\n");
