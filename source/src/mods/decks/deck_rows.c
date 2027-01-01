/* deck_rows.c -- ExtendRR: CDJ View with three or four decks: a row for each, 1 2 3 4 from the top (deck_scene.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As soon as deck 3 or 4 has a song, CDJ View's two screens become rows with one playhead and one beat scale; once the
 * songs have moved in, they are two screens again. The player's own decks are the larger ones.
 */
#include <string.h>
#include "deck_row.h"

enum { MAGIC = 0x524f5753, BETWEEN = 4 };
static const struct dk_shape SHAPE[2][2] = { { { 40, 84, 34 }, { 32, 56, 28 } }, { { 30, 64, 26 }, { 26, 48, 20 } } };       /* three decks, four: decks 1 and 2, decks 3 and 4 */
struct priv { uint32_t magic, set; struct dk_row row[4]; struct cdjv_state fx; char keys[40]; };
_Static_assert(sizeof(struct priv) <= sizeof ((struct cdjv_canvas *)0)->priv, "priv fits");
_Static_assert(ROW_W * 2 * (33 + 23) <= sizeof ((struct cdjv_canvas *)0)->ring / 2, "the rings fit: dk_row_ext() of the heights above");

int dk_rows_draw(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c)
{
    struct priv *p = (struct priv *)(void *)c->priv; const struct dk_shape *shape = SHAPE[q->there[0] && q->there[1]];
    uint32_t set = (uint32_t)(1 | q->there[0] << 1 | q->there[1] << 2); uint16_t *ring = c->ring; int y = 0, full = p->magic != MAGIC || p->set != set;
    c->nrects = 0; c->px_new = c->px_drawn = 0;
    if (full) {
        struct cv all = { c->px, 0, 0, CDJV_W, CDJV_H, 0 };
        memset(p, 0, sizeof *p); p->magic = MAGIC; p->set = set;
        cv_rect(&all, 0, 0, CDJV_W, CDJV_H, T_BG); dk_changed(c, 0, 0, CDJV_W, CDJV_H);
    }
    for (int i = 0; i < 4; i++) {
        const struct dk_shape *a = &shape[i / 2];
        if (i >= 2 && !q->there[i - 2]) continue;
        dk_row_draw(c, &p->row[i], ring, s, q, i, y, a, full);
        ring += ROW_W * dk_row_ext(a); y += dk_row_h(a) + BETWEEN;
    }
    dk_bottom(s, q, c, &p->fx, p->keys, full);
    return (int)c->nrects;
}
