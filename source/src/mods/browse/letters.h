/* letters.h -- ExtendRR: names in other alphabets, with the letters our fonts have (letters.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LETTERS_H
#define XRR_LETTERS_H
#include <stddef.h>

/* Character cp of a name in the letters of our fonts (Latin-1) into o, no 0 at the end: how many, 0 .. LETTERS_MOST. 0 = it has
 * no letter of its own (an accent, an emoji, a soft sign). A script we cannot spell gives one '?' */
#define LETTERS_MOST 7
int brw_letters(unsigned cp, char o[LETTERS_MOST]);

/* UTF-8 -> those letters; at most cap - 1 of them, and never half of a character. Returns how many */
size_t brw_font_text(char *out, size_t cap, const char *u8, size_t n);
#define LETTERS_ROOM(bytes) ((bytes) * 3 + 1)    /* this much holds every text of so many bytes */

/* The same letter to search by: 'A' .. 'Z', '0' .. '9'; ' ' = between two words; 0 = nobody types it ("DON'T" is DONT). c: Latin-1 */
int brw_find_letter(unsigned char c);

#endif
