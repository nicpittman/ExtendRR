/* chipsum.h -- ExtendRR: the 3D chip's arithmetic, asked for from the Tests page (chipsum.c). All weak: a build without it has no such test.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CHIPSUM_H
#define XRR_CHIPSUM_H
#define CS_SECONDS 20
#define CS_PLAY_SECONDS 75
#ifndef CS_WEAK
#define CS_WEAK __attribute__((weak))
#endif
int  cs_offered(void) CS_WEAK;                     /* the helper of a private test stick waits for it */
int  cs_start(long now, int playing, char *t, unsigned n) CS_WEAK; /* poll thread. playing: -1 info only, 0 stopped decks, 1 two decks */
int  cs_done(long now, unsigned drops, char *t, unsigned n) CS_WEAK;      /* 0 = not yet, else 1 + TG_, and its result in words */
void cs_stop(void) CS_WEAK;                        /* any thread */
#endif
