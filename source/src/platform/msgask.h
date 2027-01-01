/* msgask.h -- ExtendRR platform: something is to be done on the player's message thread, and nobody waits for that without an end.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own way there (callFunctionOnMessageThread) waits until it is done, however long that takes. A thread of ours that calls it
 * stands for good if the message thread does not come back, and with the poll thread everything stands that it looks after. So one thread
 * of its own makes that call for all of ours, one after the other in the order they were asked, and who asks waits at most wait_ms.
 *
 * What was asked lives in here until the player has let go of it, never on the stack of whoever gave up. Asked on the message thread
 * itself it is done at once. While a question stands all others are answered at once: with "no". The log says once who asked, and once
 * when it goes on.
 *
 * The player's own key thread may call it, too. Never the sound thread.
 */
#ifndef RRP_MSGASK_H
#define RRP_MSGASK_H
#include <stddef.h>

#define RRP_ASK_MS 2000            /* the usual wait_ms: far more than it takes, for a menu row or the poll thread */
/* Added to wait_ms: after that time it is not called off, it is done as soon as the message thread comes back. For what ends something:
 * FX off, the light back. fn and what it reads must live for good, and it must still be right then */
#define RRP_LATE   0x100000

enum { RRP_DONE = 0,               /* fn has run */
       RRP_LATER = 1,              /* not yet: it still will (RRP_LATE, or wait_ms 0) */
       RRP_NO_ANSWER = -1,         /* fn has not run and will not */
       RRP_UNSURE = -2 };          /* it had begun when the time was over: it may have done its work, or half of it */

/* wait_ms 0: a question that comes again and again. Nothing is waited for; fn leaves the answer where its owner finds it the next time.
 * One that still waits to be asked is not put there twice. who: for the log, a text that stays. arg: a number, or what lives for good */
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int wait_ms);
/* The same with a few words: fn gets a copy of the n bytes at data (24 at most), and what it left in them is there after RRP_DONE, only then */
int rrp_ask_with(const char *who, void *(*fn)(void *), void *data, size_t n, int wait_ms);

#endif
