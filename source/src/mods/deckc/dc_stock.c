/* dc_stock.c -- ExtendRR, decks 3 and 4 on the player's own screen (dc_stock.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "Deck 3 and 4 in stock don't look anything like stock". So every place, size and colour here was measured in a screenshot of
 * decks 1 and 2, and nothing of theirs shows between ours. The letters are not the player's: Inter, drawn thin and narrow (tools/gen_cdj_inter.py).
 * What the player does not have is small and only there while it matters: the fader sign before the title (dc_face.c), and in the red frame where decks 1
 * and 2 have A.HOTCUE the beats until it starts, or that the deck behind this one is on air.
 */
#include <stdio.h>
#include <string.h>
#include "dc_stock.h"
#include "dc_face.h"
#include "../cdjview/cdjview_file.h"
#include "../keep/keep_sign.h"
#include "../../abi/rr108.h"

#define S_NAVY   CDJV_RGB(16, 48, 99)            /* the title's bar */
#define S_EDGE   CDJV_RGB(0, 36, 82)             /* beside a white line */
#define S_GROUND CDJV_RGB(8, 12, 8)
#define S_TICK   CDJV_RGB(206, 203, 206)
#define S_GREY   CDJV_RGB(74, 73, 74)            /* the bar of what was played */
#define S_DOT    CDJV_RGB(74, 89, 107)
#define S_RED    CDJV_RGB(255, 0, 0)
#define S_MASTER CDJV_RGB(255, 89, 0)
enum { TAB_H = 39, WHOLE_X = 10, WHOLE_Y = 423 };
_Static_assert(SWAP_EXT == WV_TOP, "a height is a row");

static void bits(struct cv *v, int x, int y, const uint32_t *row, int w, int h, uint16_t c)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (row[j] >> (w - 1 - i) & 1) cv_rect(v, x + i, y + j, 1, 1, c);
}
static int chosen(const struct desk *k, int which) { return (k->act == 2) == (which & 1); }          /* the side that DECK 1/2 is on, as the player's own panels have it */
static uint16_t playhead(const struct desk_deck *d) { return d->play == 1 ? S_RED : T_HEAD; }

