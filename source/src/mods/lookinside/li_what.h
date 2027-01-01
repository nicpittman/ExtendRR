/* li_what.h -- ExtendRR: what a file is, from its name and its first bytes. Look inside and the terminal's explorer both ask here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef LI_WHAT_H
#define LI_WHAT_H
#include <stddef.h>
#include <stdint.h>
/* Pure. One to three lines, each short enough for half of the terminal (38 letters), "" = nothing is known about it.
 * name: with or without its folder. t: the first n bytes of a file of that size. at > 0: the piece is from there. Returns where to look
 * for more (a long tag stands before the sound: read there and ask again with that at), 0 = this was all */
uint32_t li_what(const char *name, const char *t, int n, uint32_t at, int64_t size, char *out, size_t max);
/* Pure. Is it a text? Said by what is in it, never by its name: a script, a settings file, a log, whatever its ending is. t: its first bytes */
int li_is_text(const char *t, int n);
/* A text with two bytes a letter, as some programs for Windows write it: 1 = it begins like one */
int li_is_wide(const char *t, int n);
#endif
