/* deck_row.c -- ExtendRR: one deck as a row over the whole width (deck_row.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A filled number: this side's buttons work this song. The red bar beside it: its fader, so red = the room hears it.
 * A dark waveform: the room does not.
 * The row above the scrolling waveform has the count to the next cue, cue letters and bar numbers. The beats stand at the top
 * of the waveform, the first of each bar reaches up into that row. Numbers keep clear of letters and of the playhead.
 */
#include <stdio.h>
#include <string.h>
#include "deck_row.h"

enum { NUM_W = 40, AIR_X = 43, TITLE_X = 58, TIME_R = 506, TEMPO_R = 586, BPM_X = 598, BPM_W = 142, SAY_X = 518, RIGHT = 796, LETTER = 16 };

/* ------------------------------ the line of text ------------------------------ */
static int put(struct cv *v, int right, int y, const char *t, int font, uint16_t c) { right -= cv_text_w(t, font); if (v) cv_text(v, right, y, t, font, c); return right; }
static int chip(struct cv *v, int right, int y, const char *t, uint16_t c) { right -= cv_chip(v, 0, 0, 0, t, c, 1); if (v) cv_chip(v, right, y, 18, t, c, 1); return right - 5; }
static int clock_font(int big) { return big ? T_KEY : T_M; }
static int base_of(int y, int hh, int big) { return y + (hh + cv_text_h(clock_font(big))) / 2; }          /* all words stand on one line */
static int clock_draw(struct cv *v, const struct dk_head *h, int y, int hh, int big)          /* digits are all equally wide: the time stands still. -> its left edge */
{
    int f = clock_font(big), x = TIME_R - dk_time(NULL, 0, 0, f, h);
    if (v) dk_time(v, x, base_of(y, hh, big) - cv_text_h(f), f, h);
    return x;
}
/* v NULL: nothing is drawn. -> where the title has to end */
static int words(struct cv *v, const struct dk_head *h, int y, int hh, int big)
{
    int g = big ? T_M : T_S, fh = hh - 2 < 32 ? hh - 2 : 32, fy = y + (hh - fh) / 2, base = base_of(y, hh, big), s = base - cv_text_h(T_S), x;
    if (v && h->say[0]) dk_say(v, SAY_X, fy, RIGHT - SAY_X, fh, h);      /* the time stays where it is */
    else if (v) {
        put(v, RIGHT, base - cv_text_h(g), h->key, g, h->fits ? T_OK : T_TEXT);
        put(v, TEMPO_R, s, h->pitch, T_S, T_TEXT);
        dk_bpm(v, BPM_X, fy, BPM_W, fh, g, h);
    }
    x = clock_draw(v, h, y, hh, big) - 19;
    if (v) dk_play(v, x, y + (hh - 14) / 2, h->play);
    x -= 9;
    x = cdjv_file_chip(v, x, y + (hh - 18) / 2, 18, h->flac);
    if (h->loop[0] && !h->msg) x = chip(v, x, y + (hh - 18) / 2, h->loop, T_LOOP);
    if (h->slip && !h->msg) x = chip(v, x, y + (hh - 18) / 2, "SLIP", T_SLIP);
    if (h->say[0] && h->sub[0]) return put(v, x, s, h->sub, T_S, T_TEXT) - 12;
    if (h->fader >= 0 && h->n > 2) { char t[] = "FADER 1"; t[6] = (char)('1' + h->fader); x = put(v, x, s, t, T_S, dk_deck_color(h->n - 1)) - 12; }
    if (h->cross) { char t[20]; snprintf(t, sizeof t, "X-FADER %d", h->cross - 1); x = put(v, x, s, t, T_S, dk_deck_color(h->n - 1)) - 12; }
    if (h->word[0]) x = put(v, x, s, h->word, T_S, dk_word_ink(h)) - 6;
    if (h->phones) { x -= 20; if (v) dk_phones(v, x, y + (hh - 14) / 2, dk_deck_color(h->n - 1)); }
    return x - 6;
}

