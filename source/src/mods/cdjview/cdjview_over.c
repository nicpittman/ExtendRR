/* cdjview_over.c -- ExtendRR: CDJ View, the whole-track overview.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * From top to bottom: the hot cues' letters, a row with every cue's exact place, the waveform with
 * the part already played dimmed, a line that is white for what is left, and the CUE point with one mark a minute or,
 * with the extra "sections", rekordbox's phrases in their colours. Letters of
 * cues that are close together move apart; the line from the letter to the row below shows where
 * the cue is. Between the letters stand the minutes from the song's beginning, 1:00 2:00. While the deck slips, a dashed violet line
 * says where the song goes on, as in the scrolling waveform.
 */
#include "cdjview_int.h"
#include "../../abi/rr108.h"               /* the size of the player's own whole song */
#include "../wave/wave_look.h"
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */

enum { FLAG_W = OVER_FLAG_W, FLAG_H = 16, PLACE_H = 5, RULER_H = 11, TOP = FLAG_H + PLACE_H };
_Static_assert(TOP + RULER_H == OVER_FRAME, "OVER_FRAME");

void over_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, const struct cdjv_peaks *small, struct over_cols *k, struct over_view *v)
{
    const struct cdjv_deck *dk = &s->deck[d];
    struct xz_layered_data data;
    struct ring_key now;
    int ext = r->h - OVER_FRAME;
    memset(v, 0, sizeof *v);
    v->pos = 0xffff; v->slip = -1; v->small = s->cue_marks == CDJV_CUES_SMALL;
    for (int i = 0; i < 8; i++) v->flag[i].x = -1;
    wave_painter(dk, &data); wave_look_tall(data.colors, ext);
    memset(&now, 0, sizeof now);
    now.valid = 1; now.gen = dk->load_gen; now.w = (uint16_t)r->w; now.ext = (uint16_t)ext;
    if (wave_known(dk)) { now.wave = 1; now.count = data.count; now.norm = data.normalization; memcpy(now.c, data.colors, sizeof now.c); }
    const uint8_t *own = now.wave && wave_stock(dk) ? dk->stock_whole : NULL;
    if (own) now.c[0] = WHOLE_MARK;
    v->gen = (uint16_t)k->k.first;                              /* counts rebuilds, so a new picture is a new view */
    now.first = k->k.first;
    if (memcmp(&now, &k->k, sizeof now)) {
        for (int x = 0; x < r->w && own; x++) {
            const uint8_t *e = own + x * WV_WHOLE_N / r->w * 6; int out = e[0] * ext / WV_WHOLE_TOP, in = e[1] * ext / WV_WHOLE_TOP;
            if (out > ext) out = ext;
            if (out < 1) out = 1;
            k->h[x][0] = (uint8_t)out; k->h[x][1] = k->h[x][2] = (uint8_t)(in < out ? in : out); k->ok[x] = 1;
            k->ink[x][0] = (uint16_t)(e[2] << 8 | e[3]); k->ink[x][1] = (uint16_t)(e[4] << 8 | e[5]);
        }
        for (int x = 0; x < r->w && now.wave && !own; x++) {
            struct xz_layered_col col;
            uint32_t a = (uint32_t)((uint64_t)x * data.count / (unsigned)r->w), b = (uint32_t)(((uint64_t)x + 1) * data.count / (unsigned)r->w);
            k->ok[x] = (uint8_t)wave_heights(&data, small, a, b, (unsigned)ext, &col);
            memcpy(k->h[x], col.h, 3);
        }
        now.first = (now.first + 1) & 0x7fff;
        k->k = now;
        v->gen = (uint16_t)now.first;
    }
    if (!dk->loaded) return;
    v->wave = (uint16_t)(now.wave + 1);                         /* 1 = a track without waveform data */
    uint64_t len = dk->have & CDJV_TOTAL ? (uint64_t)dk->total_ms * 441 / 10 : now.wave ? (uint64_t)data.count * CDJV_SMP_PER_ENTRY : 0;
    if (!len) return;
    v->len_ms = (uint32_t)(len * 10 / 441);
    if (dk->have & CDJV_POS) v->pos = (uint16_t)(dk->pos_smp >= len ? (uint64_t)r->w - 1 : (uint64_t)dk->pos_smp * (unsigned)r->w / len);
    if (dk->have & CDJV_SLIP && dk->slipping) v->slip = (int16_t)(dk->slip_smp >= len ? r->w - 1 : (int)((uint64_t)dk->slip_smp * (unsigned)r->w / len));
    v->now = -1; plan_place(dk, (int64_t)((uint64_t)(dk->plan_smp < len ? dk->plan_smp : len - 1) * (unsigned)r->w / len), r->w, &v->plan);
    if (dk->have & CDJV_LOOP && dk->loop_active && dk->have & CDJV_LOOP_PTS && dk->loop_in_smp < dk->loop_out_smp && dk->loop_in_smp < len) {
        int a = (int)((uint64_t)dk->loop_in_smp * (unsigned)r->w / len), b = (int)((uint64_t)dk->loop_out_smp * (unsigned)r->w / len);
        if (b < a + OVER_LOOP) b = a + OVER_LOOP;
        v->loop_a = (int16_t)a; v->loop_b = (int16_t)(b > r->w ? r->w : b);
    }
    for (uint32_t i = 0; s->extra & CDJV_X_SECTIONS && phr_known(dk) && i < dk->nphrases && v->nparts < OVER_PARTS; i++) {
        uint32_t a = dk->phrases[i].beat, b = i + 1 < dk->nphrases ? dk->phrases[i + 1].beat : dk->phrase_end;
        if (a >= dk->nbeats) break;
        int x = (int)((uint64_t)dk->beats[a].ms * (unsigned)r->w / v->len_ms), end = b < dk->nbeats ? (int)((uint64_t)dk->beats[b].ms * (unsigned)r->w / v->len_ms) : r->w;
        if (end > r->w) end = r->w;
        if (x >= end) continue;
        if (v->pos != 0xffff && v->pos >= x) v->now = v->nparts;
        v->part[v->nparts].x = (int16_t)x; v->part[v->nparts].end = (int16_t)end; v->part[v->nparts++].kind = dk->phrases[i].kind;
    }
    struct { int x, i; } q[8]; int n = 0;                       /* the letters, from left to right */
    for (uint32_t i = 0; s->cue_marks != CDJV_CUES_OFF && dk->cues && i < dk->ncues && i < CDJV_MAX_CUES; i++) {
        const struct cdjv_cue *u = &dk->cues[i];
        if (!cue_known(dk, u) || u->smp >= len) continue;
        int x = (int)((uint64_t)u->smp * (unsigned)r->w / len), j;
        v->mark[v->n].x = (int16_t)x; v->mark[v->n].kind = u->kind; v->mark[v->n++].c = cue_color(dk, u);
        if (u->kind != CDJV_CUE_HOT || v->small || v->flag[u->index].x >= 0) continue;
        v->flag[u->index].x = 0; v->flag[u->index].c = cue_color(dk, u);
        for (j = n++; j && (q[j - 1].x > x || (q[j - 1].x == x && q[j - 1].i > u->index)); j--) q[j] = q[j - 1];
        q[j].x = x; q[j].i = u->index;
    }
    int at[8], next = 0;
    for (int j = 0; j < n; j++) { at[j] = q[j].x - FLAG_W / 2 + 1; if (at[j] < next) at[j] = next; next = at[j] + FLAG_W + 1; }
    next = r->w;                                                /* and back from the right edge: eight letters always fit */
    for (int j = n; j-- > 0;) { if (at[j] > next - FLAG_W) at[j] = next - FLAG_W; next = at[j] - 1; v->flag[q[j].i].x = (int16_t)at[j]; }
}

