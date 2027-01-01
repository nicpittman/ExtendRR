/* kart_hud_draw.c -- ExtendRR: RR Arcade, RACERR: the TEMPO slider, the small map and the colours to choose from.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All of it stands at an edge of the picture: the road's middle stays free.
 */
#define FK_SMALL
#include "kart.h"
#include "arc_gfx.h"
#include "kart_look.h"

#define F(v) ((float)(v))
#define PLATE 0x05060b
#define TRACK 0x2a3047

/* The slider as on the deck: down, towards the DJ, is faster, and there it is wide and gold. known 0: nobody has moved it yet, so where it is
 * can not be told */
static void slider(struct arc_canvas *c, float x, float y, float h, float w, int tempo, int known, int alpha)
{
    if (!known) tempo = 0;
    float at = y + h * (F(tempo) / 2000 + .5f), wide = arc_lerp(.18f, 1, (at - y) / h) * w; arc_rgb col = arc_mix(ARC_DECK1, ARC_GOLD, F(tempo) / 2000 + .5f);
    arc_strip(c, x - w * .18f, x + w * .18f, y, x - w, x + w, y + h, TRACK, alpha);
    if (known) arc_strip(c, x - w * .18f, x + w * .18f, y, x - wide, x + wide, at, col, alpha);
    arc_rect(c, x - w - 1, y + h / 2 - .25f, 2 * w + 2, .5f, ARC_SOFT, alpha / 2);      /* 0 % */
    arc_rect(c, x - w - 2, at - 1.5f, 2 * w + 4, 3, known ? ARC_INK : TRACK, alpha); arc_rect(c, x - w - 1.5f, at - (known ? .25f : 1), 2 * w + 3, known ? .5f : 2, known ? 0x05060b : ARC_SOFT, alpha);
}
static void arrow(struct arc_canvas *c, float x, float y, float r, int way, arc_rgb col, int alpha) { const float q[] = { x - r, y - F(way) * r * .5f, x + r, y - F(way) * r * .5f, x, y + F(way) * r * .5f }; arc_poly(c, q, 3, col, alpha); }

/* x0: the view's left edge. With its words before the start, in the first seconds and whenever it moves; then small, beside the speed */
void ka_tempo(struct arc_canvas *c, const struct ka_game *g, int p, float x0, float beat)
{
    int is = g->tempo_is[p], known = is == ARC_TEMPO_FREE, racing = g->phase == KP_RACE, alpha = 255; float x = x0 + 27, y = 84;
    if (g->song && !known) return;                          /* the song sets the speed */
    if (racing) {
        arc_round(c, x0 + 45, 184, 15, 44, 4, PLATE, 215); slider(c, x0 + 52.5f, 190, 32, 3, g->tempo[p], known, 255); arrow(c, x0 + 52.5f, 225, 2.4f, 1, ARC_GOLD, 255);
        int left = 6000 - g->t, moved = known ? 1800 - g->tempo_t[p] : 0; if (moved > left) left = moved;
        if (left <= 0) return;
        if (left < 300) alpha = left * 255 / 300;
    }
    arc_round(c, x0 + 3, y, 48, racing ? 97 : 118, 5, PLATE, alpha * 215 / 255);
    arc_text(c, x, y + 8, ARC_T11, ARC_MID, "TEMPO", ARC_INK, alpha);
    arrow(c, x - 17, y + 19, 2.6f, -1, ARC_DECK1, alpha); arc_text(c, x + 3, y + 19, ARC_T11, ARC_MID, "SLOWER", ARC_DECK1, alpha);
    slider(c, x, y + 28, 50, 7, g->tempo[p], known, alpha);
    { float hop = arc_sin(beat / 2) * .6f; arrow(c, x - 17, y + 88 + hop, 2.6f, 1, ARC_GOLD, alpha); } arc_text(c, x + 3, y + 88, ARC_T11, ARC_MID, "FASTER", ARC_GOLD, alpha);
    if (racing) return;
    if (!known) { arc_text(c, x, y + 101, ARC_T11, ARC_MID, "Move it", ARC_INK, alpha); return; }
    { char t[16]; arc_cat(arc_num(t, ka_pace(ka_full(g), g->tempo[p]) * 36 / 10000), " km/h"); arc_text(c, x, y + 101, ARC_T11, ARC_MID, t, ARC_INK, alpha); }
}

