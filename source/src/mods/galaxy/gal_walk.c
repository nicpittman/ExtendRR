/* gal_walk.c -- ExtendRR: GALAXY, from star to star, and which songs are stars from how near (gal.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As on a map of a country: from far away the big places have a name, from nearer the small ones too. A song is a star from the level on where it
 * has room for its name beside those that matter more: what follows best, what was played most, the best of each group. The others are dust
 * there. So whatever is a star can be read, there are never many of them, and the knob goes to each.
 *
 * A step (gal_go) goes to the nearest song in the quarter that the knob points to, and to none if there is none. The dust that is a star one
 * level nearer counts too: so a step is a short one, half as long as from star to star. Whoever turns towards the star they want, the way it
 * mostly lies, comes nearer with every step and gets there. The knob spun (gal_spin_gear) goes by the way on the screen instead, further with
 * every click (gal_far). The view stands still until the song comes near an edge, then it goes on as far as that takes: tests/host_galaxy_test.c.
 */
#include <stdlib.h>
#include <string.h>
#include "gal.h"

#define STAR_W 80                                /* pixels a star has for itself. More room: fewer stars, and more steps nearer until all have their name */
#define STAR_H 22
#define EDGE_X 90                                /* pixels: nearer to the edge the chosen star does not come, the view moves on */
#define EDGE_Y 50
#define SPIN_MS 170                              /* three clicks one after another in less: the knob is spun. A quick hand makes 6 to 8 in 250 ms, one that looks makes 1 to 3 */
#define FITS   12                                /* so many of those that follow best are stars from afar */

static uint32_t worth(const gal *g, uint32_t i, uint32_t place)              /* the lowest is a star first */
{
    const gal_song *s = &g->song[i];
    if ((int)i == g->me) return 0;
    if (g->has && place < FITS && s->cost < GAL_OUT) return 1 + place;
    if (g->isle[s->isle].best == (int)i) return 100u + s->isle;
    if (s->mark) return 200u + s->mark;
    return 1000u + place;
}
int gal_levels(gal *g)
{
    for (uint32_t i = 0; i < g->n; i++) { g->a[i] = (gal_key){ worth(g, i, g->n), i }; g->song[i].from = GAL_LEVELS - 1; }
    for (uint32_t k = 0; k < g->orders; k++) g->a[g->order[k]].k = worth(g, g->order[k], k);
    gal_sort(g->a, g->n);
    g->levels = GAL_LEVELS;
    for (int l = 0; l < GAL_LEVELS - 1; l++) {
        const int32_t w = STAR_W * 2048 / GAL_Z[l], h = STAR_H * 2048 / GAL_Z[l], cw = GAL_W / w + 1, ch = GAL_H / h + 1; uint32_t left = 0;
        uint32_t *cell = calloc((size_t)(cw * ch), sizeof *cell);            /* the star in it, from 1: two in one would be too close */
        if (!cell) return 0;
        for (int pass = 0; pass < 2; pass++) for (uint32_t k = 0; k < g->n; k++) {
            const uint32_t i = g->a[k].i; gal_song *s = &g->song[i];
            const int cx = s->x < 0 ? 0 : s->x / w < cw ? s->x / w : cw - 1, cy = s->y < 0 ? 0 : s->y / h < ch ? s->y / h : ch - 1; int room = 1;
            if ((s->from < l) != !pass) continue;        /* first those that are stars already */
            for (int y = cy ? cy - 1 : 0; pass && room && y <= cy + 1 && y < ch; y++) for (int x = cx ? cx - 1 : 0; room && x <= cx + 1 && x < cw; x++) {
                const uint32_t o = cell[y * cw + x]; if (!o) continue;
                const int dx = g->song[o - 1].x - s->x, dy = g->song[o - 1].y - s->y;
                room = dx >= w || -dx >= w || dy >= h || -dy >= h;
            }
            if (room) { cell[cy * cw + cx] = i + 1; if (pass) s->from = (uint8_t)l; } else left++;
        }
        free(cell);
        if (!left) { g->levels = l + 1; break; }
    }
    return 1;
}
void gal_cam_hold(gal_cam *c)
{
    const int32_t hx = GV_W * 1024 / c->z, hy = GV_H * 1024 / c->z;
    if (c->x < hx) c->x = hx;
    if (c->x > GAL_W - hx) c->x = GAL_W - hx;
    if (c->y < hy) c->y = hy;
    if (c->y > GAL_H - hy) c->y = GAL_H - hy;
}
void gal_see(gal_cam *c, const gal *g, int level, int at)
{
    const int same = c->z == GAL_Z[level]; c->z = GAL_Z[level];
    if (at >= 0) {
        const gal_song *s = &g->song[at]; const int32_t x = (GV_W / 2 - EDGE_X) * 2048 / c->z, y = (GV_H / 2 - EDGE_Y) * 2048 / c->z;       /* so far from the middle it may be */
        if (!same) { c->x = s->x; c->y = s->y; }
        if (s->x > c->x + x) c->x = s->x - x; else if (s->x < c->x - x) c->x = s->x + x;
        if (s->y > c->y + y) c->y = s->y - y; else if (s->y < c->y - y) c->y = s->y + y;
    }
    gal_cam_hold(c);
}
/* the star nearest to (x, y) in this quarter around the song at. Itself: there is none */
static int nearest(const gal *g, int level, int at, int way, int32_t x, int32_t y)
{
    const gal_song *a = &g->song[at]; const int flat = way < GAL_UP, d = way & 1 ? 1 : -1; int to = at; int64_t best = (int64_t)1 << 62;
    for (uint32_t i = 0; i < g->n; i++) {
        const gal_song *s = &g->song[i]; if (s->from > level || (int)i == at || (int)i == g->me) continue;
        int32_t on = (flat ? s->x - a->x : s->y - a->y) * d, side = flat ? s->y - a->y : s->x - a->x;
        if (!on && !side) on = ((int)i - at) * d > 0;                        /* one on top of the other */
        if (on <= 0) continue;
        side = side < 0 ? -side : side;
        if (flat ? side > on : side >= on) continue;
        const int64_t dx = s->x - x, dy = s->y - y, far_ = dx * dx + dy * dy;
        if (far_ < best) { best = far_; to = (int)i; }
    }
    return to;
}
int gal_go(const gal *g, int level, int at, int way) { const gal_song *a = &g->song[at]; return nearest(g, level + 1, at, way, a->x, a->y); }
int gal_far(const gal *g, int level, int at, int way, int px, int32_t line)
{
    const gal_song *a = &g->song[at]; const int32_t on = (int32_t)((int64_t)px * 2048 / GAL_Z[level]) * (way & 1 ? 1 : -1);
    const int to = way < GAL_UP ? nearest(g, level, at, way, a->x + on, line) : nearest(g, level, at, way, line, a->y + on);
    return to == at ? gal_go(g, level, at, way) : to;
}

/* ------------------------------ slow and fast ------------------------------ */
int gal_spin_gear(gal_spin *s, long now, int d, int way)
{
    const int f = d < 0 ? -d : d;
    if (s->way != way + 1) { memset(s, 0, sizeof *s); s->way = way + 1; }
    const int fast = f >= 10 || (s->at[2] && now - s->at[2] < SPIN_MS);
    s->at[2] = s->at[1]; s->at[1] = s->at[0]; s->at[0] = now ? now : 1;
    s->run = fast ? s->run + (f >= 20 ? 3 : f >= 10 ? 2 : 1) : 0;
    if (s->run > GAL_GEARS) s->run = GAL_GEARS;
    return s->run;
}
