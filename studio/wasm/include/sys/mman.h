#ifndef STUDIO_MMAN_H
#define STUDIO_MMAN_H
#include <stddef.h>
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_ANONYMOUS 0x20
#define MAP_NORESERVE 0x4000                           /* mods/keep: Studio has plain memory */
#define MADV_DONTNEED 4
static inline int madvise(void *p, size_t n, int how) { (void)p; (void)n; (void)how; return 0; }
#define MAP_FAILED ((void *)-1)
int mprotect(void *, size_t, int);
void *mmap(void *, size_t, int, int, int, long);       /* screen_host.c: fb1, or plain memory */
int munmap(void *, size_t);
#endif
