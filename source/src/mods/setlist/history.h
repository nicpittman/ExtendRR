/* history.h -- ExtendRR: the songs played since power on, for whoever lists them (HISTORY in the MODS browser).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * setlist.c keeps it in memory, by the rules of a recording's text file (setlist_log.h) but at all times, and
 * writes nothing. It holds no pointers into a library: a song stays on it when its stick is gone.
 */
#ifndef XRR_HISTORY_H
#define XRR_HISTORY_H
#include <stdint.h>

#define HIST_MAX 200                      /* the last ones */
struct xrr_played {
    unsigned nr;                          /* counts up: the same song played twice has two. Loaded and heard again right after itself it stays one, with the next number */
    uint32_t at;                          /* first heard, in seconds from the first song */
    uint32_t id, file;                    /* its number on the stick (0 = not from the library); xrr_history_file of its path (0 = not known) */
    unsigned bpm_x10;                     /* as it was played */
    uint8_t kind;                         /* the stick: 2 = USB1, 3 = USB2 */
    char title[120], artist[120], key[8];
};
unsigned xrr_history_gen(void);           /* another number whenever the list changes; 0 = nobody keeps one */
int xrr_history(struct xrr_played *out, int cap);        /* newest first; how many. Not from the audio or key thread */

/* a file by its name without the folders: a stick is somewhere else in the other slot */
static inline uint32_t xrr_history_file(const char *path)
{
    uint32_t h = 2166136261u;
    for (; *path; path++) h = *path == '/' ? 2166136261u : (h ^ (uint8_t)*path) * 16777619u;
    return h ? h : 1;
}
#endif
