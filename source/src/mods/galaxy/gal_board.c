/* gal_board.c -- ExtendRR: the song map as rows (gal_board.h). No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Who gets a name first: what plays, its best next songs, then all others in that order, as long as there is room near their tempo.
 */
#include <stdio.h>
#include <string.h>
#include "../../ui/ui.h"
#include "gal_board.h"

void gal_title(const char *t, char *o, size_t cap);          /* gal_names.c */
#define MOST_W 184                               /* no name is wider */
#define AIR    14                                /* between two of them */
#define NEAR   104                               /* a name stands no further than this from its tempo; the best ones may */
#define WIDE   2                                 /* so many of the best ones side by side, or they stand too far from their tempo */
#define SPOT   16
#define TRIES  4                                 /* so many found no room at this spot of their lane: nobody asks there again */

static int title(const gal *g, uint32_t i, int badge, char *t, size_t cap)   /* how wide */
{
    gal_title(gal_text(g, g->song[i].title), t, cap);
    if (!t[0]) snprintf(t, cap, "(no title)");
    const int w = ui_text_w(&UI_R, t) + (badge ? GB_BADGE : 0);
    return w > MOST_W ? MOST_W : w;
}
static int is_free(const gal_board *b, int row, int x, int w)
{
    for (int k = 0; k < b->names; k++) if (b->name[k].row == row && x < b->name[k].x + b->name[k].w + AIR && b->name[k].x < x + w + AIR) return 0;
    return 1;
}
static void put(gal_board *b, uint32_t i, int lane, int row, int x, int w, int next, const char *t)
{
    gb_name *n = &b->name[b->names++];
    n->i = i; n->lane = (uint8_t)lane; n->row = (uint8_t)row; n->x = (int16_t)x; n->w = (int16_t)w; n->next = (uint8_t)next; snprintf(n->t, sizeof n->t, "%s", t);
}
static int near(gal_board *b, const gal *g, uint32_t i)      /* 1 = it has its name now */
{
    const gb_lane *l = &b->lane[g->song[i].y]; char t[44]; const int w = title(g, i, 0, t, sizeof t);
    if (b->names == GB_NAMES) return 0;
    for (int off = 0; off <= NEAR; off += 8) for (int side = 0; side < 2; side++) {
        int x = g->song[i].x + (side ? off : -off); if (x > GB_W - w) x = GB_W - w; if (x < 0) x = 0;
        for (int r = 0; r < l->rows; r++) if (is_free(b, l->row + r, x, w)) { put(b, i, g->song[i].y, l->row + r, x, w, 0, t); return 1; }
    }
    return 0;
}
static int before(const gb_name *a, const gb_name *b) { return a->row != b->row ? a->row < b->row : a->x < b->x; }
static void in_order(gal_board *b)
{
    for (int k = 1; k < b->names; k++) { const gb_name n = b->name[k]; int j = k; for (; j && before(&n, &b->name[j - 1]); j--) b->name[j] = b->name[j - 1]; b->name[j] = n; }
}
static void tempo(char *o, size_t cap, uint32_t a, uint32_t z)
{
    a = (a + 50) / 100; z = (z + 50) / 100;
    if (!z) snprintf(o, cap, "no BPM"); else if (!a) snprintf(o, cap, "up to %u", (unsigned)z); else if (a == z) snprintf(o, cap, "%u", (unsigned)a); else snprintf(o, cap, "%u to %u", (unsigned)a, (unsigned)z);
}

