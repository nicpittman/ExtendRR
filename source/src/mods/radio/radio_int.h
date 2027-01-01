/* radio_int.h -- ExtendRR: between the parts of RR Radio. radio.c is the module, radio_rows.c its settings and its page in
 * the menu, radio_lib.c reads the stick's songs, radio_pick.c chooses, radio_card.c draws the line.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_RADIO_INT_H
#define XRR_RADIO_INT_H
#include "radio.h"
#include "radio_pick.h"
#include "radio_songs.h"

/* ---- radio_rows.c ---- */
typedef struct {                         /* what there is to choose from on this stick */
    char genre[PICK_GENRES][PICK_NAME]; int genres;
    uint8_t keys, stars, plays;
    uint8_t list; char list_name[64];    /* the playing song came out of a list of the song list; its name, in our letters */
} radio_can;
void radio_can_set(const radio_can *c);
void radio_can_get(radio_can *c);
int  radio_page(void);                   /* 1 = its page in the menu is being looked at */

/* ---- radio.c ---- */
int  radio_state(void);                  /* -1 = not on this firmware */

#endif