/* ------------------------------ above ------------------------------ */
static void tab(struct cv *v, int y, int on, int n)
{
    char t[20]; const uint16_t top = CDJV_RGB(41, 60, 82), low = CDJV_RGB(33, 48, 66);
    for (int r = 0; r < TAB_H; r++) {
        const int edge = r == 0 ? 97 : 98 + r * 13 / TAB_H, line = r == 0 || r == TAB_H - 1;          /* its right side leans */
        cv_rect(v, 0, y + r, edge, 1, on && line ? T_TEXT : line ? CDJV_RGB(66, 81, 99) : cv_mix(top, low, (unsigned)r * 256 / TAB_H));
        if (on && (r == 1 || r == TAB_H - 2)) cv_rect(v, 0, y + r, edge, 1, S_EDGE);
        cv_rect(v, edge, y + r, on ? 2 : 1, 1, on ? T_TEXT : CDJV_RGB(49, 65, 82)); if (on) cv_rect(v, edge + 2, y + r, 1, 1, S_EDGE);
    }
    if (on) { cv_rect(v, 0, y - 1, 99, 1, S_EDGE); cv_rect(v, 0, y + TAB_H, 111, 1, S_EDGE); }
    snprintf(t, sizeof t, "DECK %d", n); cv_text(v, 19, y + 11, t, T_SONG, T_TEXT);
}
static void dots(struct cv *v, int y) { for (int x = 8; x < 104; x += 2) cv_rect(v, x, y, 1, 1, S_DOT); }
static void left(struct cv *v, int y, const struct desk_deck *d, const struct lane_view *lv)
{
    static const uint32_t PLUG[] = { 0x000380, 0x000f80, 0x001380, 0x002000, 0x704010, 0xf8c01c, 0xffffff, 0xf8201c, 0x701010, 0x000b80, 0x000780, 0x000380 };          /* 24 x 12 */
    static const uint32_t FLAT[] = { 0x0000, 0x0012, 0x2012, 0x203f, 0x2012, 0x2012, 0x2c3f, 0x3212, 0x2212, 0x2200, 0x2400, 0x3800, 0x2000 };        /* a flat and a sharp, 14 x 13 */
    char t[20];
    bits(v, 13, y + 50, PLUG, 24, 12, T_TEXT);
    if (d->usb) { snprintf(t, sizeof t, "USB%d", d->usb); cv_text(v, 40, y + 47, t, T_SONG, T_TEXT); }
    dots(v, y + 70);
    cv_rect(v, 15, y + 77, 17, 17, T_TEXT); bits(v, 16, y + 79, FLAT, 14, 13, T_INK); cv_text(v, 40, y + 75, d->key, T_LIST, d->fits ? T_OK : T_TEXT);
    dots(v, y + 99);
    if (lv->next.t[0]) cv_text(v, 60 - cv_text_w(lv->next.t, T_S), y + 113, lv->next.t, T_S, T_TEXT);          /* bars and beats to the next cue */
    else { for (int i = 0; i < 3; i++) cv_rect(v, (int[]){ 17, 32, 51 }[i], y + 117, 7, 2, T_TEXT); cv_rect(v, 44, y + 123, 2, 2, T_TEXT); }
    cv_text(v, 66, y + 117, "Bars", T_TINY, T_TEXT);
}
/* behind the waveform, r rows from its middle: from the middle outwards darker, grey or, with the player on BLUE, blue */
static uint16_t ground(int r, int blue) { const int l = WV_TOP - r; return blue ? CDJV_RGB(0, l, 2 * l) : CDJV_RGB(l, l, l); }
static void box(struct cv *v, int x, int y, uint16_t c, char letter)          /* a hot cue */
{
    char t[2] = { letter, 0 }; cv_rect(v, x, y, 10, 10, c); cv_text(v, x + (11 - cv_text_w(t, T_TINY)) / 2, y + 1, t, T_TINY, T_INK);
}
static void wave(struct cv *v, int top, int head, const struct lane_view *lv, const struct cdjv_deck *k, const struct desk_deck *d, const struct swap_keep *q)
{
    enum { W = SWAP_LANE, EXT = SWAP_EXT }; const int at = (lv->first % W + W) % W, x0 = SWAP_WAVE, up = top + EXT - 1, bot = top + 2 * EXT, blue = k->blue && !k->stock;
    for (int r = 0; r < EXT; r++) {
        const uint16_t *from = q->ring + r * W, plain = ground(r, blue), loop = lv->loop_on ? WV_LOOP_ON : WV_LOOP_OFF; uint16_t *to = v->px + (up - r) * CDJV_W + x0;
        for (int i = 0, c = at; i < W; i++, c = c + 1 == W ? 0 : c + 1) {
            const uint16_t p = from[c]; to[i] = p == T_LANE ? i >= lv->loop_a && i < lv->loop_b ? loop : plain : p == T_HATCH ? T_BG : p;
        }
        memcpy(v->px + (up + 1 + r) * CDJV_W + x0, to, W * 2);
    }
    for (int i = 0; i < W; i++) if (lv->beat[i]) {
        const int bar = lv->beat[i] == 2, h = bar ? 14 : 10, x = x0 + i - bar; const uint16_t c = bar ? S_RED : S_TICK;
        cv_rect(v, x, top - h, 1 + bar, h, c); cv_rect(v, x, bot, 1 + bar, h, c);
    }
    cv_rect(v, x0 + head, top - 14, 2, bot - top + 32, playhead(d));
    for (int i = lv->nmarks; i-- > 0;) {
        const int x = x0 + lv->mark[i].x;
        if (lv->mark[i].kind == CDJV_CUE_HOT) box(v, x - 5, top - 14, lv->mark[i].c, (char)lv->mark[i].ch);
        else if (lv->mark[i].kind == CDJV_CUE_MEMORY) cv_tri(v, x, top - 5, 5, 6, -1, S_RED);
        else cv_tri(v, x, bot + 4, 5, 6, 1, lv->mark[i].c);
    }
}
void swap_draw(uint16_t *px, int y, int h, int head, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int which, struct swap_keep *q)
{
    struct cv v = { px, 0, y, SWAP_W, y + h, 0 }; const struct desk_deck *d = &k->d[which]; const int low = which & 1, line = y + (low ? 7 : 4), top = y + (low ? 14 : 18);
    static struct cdjv_state one; static struct lane_view lv; uint32_t n = 0; if (head < 8 || head > SWAP_LANE - 8) head = 144;
    const struct lane_geom g = { .x = SWAP_WAVE, .y = top, .w = SWAP_LANE, .h = 2 * SWAP_EXT, .ext = SWAP_EXT, .head = head, .how = WAVE_HEARD };
    one = *s; one.layout = CDJV_STACKED; one.deck[0] = *song; wave_peaks(song, &q->peaks); lane_resolve(&one, 0, &g, &lv);
    cv_rect(&v, 0, y, SWAP_W, h, T_BG);
    tab(&v, line, chosen(k, which), which + 1); left(&v, line, d, &lv);
    struct cv in = { px, SWAP_WAVE, y, SWAP_WAVE + SWAP_LANE, y + h, 0 };
    if (lv.msg == 1 || lv.msg == 2 || lv.msg == 6) { lane_says(&in, SWAP_WAVE, SWAP_LANE, top + SWAP_EXT, T_S, &lv); return; }
    lane_ring(&one, 0, &g, lv.first, &q->peaks, &q->key, q->ring, &n);
    wave(&in, top, head, &lv, song, d, q);
}