/* ------------------------------ the scrolling waveform ------------------------------ */
struct taken { int a, b; };                                             /* places in the row of numbers */
static int hit(const struct taken *t, int n, int a, int b) { for (int i = 0; i < n; i++) if (a < t[i].b && b > t[i].a) return i + 1; return 0; }
static void letter(struct cv *v, int x, int y, int ch, uint16_t c) { char t[2] = { (char)ch, 0 }; cv_rect(v, x, y, LETTER, LETTER, c); cv_text_mid(v, x, y, LETTER, LETTER, t, T_S, T_INK); }
static void ring_out(struct cv *v, const struct lane_geom *g, int32_t first, const uint16_t *ring, int mid)
{
    int at = (first % g->w + g->w) % g->w, n = g->w - at;
    for (int r = 0; r < g->ext; r++) {
        const uint16_t *src = ring + r * g->w; uint16_t *up = v->px + (mid - r) * CDJV_W + g->x;
        memcpy(up, src + at, (size_t)n * 2); memcpy(up + n, src, (size_t)at * 2);
        if (r) memcpy(v->px + (mid + r) * CDJV_W + g->x, up, (size_t)g->w * 2);
    }
    v->n += (uint32_t)(g->w * (2 * g->ext - 1));
}
static void wave_draw(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring)
{
    int top = g->y + LANE_RAIL, end = g->y + g->h, low = top + 2 * g->ext - 1, hx = g->x + lv->head, n = 0;
    struct taken t[LANE_FLAGS + LANE_NUMS + 2]; uint8_t shown[LANE_FLAGS] = { 0 };
    cv_rect(v, g->x, g->y, g->w, LANE_RAIL, T_BG); cv_rect(v, g->x, low, g->w, end - low, T_LANE);
    ring_out(v, g, lv->first, ring, top + g->ext - 1);
    if (lv->loop_a <= lv->loop_b) {
        uint16_t c = lv->loop_on ? T_LOOP : T_EDGE; int x = g->x + lv->loop_a, w = lv->loop_b - lv->loop_a;
        if (lv->loop_on) cv_behind(v, x, top, w, end - top, cv_mix(T_LANE, T_LOOP, 72));
        cv_rect(v, x, top, w, 2, c); cv_rect(v, x, end - 2, w, 2, c); cv_rect(v, x - 1, top, 3, end - top, c); cv_rect(v, x + w - 1, top, 3, end - top, c);
    }
    t[n++] = (struct taken){ hx - 3, hx + 5 };
    { int at[2]; lane_next(v, g, lv, g->y, at); t[n++] = (struct taken){ at[0], at[1] }; }         /* the count to the next cue */
    for (int i = 0; i < lv->nmarks; i++) {                               /* lab is far to the left where a cue has no letter */
        int x = g->x + lv->mark[i].lab, w = LETTER + (lv->mark[i].name[0] ? 4 + cv_text_w(lv->mark[i].name, T_S) : 0);
        if (hit(t, n, x, x + w)) w = LETTER;                              /* no room for its name */
        if (lv->mark[i].kind != CDJV_CUE_HOT || x < g->x || x + LETTER > g->x + g->w || hit(t + 1, n - 1, x, x + w)) continue;      /* t[0], the line for "now", goes over it */
        shown[i] = w > LETTER ? 2 : 1; t[n++] = (struct taken){ x - 2, x + w + 2 };
    }
    for (int i = 0; i < lv->nnums; i++) {                                /* a number moves right until it is free, but stays by its bar */
        char b[12]; put_num(b, lv->num[i].n, 1);
        int x0 = g->x + lv->num[i].x + 2, x = x0, w = cv_text_w(b, T_S), j;
        while ((j = hit(t, n, x, x + w)) != 0) x = t[j - 1].b;
        if (x - x0 > 36 || x + w > g->x + g->w) continue;
        cv_text(v, x, g->y + 1, b, T_S, wave_mark(T_DIM, g->how)); t[n++] = (struct taken){ x, x + w + 4 };
    }
    for (int i = 0; i < g->w; i++) {
        if (!lv->beat[i]) continue;
        int bar = lv->beat[i] == 2, x = g->x + i, y = bar && !hit(t, n, x - 1, x + 3) ? g->y + 2 : top;
        if (bar) cv_behind(v, x, top, 1, end - top, T_BARLINE);
        cv_rect(v, x - bar, y, 2 + bar, top + 5 - y, wave_mark(bar ? T_BAR : T_BEAT, g->how));
    }
    if (lv->slip >= 0) for (int y = top; y < end; y += 10) cv_rect(v, g->x + lv->slip - 1, y, 3, 6, T_SLIP);
    for (int i = lv->nmarks; i-- > 0;) {                                 /* the first of two cues in one place stays readable */
        int x = g->x + lv->mark[i].x, lab = g->x + lv->mark[i].lab; uint16_t c = lv->mark[i].c;
        if (lv->mark[i].kind != CDJV_CUE_HOT) { cv_tri(v, x, end - 6, 7, 6, 1, c); continue; }       /* CUE and memory cues point up from below */
        cv_rect(v, x, top, 2, end - top, c);
        if (!shown[i]) continue;
        cv_rect(v, x, top - 2, lab - x + 2, 2, c);                       /* ties a moved letter to its line */
        letter(v, lab, g->y, lv->mark[i].ch, c); if (shown[i] > 1) cv_text(v, lab + LETTER + 4, g->y + 1, lv->mark[i].name, T_S, c);
    }
    cv_rect(v, hx - 2, top, 6, end - top, T_BG); cv_rect(v, hx, g->y, 2, g->h, T_HEAD);
}

