/* invaders_duel_draw.c -- ExtendRR: RR Arcade, Invaders, VERSUS: its pictures.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A figure has the colour of the deck it fires for; its shape says nothing. What comes at a deck has the other deck's colour.
 */
#include "invaders_duel.h"
#include "arc_gfx.h"

static const arc_rgb SIDE[2] = { ARC_DECK1, ARC_DECK2 };
static const float HULL[20] = { 0, -9, 2.2f, -3, 9, 3, 9, 6, 3, 4.4f, 0, 6.5f, -3, 4.4f, -9, 6, -9, 3, -2.2f, -3 };      /* as in the other two games, lying on its side */

static void paint_ship(struct arc_canvas *c, int p)
{
    float q[20], to = p ? 1 : -1; for (int i = 0; i < 20; i += 2) { q[i] = 14 + to * HULL[i + 1]; q[i + 1] = 14 + HULL[i]; }
    arc_glow(c, 14, 14, 13, 14, SIDE[p], 70); arc_poly(c, q, 10, arc_mix(SIDE[p], ARC_NIGHT, 0.72f), 255);
    for (int i = 0; i < 20; i += 2) { int n = (i + 2) % 20; arc_line(c, q[i], q[i + 1], q[n], q[n + 1], 1.2f, SIDE[p], 255); }
}
static void paint_shot(struct arc_canvas *c, int arg)          /* a ship's is long, a figure's short */
{
    int p = arg & 1; float w = arg & 2 ? 5 : 9;
    arc_glow(c, 9, 5, 9, 5, SIDE[p], 110); arc_round(c, 9 - w / 2, 4.2f, w, 1.6f, 0.8f, arc_mix(SIDE[p], 0xffffff, 0.45f), 255);
}
static void shield(struct arc_canvas *c, int p, float x, float y, int alpha)
{
    float to = p ? -1 : 1; arc_rgb col = arc_mix(SIDE[p], 0xffffff, 0.5f);
    for (int i = -4; i < 4; i++) { float a = 0.05f * (float)i, b = a + 0.05f; arc_line(c, x + to * 18 * arc_cos(a), y + 18 * arc_sin(a), x + to * 18 * arc_cos(b), y + 18 * arc_sin(b), 2, col, alpha); }
}
static void side(const struct iv_duel *s, struct arc_canvas *c, int p)
{
    const struct iv_d_side *q = &s->side[p]; float x = p ? 388 : 12, at = IV_D_SHIP(p); int al = p ? ARC_RIGHT : ARC_LEFT;
    arc_word(c, x, 16, 11, al, p ? "DECK 2" : "DECK 1", SIDE[p], 255, 0);
    for (int i = 0; i < 3; i++) arc_round(c, p ? x - 9 - 12 * (float)i : x + 12 * (float)i, 27, 9, 3.5f, 1, i < q->lives ? SIDE[p] : 0x262c3e, 255);
    /* the shield, as it fills up again: under the ship's hits, full = there */
    float full = arc_clamp(1 - (float)q->ready_ms / IV_D_READY_MS, 0, 1) * 33;
    arc_rect(c, p ? x - 33 : x, 34, 33, 1.5f, 0x262c3e, 255); arc_rect(c, p ? x - full : x, 34, full, 1.5f, full >= 33 ? ARC_INK : ARC_SOFT, 255);
    if (q->lives <= 0 || (s->state == IV_D_HIT && s->struck == p) || (q->safe_ms > 0 && (q->safe_ms / 130 & 1))) return;
    arc_put(c, arc_sprite(c, 0x50000000u + (uint32_t)p, 28, 28, paint_ship, p), at, q->y, 255, 0);
    if (q->shield_ms > 0) shield(c, p, at, q->y, q->shield_ms < 150 ? 120 : 255);
}
void iv_d_draw(const struct iv_duel *s, struct arc_canvas *c)
{
    char t[24];
    arc_ground(c, ARC_NIGHT, ARC_DUSK); iv_stars(c, s->ms);
    for (float y = 38; y < 236; y += 9) arc_rect(c, 199.5f, y, 1, 4.5f, 0x3c4660, 255);
    for (int r = 0; r < IV_D_ROWS; r++) for (int k = 0; k < IV_D_COLS; k++) iv_figure(c, iv_d_fig_x(k), iv_d_fig_y(s, r), r % IV_KINDS, (s->pose + r + k) & 1, SIDE[s->of[r][k] & 1], 255);
    for (int i = 0; i < IV_SHOTS; i++) if (s->shot[i].on) { int a = s->shot[i].who | s->shot[i].theirs << 1; arc_put(c, arc_sprite(c, 0x52000000u + (uint32_t)a, 18, 10, paint_shot, a), s->shot[i].x, s->shot[i].y, 255, 0); }
    for (int p = 0; p < 2; p++) side(s, c, p);
    for (int i = 0; i < IV_BANGS; i++) if (s->bang[i].ms > 0) iv_burst(c, &s->bang[i], SIDE[s->bang[i].who & 1]);
    if (s->state == IV_D_OVER) return;
    if (s->drop_ms > 0) arc_word(c, 200, 16, 11, ARC_MID, "FASTER", ARC_GOLD, (int)(255 * arc_clamp((float)s->drop_ms / 250, 0, 1)), 0);
    else if (s->left <= 4) { arc_num(arc_cat(t, "DROP IN "), s->left); arc_word(c, 200, 16, 9, ARC_MID, t, ARC_GOLD, 255, 0); }
}

/* ---- the results: who, how, and the swarm in the winner's colour ---- */
void iv_d_summary(const struct iv_duel *s, struct arc_canvas *c, const struct arc_final *f)
{
    int w = f->r.winner, beat = (int)(f->ms / 500 & 1); char n[24]; float up = arc_ease((float)f->ms / 900);
    static const char *const WHAT[] = { "TURNED", "SHOTS", "SHIELDED" };
    arc_ground(c, ARC_NIGHT, ARC_DUSK); iv_stars(c, f->ms);
    arc_word(c, 28, 40, 18, ARC_LEFT, w < 0 ? "A DRAW" : w ? "DECK 2 WINS" : "DECK 1 WINS", w < 0 ? ARC_INK : SIDE[w], 255, 0.12f);
    for (int k = 0; k < 3; k++) arc_text(c, 130 + 64 * (float)k, 78, ARC_T11, ARC_LEFT, WHAT[k], ARC_SOFT, 255);
    for (int p = 0; p < 2; p++) {
        const struct iv_d_side *q = &s->side[p]; const int v[3] = { q->turned, q->shots, q->saved }; float y = 102 + 36 * (float)p;
        arc_word(c, 28, y, 11, ARC_LEFT, p ? "DECK 2" : "DECK 1", SIDE[p], 255, 0);
        for (int k = 0; k < 3; k++) { arc_num(n, (long)((float)v[k] * up + 0.5f)); arc_word(c, 130 + 64 * (float)k, y, 15, ARC_LEFT, n, ARC_INK, 255, 0); }
        for (int i = 0; i < 3; i++) arc_round(c, 28 + 12 * (float)i, y + 11, 9, 3.5f, 1, i < q->lives ? SIDE[p] : 0x262c3e, 255);
    }
    if (f->r.line) arc_text(c, 28, 194, ARC_T16, ARC_LEFT, f->r.line, ARC_SOFT, 255);
    for (int r = 0; r < 3; r++) iv_figure(c, 352, 90 + 30 * (float)r, r, (beat + r) & 1, w < 0 ? SIDE[r & 1] : SIDE[w], 255);
}
