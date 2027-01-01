/* cdjview_upright.c -- ExtendRR: CDJ View, waveforms that stand upright (cdjview_upright.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The columns of the lying waveform (cdjview_lane.c) are the rows here, from the bottom up; the ring is turned the same way
 * (g->up), so a row is one piece of memory. Letters and numbers stand upright.
 */
#include <string.h>
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */
#include "cdjview_upright.h"

enum { BOX = 16, NEXT_H = 30, IN = 11, PLACE = 5, FLAG = 14 };           /* a hot cue's letter; the count to the next cue, below "now"; of the whole song: inside of its peaks, a letter's line, its height */

void upright_geometry(struct lane_geom *g, const struct cdjv_rect *r, unsigned playhead_q8, int side, int rail)
{
    int ext = (r->w - rail) / 2;
    *g = (struct lane_geom){ .x = r->x + (side < 0 ? r->w - 2 * ext : 0), .y = r->y, .w = r->h, .h = 2 * ext, .ext = ext, .head = (r->h - 1) * (int)playhead_q8 / 256, .up = 1, .side = side, .rail = rail };
}
static struct cv within(const struct cv *v, int x, int y, int w, int h)  /* the same canvas, clipped to a box as well: a loop, a cue or "now" at its very edge is thicker than what is left */
{
    struct cv c = *v;
    if (c.x0 < x) c.x0 = x;
    if (c.y0 < y) c.y0 = y;
    if (c.x1 > x + w) c.x1 = x + w;
    if (c.y1 > y + h) c.y1 = y + h;
    return c;
}
static int outer(const struct lane_geom *g, int w, int gap)              /* where something w wide stands on the outer side; gap: from the waveform, if it has a strip */
{
    if (g->rail) return g->side < 0 ? g->x - gap - w : g->x + 2 * g->ext + gap;
    return g->side < 0 ? g->x : g->x + 2 * g->ext - w;
}
static void letter(struct cv *v, int x, int y, int h, int font, int ch, uint16_t c)
{
    char t[2] = { (char)ch, 0 };
    cv_rect(v, x, y, BOX, h, c); cv_text_mid(v, x, y, BOX, h, t, font, T_INK);
}
static void number(struct cv *v, const struct lane_geom *g, int y, const char *t, uint16_t c)       /* on the outer side; in a strip never wider than it */
{
    int font = g->rail && cv_text_w(t, T_S) > g->rail ? T_CHIP : T_S, w = cv_text_w(t, font);
    cv_text(v, g->rail ? outer(g, w, w + 4 > g->rail ? g->rail - w : 4) : outer(g, w + 4, 0) + 2, y, t, font, c);
}
/* How far to the next cue, in bars.beats: "TO A", and under it the count. Words, no box: a box with a letter stands at its cue's own place and nowhere else */
static void next_draw(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, int y)
{
    char t[2] = { (char)lv->next.ch, 0 }; int x = outer(g, cv_text_w("TO A", T_CHIP), 2);
    x = cv_text(v, x, y, "TO ", T_CHIP, T_DIM);
    if (lv->next.kind == CDJV_CUE_HOT) cv_text(v, x, y, t, T_CHIP, lv->next.c); else cv_tri(v, x + 5, y + 10, 5, 9, -1, lv->next.c);
    number(v, g, y + 15, lv->next.t, T_TEXT);
}
static void lane_in(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring)          /* g->only */
{
    const int goes = lane_goes(g), stands = lane_stands(g);
    int x = g->x, w = 2 * g->ext, mid = x + g->ext, bot = g->y + g->w - 1, now = bot - lv->head, at = (lv->first % g->w + g->w) % g->w;
    int next = g->rail && lv->next.t[0] ? now + 6 : g->y - 100, low = g->rail ? 8 : 0;          /* its top; a hot cue's letter goes through it, no number does. In the strip letters and numbers are beside their line, else over it */
    for (int i = 0; i < lv->nmarks; i++) { int l = bot - lv->mark[i].lab - BOX + low; if (lv->mark[i].kind == CDJV_CUE_HOT && l < next + NEXT_H && l + BOX + 2 > next) { next = g->y - 100; break; } }
    if (goes && g->rail) cv_rect(v, g->side < 0 ? x - g->rail : x + w, g->y, g->rail, g->w, T_BG);
    if (lane_bare(lv->msg)) { cv_rect(v, x, g->y, w, g->w, T_LANE); if (lv->msg != 1 && lv->msg != 6) cv_rect(v, x, now, w, 2, T_HEAD); lane_says(v, x, w, (g->y + now) / 2, T_M, lv); return; }
    for (int j = 0; j < g->w && goes; j++) {
        const uint16_t *src = ring + (at + j) % g->w * g->ext; uint16_t *o = v->px + (bot - j) * CDJV_W + mid;
        memcpy(o, src, (size_t)g->ext * 2);
        for (int r = 0; r < g->ext; r++) o[-1 - r] = src[r];
    }
    if (goes) v->n += (uint32_t)(w * g->w);
    if (goes && lv->loop_a <= lv->loop_b) {
        uint16_t c = lv->loop_on ? T_LOOP : T_EDGE; int y = bot - lv->loop_b, h = lv->loop_b - lv->loop_a;
        if (lv->loop_on) cv_behind(v, x, y, w, h, cv_mix(T_LANE, T_LOOP, 72));
        cv_rect(v, x, y, 3, h, c); cv_rect(v, x + w - 3, y, 3, h, c); cv_rect(v, x, y - 1, w, 3, c); cv_rect(v, x, y + h - 1, w, 3, c);
    }
    for (int j = 0; j < g->w && goes; j++) {                            /* the beats, on both sides */
        if (!lv->beat[j]) continue;
        const int bar = !(lv->beat[j] & 1), l = bar ? 14 : 7;
        const uint16_t c = wave_mark(lv->beat[j] > 2 ? cv_mix(T_LANE, T_OURS, lv->ours == 2 ? 256 : 150) : bar ? T_BAR : T_BEAT, g->how);
        cv_rect(v, x, bot - j - bar, l, 2 + bar, c); cv_rect(v, x + w - l, bot - j - bar, l, 2 + bar, c);
    }
    for (int i = 0; i < lv->nnums && stands; i++) {                     /* not on the line for "now", and not on the count */
        int y = bot - lv->num[i].x - 14 + low; char t[12]; put_num(t, lv->num[i].n, 1);
        if (y <= g->y || y + 14 > bot || (y < now + 4 && y + 17 > now - 4) || (y < next + NEXT_H && y + 17 > next)) continue;
        number(v, g, y, t, wave_mark(T_DIM, g->how));
    }
    for (int i = 0; i < LANE_AHEAD && stands; i++) {                    /* 4 8 16 32 beats from "now"; a letter that comes by goes first */
        int y = bot - lv->ahead[i] - 7, free = lv->ahead[i] && y > g->y; char t[4]; put_num(t, 4u << i, 1);
        for (int j = 0; j < lv->nmarks && free; j++) { int l = bot - lv->mark[j].lab - BOX + low; free = lv->mark[j].kind != CDJV_CUE_HOT || l > y + 17 || l + BOX + 3 < y; }
        if (free) number(v, g, y, t, wave_mark(T_DIM, g->how));
    }
    phr_lane(v, g, lv);
    if (goes && lv->slip >= 0) for (int i = 0; i < w; i += 10) cv_rect(v, x + i, bot - lv->slip - 1, 6, 3, T_SLIP);
    if (stands && lv->slip_off) { int up = lv->slip_off > 0, tip = up ? g->y + 3 : bot - 3; cv_tri(v, mid, up ? tip - 3 : tip + 3, 14, 16, up ? 1 : -1, T_BG); cv_tri(v, mid, tip, 9, 10, up ? 1 : -1, T_SLIP); }       /* it goes on beyond the edge */
    for (int i = lv->nmarks; i-- > 0;) {                                 /* the first of two cues in one place stays readable */
        int y = bot - lv->mark[i].x, l = bot - lv->mark[i].lab - BOX + low, s = outer(g, BOX, 2);
        if (lv->mark[i].kind != CDJV_CUE_HOT) { if (goes) { cv_rect(v, x, y, 22, 2, lv->mark[i].c); cv_rect(v, x + w - 22, y, 22, 2, lv->mark[i].c); } continue; }        /* CUE and memory cues: only from both edges, longer than a beat */
        if (goes) cv_rect(v, x, y, w, 2, lv->mark[i].c);
        if (!stands || l > bot) continue;
        letter(v, s, l, BOX, T_S, lv->mark[i].ch, lv->mark[i].c);
        int from = l + (g->rail ? low : BOX - 1), tie = g->rail ? (g->side < 0 ? s + BOX : s - 2) : g->side < 0 ? s : s + BOX - 2;       /* a letter that had to move up is tied to its line */
        if (from <= y) cv_rect(v, tie, from, 2, y + 2 - from, lv->mark[i].c);
    }
    plan_upright(v, x, w, bot - lv->plan.x - 1, g->side, g->y, &lv->plan, goes ? stands ? 0 : PLAN_LINE : PLAN_FLAG);
    if (!stands) return;
    cv_rect(v, x, now - 2, w, 6, T_BG); cv_rect(v, x, now, w, 2, T_HEAD);
    if (next > g->y) next_draw(v, g, lv, next);
    char own[24];
    if (lane_ours(own, sizeof own, lv)) {                                /* whose grid this is, at the foot */
        const int f = cv_text_w(own, T_S) + 8 <= w ? T_S : T_CHIP, tw = cv_text_w(own, f), h = cv_text_h(f), left = mid - tw / 2;
        if (tw + 8 <= w) { cv_rect(v, left - 4, bot - h - 6, tw + 8, h + 6, T_BG); cv_text(v, left, bot - h - 3, own, f, T_OURS); }
    }
    if (lv->msg) lane_says(v, x, w, (g->y + now) / 2, T_M, lv);
}