/* ------------------------------ the whole song ------------------------------ */
static void whole_draw(struct cv *v, int y, int h, const struct dk_whole *w, const struct over_cols *k)
{
    int x = ROW_X, foot = h > 30 ? 11 : 8, ext = h - foot, bot = y + ext, line = foot == 11 ? 5 : 4, px = w->o.pos == 0xffff ? 0 : w->o.pos;
    cv_rect(v, x, y - ROW_GAP, ROW_W, h + ROW_GAP, T_BG);
    if (!w->o.wave) return;
    cv_rect(v, x, y, ROW_OVER_W, ext, T_LANE);
    if (w->o.wave == 1) cv_rect(v, x, y + ext / 2 - 1, ROW_OVER_W, 2, T_EDGE);
    else for (int i = 0; i < ROW_OVER_W; i++) over_stack(v, k, i, x + i, bot, 0, w->how, i < px);
    if (!w->o.len_ms) return;
    cv_rect(v, x, bot + 1, px, 2, T_EDGE); cv_rect(v, x + px, bot + 1, ROW_OVER_W - px, 2, T_TEXT);          /* white: what is left */
    for (int i = 0; i < w->o.nparts; i++) cv_rect(v, x + w->o.part[i].x, bot + 4, w->o.part[i].end - w->o.part[i].x - 1, line, wave_mark(cv_mix(T_BG, phr_color(w->o.part[i].kind), i < w->o.now ? 115 : 230), w->how));
    if (!w->o.nparts) for (uint32_t ms = 60000; ms < w->o.len_ms; ms += 60000) cv_rect(v, x + (int)((uint64_t)ms * ROW_OVER_W / w->o.len_ms), bot + 4, 1, line, T_EDGE);
    over_lines(v, x, y, bot, &w->o);
    cv_rect(v, x + px - 2, y, 6, ext, T_BG); cv_rect(v, x + px, y - 2, 2, ext + 5, T_HEAD);
    over_marks(v, x, ROW_OVER_W, y, bot, foot, &w->o, y, 12);          /* no room above: the letters stand over the peaks, with a dark edge */
}

