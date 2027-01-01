/* blocks_draw.c -- ExtendRR: RR Arcade, BlockRR's pictures: the board as a level meter, the next piece on a record, the results, the cover.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A cell has the colour of its row, as the lamps of a meter have: the deck's, gold from -6 dB, red at the top. So a piece has no colour
 * of its own and takes on that of the rows it sinks through.
 */
#include "arc_small.h"
#include "blocks.h"
#include "arc_gfx.h"

#define F(v) ((float)(v))
#define U 12.0f                           /* one cell */
#define TOP 22.0f                         /* where the first row begins */
#define LOW (TOP + U * BK_ROWS)
#define PANEL 0x10152a
#define DIM 0x828eb0
static const arc_rgb DECK[2] = { ARC_DECK1, ARC_DECK2 };
static arc_rgb lamp(int row, int p) { return row < BK_OVER + 3 ? 0xff4038 : row < BK_OVER + 7 ? ARC_GOLD : DECK[p]; }      /* row: 0 is the highest */
static float away(int ms, int all) { return arc_clamp(1 - F(ms) / F(all), 0, 1); }

static void cell(struct arc_canvas *c, float x, float y, float u, arc_rgb col, float light)
{
    float g = u * .06f; arc_round(c, x + g, y + g, u - 2 * g, u - 2 * g, u * .18f, arc_mix(col, ARC_NIGHT, .52f - .3f * light), 255);
    arc_rect(c, x + u * .22f, y + u * .2f, u * .56f, u * .16f, arc_mix(col, 0xffffff, .15f + .5f * light), 255);      /* the lamp's upper edge */
}
/* A piece around its own middle */
static void piece(struct arc_canvas *c, int kind, int turn, float x, float y, float u, arc_rgb col, float light)
{
    struct bk_piece q = { (int8_t)kind, (int8_t)turn, 0, 0 }; int n = bk_cells(kind), lo[2] = { 9, 9 }, hi[2] = { -9, -9 }, at[4][2];
    for (int i = 0; i < n; i++) { bk_at(&q, i, &at[i][0], &at[i][1]); for (int j = 0; j < 2; j++) { if (at[i][j] < lo[j]) lo[j] = at[i][j]; if (at[i][j] > hi[j]) hi[j] = at[i][j]; } }
    for (int i = 0; i < n; i++) cell(c, x + (F(at[i][0]) - F(lo[0] + hi[0] + 1) / 2) * u, y + (F(at[i][1]) - F(lo[1] + hi[1] + 1) / 2) * u, u, col, light);
}
static void record(struct arc_canvas *c, float x, float y, float r, arc_rgb col, float beat)
{
    float a = beat / 4; arc_disc(c, x, y, r, 0x10131f, 255); arc_ring(c, x, y, r, 1, 0x39425e, 255); arc_ring(c, x, y, r * .86f, .5f, 0x262d44, 255); arc_ring(c, x, y, r * .74f, .5f, 0x262d44, 255);
    arc_arc(c, x, y, r * .8f, r * .16f, a, a + .07f, 0x4a5574, 255); arc_arc(c, x, y, r * .8f, r * .16f, a + .5f, a + .57f, 0x4a5574, 255);
    arc_disc(c, x + arc_sin(a) * r, y - arc_cos(a) * r, 1.6f, col, 255);
}

