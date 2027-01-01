/* gfx_windows.c -- ExtendRR: which windows the player lays over each other for its next picture (see gfx.h; the player's side: GW_ in
 * abi/rr108.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * gw_walk goes through the player's list in the player's own screen task, right before the player does the same, and works out what it is
 * going to copy. It changes nothing: every sum is made in boxes of our own.
 */
#include "../../core/xrr.h"
#include "../../abi/rr108.h"
#include "../../platform/peek.h"
#include "gfx.h"

#ifdef GW_HOST
extern uint32_t gw_word(uint32_t a);
#else
static inline uint32_t gw_word(uint32_t a) { return *(const volatile uint32_t *)(uintptr_t)a; }
#endif

struct box { int32_t x0, y0, x1, y1; };
static int empty(const struct box *b) { return b->x0 >= b->x1 || b->y0 >= b->y1; }
static struct box box_at(uint32_t a) { return (struct box){ (int32_t)gw_word(a), (int32_t)gw_word(a + 4), (int32_t)gw_word(a + 8), (int32_t)gw_word(a + 12) }; }
static int there(uint32_t p) { return p >= 0x10000u && p < 0xc0000000u && !(p & 3); }
static struct box cut(struct box b, struct box to)
{
    if (b.x0 < to.x0) b.x0 = to.x0;
    if (b.y0 < to.y0) b.y0 = to.y0;
    if (b.x1 > to.x1) b.x1 = to.x1;
    if (b.y1 > to.y1) b.y1 = to.y1;
    return empty(&b) ? (struct box){ 0, 0, 0, 0 } : b;
}
static struct box moved(struct box b, int dx, int dy) { return (struct box){ b.x0 + dx, b.y0 + dy, b.x1 + dx, b.y1 + dy }; }
static struct box both(struct box a, struct box b, struct box limits)        /* the player's ChangeUpdateArea */
{
    if (!empty(&a)) {
        if (a.x0 < b.x0) b.x0 = a.x0;
        if (a.y0 < b.y0) b.y0 = a.y0;
        if (a.x1 > b.x1) b.x1 = a.x1;
        if (a.y1 > b.y1) b.y1 = a.y1;
    }
    return cut(b, limits);
}
static int put(struct gw_rect *to, int *n, struct box b, uint32_t flags, uint32_t solid)        /* what of it is on the screen */
{
    b = cut(b, (struct box){ 0, 0, GX_W, GX_H });
    if (empty(&b) || *n >= GW_MOST) return 0;
    to[(*n)++] = (struct gw_rect){ (int16_t)b.x0, (int16_t)b.y0, (int16_t)(b.x1 - b.x0), (int16_t)(b.y1 - b.y0), (uint8_t)(flags & 1), (uint8_t)solid };
    return (b.x1 - b.x0) * (b.y1 - b.y0);
}