void dk_row_draw(struct cdjv_canvas *c, struct dk_row *p, uint16_t *ring, const struct cdjv_state *s, const struct dk_scene *q, int i, int y, const struct dk_shape *a, int full)
{
    static struct cdjv_state one;                                        /* the painters take the song from a state */
    const struct cdjv_deck *k = dk_deck(s, q, i); int all = dk_row_h(a), big = i < 2, y1 = y + a->head + ROW_GAP, y2 = y1 + a->wave + ROW_GAP, redo = 0;
    struct cv v = { c->px, 0, y, CDJV_W, y1, 0 }; struct dk_head h; struct lane_view lv; struct dk_whole w;
    struct lane_geom g = { ROW_X, y1, ROW_W, a->wave, 0, dk_row_ext(a), (int)((ROW_W - 1) * (s->playhead_q8 > 256 ? 256u : s->playhead_q8) / 256u), .how = WAVE_HEARD };

    dk_head_of(s, q, i, &h); dk_names(s, k, &h, big ? T_M : T_S, words(NULL, &h, y, a->head, big) - TITLE_X - 8, 0);
    if (full || h.solid != p->head.solid || h.active != p->head.active || h.play != p->head.play || h.level != p->head.level || h.silent != p->head.silent) { v.y1 = y + all; dk_number(&v, 0, y, NUM_W, all, &h); dk_air(&v, AIR_X, y, all, &h); if (!full) dk_changed(c, 0, y, ROW_X, all); v.y1 = y1; }
    v.x0 = ROW_X;
    if (!full && dk_only_time(&p->head, &h)) {
        if (memcmp(&h, &p->head, sizeof h)) {
            int x = clock_draw(NULL, &h, y, a->head, big);
            cv_rect(&v, x, y, TIME_R - x, a->head, h.red ? T_END : T_BG); clock_draw(&v, &h, y, a->head, big); dk_changed(c, x, y, TIME_R - x, a->head);
        }
    } else {
        cv_rect(&v, ROW_X, y, ROW_W, a->head + ROW_GAP, T_BG);           /* g and p reach into the gap */
        if (h.red) cv_rect(&v, ROW_X, y, ROW_W, a->head, T_END);
        words(&v, &h, y, a->head, big);
        cv_text(&v, TITLE_X, base_of(y, a->head, big) - cv_text_h(big ? T_M : T_S), h.title, big ? T_M : T_S, h.how == WAVE_HEARD || h.solid ? T_TEXT : T_DIM);
        if (!full) dk_changed(c, ROW_X, y, ROW_W, a->head + ROW_GAP);
    }

    one = *s; one.deck[i & 1] = *k; g.how = h.how;
    wave_peaks(k, &c->peaks[i]); lane_resolve(&one, i & 1, &g, &lv);
    if (lv.msg != 1 && lv.msg != 2) redo = lane_ring(&one, i & 1, &g, lv.first, &c->peaks[i], &p->ring, ring, &c->px_new);
    if (full || redo || memcmp(&lv, &p->lane, sizeof lv)) {
        v.y0 = y1; v.y1 = y1 + a->wave;
        if (lv.msg == 1) cv_rect(&v, ROW_X, y1, ROW_W, a->wave, T_LANE);          /* the title says it */
        else if (lv.msg) lane_draw(&v, &g, &lv, ring); else wave_draw(&v, &g, &lv, ring);          /* lane_draw: the words instead of it */
        if (!full) dk_changed(c, ROW_X, y1, ROW_W, a->wave);
    }
    memset(&w, 0, sizeof w); w.how = h.how;
    over_resolve(&one, i & 1, &(struct cdjv_rect){ 0, 0, ROW_OVER_W, (int16_t)(a->whole - (a->whole > 30 ? 11 : 8) + OVER_FRAME) }, &c->peaks[i], &p->cols, &w.o);
    if (full || memcmp(&w, &p->whole, sizeof w)) {
        v.y0 = y2 - ROW_GAP; v.y1 = y2 + a->whole;
        whole_draw(&v, y2, a->whole, &w, &p->cols);
        if (!full) dk_changed(c, ROW_X, y2 - ROW_GAP, ROW_W, a->whole + ROW_GAP);
    }
    p->head = h; p->lane = lv; p->whole = w; c->px_drawn += v.n;
}