void upright_lane(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring)
{
    struct cv c = within(v, g->x - (g->side < 0 ? g->rail : 0), g->y, 2 * g->ext + g->rail, g->w);
    if (!lv->phase || lane_bare(lv->msg)) { lane_in(&c, g, lv, ring); v->n = c.n; return; }
    struct lane_geom h = *g;                                            /* as lane_draw() */
    h.only = LANE_GOES; lane_in(&c, &h, lv, ring);
    cv_slide(&c, g->x, g->y, 2 * g->ext, g->w, lv->phase, 1);
    h.only = LANE_STANDS; lane_in(&c, &h, lv, ring); v->n = c.n;
}

static unsigned light(int how) { return how == WAVE_HEARD ? 256 : how == WAVE_CUED ? 212 : 198; }          /* a whole song is small: less dark than wave_shade() */
void over_stack(struct cv *v, const struct over_cols *k, int col, int x, int y, int dir, int how, int played)
{
    int run[4]; uint16_t ink[3];
    if (!over_runs(k, col, run, ink)) return;
    for (int i = 0; i < 3; i++) {
        int n = run[i + 1] - run[i]; if (n <= 0) continue;
        uint16_t c = cv_mix(T_LANE, ink[i], (played ? 97u : 256u) * light(how) / 256u);
        if (!dir) cv_rect(v, x, y - run[i + 1], 1, n, c); else cv_rect(v, dir > 0 ? x + run[i] : x - run[i + 1], y, n, 1, c);
    }
}
static void side_rect(struct cv *v, const struct cdjv_rect *r, int side, int q, int y, int w, int h, uint16_t c) { cv_rect(v, side < 0 ? r->x + r->w - q - w : r->x + q, y, w, h, c); }      /* q: from the inner side */
static void over_in(struct cv *v, const struct cdjv_rect *r, const struct over_view *o, const struct over_cols *k, int side, int how)
{
    int bot = r->y + r->h - 1, ext = UPRIGHT_EXT(r->w), now = o->pos == 0xffff ? 0 : o->pos, y = bot - now, letters = r->w >= UPRIGHT_LETTERS;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!o->wave) return;
    side_rect(v, r, side, IN, r->y, ext, r->h, T_LANE);
    int from = bot + 1 - v->y1, to = bot + 1 - v->y0;                    /* most pictures only move the line: just the rows that are drawn */
    for (int j = from < 0 ? 0 : from; o->wave == 2 && j < r->h && j < to; j++) over_stack(v, k, j, side < 0 ? r->x + r->w - IN : r->x + IN, bot - j, side, how, j < now);
    if (!o->len_ms) return;
    side_rect(v, r, side, 8, r->y, 2, y - r->y, T_TEXT); side_rect(v, r, side, 8, y, 2, bot + 1 - y, T_EDGE);          /* white: what is left */
    for (int i = 0; i < o->nparts; i++) phr_bar(v, side < 0 ? r->x + r->w - 7 : r->x + 2, bot + 2 - o->part[i].end, 5, o->part[i].end - o->part[i].x - 1, o->part[i].kind, i < o->now ? 115 : 230, 1);
    if (!o->nparts) {
        uint32_t step = 60000;
        while (o->len_ms / step > 16) step *= 2;
        for (uint32_t i = 1; i <= o->len_ms / step; i++) side_rect(v, r, side, 2, bot - (int)((uint64_t)i * step * (unsigned)r->h / o->len_ms), 5, 1, T_EDGE);
    }
    for (uint64_t step = over_minutes(o->len_ms, r->h, 34), ms = step; letters && ms < o->len_ms; ms += step) {          /* 1' 2' 3': the minutes, where no letter stands */
        char t[16]; char *p = put_num(t, (uint32_t)(ms / 60000), 1); if (ms < 600000) memcpy(p, "'", 2); int at = (int)(ms * (unsigned)r->h / o->len_ms), free = at > 6 && at < r->h - 6;
        for (int i = 0; i < 8 && free; i++) free = o->flag[i].x < 0 || at - 6 > o->flag[i].x + FLAG + 2 || at + 8 < o->flag[i].x;
        if (!free) continue;
        int w = cv_text_w(t, T_CHIP), box = w > BOX ? w : BOX; cv_text_mid(v, side < 0 ? r->x : r->x + r->w - box, bot - at - 5, box, 11, t, T_CHIP, T_DIM); if (w < BOX) side_rect(v, r, side, IN + ext, bot - at, PLACE, 1, T_EDGE);          /* two digits go up to the peaks */
    }
    if (o->loop_b) cv_behind(v, side < 0 ? r->x + r->w - IN - ext : r->x + IN, bot + 1 - o->loop_b, ext, o->loop_b - o->loop_a, cv_mix(T_LANE, T_LOOP, 72));
    if (o->slip >= 0) { side_rect(v, r, side, IN, bot - o->slip - 2, ext, 6, T_BG); for (int i = 0; i < ext; i += 9) side_rect(v, r, side, IN + i, bot - o->slip - 1, ext - i < 6 ? ext - i : 6, 3, T_SLIP); }
    for (int pass = 0; pass < 2; pass++) for (int i = o->n; i-- > 0;) {          /* over_lines(), turned */
        if (o->mark[i].kind != CDJV_CUE_HOT) continue;
        if (o->small) { if (pass) side_rect(v, r, side, IN, bot - o->mark[i].x, ext, 1, o->mark[i].c); continue; }
        if (pass) side_rect(v, r, side, IN, bot - o->mark[i].x, ext + (letters ? PLACE : 0), 2, o->mark[i].c); else side_rect(v, r, side, IN, bot - o->mark[i].x - 1, ext + (letters ? PLACE : 0), 4, T_BG);
    }
    plan_upright(v, side < 0 ? r->x + r->w - IN - ext : r->x + IN, ext, bot - o->plan.x - 1, side, r->y, &o->plan, 1);
    side_rect(v, r, side, 6, y - 2, ext + 5, 6, T_BG);
    if (o->loop_b) {                                            /* as over_draw(): out is above in here */
        int low = bot - o->loop_a + 1, high = bot - 1 - o->loop_b; if (low > bot - 1) low = bot - 1; if (high < r->y) high = r->y;
        side_rect(v, r, side, IN, low, ext, 2, T_LOOP); side_rect(v, r, side, IN, high, ext, 2, T_LOOP); side_rect(v, r, side, IN + ext - 3, high, 3, low + 2 - high, T_LOOP); side_rect(v, r, side, 8, high, 2, low + 2 - high, T_LOOP);
    }
    side_rect(v, r, side, 6, y, ext + 5, 2, T_HEAD);
    for (int i = o->n; i-- > 0;) {
        int m = o->mark[i].x, at = bot - (m < 5 ? 5 : m > r->h - 7 ? r->h - 7 : m);        /* memory cues from the outer side, CUE from the inner one: over_marks(), turned */
        if (o->mark[i].kind == CDJV_CUE_MEMORY || (o->small && o->mark[i].kind == CDJV_CUE_HOT)) for (int pass = 0; pass < 2; pass++) for (int j = 0; j < 6; j++) { int k = j * 5 / 6 + (pass ? 0 : 2); side_rect(v, r, side, IN + ext - 6 + j - (pass ? 0 : 2), at - k, 1 + (pass ? 0 : 2), 2 * k + 2, pass ? o->mark[i].c : T_BG); }
        else if (o->mark[i].kind == CDJV_CUE_POINT) for (int j = 0; j < 6; j++) { int k = j * 5 / 6; side_rect(v, r, side, 6 - j, at - k, 1, 2 * k + 2, o->mark[i].c); }
    }
    for (int i = 0; i < 8; i++) {                               /* a narrow one has them over its peaks, with a dark edge */
        int l = bot + 1 - FLAG - o->flag[i].x; if (o->flag[i].x < 0) continue;
        if (!letters) side_rect(v, r, side, r->w - BOX - 1, l - 1, BOX + 1, FLAG + 2, T_BG);
        letter(v, side < 0 ? r->x : r->x + r->w - BOX, l, FLAG, T_CHIP, 'A' + i, o->flag[i].c);
    }
}
void upright_over(struct cv *v, const struct cdjv_rect *r, const struct over_view *o, const struct over_cols *k, int side, int how)
{
    struct cv c = within(v, r->x, r->y, r->w, r->h);
    over_in(&c, r, o, k, side, how); v->n = c.n;
}