int gw_known(void)
{
    static const uint32_t CODE[][2] = GW_WORDS;
    static int known;
    for (unsigned i = 0; !known && i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(CODE[i][0], &w) == 0 && w == CODE[i][1]) continue;
        xrr_log("GFXTEST_REFUSED 0x%x holds %08x, expected %08x: the player's windows cannot be read", (unsigned)CODE[i][0], (unsigned)w, (unsigned)CODE[i][1]);
        known = -1;
    }
    if (!known) known = 1;
    return known > 0;
}
void gw_walk(int layer, struct gw_pic *o)
{
    const uint32_t l = GW_LAYER + (uint32_t)layer * GW_LAYER_N;
    o->n = o->owns = o->all = o->dots = o->keyed = o->box = 0;
    if (layer < 0 || layer > 3 || !(gw_word(l) & 0x40000000u)) return;
    const uint32_t limits = gw_word(l + 0x44);
    if (!there(limits)) return;
    const struct box edge = box_at(limits), was = box_at(l + 0x34), more = box_at(l + 0x48), free_ = box_at(l + 0x5c);
    struct box all = was, seen = { 0, 0, 0, 0 };                             /* seen: round every box somebody owns up to */
    const struct box big = { -0x4000, -0x4000, 0x4000, 0x4000 };
    if (!empty(&more)) { all = both(all, more, edge); put(o->own, &o->owns, more, 0, 255); seen = both(seen, more, big); }
    if (!empty(&free_)) { all = both(all, free_, edge); put(o->own, &o->owns, free_, 0, 255); seen = both(seen, free_, big); }
    const int any = !empty(&all);
    if (any && !empty(&free_) && (gw_word(l + 0x88) & 0x40000000u)) {
        const int x = (int32_t)gw_word(l + 0x98), y = (int32_t)gw_word(l + 0x9c); const uint32_t size = gw_word(l + 0x8c);
        const int k = o->n, dots = put(o->copy, &o->n, cut(free_, (struct box){ x, y, x + (int)(size & 0xffff), y + (int)(size >> 16) }), 0, 255);
        if (o->n > k) o->dots += dots;
    }
    uint32_t w = gw_word(l + 0x70);
    for (int i = 0; i < 64 && there(w); i++, w = gw_word(w + 0x84)) {
        const uint32_t flags = gw_word(w + 4), its = gw_word(w + 0x50), solid = gw_word(w + 0x10) & 0xff;
        if (!(flags & 8) || !there(its)) continue;
        const int x = (int32_t)gw_word(w + 0x54), y = (int32_t)gw_word(w + 0x58);
        const struct box size = box_at(its), own = box_at(w + 0x40);
        struct box b = own;
        put(o->win, &o->all, moved(size, x, y), flags, solid);
        if (!any) continue;                      /* the player goes home before it comes to its windows */
        if (!empty(&own)) { put(o->own, &o->owns, moved(own, x, y), flags, solid); seen = both(seen, moved(own, x, y), big); }
        b = both(b, moved(all, -x, -y), size);
        if (empty(&b)) continue;
        const int dots = put(o->copy, &o->n, moved(b, x, y), flags, solid);
        o->dots += dots;
        if (flags & 1) o->keyed += dots;
    }
    if (!any) return;
    o->box = (all.x1 - all.x0) * (all.y1 - all.y0);
    /* a part of the layer's box that nobody owns up to: then the whole of it counts as drawn into. Never promise too much */
    if (!empty(&was) && (was.x0 < seen.x0 || was.y0 < seen.y0 || was.x1 > seen.x1 || was.y1 > seen.y1)) put(o->own, &o->owns, was, 0, 255);
}

int gw_inside(const struct gw_rect *what, int n, const struct gw_rect *of, int k)
{
    int dots = 0;
    if (k > GW_MOST) k = GW_MOST;
    for (int y = 0; y < GX_H; y++) {
        int16_t a[GW_MOST], b[GW_MOST]; int m = 0;                           /* the parts of this line that are in one of them, joined, from left to right */
        for (int i = 0; i < k; i++) {
            if (y < of[i].y || y >= of[i].y + of[i].h || of[i].w <= 0) continue;
            int16_t p = of[i].x, q = (int16_t)(of[i].x + of[i].w); int j = 0, e;
            while (j < m && b[j] < p) j++;
            for (e = j; e < m && a[e] <= q; e++) { if (a[e] < p) p = a[e]; if (b[e] > q) q = b[e]; }
            if (e == j) { for (int t = m; t > j; t--) { a[t] = a[t - 1]; b[t] = b[t - 1]; } m++; }
            else { for (int t = e; t < m; t++) { a[t - e + j + 1] = a[t]; b[t - e + j + 1] = b[t]; } m -= e - j - 1; }
            a[j] = p; b[j] = q;
        }
        for (int i = 0; i < n && m; i++) {
            if (y < what[i].y || y >= what[i].y + what[i].h) continue;
            for (int j = 0; j < m; j++) {
                int p = what[i].x > a[j] ? what[i].x : a[j], q = what[i].x + what[i].w < b[j] ? what[i].x + what[i].w : b[j];
                if (q > p) dots += q - p;
            }
        }
    }
    return dots;
}
