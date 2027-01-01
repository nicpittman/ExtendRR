/* radio.h -- ExtendRR: public interface of RR Radio (src/mods/radio).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_RADIO_H
#define XRR_RADIO_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_radio_help */

/* The rows of its page in the MODS menu, which show only what the stick can do. The menu's thread. Nothing starts before
 * xrr_radio_set */
enum { RR_NEXT, RR_PLAY, RR_ORDER, RR_KEY, RR_SONGS, RR_CHANGE, RR_ROWS };          /* RR_NEXT, RR_CHANGE: Radio and Automix as one, ../automix/auto_way.h */
int  xrr_radio_choices(int row);                             /* 0 = the row is left out */
int  xrr_radio_now(int row);                                 /* the choice that counts; -1 = another one (text: k < 0), -2 = it does not run */
void xrr_radio_text(int row, int k, char *out, size_t n);    /* choice k, k < 0: what counts now; capitals, at most 13 letters */
int  xrr_radio_set(int row, int k);                          /* 0 = taken */

/* The song list loads id[0] of stick kind on that deck; id[0 .. n) are the songs of the list on the screen from that one on,
 * once around, as they stand there. id comes from malloc and is Radio's from here on. name: in our letters */
void xrr_radio_from(int deck, int kind, uint32_t *id, uint32_t n, const char *name);

/* For the engine, src/mods/automix. The list song id of stick kind on that deck was loaded from: how many songs, from that one on; *to for free(). 0 = none */
uint32_t xrr_radio_list(int deck, int kind, uint32_t id, uint32_t **to, char name[64]);
/* PLAY or pause, as the key does it. 0 = done, or it was so already, -1 = not possible. Whoever uses it checks RADIO_WORDS first */
int  xrr_radio_press(int deck, int play);

#endif
