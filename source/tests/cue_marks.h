/* cue_marks.h -- ExtendRR, part of cdjview_test.c and host_deck3_test.c: are the hot cues on a whole song all to be seen, each with its letter?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CUE_MARKS_H
#define CUE_MARKS_H
enum { MK_LETTER = OVER_FLAG_W };
/* a whole song in the picture: its box, which side the letters are on (0 above, -1 left, 1 right), its peaks' first and last row (upright: column) + 1 */
struct mk_strip { struct cdjv_rect r; int side, from, to; };
static const uint8_t MK_RGB[8][3] = { { 255, 0, 255 }, { 0, 255, 160 }, { 160, 255, 0 }, { 120, 0, 255 }, { 255, 80, 200 }, { 90, 255, 90 }, { 200, 130, 255 }, { 255, 255, 120 } };
static uint16_t mk_ink(int i) { return CDJV_RGB(MK_RGB[i][0], MK_RGB[i][1], MK_RGB[i][2]); }
static int mk_long(const struct mk_strip *t) { return t->side ? t->r.h : t->r.w; }
static void mk_cues(struct cdjv_deck *k, struct cdjv_cue *q, const struct mk_strip *t, const int *col, int n)          /* A, B, C .. in these columns */
{
    const uint64_t len = (uint64_t)k->total_ms * 441 / 10; const unsigned w = (unsigned)mk_long(t);
    memset(q, 0, (size_t)n * sizeof *q);
    for (int i = 0; i < n; i++) { q[i].smp = (uint32_t)((col[i] * len + w - 1) / w); q[i].kind = CDJV_CUE_HOT; q[i].index = (uint8_t)i; memcpy(q[i].rgb, MK_RGB[i], 3); }
    k->cues = q; k->ncues = (uint32_t)n; k->have |= CDJV_HOT | CDJV_HOT_COLOR | CDJV_TOTAL;
}
static uint16_t mk_at(const uint16_t *px, const struct mk_strip *t, int along, int across)          /* across: a row, upright a column of the screen */
{
    return t->side ? px[(t->r.y + t->r.h - 1 - along) * CDJV_W + across] : px[across * CDJV_W + t->r.x + along];
}
/* -> how much is wrong: a letter that is not there once, whole and in the box, or not in order; a line that is not in its very column all through the peaks, but for the playhead's place */
static int mk_wrong(const uint16_t *px, const struct mk_strip *t, const int *col, int n, int pos, const char *what)
{
    int bad = 0, last = -1, edge = t->side > 0 ? t->r.x + t->r.w - 1 : t->side ? t->r.x : t->r.y;
    for (int i = 0; i < n; i++) {
        int first = -1, runs = 0, all = 0, was = 0, gap = 0;
        for (int a = 0; a < mk_long(t); a++) { int is = mk_at(px, t, a, edge) == mk_ink(i); all += is; if (is && !was) { runs++; if (first < 0) first = a; } was = is; }
        if (runs != 1 || all != MK_LETTER || first <= last) { bad++; printf("    %s: letter %c stands there %d times, %d wide, from column %d\n", what, 'A' + i, runs, all, first); }
        last = first;
        for (int q = t->from; q < t->to; q++) gap += mk_at(px, t, col[i], q) != mk_ink(i);
        if (gap && (pos < 0 || abs(pos - col[i]) > 4)) { bad++; printf("    %s: the line of %c in column %d misses %d of %d\n", what, 'A' + i, col[i], gap, t->to - t->from); }
    }
    return bad;
}
static int mk_count(const uint16_t *px, const struct cdjv_rect *r, uint16_t c) { int n = 0; for (int y = r->y; y < r->y + r->h; y++) for (int x = r->x; x < r->x + r->w; x++) n += px[y * CDJV_W + x] == c; return n; }
static int mk_beside(const uint16_t *a, const uint16_t *b, const struct cdjv_rect *r) { int n = 0; for (int i = 0; i < CDJV_W * CDJV_H; i++) { const int x = i % CDJV_W, y = i / CDJV_W; n += a[i] != b[i] && (x < r->x || x >= r->x + r->w || y < r->y || y >= r->y + r->h); } return n; }
/* SMALL: each cue still in its column, one column wide, with a small mark of its colour and no letter. -> how much is wrong */
static int mk_small_wrong(const uint16_t *px, const struct mk_strip *t, const int *col, int n, const char *what)
{
    int bad = 0;
    for (int i = 0; i < n; i++) {
        int all = mk_count(px, &t->r, mk_ink(i)), line = 0, beside = 0;
        for (int q = t->from + 8; q < t->to - 8; q++) { line += mk_at(px, t, col[i], q) == mk_ink(i); if (col[i] + 1 < mk_long(t)) beside += mk_at(px, t, col[i] + 1, q) == mk_ink(i); }
        if (line < t->to - t->from - 16 || beside || all > 60 + t->to - t->from + 8) { bad++; printf("    %s, SMALL: %c has %d px, %d of its line, %d beside it\n", what, 'A' + i, all, line, beside); }
    }
    return bad;
}
/* columns to try in a whole song w long: well apart; all eight at the very beginning; at the very end; two and two */
static int mk_try(int w, int which, int *col)
{
    for (int i = 0; i < 8; i++) col[i] = which == 0 ? (2 * i + 1) * w / 16 : which == 1 ? 3 * i : which == 2 ? w - 1 - 3 * (7 - i) : i / 2 * (w / 5) + i % 2 * 4 + w / 9;
    return which < 4;
}
#endif
