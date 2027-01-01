/* dc_strip.c -- ExtendRR, deck 3: its strip on the stock screen (dc_strip.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It lies where the stock screen has nothing but the ticks between its two waveforms. "Now" is at the stock playhead, and a beat is as
 * wide as there, so deck 3 is in time when its red marks stand over and under those of decks 1 and 2.
 */
#include <stdio.h>
#include <string.h>
#include "dc_strip.h"
#include "dc_face.h"

enum { TAB = 28, LINE = 18, EXT = 10, WAVE_Y = LINE + 1, NEXT_Y = WAVE_Y + 2 * EXT, LANE_W = STRIP_W - TAB };

/* head: a column of the lane, which is w wide and 2 * ext high */
static void lane(struct cv *v, int x, int y, int w, int ext, int head, const struct cdjv_state *s, const struct cdjv_deck *k, struct cdjv_peaks *q, uint16_t *ring, struct ring_key *key, int how)
{
    static struct cdjv_state one; struct lane_view lv; uint32_t n = 0;
    struct lane_geom g = { .x = x, .y = y, .w = w, .h = 2 * ext, .ext = ext, .head = head, .how = how };
    one = *s; one.layout = CDJV_STACKED; one.deck[0] = *k;
    wave_peaks(k, q); lane_resolve(&one, 0, &g, &lv);
    cv_rect(v, x, y, w, 2 * ext, T_LANE);
    if (lv.msg == 1 || lv.msg == 2) return;
    lane_ring(&one, 0, &g, lv.first, q, key, ring, &n);
    int at = (lv.first % w + w) % w, m = w - at, mid = y + ext - 1;
    for (int r = 0; r < ext; r++) for (int up = 0; up < 2; up++) {
        uint16_t *to = v->px + (up ? mid - r : mid + r) * CDJV_W + x; const uint16_t *from = ring + r * w;
        memcpy(to, from + at, (size_t)m * 2); memcpy(to + m, from, (size_t)at * 2);
    }
    for (int i = 0; i < w; i++) if (lv.beat[i]) {
        int bar = lv.beat[i] == 2; uint16_t c = wave_mark(bar ? T_BAR : T_BEAT, how);
        cv_rect(v, x + i - bar, y, 1 + 2 * bar, bar ? 6 : 4, c); cv_rect(v, x + i - bar, y + 2 * ext - (bar ? 7 : 5), 1 + 2 * bar, bar ? 6 : 4, c);
    }
    for (int i = lv.nmarks; i-- > 0;) if (lv.mark[i].kind == CDJV_CUE_HOT) cv_rect(v, x + lv.mark[i].x, y, 2, 2 * ext, lv.mark[i].c);
    cv_rect(v, x + g.head - 1, y, 4, 2 * ext, T_BG); cv_rect(v, x + g.head, y, 2, 2 * ext, T_HEAD);
}
void strip_draw(uint16_t *px, int x, int y, int head, const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, struct cdjv_peaks *q)
{
    struct cv v = { px, x, y, x + STRIP_W, y + STRIP_H, 0 }; const struct desk_deck *d = &k->d[2]; int r = x + STRIP_W, a;
    if (k->row) { face_row(&v, x, y, STRIP_W, STRIP_H, k); return; }
    cv_rect(&v, x, y, STRIP_W, STRIP_H, T_BG);
    face_title(&v, x + TAB, y, 168, LINE, d); face_cue(&v, x + TAB + 171, y + 2, d);          /* the widest state begins at 189 */
    face_state(&v, x + TAB + 298, y, LINE, d);
    a = x + TAB + 308; face_time(&v, a, y + 1, T_M, d);
    a = r - cv_text_w(d->key, T_S) - 3; cv_text(&v, a, y + 2, d->key, T_S, d->fits ? T_OK : T_TEXT);
    face_bpm(&v, r - 46 - 56, y, 56, LINE, T_S, d);          /* a key as wide as Gbm keeps clear of it */
    static uint16_t ring[LANE_W * EXT]; static struct ring_key key;
    lane(&v, x + TAB, y + WAVE_Y, LANE_W, EXT, (head < TAB + 8 || head > STRIP_W - 8 ? STRIP_HEAD : head) - TAB, s, song, q, ring, &key, d->level > 0 && d->play == 2 ? WAVE_HEARD : d->play == 2 ? WAVE_CUED : WAVE_STANDS);
    face_next(&v, x, y + NEXT_Y, STRIP_W, STRIP_H - NEXT_Y, k);
    face_tab(&v, x, y, TAB, NEXT_Y, d);
}