static void board(struct arc_canvas *c, const struct blocks *g, int p, float x0, float pulse)
{
    const struct bk_side *s = &g->side[p]; float w = U * BK_W, shake = s->hit_ms < 160 && s->hit_ms & 32 ? 1 : 0, gone = F(BK_CLEAR_MS - s->clear_ms) / BK_CLEAR_MS; int end = g->over_ms && s->out;
    arc_card(c, x0 - 2, TOP - 2, w + 4, LOW - TOP + 4, 3, 0x1a1424, PANEL, 255);
    for (int r = 0; r < BK_ROWS; r++) for (int k = 0; k < BK_W; k += 1) arc_rect(c, x0 + F(k) * U + 5, TOP + F(r) * U + 5, 2, 2, lamp(r + BK_OVER, p), 34);      /* the lamps that are off */
    static const char *const DB[4] = { "+6", "0", "-6", "-20" }; static const uint8_t AT[4] = { 0, 3, 7, 12 };
    for (int i = 0; i < 4; i++) { float y = TOP + F(AT[i]) * U; arc_rect(c, p ? x0 + w + 3 : x0 - 7, y - .25f, 4, .5f, DIM, 255); arc_text(c, p ? x0 + w + 9 : x0 - 9, y + (i ? 0 : 4), ARC_T11, p ? ARC_LEFT : ARC_RIGHT, DB[i], i ? DIM : 0xff4038, 255); }
    arc_neon(c, x0, LOW + 3.5f, x0 + w, LOW + 3.5f, 1.5f, 2 + 2 * pulse, DECK[p], 110 + (int)(145 * pulse));      /* the beat runs under it */
    if (s->falls) {                                                       /* the columns it is over are lit, down to where it would lie */
        int low = bk_low(s, &s->now), n = bk_cells(s->now.kind), on[BK_W]; struct bk_piece q = s->now; q.y = (int8_t)low; for (int i = 0; i < BK_W; i++) on[i] = -1;
        for (int i = 0; i < n; i++) { int x, y; bk_at(&q, i, &x, &y); if (y > on[x]) on[x] = y; }
        for (int x = 0; x < BK_W; x++) if (on[x] >= BK_OVER) { float to = TOP + F(on[x] + 1 - BK_OVER) * U; arc_rect(c, x0 + F(x) * U, TOP, U, to - TOP, DECK[p], 26); arc_rect(c, x0 + F(x) * U + .5f, to - 1.5f, U - 1, 1.5f, ARC_INK, 200); }
    }
    for (int y = BK_OVER; y < BK_H; y++) for (int x = 0; x < BK_W; x++) if (s->cell[y][x]) {
        float px = x0 + F(x) * U + shake, py = TOP + F(y - BK_OVER) * U; arc_rgb col = s->cell[y][x] == BK_NOISE ? 0x7f879c : lamp(y, p);
        if (s->full >> y & 1) { float h = U * (1 - gone); arc_rect(c, px, py + (U - h) / 2, U, h, arc_mix(0xffffff, col, gone), 255); }
        else cell(c, px, py, U, end ? arc_mix(col, 0xff4038, .6f) : col, end ? .1f : .12f + .2f * pulse);
    }
    if (s->drop_ms < 180) { int a = (int)(80 * away(s->drop_ms, 180)); float y0 = TOP + F(s->drop_y0 - BK_OVER) * U, y1 = TOP + F(s->drop_y1 - BK_OVER) * U; if (y0 < TOP) y0 = TOP; if (y1 > y0) arc_rect(c, x0 + F(s->drop_x0) * U, y0, F(s->drop_x1 + 1 - s->drop_x0) * U, y1 - y0, s->twice || s->streak ? ARC_GOLD : DECK[p], a); }
    if (s->falls) for (int i = 0; i < bk_cells(s->now.kind); i++) {
        int x, y; bk_at(&s->now, i, &x, &y); if (y < BK_OVER - 1) continue;
        cell(c, x0 + F(x) * U, TOP + F(y - BK_OVER) * U, U, lamp(y, p), 1);
    }
    /* noise on its way: beside the board, as high as it will be */
    for (int i = 0; i < s->owed; i++) arc_round(c, p ? x0 - 9 : x0 + w + 4, LOW - F(i + 1) * U + 1, 5, U - 2, 1.5f, s->owed_bars && pulse > .5f ? 0xffffff : 0xff4038, 255);
    if (end) { arc_round(c, x0 + 4, 104, w - 8, 26, 3, 0x1a0608, 235); arc_word(c, x0 + w / 2, 117, 13, ARC_MID, "CLIPPED", 0xff4038, 255, 0); }
    else if (s->say_ms < 900 && s->say) {
        static const char *const ROWS[5] = { "", "1 ROW", "2 ROWS", "3 ROWS", "4 ROWS" }; char t[24]; arc_rgb col = ARC_INK; const char *say = t; int a = (int)(255 * away(s->say_ms - 500, 400)); float up = 6 * arc_ease(F(s->say_ms) / 300);
        switch (s->say) {
        case BK_SAY_BEAT: if (s->said < 2) say = "ON THE BEAT"; else arc_num(arc_cat(t, "ON THE BEAT "), s->said); col = ARC_GOLD; break;
        case BK_SAY_ROWS: say = ROWS[s->said % 5]; break;
        case BK_SAY_DOUBLE: arc_cat(arc_cat(t, ROWS[s->said % 5]), " X2"); col = ARC_GOLD; break;
        case BK_SAY_SENT: arc_cat(arc_num(t, s->said), " SENT"); col = DECK[p]; break;
        default: say = "FASTER"; col = 0xff7a50;
        }
        float h = s->say == BK_SAY_BEAT ? 7.5f : 13, half = arc_word_w(h, say) / 2 + 5; arc_round(c, x0 + w / 2 - half, 74 - up - h / 2 - 4, 2 * half, h + 8, 3, ARC_NIGHT, a * 190 / 255); arc_word(c, x0 + w / 2, 74 - up, h, ARC_MID, say, col, a, 0);
    }
}
static void numbers(struct arc_canvas *c, const struct blocks *g, int p, float x, float beat)
{
    const struct bk_side *s = &g->side[p]; char t[24]; float y = 60;
    arc_text(c, x, 26, ARC_T11, ARC_MID, "NEXT", DIM, 255); record(c, x, y, 25, DECK[p], beat); piece(c, s->next, 0, x, y, 8, DECK[p], .6f);
    arc_num(t, s->rows); arc_word(c, x, 112, 17, ARC_MID, t, ARC_INK, 255, 0); arc_text(c, x, 127, ARC_T11, ARC_MID, "ROWS", DIM, 255);
    arc_num(t, s->score); arc_word(c, x, 150, 9, ARC_MID, t, DECK[p], 255, 0); arc_text(c, x, 162, ARC_T11, ARC_MID, "POINTS", DIM, 255);
}
/* How fast it sinks now: sixteen lamps of a bar, those it sinks on are bright, the one that sounds is white */
static void pace(struct arc_canvas *c, const struct blocks *g, float x, float y)
{
    for (int i = 0; i < 16; i++) { int on = i % g->period == 0; arc_rect(c, x + F(i % 8) * 6 - 23.5f, y + F(i / 8) * 7, 4.5f, 4.5f, i == g->ear.slot ? 0xffffff : on ? ARC_GOLD : 0x2a3047, 255); }
}