void wave_stack(struct cv *v, const struct xz_layered_data *data, int x, int bot, const uint8_t *h, int played)
{
    struct xz_layered_col col = { { h[0], h[1], h[2] }, 1 };
    int run[4]; wave_runs(data, &col, run);
    for (int i = 0; i < 3; i++) {
        if (run[i + 1] <= run[i]) continue;
        uint16_t c = (uint16_t)wave_ink(data, &col, (unsigned)run[i]);
        if (played) c = cv_mix(T_LANE, c, 96);
        cv_rect(v, x, bot - run[i + 1], 1, run[i + 1] - run[i], c);
    }
}

int over_runs(const struct over_cols *k, int x, int run[4], uint16_t ink[3])
{
    struct xz_layered_data data; const uint8_t *h = k->h[x]; struct xz_layered_col col = { { h[0], h[1], h[2] }, 1 };
    if (!k->ok[x]) return 0;
    if (k->k.c[0] == WHOLE_MARK) { run[0] = 0; run[1] = run[2] = h[1]; run[3] = h[0]; ink[0] = ink[1] = k->ink[x][1]; ink[2] = k->ink[x][0]; return 1; }
    memset(&data, 0, sizeof data); data.kind = XZ_LAYERED_THREE_BAND; memcpy(data.colors, k->k.c, sizeof data.colors);
    wave_runs(&data, &col, run);
    for (int i = 0; i < 3; i++) ink[i] = run[i + 1] > run[i] ? (uint16_t)wave_ink(&data, &col, (unsigned)run[i]) : 0;
    return 1;
}

