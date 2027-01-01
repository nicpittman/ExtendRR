/* cover.h -- ExtendRR: covers for INFO: small pictures read from the stick in the background.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_COVER_H
#define XRR_COVER_H
#include <stdint.h>

#define COVER_PX 80                              /* rekordbox's small one: 80 x 80; no other size is taken */
enum { COVER_BROWSER, COVER_DECK1, COVER_DECK2, COVER_DECK3, COVER_DECK4, COVER_ASKERS };       /* one song each */

/* The cover of this song, please: dir and path as the library has them (l->dir, brw_cover), song = its file,
 * which tells two sticks with the same path apart. Returns the number to ask for it with; 0 = it has none.
 * What `who` asked for before is dropped. Never waits; may be called under g_lib_mx. One thread for each `who`. */
unsigned cover_ask(int who, const char *dir, const char *path, const char *song);
void cover_thread(void);                         /* starts the thread, once: preview.c works in it too */
void cover_drop(int who);                        /* nothing any more */
/* 1 = here it is, copied to px (COVER_PX x COVER_PX). 0 = not there: not yet, or it cannot be shown. Ask again at the next tick. */
int cover_get(int who, unsigned nr, uint16_t *px);

/* A file to pixels; 0 = done, else px is not to be used. go_on says 0 to stop halfway; NULL = to the end.
 * One at a time. */
int cover_read(const char *file, uint16_t *px, int (*go_on)(void));
#endif
