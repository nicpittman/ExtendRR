/* blocks.h -- ExtendRR: RR Arcade, BlockRR: what its rules (blocks.c), its picture (blocks_draw.c) and the hands of the demo (blocks_think.c) share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_BLOCKS_H
#define XRR_BLOCKS_H
#include "fishkart.h"

#define BK_W 9                            /* the board: columns, rows, and rows above it where pieces come from */
#define BK_ROWS 16
#define BK_OVER 2
#define BK_H (BK_ROWS + BK_OVER)
#define BK_KINDS 9                        /* pieces: everything of three and of four cells, but no straight two */
#define BK_CLEAR_MS 220                   /* full rows light up that long before they go */
#define BK_BEAT_MS 75                     /* so close to the beat a drop is on it */
enum { BK_FREE, BK_CELL, BK_NOISE };      /* what is in a cell */
enum { BK_SAY_NONE, BK_SAY_BEAT, BK_SAY_ROWS, BK_SAY_DOUBLE, BK_SAY_SENT, BK_SAY_FASTER };

struct bk_piece { int8_t kind, turn, x, y; };                             /* turn 0 .. 3, clockwise */
struct bk_side {
    uint8_t cell[BK_H][BK_W];             /* [0] is the highest */
    struct bk_piece now; uint8_t falls;   /* falls 0: rows are going, or it is over */
    uint8_t bag[BK_KINDS], at, next; uint32_t bag_rnd;
    int32_t jog; int16_t still_ms, held_ms[2], land_ms, land_all; uint8_t pushed;         /* the wheel's rest and how long it stood still; the pads; how long it lies, and how often that began again */
    uint32_t full; int16_t clear_ms;      /* rows that go, as bits */
    int32_t score; int16_t rows, pieces, on_beat, sent; uint8_t streak, twice;            /* on_beat: drops; streak: in a row; twice: this piece was dropped on the beat */
    uint8_t owed, owed_bars;              /* rows of noise on their way here, and how many bars ago the first was announced */
    uint8_t say, said, out; int16_t say_ms, drop_ms, hit_ms; int8_t drop_x0, drop_x1, drop_y0, drop_y1;      /* for the picture */
};
struct blocks {
    struct bk_side side[2]; struct fk_ear ear;
    uint32_t rnd, ms, bars; int16_t quiet_ms, over_ms; uint8_t players, level, stage, period, winner;     /* quiet_ms: since the song's last sixteenth. winner: 0, 1, 2 none */
};
/* the piece's cell i, 0 .. n - 1; returns n */
int  bk_cells(int kind);
void bk_at(const struct bk_piece *q, int i, int *x, int *y);
int  bk_fits(const struct bk_side *s, const struct bk_piece *q);
int  bk_low(const struct bk_side *s, const struct bk_piece *q);           /* the row where it would come to lie */
void bk_noise(struct bk_side *s, int rows, int gap);                      /* rows from below; the falling piece is lifted out of their way */
/* where a careful player would put the piece: 0 = there is no place */
int  bk_think(const struct bk_side *s, struct bk_piece *to);

struct arc_canvas; struct arc_final;
void blocks_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void blocks_summary(const void *g, struct arc_canvas *c, const struct arc_final *f);
void blocks_cover(struct arc_canvas *c, float x, float y, float z, float beat);
#endif
