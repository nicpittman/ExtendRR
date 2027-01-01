/* blocks_think.c -- ExtendRR: RR Arcade, BlockRR: where a careful player would put a piece. For demo mode and the tests; no player meets it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define FK_SMALL
#include "blocks.h"

/* How the board would look: full rows are good; holes, height and steps between columns are not */
static int worth(const struct bk_side *s, const struct bk_piece *q)
{
    uint16_t row[BK_H]; int v = 0, last = -1;
    for (int y = 0; y < BK_H; y++) { row[y] = 0; for (int x = 0; x < BK_W; x++) if (s->cell[y][x]) row[y] |= (uint16_t)(1 << x); }
    for (int i = 0; i < bk_cells(q->kind); i++) { int x, y; bk_at(q, i, &x, &y); row[y] |= (uint16_t)(1 << x); }
    int to = BK_H - 1, rows = 0; for (int y = BK_H - 1; y >= 0; y--) if (row[y] == (1 << BK_W) - 1) rows++; else row[to--] = row[y];
    while (to >= 0) row[to--] = 0;
    for (int x = 0; x < BK_W; x++) {
        int top = 0; while (top < BK_H && !(row[top] >> x & 1)) top++;
        int high = BK_H - top; for (int y = top; y < BK_H; y++) if (!(row[y] >> x & 1)) v -= 36;
        v -= high * 5 + (high > 11 ? (high - 11) * 20 : 0); if (last >= 0) v -= fk_abs(high - last) * 2;
        last = high;
    }
    return v + rows * 76;
}
int bk_think(const struct bk_side *s, struct bk_piece *to)
{
    int best = -1000000, found = 0;
    for (int t = 0; t < 4; t++) for (int x = 0; x < BK_W; x++) {
        struct bk_piece q = s->now; q.turn = (int8_t)t; q.x = (int8_t)x;
        if (!bk_fits(s, &q)) { q.y++; if (!bk_fits(s, &q)) continue; }
        q.y = (int8_t)bk_low(s, &q); int v = worth(s, &q); if (v > best) { best = v; *to = q; found = 1; }
    }
    return found;
}
