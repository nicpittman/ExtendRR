#ifndef STUDIO_PTHREAD_H
#define STUDIO_PTHREAD_H
#include <stddef.h>
typedef unsigned long pthread_t;
typedef struct { unsigned long opaque[8]; } pthread_attr_t;
#define PTHREAD_CREATE_DETACHED 1
int pthread_attr_init(pthread_attr_t *);
int pthread_attr_destroy(pthread_attr_t *);
int pthread_attr_setdetachstate(pthread_attr_t *, int);
int pthread_attr_setstacksize(pthread_attr_t *, size_t);
int pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);   /* player.h: a macro */
int pthread_detach(pthread_t);
int pthread_join(pthread_t, void **);
static inline pthread_t pthread_self(void) { return 1; }      /* the one thread there is */
/* One thread does everyone's work, so a mutex only counts (host.c). */
typedef struct { int locked; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER { 0 }
int pthread_mutex_lock(pthread_mutex_t *);
int pthread_mutex_unlock(pthread_mutex_t *);
int pthread_mutex_trylock(pthread_mutex_t *);
/* worker loops run one pass at a time: a wait returns for the next pass, as usleep does */
typedef struct { int wakes; } pthread_cond_t;
#define PTHREAD_COND_INITIALIZER { 0 }
int pthread_cond_wait(pthread_cond_t *, pthread_mutex_t *);
int pthread_cond_signal(pthread_cond_t *);
int pthread_cond_broadcast(pthread_cond_t *);
#endif