/* ------------------------------ below ------------------------------ */
static void frame(struct cv *v, int x, int y, int w, int h, uint16_t c)          /* without its corners */
{
    cv_rect(v, x + 1, y, w - 2, 1, c); cv_rect(v, x + 1, y + h - 1, w - 2, 1, c);
    cv_rect(v, x, y + 1, 1, h - 2, c); cv_rect(v, x + w - 1, y + 1, 1, h - 2, c);
}
static void title(struct cv *v, int x, const struct desk_deck *d)
{
    static const uint32_t NOTE[] = {
        0x0200, 0x0200, 0x0300, 0x0380, 0x02c0, 0x0270, 0x0238, 0x021c, 0x020c, 0x0206, 0x0206, 0x0206, 0x0206, 0x020c, 0x0208, 0x3e10, 0x7e00, 0xfe00, 0xfc00, 0xfc00, 0x7000 };        /* 16 x 21 */
    char t[72]; int w = 358, y = 313;
    cv_rect(v, x, y - 1, SWAP_FOOT_W, 30, d->red ? T_END : S_NAVY); bits(v, x + 12, 317, NOTE, 16, 21, T_TEXT); x += 37;
    const int waits = face_waits(v, x, y + 6, d); if (waits) { x += waits + 4; w -= waits + 4; }
    if (d->kept) { ks_disk(v, face_fill, x, y + 8, d->kept, T_TEXT, T_EDGE, T_WARN, T_END); x += UI_DISK + 6; w -= UI_DISK + 6; }
    (void)cdjv_file_chip(v, x + w, y + 6, 17, d->flac); if (d->flac) w = cdjv_file_room(1, w);
    if (cv_fit(t, sizeof t, d->title, 200, T_SONG, w) >= 0 && strcmp(t, "..")) cv_text(v, x, 319, t, T_SONG, T_TEXT);
}
static void sign(struct cv *v, int x, const struct desk *k, const struct desk_deck *d)          /* one short thing, where decks 1 and 2 have A.HOTCUE */
{
    char t[16] = ""; uint16_t c = S_RED;
    if (d->state == DS_SOON) { snprintf(t, sizeof t, "START %d", d->soon > 99 ? 99 : d->soon); c = T_WARN; }
    else if (d->state == DS_LOADS) { snprintf(t, sizeof t, "LOAD %d%%", d->load > 100 ? 100 : d->load); c = S_TICK; }
    else if (k->rest.deck && k->rest.deck != d->n && desk_side(k->rest.deck) == desk_side(d->n)) snprintf(t, sizeof t, "%d ON AIR", k->rest.deck);
    if (t[0]) { frame(v, x + 66, 369, 61, 14, c); cv_text_mid(v, x + 66, 369, 61, 14, t, T_TINY, c); }
}
static void tempo(struct cv *v, int x, const struct cdjv_deck *k, const struct desk_deck *d)
{
    char t[20]; const uint16_t c = d->master ? S_MASTER : T_TEXT, r = d->master ? S_MASTER : S_RED;
    cv_text(v, x + 315, 351, "TEMPO", T_TINY, T_TEXT);
    if (k->have & CDJV_RANGE && k->range > 16) cv_text(v, x + 394 - cv_text_w("WIDE", T_TINY), 351, "WIDE", T_TINY, S_RED);
    else if (k->have & CDJV_RANGE) {
        snprintf(t, sizeof t, "%d%%", k->range); const int at = x + 394 - cv_text_w(t, T_TINY); cv_text(v, at, 351, t, T_TINY, S_RED);
        cv_rect(v, at - 8, 354, 5, 1, S_RED); cv_rect(v, at - 6, 352, 1, 5, S_RED); cv_rect(v, at - 8, 359, 5, 1, S_RED);
    }
    size_t n = strcspn(d->pitch, "%"); if (n >= sizeof t) n = sizeof t - 1;
    memcpy(t, d->pitch, n); while (n && t[n - 1] == ' ') n--;
    t[n] = 0; if (n) { cv_text(v, x + 394 - cv_text_w("%", T_TINY), 381, "%", T_TINY, T_TEXT); cv_text(v, x + 383 - cv_text_w(t, T_THIN_S), 371, t, T_THIN_S, T_TEXT); }
    frame(v, x + 313, 400, 80, 45, d->master ? r : T_TEXT); n = strcspn(d->bpm, "."); if (n >= sizeof t) n = sizeof t - 1;
    memcpy(t, d->bpm, n); t[n] = 0; const int l = cv_text_w(d->bpm + n, T_THIN_S);
    if (d->bpm[0]) { cv_text(v, x + 389 - l, 410, d->bpm + n, T_THIN_S, c); cv_text(v, x + 388 - l - cv_text_w(t, T_THIN_LOW), 406, t, T_THIN_LOW, c); }
    else cv_text(v, x + 389 - cv_text_w("---.-", T_THIN_S), 410, "---.-", T_THIN_S, c);
    if (d->master) { cv_rect(v, x + 313, 434, 80, 11, r); cv_text_mid(v, x + 313, 434, 80, 11, "MASTER", T_TINY, T_INK); }
    else cv_text(v, x + 388 - cv_text_w("BPM", T_TINY), 433, "BPM", T_TINY, T_TEXT);
}
static void all_of_it(struct cv *v, int x, const struct over_view *ov, const struct over_cols *k, uint16_t head)
{
    const int bot = WHOLE_Y + WV_WHOLE_TOP, now = ov->pos == 0xffff ? 0 : ov->pos;
    for (int i = 0; ov->wave == 2 && i < WV_WHOLE_N; i++) {
        int run[4]; uint16_t ink[3];
        for (int r = 0, there = over_runs(k, i, run, ink); there && r < 3; r++) if (run[r + 1] > run[r]) cv_rect(v, x + i, bot - run[r + 1], 1, run[r + 1] - run[r], ink[r]);
    }
    cv_rect(v, x, bot + 2, now, 1, S_GREY); cv_rect(v, x, bot + 6, now, 1, S_GREY); cv_rect(v, x, bot + 2, 1, 5, S_GREY);
    for (int i = now; i < WV_WHOLE_N; i++) cv_rect(v, x + i, bot + 2, 1, 5, i & 1 ? S_TICK : T_TEXT);
    const uint32_t step = ov->len_ms > 32 * 60000u ? 300000 : 60000;
    for (uint32_t ms = step; ov->len_ms && ms < ov->len_ms; ms += step) cv_rect(v, x + (int)((uint64_t)ms * WV_WHOLE_N / ov->len_ms), bot + 9, 1, 6, T_TEXT);
    if (ov->len_ms) cv_rect(v, x + WV_WHOLE_N, bot + 9, 1, 6, T_TEXT);
    if (ov->loop_b) { cv_rect(v, x + ov->loop_a, bot + 2, ov->loop_b - ov->loop_a, 5, T_LOOP); }
    if (ov->pos != 0xffff) { cv_rect(v, x + now - 1, bot - 33, 4, 41, S_GROUND); cv_rect(v, x + now, bot - 33, 2, 48, head); }
    for (int i = ov->n; i-- > 0;) {
        const int at = x + ov->mark[i].x;
        if (ov->mark[i].kind == CDJV_CUE_MEMORY) cv_tri(v, at, bot - 36, 4, 5, -1, S_RED); else if (ov->mark[i].kind == CDJV_CUE_POINT) cv_tri(v, at, bot + 8, 4, 5, 1, ov->mark[i].c);
    }
}
static void letters(struct cv *v, int x, const struct cdjv_deck *k, const struct over_view *ov)          /* above and below; one that is close to the next covers it, as there */
{
    const uint64_t len = (uint64_t)ov->len_ms * 441 / 10;
    for (uint32_t i = k->cues && k->have & CDJV_HOT ? k->ncues : 0; i-- > 0;) {
        const struct cdjv_cue *c = &k->cues[i]; if (c->kind != CDJV_CUE_HOT || c->index > 7 || c->smp >= len) continue;
        const int at = x + (int)((uint64_t)c->smp * WV_WHOLE_N / len) - 4; for (int low = 0; low < 2; low++) box(v, at, low ? 465 : 415, cue_color(k, c), (char)('A' + c->index));
    }
}
void swap_clock(uint16_t *px, int x, const struct cdjv_deck *song, const struct desk *k, int which)
{
    struct cv v = { px, x + SWAP_CLOCK_X, SWAP_CLOCK_Y, x + SWAP_CLOCK_X + SWAP_CLOCK_W, SWAP_CLOCK_Y + SWAP_CLOCK_H, 0 }; const struct desk_deck *d = &k->d[which]; char t[8] = "";
    const uint32_t left = song->total_ms > song->elapsed_ms ? song->total_ms - song->elapsed_ms : 0;
    const uint16_t c = d->play == 2 && d->last ? S_RED : T_TEXT;          /* its last 30 seconds */
    cv_rect(&v, v.x0, v.y0, SWAP_CLOCK_W, SWAP_CLOCK_H, S_GROUND); if (d->tenth) snprintf(t, sizeof t, ".%03u", (unsigned)(left % 1000));
    cv_text(&v, cv_text(&v, x + 134, 369, d->time, T_THIN, c), 379, t, T_THIN_LOW, c);
}
void swap_foot(uint16_t *px, int x, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int which, struct swap_keep *q)
{
    struct cv v = { px, x, SWAP_FOOT_Y, x + SWAP_FOOT_W, SWAP_FOOT_Y + SWAP_FOOT_H, 0 }; const struct desk_deck *d = &k->d[which]; const int on = chosen(k, which), right = x > 0; char t[16];
    static struct cdjv_state one; static struct over_view ov; const struct cdjv_rect whole = { 0, 0, WV_WHOLE_N, WV_WHOLE_TOP + OVER_FRAME };
    static const char *const SNAP[] = { "", "1/8", "1/4", "", "1/2", "", "", "", "1" };
    cv_rect(&v, x, 341, SWAP_FOOT_W, 139, S_GROUND); title(&v, x, d);
    snprintf(t, sizeof t, "DECK%d", which + 1); cv_text(&v, x + 17, 351, t, T_TINY, T_TEXT); cv_text(&v, x + 17, 370, "TRACK", T_TINY, T_TEXT);
    cv_text(&v, x + 24, 385, "--", T_THIN_S, T_TEXT);          /* its number in the stick's list is not known here */
    sign(&v, x, k, d); cv_text(&v, x + 137, 351, "REMAIN", T_TINY, T_TEXT);
    if (d->snap && d->snap <= 8) { snprintf(t, sizeof t, "QUANTIZE:%s", SNAP[d->snap]); cv_text(&v, x + 198, 351, t, T_TINY, S_RED); }
    swap_clock(px, x, song, k, which); tempo(&v, x, song, d);
    if (d->play || song->have & CDJV_WAVE) {
        one = *s; one.deck[0] = *song; over_resolve(&one, 0, &whole, &q->peaks, &q->over, &ov);
        if (ov.wave) all_of_it(&v, x + WHOLE_X, &ov, &q->over, playhead(d));
        if (ov.wave && ov.len_ms) letters(&v, x + WHOLE_X, song, &ov);
    }
    /* the edges: a white line around the one that DECK 1/2 is on, else a dark one towards the other */
    cv_rect(&v, x, 310, SWAP_FOOT_W, on ? 1 : 2, on ? S_EDGE : T_BG); if (on) cv_rect(&v, x, 311, SWAP_FOOT_W, 1, T_TEXT);
    const int e = right ? x : x + 397;
    if (on) { cv_rect(&v, e, 311, 3, 169, S_EDGE); cv_rect(&v, e + 1, 311, 1, 169, T_TEXT); }
    else { cv_rect(&v, right ? e : e + 1, 310, 2, 170, T_BG); cv_rect(&v, right ? e + 2 : e, 312, 1, 168, S_NAVY); }
}