/* ------------------------------ groups as lanes ----------------------------- */
/* what plays and its best next songs: k = 0 is what plays, -1 = there is none like that */
static int best(const gal *g, int k) { return !k ? g->me : g->has && (uint32_t)k <= g->orders && g->song[g->order[k - 1]].cost < GAL_OUT ? (int)g->order[k - 1] : -1; }
static void best_of(gal_board *b, const gal *g, int lane)    /* those of this lane always have their name: side by side, as near to their tempo as that goes */
{
    int of[GB_NEXT + 1], nr[GB_NEXT + 1], n = 0; const gb_lane *l = &b->lane[lane];
    for (int k = 0; k <= GB_NEXT; k++) { const int i = best(g, k); int j = n; if (i < 0 || g->song[i].y != lane) continue; for (; j && g->song[of[j - 1]].x > g->song[i].x; j--) { of[j] = of[j - 1]; nr[j] = nr[j - 1]; } of[j] = i; nr[j] = k; n++; }
    for (int r = 0; r < l->rows && r < n; r++) {
        const int from = b->names; int end = 0; char t[44];
        for (int k = r; k < n; k += l->rows) { const int w = title(g, (uint32_t)of[k], 1, t, sizeof t); put(b, (uint32_t)of[k], lane, l->row + r, g->song[of[k]].x, w, nr[k], t); }
        for (int again = 0; again < 12; again++) for (int k = from; k + 1 < b->names; k++) {         /* two that touch: each gives way by half */
            gb_name *q = &b->name[k]; const int o = q->x + q->w + AIR - q[1].x; if (o > 0) { q->x = (int16_t)(q->x - (o + 1) / 2); q[1].x = (int16_t)(q[1].x + (o + 1) / 2); }
        }
        for (int k = from; k < b->names; k++) { gb_name *q = &b->name[k]; if (q->x < end) q->x = (int16_t)end; end = q->x + q->w + AIR; }
        end = GB_W + AIR;
        for (int k = b->names - 1; k >= from; k--) { gb_name *q = &b->name[k]; if (q->x > end - AIR - q->w) q->x = (int16_t)(end - AIR - q->w); end = q->x; }
    }
}
static void rows_for(gal_board *b, const gal *g) /* one for each lane, and those that are left to the lanes with the most songs, by the root of how many */
{
    b->rows = 0;
    for (int k = 0; k < b->lanes; k++) { int need = 0; for (int j = 0; j <= GB_NEXT; j++) { const int i = best(g, j); need += i >= 0 && g->song[i].y == k; } b->rows += b->lane[k].rows = need > WIDE ? (uint8_t)((need + WIDE - 1) / WIDE) : 1; }
    while (b->rows < GB_ROWS) {
        int to = -1; uint32_t most = 0;
        for (int k = 0; k < b->lanes; k++) { const gb_lane *l = &b->lane[k]; const uint32_t v = gal_root(l->n * 256) / l->rows; if (l->n > 3u * l->rows && v > most) { most = v; to = k; } }
        if (to < 0) break;
        b->lane[to].rows++; b->rows++;
    }
    for (int k = 0, r = 0; k < b->lanes; k++) { b->lane[k].row = (uint8_t)r; r += b->lane[k].rows; }
}
static void groups(gal_board *b, gal *g)
{
    uint8_t miss[GB_ROWS][GB_W / SPOT + 1] = { { 0 } }; int last = -100;
    b->lanes = g->isles < GB_ROWS ? g->isles : GB_ROWS;
    for (int k = 0; k < b->lanes; k++) { snprintf(b->lane[k].name, GAL_NAME, "%s", g->isle[k].name); b->lane[k].n = 0; }
    for (uint32_t r = 0; r < g->n; r++) {        /* g->a: from the slowest to the fastest */
        gal_song *s = &g->song[g->a[r].i]; s->x = (int16_t)(g->n > 1 ? r * (GB_W - 1) / (g->n - 1) : 0); s->y = (int16_t)(s->isle < b->lanes ? s->isle : b->lanes - 1); b->lane[s->y].n++;
        const uint32_t bpm = s->bpm / 100u;
        if (bpm && (!b->ticks || b->tick[b->ticks - 1].bpm != bpm) && b->ticks < 12 && s->x - last >= 54 && s->x < GB_W - 24) { b->tick[b->ticks].x = s->x; b->tick[b->ticks++].bpm = (uint16_t)bpm; last = s->x; }
        if (g->ask.bpm && b->here < 0 && s->bpm >= g->ask.bpm) b->here = s->x;
    }
    if (g->ask.bpm && b->here < 0) b->here = GB_W - 1;       /* faster than all of them */
    rows_for(b, g);
    for (int k = 0; k < b->lanes; k++) best_of(b, g, k);
    for (uint32_t k = 0; k < g->orders; k++) {
        const uint32_t i = g->order[k]; const int y = g->song[i].y; if (k < GB_NEXT && best(g, (int)k + 1) >= 0) continue;
        uint8_t *const m = &miss[y][g->song[i].x / SPOT]; if (*m < TRIES && !near(b, g, i)) ++*m;
    }
}