void blocks_draw(const void *v, struct arc_canvas *c, const struct arc_music *m)
{
    const struct blocks *g = v; float q = F(m->beat_q8) / 256, beat = F(m->beat & 1023) + q, pulse = (1 - q) * (1 - q); int two = g->players == 2;
    arc_ground(c, ARC_NIGHT, 0x0b0f1e);
    if (two) { board(c, g, 0, 30, pulse); board(c, g, 1, 262, pulse); numbers(c, g, 0, 173, beat); numbers(c, g, 1, 227, beat); arc_rect(c, 199.75f, 24, .5f, 142, 0x2a3047, 255); }
    else {
        char t[8]; board(c, g, 0, 146, pulse); numbers(c, g, 0, 318, beat);
        arc_text(c, 66, 26, ARC_T11, ARC_MID, "DROP ON THE BEAT", ARC_GOLD, 255); arc_text(c, 66, 92, ARC_T11, ARC_MID, "rows count double", DIM, 255);
        arc_ring(c, 66, 62, 15, 2.5f, pulse > .7f ? ARC_GOLD : 0x39425e, 255); if (q > .4f) arc_ring(c, 66, 62, 15 + 20 * (1 - q), 1, ARC_GOLD, (int)(425 * (q - .4f))); arc_disc(c, 66, 62, 7 + 5 * pulse, ARC_GOLD, 70 + (int)(185 * pulse));      /* the thin ring closes on the beat */
        arc_text(c, 66, 143, ARC_T11, ARC_MID, "SPEED", DIM, 255); arc_num(t, g->stage + 1); arc_word(c, 66, 158, 13, ARC_MID, t, ARC_INK, 255, 0);
    }
    pace(c, g, two ? 200 : 66, two ? 180 : 178); if (two) { char t[16]; arc_num(arc_cat(t, "SPEED "), g->stage + 1); arc_text(c, 200, 203, ARC_T11, ARC_MID, t, DIM, 255); }
    arc_text(c, 200, 230, ARC_T11, ARC_MID, "JOG or PAD 1, 2: move     CUE or PAD 3: turn     PLAY or PAD 4: drop", ARC_SOFT, 255);
}

