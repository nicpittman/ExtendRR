/* xrr_guard.h -- ExtendRR core: a screen of ours that falls takes nothing with it (xrr_guard.c, xrr_last.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GUARD_H
#define XRR_GUARD_H
#ifndef __wasm__                          /* Studio: no signals there, host.c only calls the function */
#include <signal.h>
#endif
#include <stdint.h>

/* Runs fn(arg), on one of our own threads that never ends. 0 = done.
 * 1 = it fell (a division by zero, an address that is not there, its stack is full, it hangs), or did so before: `name` is over until
 * power off and fn is not called any more. Then: take its picture away, give back keys and lights, and do NOT free what it held: that
 * memory may be damaged, and the heap's own books with it.
 * fn draws or reckons. It takes no lock that it could die with, allocates as little as it can, and calls nothing of the player's: a
 * fault there is not caught (xrr_guard_no). name: a text that stays. Safety net off: only fn(arg). */
int xrr_guarded(const char *name, void (*fn)(void *arg), void *arg);
int xrr_fell(const char *name);                   /* 1 = that one is over. Any thread */
const char *xrr_fell_which(int *hung);            /* the one that is over, NULL = none */
extern const char *volatile xrr_fell_title;       /* its name for people, where the one it fell in knows a better one */
void xrr_stopped_poll(long now) __attribute__((weak));       /* the menu's (stopped.c): says so on the screen */
void xrr_guard_outer(const void *mutex);          /* this lock is taken before xrr_guarded and let go after it: it may be held */

#ifndef __wasm__
/* ---- for xrr_last.c ---- */
struct xrr_place { uintptr_t at, start, end, off; char file[48]; uint8_t can; };      /* an address, and the piece of memory it lies in; end 0 = in none. can: 1 read, 2 run */
void xrr_where(struct xrr_place *p, int n, char *b, size_t cap);      /* xrr_last.c: fills in what is known of each p[i].at. b: room to read in */
int  xrr_called(uintptr_t at);                    /* the instruction before it is a call. at + 4 lies in code that can be read */
void xrr_guard_on(int on);
void xrr_guard_watch(long now);                   /* the poll thread: who hangs? */
int  xrr_guard_kicked(int sig, const siginfo_t *si);      /* this signal is xrr_guard_watch's: 1 = the section still hangs, -1 = it is over by now, 0 = not ours */
/* why this fault can not be caught, NULL = it can. pc; caller: who called what pc is in, as far as that can be told; lib: our own code; data: our own memory */
const char *xrr_guard_no(int sig, const siginfo_t *si, const struct xrr_place *pc, const struct xrr_place *caller, const struct xrr_place *lib, const struct xrr_place *data);
const char *xrr_guard_name(void);                 /* what this thread is in, or NULL */
void xrr_guard_land(const sigset_t *mask, int hung) __attribute__((noreturn));
extern int xrr_guard_data;                        /* lies in our .data */
#endif
#endif