/* ------------------------------ steps of tempo ------------------------------ */
static void cells(gal_board *b, gal *g, int lane, const uint32_t *of, int n, int cols)       /* these songs, from the slowest on, side by side */
{
    const int wide = GB_W / cols; char t[44];
    for (int k = 0; k < n && b->names < GB_NAMES; k++) {
        const uint32_t i = of[k]; int next = 0; for (uint32_t j = 0; g->has && j < GB_NEXT && j < g->orders; j++) if (g->order[j] == i && g->song[i].cost < GAL_OUT) next = (int)j + 1;
        int w = title(g, i, next || (int)i == g->me, t, sizeof t); if (w > wide - AIR) w = wide - AIR;
        put(b, i, lane, b->lane[lane].row + k / cols, k % cols * wide, w, next, t);
    }
}
static void steps(gal_board *b, gal *g)
{
    const int few = g->n <= GB_FULL, cols = !few ? 4 : (int)(g->n + GB_ROWS - 1) / GB_ROWS, per = few ? cols : 0; uint32_t first[GB_ROWS + 1]; int two = -1, most = 4;
    b->steps = 1; b->cols = cols; b->lanes = few ? ((int)g->n + cols - 1) / cols : GB_ROWS - 1;
    for (int k = 0; k <= b->lanes; k++) { first[k] = few ? (uint32_t)(k * per) : (uint32_t)((uint64_t)g->n * (uint32_t)k / (uint32_t)b->lanes); if (first[k] > g->n) first[k] = g->n; }
    for (int k = 0; k < b->lanes; k++) {
        gb_lane *l = &b->lane[k]; l->n = first[k + 1] - first[k]; l->rows = 1;
        tempo(l->name, sizeof l->name, g->song[g->a[first[k]].i].bpm, g->song[g->a[first[k + 1] - 1].i].bpm);
        for (uint32_t r = first[k]; r < first[k + 1]; r++) { gal_song *s = &g->song[g->a[r].i]; s->y = (int16_t)k; s->x = (int16_t)((r - first[k]) * GB_W / l->n); if (g->ask.bpm && b->here_lane < 0 && s->bpm >= g->ask.bpm) b->here_lane = k; }
    }
    if (!few) for (int k = 0; k < b->lanes; k++) {           /* the one with more of the best next songs than one row holds has two */
        int here = g->me >= 0 && g->song[g->me].y == k; for (uint32_t j = 0; g->has && j < GB_NEXT && j < g->orders; j++) here += g->song[g->order[j]].y == k;
        if (here > most) { most = here; two = k; }
    }
    if (!few) b->lane[two < 0 ? b->here_lane < 0 ? 0 : b->here_lane : two].rows = 2;
    for (int k = 0, r = 0; k < b->lanes; k++) { b->lane[k].row = (uint8_t)r; r += b->lane[k].rows; b->rows = r; }
    for (int k = 0; k < b->lanes; k++) {
        const int room = few ? per : 4 * b->lane[k].rows; uint32_t of[GB_FULL]; int n = 0;
        if (few || b->lane[k].n <= (uint32_t)room) for (uint32_t r = first[k]; r < first[k + 1]; r++) of[n++] = g->a[r].i;
        else {                                   /* what plays, then the best ones, put back in the order of their tempo */
            if (g->me >= 0 && g->song[g->me].y == k) of[n++] = (uint32_t)g->me;
            for (uint32_t j = 0; j < g->orders && n < room; j++) if (g->song[g->order[j]].y == k) of[n++] = g->order[j];
            for (int p = 1; p < n; p++) { const uint32_t i = of[p]; int j = p; for (; j && g->song[of[j - 1]].x > g->song[i].x; j--) of[j] = of[j - 1]; of[j] = i; }
        }
        cells(b, g, k, of, n, cols);
    }
}

