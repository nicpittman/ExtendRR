#ifndef STUDIO_STDLIB_H
#define STUDIO_STDLIB_H
#include <stddef.h>
int abs(int);
long labs(long);
int atoi(const char *);
static inline long atol(const char *s) { return atoi(s); }      /* long is 32 bits there, as on the player */
long strtol(const char *, char **, int);
unsigned long strtoul(const char *, char **, int);
void *malloc(size_t);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void free(void *);
char *realpath(const char *, char *);
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
#endif