/* ---- the map ---- */
#define POINTS 40
/* The lap seen from above, as points in a box of 1 x 1 around 0,0. The road is made of bends, not of places: added up they never meet again.
 * So it goes round once, with each bend as far off that circle as it is long and sharp, and what is still missing at the end is shared out */
static void shape(const struct ka_game *g, float *xy, float *wide, float *high)
{
    int n = g->lap_len / KA_SEG, sum = 0, all = 0, at = 0; float most = 1, x = 0, y = 0, dx = 0, dy = 0, k, lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f }, size;
    for (int i = 0; i < n; i++) all += g->road[i].curve;
    for (int i = 0; i < n; i++) { float d = F(sum += g->road[i].curve) - F(all) * F(i) / F(n); if (d < 0) d = -d; if (d > most) most = d; }
    k = .00022f * most > .3f ? .3f / most : .00022f; sum = 0;             /* turns for a curve of 1, one piece long */
    for (int i = 0; i < n; i++) {
        if (i * POINTS >= at * n && at < POINTS) { xy[2 * at] = x; xy[2 * at + 1] = y; at++; }
        if (i % 4 == 0) { float h = F(i) / F(n) + k * (F(sum) - F(all) * F(i) / F(n)); dx = arc_cos(h); dy = arc_sin(h); }      /* every fourth piece: nobody sees more */
        x += dx; y += dy; sum += g->road[i].curve;
    }
    for (int i = 0; i < POINTS; i++) { float *q = xy + 2 * i; q[0] -= x * F(i) / POINTS; q[1] -= y * F(i) / POINTS; for (int j = 0; j < 2; j++) { if (q[j] < lo[j]) lo[j] = q[j]; if (q[j] > hi[j]) hi[j] = q[j]; } }
    *wide = hi[0] - lo[0]; *high = hi[1] - lo[1]; size = *wide > *high ? *wide : *high; if (size < 1) size = 1;
    for (int i = 0; i < POINTS; i++) for (int j = 0; j < 2; j++) xy[2 * i + j] = (xy[2 * i + j] - (lo[j] + hi[j]) / 2) / size;
    *wide /= size; *high /= size;
}
/* Everybody on it, whoever plays last and with a white rim */
static void dots(struct arc_canvas *c, const struct ka_game *g, const float *px, const float *py)
{
    for (int i = g->karts - 1; i >= 0; i--) {
        arc_rgb col = ka_colour[ka_coat(g, g->k[i].who)]; int mine = i < g->players;
        arc_disc(c, px[i], py[i], mine ? 3.7f : 2.5f, mine ? 0xffffff : PLATE, 255); if (mine) arc_disc(c, px[i], py[i], 3, PLATE, 255);
        arc_disc(c, px[i], py[i], mine ? 2.5f : 1.8f, col, 255);
    }
}
void ka_map(struct arc_canvas *c, const struct ka_game *g, float x, float y, float w, float h, arc_rgb edge)      /* x, y: its middle */
{
    float xy[2 * POINTS + 2], wide, high, px[KA_KARTS], py[KA_KARTS], size; int32_t z[KA_KARTS];
    if (g->song || g->lap_len < KA_SEG) return;
    shape(g, xy, &wide, &high); size = w / wide < h / high ? w / wide : h / high;
    for (int i = 0; i < POINTS; i++) { xy[2 * i] = x + xy[2 * i] * size; xy[2 * i + 1] = y + xy[2 * i + 1] * size; }
    xy[2 * POINTS] = xy[0]; xy[2 * POINTS + 1] = xy[1];
    for (int k = 0; k < 2; k++) for (int i = 0; i < POINTS; i++) { const float *q = xy + 2 * i; float dx = (q[2] - q[0]) * .16f, dy = (q[3] - q[1]) * .16f; arc_beam(c, q[0] - dx, q[1] - dy, q[2] + dx, q[3] + dy, k ? 1.8f : 5, k ? arc_mix(edge, 0xffffff, .35f) : PLATE, 255); }      /* each a little into the next: no gaps */
    { float dx = xy[2] - xy[0], dy = xy[3] - xy[1], l = arc_sqrt(dx * dx + dy * dy); if (l > .01f) arc_line(c, xy[0] + dy / l * 3.5f, xy[1] - dx / l * 3.5f, xy[0] - dy / l * 3.5f, xy[1] + dx / l * 3.5f, 1.4f, ARC_INK, 255); }      /* start and finish */
    ka_row_up(g, g->lap_len / 38, z);
    for (int i = 0; i < g->karts; i++) {
        int32_t at = z[i] % g->lap_len; if (at < 0) at += g->lap_len; float f = F(at / 1000) / F(g->lap_len / 1000) * POINTS; int j = (int)f; if (j >= POINTS) j = POINTS - 1; f -= F(j);
        px[i] = arc_lerp(xy[2 * j], xy[2 * j + 2], f); py[i] = arc_lerp(xy[2 * j + 1], xy[2 * j + 3], f);
    }
    dots(c, g, px, py);
}
/* A race to a song has no lap: the song from its start to the finish in one line at the bottom, and everybody on it */
void ka_line(struct arc_canvas *c, const struct ka_game *g, arc_rgb edge, const arc_rgb *part)
{
    float x0 = 90, w = 220, y = 233, px[KA_KARTS], py[KA_KARTS]; int32_t len = g->s.end - g->s.off - 8, at = (g->s.road >> 16) - 8, beat = g->s.per_beat * KA_SEG, z[KA_KARTS];
    if (len < 4) return;
    for (int i = 0; i < 50; i++) { int32_t b = (g->s.off + 8 + len * i / 50) / 4; int is = b >= 0 && b < g->s.bars ? g->s.parts[b] : 0; float h = 2 + F(b >= 0 && b < g->s.bars ? g->s.loud[b] : 90) * .04f; arc_rect(c, x0 + F(i) * w / 50, y - h / 2, w / 50 - 1, h, i * len < at * 50 ? edge : arc_mix(0x141a30, part[is], .35f), 255); }
    arc_rect(c, x0 - 3, y - 5, 1.5f, 10, ARC_INK, 255);
    for (int i = 0; i < 10; i++) arc_rect(c, x0 + w + 1 + F(i & 1) * 2, y - 5 + F(i >> 1) * 2, 2, 2, (i ^ i >> 1) & 1 ? ARC_INK : PLATE, 255);      /* the flag */
    ka_row_up(g, (int32_t)(F(len) * F(beat) / 46), z);                    /* in the whole song they would all be one dot */
    for (int i = 0; i < g->karts; i++) { px[i] = x0 + w * arc_clamp((F(z[i]) / F(beat) - 8) / F(len), -.06f, 1.05f); py[i] = y; }
    dots(c, g, px, py);
}

/* Before the start: the colours, this player's with a frame, the other one's crossed out. x: the middle */
void ka_coat_row(struct arc_canvas *c, const struct ka_game *g, int p, float x, float y)
{
    arc_text(c, x - 12, y, ARC_T11, ARC_RIGHT, "CUE: colour", ARC_INK, 255);
    for (int i = 0; i < KA_COATS; i++) {
        float at = x - 1 + F(i) * 10; arc_rgb col = ka_colour[i < 2 ? i : i + KA_WHO - 2]; int mine = i == g->coat[p], gone = g->players == 2 && i == g->coat[!p];
        if (mine) arc_round(c, at - 4.5f, y - 4.5f, 9, 9, 2, ARC_INK, 255);
        arc_round(c, at - 3, y - 3, 6, 6, 1, gone ? arc_mix(PLATE, col, .35f) : col, 255);
    }
}
