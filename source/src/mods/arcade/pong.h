/* pong.h -- ExtendRR: RR Arcade, Pong: what its rules (pong.c) and its picture (pong_draw.c) share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_PONGRR_H
#define XRR_PONGRR_H
#include "arc_gfx.h"

#define PO_GOAL 11                        /* points to win */
#define PO_BAT_X 18.0f                    /* the middle of a bat, from its edge of the screen */
#define PO_BAT_W 5.0f
#define PO_BAT_H 40.0f
#define PO_BALL 4.6f                      /* radius */
enum { PO_BIG, PO_CURVE, PO_SLOW, PO_DOUBLE, PO_POWER, PO_EXTRAS };

struct po_ball { float x, y, vx, vy, bend; uint8_t on; };
struct po_side {
    float y, v;                           /* the bat; v only for the computer */
    int score, hits, charge;              /* charge: extras to spend, one for every four hits, three at most */
    uint8_t armed[PO_EXTRAS]; int big_ms, slow_ms, pop_ms;
    float aim, off; int look_ms, read_;   /* the computer: where it goes, where on its bat it wants the ball, when it looks again, */
    float slip;                           /* and how badly it misread this ball (read_: which one that was) */
};
struct pong {
    struct po_side side[2]; struct po_ball ball[2];
    uint32_t rnd, ms; int players, level, extras;
    int server, serve_ms, rally, over_ms; /* serve_ms > 0: the ball sits on the server's bat that long still */
    float speed; int best_rally;
};
float po_half(const struct po_side *s);   /* half a bat */
void  pong_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void  pong_cover(struct arc_canvas *c, float x, float y, float z, float beat);
#endif
