/* kart_end_draw.c -- ExtendRR: RR Arcade, RACERR: who came in when.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define FK_SMALL
#include "kart.h"
#include "arc_gfx.h"
#include "kart_look.h"

#define F(v) ((float)(v))
static arc_rgb tint(const struct ka_game *g, int who) { return ka_colour[ka_coat(g, who)]; }
/* What each says at the end: not first, first */
static const char *const LAST_WORD[KA_WHO][2] = {
    { "", "" }, { "", "" }, { "I was in time. The others were not.", "As calculated." }, { "On vinyl I would have won.", "Hear that? Warmth." }, { "I WAS NOT LOUD ENOUGH.", "LOUDEST AND FASTEST!" }, { "It said two minutes remaining.", "Do not close the lid." } };

void kart_summary(const void *v, struct arc_canvas *c, const struct arc_final *f)
{
    static const char *const TH[7] = { "", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH" };
    const struct ka_game *g = v; const struct ka_kart *at[KA_KARTS] = { 0 }; int two = g->players == 2, w = f->r.winner == 1, first; char t[24], *e; arc_rgb edge = two ? tint(g, w) : g->k[0].place == 1 ? ARC_GOLD : tint(g, 0);
    for (int i = 0; i < g->karts; i++) at[(g->k[i].place - 1) % KA_KARTS] = &g->k[i];
    if (!at[0]) return;
    first = at[0]->done; arc_ground(c, ARC_NIGHT, 0x0d1030);
    /* left: the players on a road of light. Right: everybody */
    { const float q[] = { 74, 100, 106, 100, 172, 214, 8, 214 }; arc_poly(c, q, 4, 0x141a30, 255); arc_line(c, 74, 100, 8, 214, 1.4f, edge, 255); arc_line(c, 106, 100, 172, 214, 1.4f, edge, 255); }
    if (two) { arc_word(c, 90, 38, 13, ARC_MID, w ? "DECK 2 WINS" : "DECK 1 WINS", edge, 255, .12f); ka_look(c, !w, ka_coat(g, !w), w ? 66 : 114, 150, 24, w ? .4f : -.4f, 0, 0); ka_look(c, w, ka_coat(g, w), 90, 206, 50, 0, 0, 0); }
    else {
        const char *best = !f->known[0] || f->r.score[0] < 1 ? 0 : f->r.score[0] < f->best[0] ? (g->song ? "BEST PLACE TO THIS SONG" : "NEW BEST TIME") : 0;
        arc_word(c, 90, 38, 30, ARC_MID, TH[g->k[0].place % 7], edge, 255, .12f); arc_text(c, 90, 66, ARC_T11, ARC_MID, f->r.line, ARC_SOFT, 255); if (best) arc_text(c, 90, 82, ARC_T11, ARC_MID, best, ARC_MINT, 255); ka_look(c, 0, ka_coat(g, 0), 90, 200, 56, 0, 0, 0);
    }
    for (int i = 0; i < g->karts; i++) {
        const struct ka_kart *k = at[i]; int late = (int)(f->ms > 9000 ? 9000 : f->ms) - i * 110, mine; float y = 34 + F(i) * (g->karts > 5 ? 31 : 36), in = arc_ease(F(late) / 220);
        if (late < 0) break;
        if (!k) continue;
        mine = k->who < KA_SYNC; y += (1 - in) * 6;
        if (mine) arc_round(c, 190, y - 12, 204, 24, 4, arc_mix(0x0d1030, tint(g, k->who), .22f), (int)(255 * in));
        t[0] = (char)('1' + i); t[1] = 0; arc_word(c, 204, y, 12, ARC_MID, t, i ? ARC_SOFT : ARC_GOLD, (int)(255 * in), .12f);
        arc_text(c, 220, mine ? y : y - 5, ARC_T16, ARC_LEFT, ka_names[k->who], tint(g, k->who), (int)(255 * in)); if (!mine) arc_text(c, 220, y + 7, ARC_T11, ARC_LEFT, LAST_WORD[k->who][i == 0], ARC_SOFT, (int)(210 * in));
        if (!k->done) e = arc_cat(t, "on the way"); else if (i == 0 || !first) e = ka_clock(t, k->done); else { int d = (k->done - first) / 100; e = arc_cat(arc_num(arc_cat(t, "+"), d / 10), "."); *e++ = (char)('0' + d % 10); *e = 0; }
        arc_text(c, 388, mine ? y : y - 5, k->done ? ARC_T16 : ARC_T11, ARC_RIGHT, t, ARC_INK, (int)(255 * in));
    }
}

/* Its picture on the arcade's first page: three cars that come out of the sun */
void kart_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    float hor = y - 6 * z, foot = y + 56 * z, l = x - 88 * z, roll = beat * .5f - F((int)(beat * .5f)), sway = arc_sin(beat / 16);
    arc_card(c, l, y - 56 * z, 176 * z, hor - y + 56 * z, 0, 0x1b0b46, 0xc2307c, 255);
    arc_card(c, x - 27 * z, hor - 36 * z, 54 * z, 54 * z, 27 * z, 0xffd84a, 0xff4a7c, 255); for (int i = 0; i < 4; i++) arc_rect(c, x - 28 * z, hor - (3 + F(i) * 6) * z, 56 * z, (2.6f - F(i) * .5f) * z, 0xa82c78, 255);
    arc_rect(c, l, hor, 176 * z, foot - hor, 0x0a0a20, 255);
    for (int i = 0; i < 5; i++) { float f = (F(i) + roll) / 5; f *= f; arc_rect(c, l, hor + f * (foot - hor), 176 * z, z, 0x7c3cff, 60 + (int)(f * 130)); }
    arc_strip(c, x - 6 * z, x + 6 * z, hor, x - 82 * z, x + 82 * z, foot, 0x1b1d38, 255);
    for (int i = 0; i < 4; i++) { float a = (F(i) + roll) / 4, b = a + .1f; a *= a; b *= b; if (b > 1) b = 1; arc_strip(c, x - (.2f + 2 * a) * z, x + (.2f + 2 * a) * z, hor + a * (foot - hor), x - (.2f + 2 * b) * z, x + (.2f + 2 * b) * z, hor + b * (foot - hor), 0xe8ecff, 210); }
    for (int i = -1; i < 2; i += 2) arc_strip(c, x + F(i) * 6 * z - .6f * z, x + F(i) * 6 * z + .6f * z, hor, x + F(i) * 82 * z - 2.6f * z, x + F(i) * 82 * z + 2.6f * z, foot, 0xff7a2c, 255);
    ka_look(c, 3, 3, x + (15 - 2 * sway) * z, y + 13 * z, 8 * z, 0, 0, 0); ka_look(c, 1, 1, x - (24 - 3 * sway) * z, y + 27 * z, 15 * z, 0, 0, 0);
    ka_look(c, 0, 0, x + (14 + 7 * sway) * z, y + 50 * z, 29 * z, sway * .5f, 0, 0);
}
