/* fc_box.h -- ExtendRR: Full check on the screen: the question, how far it is, the keys, the result.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FC_BOX_H
#define XRR_FC_BOX_H
#include "fullcheck.h"

enum { FS_ASK, FS_RUN, FS_KEYS, FS_RESULT, FS_SAID };
struct fc_show {                                 /* compared as bytes: clear it first */
    int32_t stage;
    int32_t left_s, done, of;                    /* RUN: so long to go, with what the songs still need; the bar */
    int32_t part;                                /* RUN: the FR_ row that is at work */
    int32_t songs, deck[2];                      /* ASK, and RUN with songs = 1: it waits for two songs. decktest_box.h's DT_ */
    char    doing[80];                           /* RUN: what it does now; ASK, and while it waits: the one thing to do about the songs (tests/need.h) */
    char    push[24];                            /* RUN: what PUSH does, "" = skips this part */
    struct fc_answer a[FR_N];                    /* RUN, RESULT. In RUN one without words is still to come */
    int32_t asked, page;                         /* KEYS: fc_keys.h */
    int32_t only, waits_s;                       /* KEYS: it is the test Controls; so long it waits for the one it asks for */
    uint8_t key[128];                            /* KEYS: FK_ of each */
    char    missing[220], end[56], saved[72], deck3[48];         /* RESULT; end: why it ended early; saved: SAID too, one line after a stopped test; deck3: what became of its song */
};
/* Says what is shown, NULL = away. Poll thread, at least once a second. 1 = it is up, 0 = there can be no box */
int fc_box(const struct fc_show *s);

#endif
