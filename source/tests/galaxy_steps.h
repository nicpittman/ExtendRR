/* galaxy_steps.h -- ExtendRR: part of host_galaxy_test.c: one click of the knob on the song map (src/mods/galaxy/gal_walk.c, gal_board.c), slowly
 * and spun. A slow one is a short way and passes nothing that is nearer, the picture stands still until it has to move, and the far end is near.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
static double W_px[200000]; static int W_n;
static int by_size(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static void way_is(double px) { if (W_n < (int)(sizeof W_px / sizeof *W_px)) W_px[W_n++] = px; }
static void ways_say(char *o, size_t cap) { qsort(W_px, (size_t)W_n, sizeof *W_px, by_size); if (W_n) snprintf(o, cap, "%.0f/%.0f", W_px[W_n / 2], W_px[W_n - 1]); else snprintf(o, cap, "none"); W_n = 0; }
static double apart_px(const gal *g, int a, int b, int l) { return hypot(g->song[a].x - g->song[b].x, g->song[a].y - g->song[b].y) * GAL_Z[l] / 2048.; }
static int that_way(const gal *g, int a, int b, int way)     /* b lies in this quarter around a, worked out by its angle */
{
    const double t = atan2(g->song[b].y - g->song[a].y, g->song[b].x - g->song[a].x) * 180 / M_PI; if (g->song[a].x == g->song[b].x && g->song[a].y == g->song[b].y) return 0;
    return way == GAL_RIGHT ? fabs(t) <= 45 : way == GAL_LEFT ? fabs(t) >= 135 : way == GAL_DOWN ? t > 45 && t < 135 : t < -45 && t > -135;
}
/* clicks from one end of the map to the other, from the leftmost or topmost song; ms: between two of them */
static int clicks(const gal *g, int l, int way, int gap)
{
    static const int PIXELS[GAL_GEARS + 1] = { 0, 60, 90, 140, 200, 280, 400 };       /* galaxy.c, far_on */
    gal_spin s = { 0 }; int at = -1, n = 0; long now = 5000; const int flat = way < GAL_UP;
    for (uint32_t i = 0; i < g->n; i++) if ((int)i != g->me && g->song[i].from <= l && (at < 0 || (flat ? g->song[i].x < g->song[at].x : g->song[i].y < g->song[at].y))) at = (int)i;
    for (const int32_t line = flat ? GAL_H / 2 : GAL_W / 2; n < 2000; n++) { now += gap; const int k = gal_spin_gear(&s, now, 1, way), to = k ? gal_far(g, l, at, way, PIXELS[k], line) : gal_go(g, l, at, way); if (to == at) break; at = to; }
    return n;
}
static void star_steps(uint32_t n)
{
    gal g; made_up(&g, n, 1, 7); uint32_t passed = 0, wrong = 0, shaky = 0, left = 0, steps = 0, moves = 0; int over = 0; char t[2][24], flat[200] = "", high[200] = "", ends[120] = "";
    for (int by = 0; by < GAL_BYS; by++) {
        gal_map(&g, by, GAL_STARS); play(&g, 40); gal_levels(&g);
        for (int l = 0; l < g.levels; l++) {
            const uint32_t some = n > 600 && l ? 7 : 1;
            for (int axis = 0; axis < 2; axis++) {
                for (uint32_t i = 0; i < n; i += some) for (int way = 2 * axis; g.song[i].from <= l && (int)i != g.me && way < 2 * axis + 2; way++) {
                    const int to = gal_go(&g, l, (int)i, way); if (to == (int)i) continue;
                    const double px = apart_px(&g, (int)i, to, l); wrong += !that_way(&g, (int)i, to, way) && px > .01; if (!l) way_is(px);
                    for (uint32_t j = 0; j < n; j += some) if (g.song[j].from <= l + 1 && (int)j != g.me && j != i && that_way(&g, (int)i, (int)j, way)) passed += apart_px(&g, (int)i, (int)j, l) < px - .01;
                }
                if (!l) { ways_say(t[axis], sizeof t[axis]); char *const o = axis ? high : flat; snprintf(o + strlen(o), 200 - strlen(o), " %s %s", BY[by], t[axis]); }
            }
            /* as somebody walks who looks: any way, now and then back. The picture */
            int at = (int)g.order[0]; gal_cam c = { 0, 0, 0 }; gal_see(&c, &g, l, at); mu_r = 11;
            for (int k = 0, way = 0; k < 100; k++) {
                if (!mu(4)) way = (int)mu(4);
                const int to = gal_go(&g, l, at, way); if (to == at) { way = (int)mu(4); continue; }
                const gal_cam was = c; const int x = gal_px(&c, g.song[to].x), y = gal_py(&c, g.song[to].y), inside = x >= 90 && x <= GV_W - 90 && y >= 50 && y <= GV_H - 50; gal_see(&c, &g, l, to);
                const int dx = abs(gal_px(&was, c.x) - GV_W / 2), dy = abs(gal_py(&was, c.y) - GV_H / 2), moved = dx || dy; steps++; moves += moved; shaky += inside && moved;
                left += !gal_in(&c, &g.song[to]); const int need = (x < 90 ? 90 - x : x > GV_W - 90 ? x - GV_W + 90 : 0) + (y < 50 ? 50 - y : y > GV_H - 50 ? y - GV_H + 50 : 0); if (dx + dy - need > over) over = dx + dy - need;
                at = to;
            }
        }
        const int far_ = g.levels - 1; if (by == GAL_GENRE) snprintf(ends, sizeof ends, "whole map %d slow, %d spun; nearest level %d slow, %d spun", clicks(&g, 0, GAL_RIGHT, 125), clicks(&g, 0, GAL_RIGHT, 35), clicks(&g, far_, GAL_RIGHT, 125), clicks(&g, far_, GAL_RIGHT, 35));
        const int slow = clicks(&g, far_, GAL_RIGHT, 125), fast = clicks(&g, far_, GAL_RIGHT, 35); wrong += fast > 60 || clicks(&g, 0, GAL_RIGHT, 35) > 12 || clicks(&g, 0, GAL_DOWN, 35) > 12 || (n > 600 && fast * 2 > slow);
    }
    printf("     stars, %u songs, one click on the whole map, middle/longest in pixels: left and right%s\n       up and down%s\n       from the left end to the right one: %s\n", n, flat, high, ends);
    CHECK(!passed && !wrong, "Q1 stars, %u songs: a slow click goes to the nearest song that way, at every level (%u passed over), and the knob spun gets across the largest map in a few turns (%u wrong)", n, passed, wrong);
    CHECK(!shaky && !left && over <= 2, "Q2 the picture stands while the song is well inside it (%u times not), and moves only as far as it needs to (%d pixels more at most): in %.0f of 100 slow clicks", shaky, over, 100. * moves / steps);
    gal_free(&g);
}
static void row_steps(uint32_t n)
{
    static gal_board b; gal g; made_up(&g, n, 1, 7); uint32_t lines = 0, near_ = 0, back = 0, seen = 0, gone = 0, far_ = 0; char flat[200] = "", ends[200] = "", high[200] = "", t[24];
    for (int w = 0; w < 5; w++) {
        gal_map(&g, WAYS[w], GAL_ROWS); play(&g, 40); gb_make(&b, &g, 0); int slow = 0;
        for (int k = 0; k < b.names; k++) { const int i = (int)b.name[k].i, to = gb_name_of(&b, gb_step(&b, &g, i, 1)); slow += i != g.me; if (i != g.me && to != k && b.name[to].row == b.name[k].row) way_is(b.name[to].x - b.name[k].x); }
        ways_say(t, sizeof t); snprintf(flat + strlen(flat), sizeof flat - strlen(flat), " %s %s", BY[WAYS[w]], t);
        for (int k = 0; k < b.names; k++) for (int d = -1; d < 2; d += 2) {
            const int i = (int)b.name[k].i, x = gb_x(&b, &g, i); int at = i, n_ = 0; if (i == g.me) continue;
            for (int to; (to = gb_row(&b, &g, at, d, x)) != at; at = to, n_++) {
                const gb_name *a = &b.name[gb_name_of(&b, at)], *z = &b.name[gb_name_of(&b, to)]; int between = 0, nearer = 0;
                const int aside = abs(z->x - x) > 140;       /* then no line that way has a name near there, and it is the next line */
                for (int j = 0; j < b.names; j++) if ((int)b.name[j].i != g.me && (b.name[j].row - a->row) * d > 0) { const int there = abs(b.name[j].x - x) <= 140, before = (z->row - b.name[j].row) * d > 0; between += before && (there || aside); between += aside && there; nearer += b.name[j].row == z->row && abs(b.name[j].x - x) < abs(z->x - x); }
                gone += z->row - a->row != d; far_ += aside; if (aside) { n_ = 0; break; }
                lines += between || (z->row - a->row) * d <= 0; near_ += nearer; seen++; way_is(hypot(z->x - a->x, gb_y(&b, z->row) - gb_y(&b, a->row)));
            }
            for (int j = 0; j < n_; j++) at = gb_row(&b, &g, at, -d, x);
            if (n_) back += at != i;
        }
        ways_say(t, sizeof t); snprintf(high + strlen(high), sizeof high - strlen(high), " %s %s", BY[WAYS[w]], t); snprintf(ends + strlen(ends), sizeof ends - strlen(ends), " %s %d", BY[WAYS[w]], slow);
    }
    printf("     rows, %u songs, one click, middle/longest in pixels: left and right in a line%s\n       up and down%s\n       names on the page:%s\n", n, flat, high, ends);
    CHECK(!lines && !near_ && !back, "Q3 rows, %u songs: up and down is the next line with a name near where it began (%u clicks, %u wrong, %u not the nearest; %u passed a line, %u had to go far to the side), and as many clicks back end where it began (%u not)", n, seen, lines, near_, gone, far_, back);
    gal_free(&g);
}
static void spin(void)
{
    gal_spin s = { 0 }; long now = 0; int small = 1, up = 1, was = 0; for (int i = 0; i < 40; i++) small &= !gal_spin_gear(&s, now += 60 + (i * 37) % 200, 1, GAL_RIGHT);
    int most = 0; for (int i = 0; i < 12; i++) { const int k = gal_spin_gear(&s, now += 35, 1, GAL_RIGHT); up &= k >= was; was = most = k; }
    const int after = gal_spin_gear(&s, now += 200, 1, GAL_RIGHT); for (int i = 0; i < 8; i++) was = gal_spin_gear(&s, now += 35, 1, GAL_RIGHT);
    const int turned = gal_spin_gear(&s, now += 35, -1, GAL_LEFT), three = gal_spin_gear(&s, now, -1, GAL_LEFT) + gal_spin_gear(&s, now, -1, GAL_LEFT);
    gal_spin q = { 0 }; const int ten = gal_spin_gear(&q, 9000, 10, GAL_DOWN), twenty = gal_spin_gear(&q, 9010, 20, GAL_DOWN);
    CHECK(small && up && most == GAL_GEARS, "Q4 slowly, 60 ms and more between two clicks: always a small step; spun: it grows with every click, to %d", most);
    CHECK(!after && was == GAL_GEARS && !turned && !three, "Q5 the first slow click after that is a small step again, and so is the first one the other way (%d, %d)", after, turned);
    CHECK(ten && twenty > ten, "Q6 a click that the player counts as 10 or 20 is a spun one (%d, %d)", ten, twenty);
}
