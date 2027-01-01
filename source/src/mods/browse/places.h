/* places.h -- ExtendRR: GENRE, KEY, BPM, ALBUM and the like as places of the song list (places.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSER_PLACES_H
#define BROWSER_PLACES_H
#include "browse_int.h"

/* All of it: menu thread, under g_lib_mx; l stays the same between a call and the use of what it gave */
struct brw_group { uint32_t v, first, cnt; };            /* v: what its songs have in common; 0 = they have none */
int  brw_place_by(int cat);                              /* the BY_* of category C_*, 0 = it is not one of these */
uint32_t brw_place_value(const struct lib *l, uint32_t ti, int cat);
uint32_t brw_place_count(const struct lib *l, int cat);  /* how many different ones the stick has; 0 = the category has nothing to show */
uint32_t brw_groups(const struct lib *l, int cat, const struct brw_group **g);           /* in order; those without a value last */
const uint32_t *brw_group_songs(const struct lib *l, const struct brw_group *g);         /* of the last brw_groups: its songs, by title */
void brw_group_name(const struct lib *l, int cat, const struct brw_group *g, char *o, size_t cap);
/* the group somebody was in, after the stick was read again: numbers may have moved, names have not. NULL = gone */
const struct brw_group *brw_group_find(const struct lib *l, int cat, uint32_t v, const char *name);
/* rekordbox's colours, 1 .. 8; the names are its own (browser_info.c). NULL = none */
const char *brw_color_name(int color);
uint16_t brw_color_rgb(int color);
const char *brw_month_text(uint32_t month, char o[12]);  /* a day's number / 32: "DEC 2026" */

#endif
