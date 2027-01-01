/* invaders.h -- ExtendRR: RR Arcade, Invaders: what the rules, the picture and the tests share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_INVADERR_H
#define XRR_INVADERR_H
#include "arc_gfx.h"

#define IV_COLS 9
#define IV_ROWS 5
#define IV_PX 1.5f                        /* one block of a figure: three pixels of the screen, so all are alike */
#define IV_HALF_W 9.75f                   /* half a figure, 13 x 9 of them */
#define IV_HALF_H 6.75f
#define IV_SHIP_Y 214.0f
#define IV_WALLS 3
#define IV_WALL_Y 164.0f
#define IV_BLOCK 3                        /* a shield: 12 x 5 blocks */
#define IV_SHOTS 14
#define IV_BANGS 8
#define IV_LAND 196.0f                    /* a figure this low has landed */
#define IV_SAUCER_Y 40.0f
enum { IV_HEADPHONES, IV_SPEAKER, IV_RECORD, IV_KINDS };
enum { IV_PLAYS, IV_BETWEEN, IV_LOST };   /* the swarm comes; a short line between two waves; it is over */

struct iv_shot { uint8_t on, who; float x, y, vy; };                   /* who: 0, 1 a ship's, 2 theirs */
struct iv_bang { int ms; float x, y; uint8_t kind, who; int16_t points; };     /* kind: a figure's colour, IV_KINDS a ship, + 1 the saucer; ms left */
struct iv_ship { float x, want; int lives, score, fire_ms, down_ms, safe_ms, more; int shots, hits; };       /* down_ms: until it is back; more: extra ships given */
struct invaders {
    int players, level, wave, rows, alive, state, state_ms, dir, pose, still_ms, over_ms;
    uint32_t rnd, ms, tick;
    uint8_t cell[IV_ROWS][IV_COLS], kind[IV_ROWS];     /* cell: there or not */
    float x, y, from_x, from_y, pitch; int slide_ms;   /* the upper left figure's middle; where it was before the step it is making */
    uint16_t wall[IV_WALLS][5];
    struct iv_shot shot[IV_SHOTS];
    struct iv_bang bang[IV_BANGS];
    float saucer_x, saucer_v; int saucer_ms, saucers; /* v 0: none; ms until the next */
    struct iv_ship ship[2];
};
float iv_wall_x(int w);                   /* its left edge */
float iv_fig_x(const struct invaders *s, int col);      /* as drawn: a step takes a moment */
float iv_fig_y(const struct invaders *s, int row);
const char *iv_line(const struct invaders *s);          /* between two waves */
void iv_figure(struct arc_canvas *c, float x, float y, int kind, int pose, arc_rgb col, int alpha);
void iv_burst(struct arc_canvas *c, const struct iv_bang *b, arc_rgb col);
void iv_stars(struct arc_canvas *c, uint32_t ms);
void iv_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void iv_summary(const void *g, struct arc_canvas *c, const struct arc_final *f);
void iv_cover(struct arc_canvas *c, float x, float y, float z, float beat);
#endif