uint32_t over_minutes(uint32_t len_ms, int w, int least)       /* a word every 1, 2, 5, 10, 20 .. minutes, at least so many columns apart */
{
    uint32_t step = 60000;
    while (len_ms && (uint64_t)step * (unsigned)w / len_ms < (unsigned)least) step = step == 120000 ? 300000 : step * 2;
    return step;
}
static void minutes(struct cv *v, const struct cdjv_rect *r, const struct over_view *ov)          /* in the letters' row, where none of them stands */
{
    uint32_t step = over_minutes(ov->len_ms, r->w, 54);
    for (uint64_t ms = step; ms < ov->len_ms; ms += step) {     /* 64 bits: a length that is no length must not go round for ever */
        char t[16]; char *p = put_num(t, (uint32_t)(ms / 60000), 1); memcpy(p, ":00", 4);
        int at = (int)(ms * (unsigned)r->w / ov->len_ms), w = cv_text_w(t, T_CHIP), x = at - w / 2, free = x >= 0 && x + w <= r->w;
        for (int i = 0; i < 8 && free; i++) free = ov->flag[i].x < 0 || x > ov->flag[i].x + FLAG_W + 3 || x + w + 4 < ov->flag[i].x;
        if (!free) continue;
        cv_text(v, r->x + x, r->y + 2, t, T_CHIP, T_DIM); cv_rect(v, r->x + at, r->y + TOP - PLACE_H, 1, PLACE_H, T_EDGE);
    }
}

void over_moved(const struct over_view *a, const struct over_view *b, int n, int up, struct cdjv_rect *r)
{
    struct over_view was = *a; const struct cdjv_rect all = *r;
    was.pos = b->pos;
    if (memcmp(&was, b, sizeof was) || a->pos == 0xffff || b->pos == 0xffff) return;
    int lo = (a->pos < b->pos ? a->pos : b->pos) - 2 - up, hi = (a->pos < b->pos ? b->pos : a->pos) + 4 - up;        /* upright the line's rows go down */
    if (lo < 0) lo = 0;
    if (hi > n) hi = n;
    if (up) { r->y = (int16_t)(all.y + all.h - hi); r->h = (int16_t)(hi - lo); } else { r->x = (int16_t)(all.x + lo); r->w = (int16_t)(hi - lo); }
}
void over_lines(struct cv *v, int x, int top, int bot, const struct over_view *o)
{
    for (int i = o->n; o->small && i-- > 0;) if (o->mark[i].kind == CDJV_CUE_HOT) cv_rect(v, x + o->mark[i].x, top, 1, bot - top, o->mark[i].c);
    if (o->small) return;
    for (int pass = 0; pass < 2; pass++) for (int i = o->n; i-- > 0;) {          /* first what is dark of all of them: two that are close leave each other whole */
        if (o->mark[i].kind != CDJV_CUE_HOT) continue;
        if (pass) cv_rect(v, x + o->mark[i].x, top, 2, bot - top, o->mark[i].c); else cv_rect(v, x + o->mark[i].x - 1, top, 4, bot - top, T_BG);
    }
}
void over_loop(struct cv *v, const struct cdjv_rect *r, int top, int ext, const struct over_view *o)
{
    if (!o->loop_b) return;
    int bot = top + ext, a = r->x + o->loop_a, w = o->loop_b - o->loop_a, in = a - 2 < r->x ? r->x : a - 2, out = a + w > r->x + r->w - 2 ? r->x + r->w - 2 : a + w;
    cv_rect(v, in, top, 2, ext, T_LOOP); cv_rect(v, out, top, 2, ext, T_LOOP); cv_rect(v, in, top, out + 2 - in, 3, T_LOOP); cv_rect(v, in, bot + 1, out + 2 - in, 2, T_LOOP);
}
int over_hot(const struct cdjv_state *s, const struct cdjv_deck *k)
{
    for (uint32_t i = 0; s->cue_marks == CDJV_CUES_LARGE && k->cues && i < k->ncues && i < CDJV_MAX_CUES; i++) if (k->cues[i].kind == CDJV_CUE_HOT && cue_known(k, &k->cues[i])) return 1;
    return 0;
}
void over_marks(struct cv *v, int x, int w, int top, int bot, int foot, const struct over_view *o, int y, int h)
{
    for (int i = o->n; i-- > 0;) {
        int m = o->mark[i].x, at = x + (m < 5 ? 5 : m > w - 7 ? w - 7 : m);          /* whole at both ends */
        if (o->mark[i].kind == CDJV_CUE_POINT) cv_tri(v, at, bot + 3, 5, foot < 9 ? 5 : 6, 1, o->mark[i].c);
        else if (o->small && o->mark[i].kind == CDJV_CUE_HOT) { const int t = top - 6 < y ? y : top - 6; if (t > top - 6) cv_tri(v, at, t + 7, 7, 8, -1, T_BG); cv_tri(v, at, t + 5, 5, 6, -1, o->mark[i].c); }          /* no room above: over the peaks, with a dark edge */
        else if (o->mark[i].kind == CDJV_CUE_MEMORY) { cv_tri(v, at, top + 7, 7, 9, -1, T_BG); cv_tri(v, at, top + 5, 5, 6, -1, o->mark[i].c); }
    }
    for (int i = 0; i < 8; i++) {
        if (o->flag[i].x < 0) continue;
        char t[2] = { (char)('A' + i), 0 };
        cv_rect(v, x + o->flag[i].x - 1, y, FLAG_W + 2, h + 1, T_BG); cv_rect(v, x + o->flag[i].x, y, FLAG_W, h, o->flag[i].c);
        cv_text_mid(v, x + o->flag[i].x, y, FLAG_W, h, t, h < 15 ? T_CHIP : T_S, T_INK);
    }
}

