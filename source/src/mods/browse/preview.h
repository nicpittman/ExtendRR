/* preview.h -- ExtendRR: the small waveform of one song for INFO, read from the stick in the background.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_PREVIEW_H
#define XRR_PREVIEW_H
#include <stdint.h>

#define PREVIEW_W 400                            /* columns, the whole song. Each: low 5 bits its height, high 3 bits how bright */

/* The waveform of this song, please: dir and path as the library has them (l->dir, its analysis file). Returns the number
 * to ask for it with; 0 = it has none. What `who` asked for before is dropped. Never waits; may be called under g_lib_mx.
 * One thread asks: the menu's. */
enum { PREVIEW_BROWSER, PREVIEW_DECK1, PREVIEW_DECK2, PREVIEW_DECK3, PREVIEW_DECK4, PREVIEW_ASKERS };       /* who: one song each */
unsigned preview_ask(int who, const char *dir, const char *path);
void preview_drop(int who);                      /* nothing any more */
int preview_get(int who, unsigned nr, uint8_t *to);       /* 1 = here it is, copied (PREVIEW_W bytes). 0 = not there, or not yet */
/* Its colours as rekordbox drew them (the parts of red, green and blue in each column, the largest 255), from the file beside it (ANLZ0000.EXT). For who has
 * the waveform already: 1 = copied (PREVIEW_W times 3 bytes), 0 = this song has none, or not now */
int preview_rgb(int who, unsigned nr, uint8_t (*to)[3]);
int preview_look(void);                          /* cover.c's thread: reads what is wanted. 1 = somebody waits for one */

/* An analysis file (ANLZ0000.DAT) to columns; 0 = done */
int preview_read(const char *file, uint8_t *to);
/* and the file beside it, named by the first one; 0 = done */
int preview_read_rgb(const char *file, uint8_t (*to)[3]);
#endif