#define SOFT 9                                   /* each song counts so far to both sides */
static void bars(gal_board *b, const gal *g)
{
    static uint16_t n[GB_W];                     /* the worker's own */
    for (int k = 0; k < b->lanes; k++) {
        uint32_t most = 1; memset(n, 0, sizeof n);
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].y == k) n[g->song[i].x]++;
        for (int put = 0; put < 2; put++) for (int x = 0; x < GB_W; x++) {
            uint32_t v = 0; for (int o = -SOFT; o <= SOFT; o++) if (x + o >= 0 && x + o < GB_W) v += n[x + o] * (uint32_t)(SOFT + 1 - (o < 0 ? -o : o));
            if (!put) { if (v > most) most = v; } else b->bar[k][x] = (uint8_t)(v * 255 / most);
        }
    }
}

void gb_make(gal_board *b, gal *g, int whole)
{
    memset(b, 0, sizeof *b); b->here = b->here_lane = -1;
    if (!g->n) return;
    for (uint32_t i = 0; i < g->n; i++) g->a[i] = (gal_key){ g->song[i].bpm, i };
    gal_sort(g->a, g->n);
    if (g->isles > 1 || whole) groups(b, g); else steps(b, g);
    in_order(b);
    b->all = (uint32_t)b->names == g->orders + (g->me >= 0) || (uint32_t)b->names == g->n;
    if (!b->steps) bars(b, g);
    b->row_h = (GB_H - b->lanes * GB_STRIP) / b->rows; if (b->row_h > 24) b->row_h = 24;
}

/* ----------------------------------- the way -------------------------------- */
int gb_y(const gal_board *b, int row)
{
    int lanes = 0; for (int k = 1; k < b->lanes; k++) lanes += b->lane[k].row <= row;
    return row * b->row_h + lanes * GB_STRIP;
}
int gb_over(const gal_board *b, const gb_name *a, const gb_name *n) { (void)b; return a->row == n->row && a->x < n->x + n->w + 8 && n->x < a->x + a->w + 8; }
int gb_name_of(const gal_board *b, int song) { for (int k = 0; k < b->names; k++) if (b->name[k].i == (uint32_t)song) return k; return -1; }
int gb_step(const gal_board *b, const gal *g, int song, int d)
{
    const int way = d < 0 ? -1 : 1; int k = gb_name_of(b, song), at = song;
    if (k < 0) {                                 /* it has no name: from where its name would be */
        const gb_name n = { .row = b->lane[g->song[song].y].row, .x = g->song[song].x };
        for (k = 0; k < b->names && before(&b->name[k], &n); k++) { }
        if (way > 0) k--;
    }
    for (int left = d * way; left; ) { k += way; if (k < 0 || k >= b->names) break; if ((int)b->name[k].i == g->me) continue; at = (int)b->name[k].i; left--; }
    return at;
}
int gb_x(const gal_board *b, const gal *g, int song) { const int k = gb_name_of(b, song); return k < 0 ? g->song[song].x : b->name[k].x; }
static int in_line(const gal_board *b, const gal *g, int row, int x, int *off)          /* the name nearest to x there, -1 = there is none */
{
    int to = -1; for (int j = 0; j < b->names; j++) { const int o = b->name[j].x > x ? b->name[j].x - x : x - b->name[j].x; if (b->name[j].row == row && (int)b->name[j].i != g->me && (to < 0 || o < *off)) { to = j; *off = o; } }
    return to;
}
int gb_row(const gal_board *b, const gal *g, int song, int d, int x)
{
    const int way = d < 0 ? -1 : 1, k = gb_name_of(b, song); int row = k < 0 ? b->lane[g->song[song].y].row : b->name[k].row, at = song;
    for (int left = d * way; left; left--) {
        int to = -1, off = 0; for (int r = row + way; r >= 0 && r < b->rows; r += way) { const int j = in_line(b, g, r, x, &off); if (j >= 0 && (off <= GB_ASIDE || to < 0)) to = j; if (j >= 0 && off <= GB_ASIDE) break; }
        if (to < 0) break;
        at = (int)b->name[to].i; row = b->name[to].row;
    }
    return at;
}