void over_draw(struct cv *v, const struct cdjv_rect *r, const struct over_view *ov, const struct over_cols *k)
{
    int top = r->y + TOP, ext = r->h - TOP - RULER_H, bot = top + ext;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!ov->wave) return;
    cv_rect(v, r->x, top, r->w, ext, T_LANE);
    if (ov->wave == 1) cv_rect(v, r->x, top + ext / 2 - 1, r->w, 2, T_EDGE);
    for (int x = v->x0 > r->x ? v->x0 - r->x : 0; ov->wave == 2 && x < r->w && r->x + x < v->x1; x++) {
        int run[4]; uint16_t ink[3];
        for (int i = 0, there = over_runs(k, x, run, ink); there && i < 3; i++) if (run[i + 1] > run[i]) cv_rect(v, r->x + x, bot - run[i + 1], 1, run[i + 1] - run[i], ov->pos != 0xffff && x < ov->pos ? cv_mix(T_LANE, ink[i], 96) : ink[i]);
    }
    int at = ov->pos == 0xffff ? 0 : ov->pos;
    cv_rect(v, r->x, bot + 1, at, 2, T_EDGE); cv_rect(v, r->x + at, bot + 1, r->w - at, 2, T_TEXT);
    for (int i = 0; i < ov->nparts; i++) phr_bar(v, r->x + ov->part[i].x, bot + 4, ov->part[i].end - ov->part[i].x - 1, 5, ov->part[i].kind, i < ov->now ? 115 : 230, 0);      /* over: darker */
    if (ov->len_ms && !ov->nparts) {
        uint32_t step = 60000;
        while (ov->len_ms / step > 16) step *= 2;
        for (uint32_t i = 1; i <= ov->len_ms / step; i++) cv_rect(v, r->x + (int)((uint64_t)i * step * (unsigned)r->w / ov->len_ms), bot + 4, 1, 5, T_EDGE);
    }
    if (ov->len_ms) minutes(v, r, ov);
    if (ov->loop_b) cv_behind(v, r->x + ov->loop_a, top, ov->loop_b - ov->loop_a, ext, cv_mix(T_LANE, T_LOOP, 72));
    if (ov->slip >= 0) { cv_rect(v, r->x + ov->slip - 2, top, 6, ext, T_BG); for (int y = top; y < bot; y += 9) cv_rect(v, r->x + ov->slip - 1, y, 3, bot - y < 6 ? bot - y : 6, T_SLIP); }      /* as in the scrolling waveform */
    over_lines(v, r->x, top - PLACE_H, bot, ov);
    plan_over(v, r, top, ext, &ov->plan);
    if (ov->pos != 0xffff) cv_rect(v, r->x + ov->pos - 2, top, 6, ext, T_BG);
    over_loop(v, r, top, ext, ov);
    if (ov->pos != 0xffff) cv_rect(v, r->x + ov->pos, top - 2, 2, ext + 5, T_HEAD);
    over_marks(v, r->x, r->w, top, bot, RULER_H, ov, r->y, FLAG_H);
}
