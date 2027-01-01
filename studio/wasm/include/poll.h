#ifndef STUDIO_POLL_H
#define STUDIO_POLL_H
/* mods/keep waits on a pipe of its own. In Studio nothing ever comes that way: the time is up at once (host.c gives threads their turns) */
struct pollfd { int fd; short events, revents; };
#define POLLIN 1
static inline int poll(struct pollfd *p, unsigned long n, int ms) { (void)p; (void)n; (void)ms; return 0; }
#endif