/* ------------------------------ between ------------------------------ */
int swap_says(const struct desk *k) { return k->care || k->stir || k->next[0]; }
void swap_line(uint16_t *px, int x, int y, int h, const struct desk *k)          /* as the player's screen has the other words of ours there: which deck in a small box, and the sentence on black */
{
    struct cv v = { px, x, y, x + SWAP_LANE, y + h, 0 }; char t[72]; const char *say = k->next; const uint16_t c = k->care ? T_WARN : T_TEXT;
    if (!k->care && k->stir && k->set.n) { face_next(&v, x, y, SWAP_LANE, h, k); return; }          /* a hand moves a control that waits: where it is and where it has to go */
    cv_rect(&v, x, y, SWAP_LANE, h, T_BG); snprintf(t, sizeof t, "DECK %d", desk_ours(k)->n); const int w = cv_text_w(t, T_TINY) + 12;
    cv_rect(&v, x + 2, y + 2, w, h - 4, S_TICK); cv_text_mid(&v, x + 2, y + 2, w, h - 4, t, T_TINY, T_INK);
    if (cv_text_w(say, T_S) > SWAP_LANE - w - 16) { face_brief(t, sizeof t, say); say = t; }
    cv_text(&v, x + w + 12, y + (h - cv_text_h(T_S)) / 2, say, T_S, c);
}
