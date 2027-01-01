#ifndef STUDIO_UNISTD_H
#define STUDIO_UNISTD_H
#include <stddef.h>
typedef int ssize_t;
typedef long off_t;
#define _SC_CLK_TCK 2
#define _SC_PAGESIZE 30
#define _SC_NPROCESSORS_ONLN 58
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define F_OK 0
ssize_t read(int, void *, size_t);
ssize_t pread(int, void *, size_t, off_t);
ssize_t write(int, const void *, size_t);
off_t lseek(int, off_t, int);
typedef long long off64_t;
static inline ssize_t pread64(int fd, void *p, size_t n, off64_t at) { return pread(fd, p, n, (off_t)at); }
static inline off64_t lseek64(int fd, off64_t at, int from) { return lseek(fd, (off_t)at, from); }
int close(int);
int dup(int);
int pipe(int [2]);
int unlink(const char *);
int fsync(int);
#define R_OK 4
int access(const char *, int);
typedef unsigned useconds_t;
int usleep(unsigned);
int getpid(void);
long sysconf(int);
long syscall(long, ...);
#endif