/* ---- the results, with the board that clipped ---- */
void blocks_summary(const void *v, struct arc_canvas *c, const struct arc_final *f)
{
    const struct blocks *g = v; const struct bk_side *a = &g->side[0]; int two = g->players == 2, w = f->r.winner; float up = arc_ease(F(f->ms) / 900); char n[40]; arc_rgb edge = two ? w < 0 ? ARC_INK : DECK[w] : ARC_DECK1;
    static const char *const WHAT[] = { "ROWS", "ON THE BEAT", "SENT" };
    arc_ground(c, ARC_NIGHT, 0x0b0f1e);
    arc_word(c, 28, 36, 17, ARC_LEFT, !two ? "CLIPPED" : w < 0 ? "BOTH CLIPPED" : w ? "DECK 2 WINS" : "DECK 1 WINS", two ? edge : 0xff4038, 255, .12f);
    if (!two) {
        arc_num(n, (long)(F(a->score) * up + .5f)); arc_word(c, 28, 78, 33, ARC_LEFT, n, ARC_INK, 255, 0);
        if (f->known[0]) { int is = a->score > f->best[0]; if (is && up >= 1) { arc_round(c, 28, 107, 84, 16, 2.5f, ARC_GOLD, 255); arc_word(c, 70, 115, 8.5f, ARC_MID, "NEW BEST", 0x120e04, 255, 0); } else if (!is) { arc_num(arc_cat(n, "best "), f->best[0]); arc_text(c, 28, 115, ARC_T16, ARC_LEFT, n, ARC_SOFT, 255); } }
        const int v2[3] = { a->rows, a->on_beat, a->pieces }; static const char *const ONE[3] = { "ROWS", "ON THE BEAT", "PIECES" };
        for (int k = 0; k < 3; k++) { float x = 28 + 72 * F(k); arc_num(n, (long)(F(v2[k]) * up + .5f)); arc_word(c, x, 152, 15, ARC_LEFT, n, k == 1 ? ARC_GOLD : ARC_INK, 255, 0); arc_text(c, x, 169, ARC_T11, ARC_LEFT, ONE[k], ARC_SOFT, 255); }
    } else {
        for (int k = 0; k < 3; k++) arc_text(c, 118 + 56 * F(k), 74, ARC_T11, ARC_LEFT, WHAT[k], ARC_SOFT, 255);
        for (int p = 0; p < 2; p++) {
            const struct bk_side *s = &g->side[p]; const int v2[3] = { s->rows, s->on_beat, s->sent }; float y = 98 + 36 * F(p); arc_word(c, 28, y, 11, ARC_LEFT, p ? "DECK 2" : "DECK 1", DECK[p], 255, 0);
            for (int k = 0; k < 3; k++) { arc_num(n, (long)(F(v2[k]) * up + .5f)); arc_word(c, 118 + 56 * F(k), y, 15, ARC_LEFT, n, ARC_INK, 255, 0); }
            arc_cat(arc_num(n, s->score), " points"); arc_text(c, 28, y + 15, ARC_T11, ARC_LEFT, n, ARC_SOFT, 255);
        }
    }
    if (f->r.line) arc_text(c, 28, 200, ARC_T16, ARC_LEFT, f->r.line, ARC_SOFT, 255);
    { int p = two && w == 0; const struct bk_side *s = &g->side[p]; float u = 6.5f, x0 = 318, y0 = 74; arc_card(c, x0 - 4, y0 - 4, u * BK_W + 8, u * BK_ROWS + 8, 3, 0x0e1220, PANEL, 255);
      for (int y = 0; y < BK_ROWS; y++) for (int x = 0; x < BK_W; x++) if (s->cell[y + BK_OVER][x] && F(BK_ROWS - y) < up * BK_ROWS + 1) arc_rect(c, x0 + F(x) * u + .25f, y0 + F(y) * u + .25f, u - .5f, u - .5f, arc_mix(s->cell[y + BK_OVER][x] == BK_NOISE ? 0x7f879c : lamp(y + BK_OVER, p), ARC_NIGHT, .25f), 255); }
}

void blocks_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    static const uint8_t HIGH[14] = { 3, 4, 2, 4, 5, 3, 1, 0, 2, 3, 4, 5, 3, 4 }; float u = 12.4f * z, q = beat - F((int)beat); int n = (int)beat & 7; if (n > 6) n = 6;
    arc_card(c, x - 88 * z, y - 56 * z, 176 * z, 112 * z, 0, 0x10261c, 0x05080c, 255);
    arc_glow(c, x, y + 60 * z, 100 * z, 50 * z, 0x6ee65a, 60 + (int)(60 * (1 - q)));
    for (int i = 0; i < 14; i++) for (int k = 0; k < HIGH[i]; k++) cell(c, x + (F(i) - 7) * u, y + 55 * z - F(k + 1) * u, u, k > 3 ? 0xff4038 : k > 2 ? ARC_GOLD : 0x6ee65a, .15f + .5f * (1 - q));
    struct bk_piece p = { 8, 2, 0, 0 }; for (int i = 0; i < 3; i++) { int a, b; bk_at(&p, i, &a, &b); cell(c, x + F(a) * u, y + 55 * z + F(b + n - 8) * u, u, ARC_INK, 1); }      /* one row a beat, into the gap */
}
