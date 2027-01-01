/* pong_draw.c -- ExtendRR: RR Arcade, Pong's picture. Black, two bats, a ball, a dashed line, the score.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_small.h"
#include "pong.h"

static const arc_rgb COL[2] = { ARC_DECK1, ARC_DECK2 };

void pong_draw(const void *g, struct arc_canvas *c, const struct arc_music *m)
{
    const struct pong *s = g; char t[24]; (void)m;
    arc_ground(c, ARC_NIGHT, ARC_DUSK);
    for (int k = 0; k < 20; k++) arc_rect(c, 199.5f, 4 + (float)k * 12, 1, 6, 0x464e68, 255);
    for (int p = 0; p < 2; p++) {
        const struct po_side *q = &s->side[p]; float x = p ? 400 - PO_BAT_X : PO_BAT_X, h = po_half(q), pop = arc_clamp((float)q->pop_ms / 300, 0, 1);
        arc_num(t, q->score); arc_word(c, p ? 218 : 182, 32, 32 + 8 * pop, p ? ARC_LEFT : ARC_RIGHT, t, arc_mix(COL[p], 0xffffff, pop), 255, 0);
        arc_neon(c, x, q->y - h + 2, x, q->y + h - 2, PO_BAT_W, 4, q->armed[PO_POWER] || q->armed[PO_CURVE] || q->armed[PO_DOUBLE] ? 0xffffff : COL[p], 255);
        if (s->players == 1 && p) { static const char *const L[] = { "COMPUTER   EASY", "COMPUTER   NORMAL", "COMPUTER   HARD" }; arc_text(c, 382, 228, ARC_T16, ARC_RIGHT, L[s->level], 0x828eb0, 255); }
        else arc_text(c, p ? 382 : 18, 228, ARC_T16, p ? ARC_RIGHT : ARC_LEFT, p ? "DECK 2" : "DECK 1", 0x828eb0, 255);
        for (int i = 0; s->extras && i < 3; i++) arc_disc(c, p ? 376 - (float)i * 8 : 24 + (float)i * 8, 214, 2, COL[p], i < q->charge ? 255 : 60);
    }
    for (int i = 0; i < 2; i++) {
        if (!s->ball[i].on) continue;
        arc_glow(c, s->ball[i].x, s->ball[i].y, 11, 11, 0xffffff, 90); arc_disc(c, s->ball[i].x, s->ball[i].y, PO_BALL, ARC_INK, 255);
    }
}

void pong_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    float t = beat / 4, go = arc_sin(t), up = arc_sin(t * 1.5f), bx = x + 62 * z * (go < 0 ? -1 : 1) * (1 - (1 - (go < 0 ? -go : go)) * (1 - (go < 0 ? -go : go))), by = y + 26 * z * up;
    arc_card(c, x - 88 * z, y - 56 * z, 176 * z, 112 * z, 0, 0x0c1830, 0x04060e, 255);
    for (int k = 0; k < 9; k++) arc_rect(c, x - z, y + ((float)k * 12.5f - 53) * z, 2 * z, 7 * z, 0x5a668c, 255);
    arc_word(c, x - 14 * z, y - 36 * z, 20 * z, ARC_RIGHT, "7", COL[0], 255, 0); arc_word(c, x + 14 * z, y - 36 * z, 20 * z, ARC_LEFT, "5", COL[1], 255, 0);
    arc_neon(c, x - 72 * z, y + (26 * up - 15) * z, x - 72 * z, y + (26 * up + 15) * z, 5 * z, 4 * z, COL[0], 255);
    arc_neon(c, x + 72 * z, y + (24 * up - 15) * z, x + 72 * z, y + (24 * up + 15) * z, 5 * z, 4 * z, COL[1], 255);
    arc_glow(c, bx, by, 17 * z, 17 * z, 0xffffff, 120); arc_disc(c, bx, by, 5.5f * z, ARC_INK, 255);
}
