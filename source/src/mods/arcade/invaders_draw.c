/* invaders_draw.c -- ExtendRR: RR Arcade, Invaders: the picture and the results.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Small sharp figures of one colour, two poses that change with each step: headphones that nod, a speaker that pumps, a
 * record that turns; the bonus is a cassette. All drawn for this game. Black ground, a few stars, nothing else.
 */
#include "arc_small.h"
#include "invaders.h"

/* a row of a figure is a word, its left end the lowest bit */
static const uint16_t FIG[IV_KINDS][2][9] = {
    { { 0x1f0, 0x7fc, 0xe0e, 0xc06, 0x1e0f, 0x1e0f, 0x1e0f, 0xc06, 0x0 }, { 0x0, 0x1f0, 0x7fc, 0xe0e, 0x1e0f, 0x1e0f, 0x1e0f, 0xe0e, 0x0 } },          /* headphones */
    { { 0x7fc, 0x7bc, 0x7fc, 0x71c, 0x60c, 0x64c, 0x60c, 0x71c, 0x7fc }, { 0x7fc, 0x17bd, 0x7fc, 0x171d, 0x164d, 0x16ed, 0x164d, 0x171d, 0x7fc } },   /* a speaker */
    { { 0x1f0, 0x5fc, 0xefe, 0xf1e, 0xf5e, 0xf1e, 0xfee, 0x7f4, 0x1f0 }, { 0x1f0, 0x7f4, 0xfee, 0xf1e, 0xf5e, 0xf1e, 0xefe, 0x5fc, 0x1f0 } },   /* a record */
};
static const uint32_t TAPE[7] = { 0x1ffff, 0x10001, 0x13839, 0x12fe9, 0x13839, 0x10fe1, 0x1ffff };
static const arc_rgb KIND[IV_KINDS + 2] = { 0x46f096, 0xffaa32, ARC_DECK2, 0, ARC_GOLD }, SHIP[2] = { ARC_DECK1, ARC_DECK2 };
#define RIM 5.0f                          /* room for the light around a figure */
#define THEIRS 0xff7864u

static void blocks(struct arc_canvas *c, float x, float y, uint32_t row, arc_rgb col)
{
    for (int i = 0; row >> i; i++) if (row >> i & 1) { int n = 1; while (row >> (i + n) & 1) n++; arc_rect(c, x + (float)i * IV_PX, y, (float)n * IV_PX, IV_PX, col, 255); i += n; }
}
static void paint_figure(struct arc_canvas *c, int arg)        /* arg: colour << 4, kind << 1, pose */
{
    const uint16_t *f = FIG[arg >> 1 & 3][arg & 1]; arc_rgb col = (arc_rgb)arg >> 4;
    arc_glow(c, RIM + IV_HALF_W, RIM + IV_HALF_H, IV_HALF_W + RIM, IV_HALF_H + RIM, col, 60);
    for (int j = 0; j < 9; j++) blocks(c, RIM, RIM + (float)j * IV_PX, f[j], arc_mix(col, 0xffffff, 0.38f - 0.38f * (float)j / 8));
}
static void paint_tape(struct arc_canvas *c, int arg)
{
    (void)arg; arc_glow(c, 18, 10.5f, 18, 10.5f, ARC_GOLD, 70);
    for (int j = 0; j < 7; j++) blocks(c, 5.25f, 5.25f + (float)j * IV_PX, TAPE[j], arc_mix(ARC_GOLD, 0xffffff, 0.38f - 0.06f * (float)j));
}
static const float HULL[20] = { 0, -9, 2.2f, -3, 9, 3, 9, 6, 3, 4.4f, 0, 6.5f, -3, 4.4f, -9, 6, -9, 3, -2.2f, -3 };
static void paint_ship(struct arc_canvas *c, int p)
{
    float q[20]; for (int i = 0; i < 20; i += 2) { q[i] = 14 + HULL[i]; q[i + 1] = 14 + HULL[i + 1]; }
    arc_glow(c, 14, 15, 14, 13, SHIP[p], 70); arc_poly(c, q, 10, arc_mix(SHIP[p], ARC_NIGHT, 0.72f), 255);
    for (int i = 0; i < 20; i += 2) { int n = (i + 2) % 20; arc_line(c, q[i], q[i + 1], q[n], q[n + 1], 1.2f, SHIP[p], 255); }
}
static void paint_shot(struct arc_canvas *c, int col) { arc_glow(c, 5, 9, 5, 9, (arc_rgb)col, 110); arc_round(c, 4.2f, 5, 1.6f, 8, 0.8f, arc_mix((arc_rgb)col, 0xffffff, 0.45f), 255); }

void iv_figure(struct arc_canvas *c, float x, float y, int kind, int pose, arc_rgb col, int alpha)
{
    int arg = (int)(col << 4 | (uint32_t)kind << 1 | (uint32_t)pose);
    arc_put(c, arc_sprite(c, 0x10000000u ^ (uint32_t)arg, 2 * (IV_HALF_W + RIM), 2 * (IV_HALF_H + RIM), paint_figure, arg), x, y, alpha, 0);
}
void iv_burst(struct arc_canvas *c, const struct iv_bang *b, arc_rgb col)
{
    int whole = b->kind == IV_KINDS ? 900 : b->points ? 900 : 380; float f = 1 - (float)b->ms / (float)whole, far = (b->kind == IV_KINDS ? 26 : 13) * arc_sqrt(f); uint32_t r = arc_hash((uint32_t)(int32_t)(b->x * 8) ^ (uint32_t)(int32_t)b->y << 12);
    if (b->ms <= 0 || !(f >= 0)) return;
    if (f < 0.3f) arc_glow(c, b->x, b->y, far + 9, far + 8, col, (int)(150 * (1 - f / 0.3f)));
    for (int i = 0; i < (b->kind == IV_KINDS ? 22 : 14); i++) {
        float t = (float)(arc_rand(&r) >> 8) / 16777216, d = far * (0.35f + 0.65f * (float)(arc_rand(&r) >> 8) / 16777216), z = IV_PX * (f < 0.6f ? 1 : 0.67f);
        arc_rect(c, b->x + d * arc_cos(t) - z / 2, b->y + d * 0.8f * arc_sin(t) + 4 * f * f - z / 2, z, z, i % 4 ? col : arc_mix(col, 0xffffff, 0.6f), (int)(255 * arc_clamp(2 - 2 * f, 0, 1)));
    }
}
void iv_stars(struct arc_canvas *c, uint32_t ms)
{
    uint32_t r = 8;
    for (int i = 0; i < 44; i++) { float x = (float)(arc_rand(&r) >> 12) * 400 / 1048576, y = (float)(arc_rand(&r) >> 12) * 240 / 1048576 + (float)(ms % 480000) * (i % 3 ? 0.0010f : 0.0022f); y -= 240 * (float)(int)(y / 240); arc_rect(c, x, y, 1, 1, 0x96aadc, 40 + (int)(arc_rand(&r) >> 25)); }
}
static void lives(struct arc_canvas *c, float x, int right, int n, arc_rgb col) { for (int i = 0; i < 4; i++) if (i < 3 || i < n) arc_round(c, right ? x - 9 - 12 * (float)i : x + 12 * (float)i, 27, 9, 3.5f, 1, i < n ? col : 0x262c3e, 255); }

void iv_draw(const void *g, struct arc_canvas *c, const struct arc_music *m)
{
    const struct invaders *s = g; char t[32]; (void)m;
    arc_ground(c, ARC_NIGHT, ARC_DUSK); iv_stars(c, s->ms);
    for (int w = 0; w < IV_WALLS; w++) for (int j = 0; j < 5; j++) for (int i = 0; i < 12; i++) if (s->wall[w][j] >> i & 1) arc_rect(c, iv_wall_x(w) + (float)(i * IV_BLOCK), IV_WALL_Y + (float)(j * IV_BLOCK), 2.5f, 2.5f, 0x566288, 255);
    for (int r = 0; r < s->rows; r++) for (int k = 0; k < IV_COLS; k++) if (s->cell[r][k]) iv_figure(c, iv_fig_x(s, k), iv_fig_y(s, r), s->kind[r], (s->pose + r + k) & 1, KIND[s->kind[r]], 255);
    if (s->saucer_v != 0) arc_put(c, arc_sprite(c, 0x20000000u, 36, 21, paint_tape, 0), s->saucer_x, IV_SAUCER_Y, 255, 0);
    for (int i = 0; i < IV_SHOTS; i++) if (s->shot[i].on) { arc_rgb col = s->shot[i].who < 2 ? SHIP[s->shot[i].who] : THEIRS; arc_put(c, arc_sprite(c, 0x30000000u ^ col, 10, 18, paint_shot, (int)col), s->shot[i].x, s->shot[i].y, 255, 0); }
    for (int p = 0; p < s->players; p++) {
        const struct iv_ship *q = &s->ship[p]; float x = p ? 388 : 12; int al = p ? ARC_RIGHT : ARC_LEFT;
        if (q->lives > 0 && !q->down_ms && s->state != IV_LOST && (q->safe_ms / 130 & 1) == 0) arc_put(c, arc_sprite(c, 0x40000000u + (uint32_t)p, 28, 28, paint_ship, p), q->x, IV_SHIP_Y, 255, 0);
        arc_num(t, q->score); arc_word(c, x, 16, 12, al, t, SHIP[p], 255, 0); lives(c, x, p, q->lives, SHIP[p]);
    }
    for (int i = 0; i < IV_BANGS; i++) if (s->bang[i].ms > 0) {
        const struct iv_bang *b = &s->bang[i]; iv_burst(c, b, b->kind == IV_KINDS ? SHIP[b->who & 1] : KIND[b->kind]);
        if (b->points && b->ms < 800) { arc_num(t, b->points); arc_word(c, b->x, b->y, 7, ARC_MID, t, ARC_GOLD, 255, 0); }
    }
    arc_num(arc_cat(t, "WAVE "), s->wave);
    if (s->state != IV_BETWEEN) arc_word(c, s->players == 2 ? 200 : 388, 16, 12, s->players == 2 ? ARC_MID : ARC_RIGHT, t, ARC_SOFT, 255, 0);
    else { int a = (int)(255 * arc_clamp((float)(2200 - s->state_ms) / 200, 0, 1) * arc_clamp((float)s->state_ms / 200, 0, 1)); arc_word(c, 200, 96, 22, ARC_MID, t, ARC_INK, a, 0); arc_text(c, 200, 122, ARC_T16, ARC_MID, iv_line(s), ARC_SOFT, a); }
}

/* ---- the results: how far, how many points, how well aimed ---- */
static void figure(struct arc_canvas *c, float x, const char *t, const char *what, arc_rgb col) { arc_word(c, x, 162, 13, ARC_LEFT, t, col, 255, 0); arc_text(c, x, 178, ARC_T11, ARC_LEFT, what, ARC_SOFT, 255); }
static void best(struct arc_canvas *c, const struct arc_final *f, int p, float x, float y, int score, float up)
{
    char n[40];
    if (!f->known[p]) return;
    if (score > f->best[p] && up >= 1) { arc_round(c, x, y - 8, 84, 16, 2.5f, ARC_GOLD, 255); arc_word(c, x + 42, y, 8.5f, ARC_MID, "NEW BEST", 0x120e04, 255, 0); arc_num(arc_cat(n, "+"), score - f->best[p]); arc_text(c, x + 92, y, ARC_T16, ARC_LEFT, n, ARC_GOLD, 255); }
    else { arc_num(arc_cat(n, "best "), score > f->best[p] ? score : f->best[p]); arc_text(c, x, y, ARC_T16, ARC_LEFT, n, ARC_SOFT, 255); }
}
void iv_summary(const void *g, struct arc_canvas *c, const struct arc_final *f)
{
    const struct invaders *s = g; const struct iv_ship *a = &s->ship[0], *b = &s->ship[1]; float up = arc_ease((float)f->ms / 900); char n[40]; int beat = (int)(f->ms / 500 & 1), landed = a->lives > 0 || b->lives > 0;
    arc_ground(c, ARC_NIGHT, ARC_DUSK); iv_stars(c, f->ms);
    arc_word(c, 28, 34, 15, ARC_LEFT, landed ? "THEY LANDED" : s->players == 2 ? "NO SHIPS LEFT" : "NO SHIP LEFT", s->players == 2 ? ARC_INK : ARC_DECK1, 255, 0.12f);
    if (s->players == 1) {
        arc_num(n, (long)((float)a->score * up + 0.5f)); arc_word(c, 28, 80, 33, ARC_LEFT, n, ARC_INK, 255, 0); best(c, f, 0, 28, 120, a->score, up);
    } else for (int p = 0; p < 2; p++) {
        const struct iv_ship *q = p ? b : a; float x = p ? 150 : 28;
        arc_word(c, x, 64, 10, ARC_LEFT, p ? "DECK 2" : "DECK 1", SHIP[p], 255, 0); arc_num(n, (long)((float)q->score * up + 0.5f)); arc_word(c, x, 90, 20, ARC_LEFT, n, ARC_INK, 255, 0);
        if (p == 0) { arc_num(arc_cat(n, "together "), (long)a->score + b->score); arc_text(c, 28, 120, ARC_T16, ARC_LEFT, n, ARC_GOLD, 255); }
    }
    int shots = a->shots + b->shots, hits = a->hits + b->hits;
    arc_num(n, s->wave); figure(c, 28, n, "WAVE", ARC_GOLD); arc_num(n, hits); figure(c, 88, n, "HITS", ARC_MINT);
    arc_cat(arc_num(n, shots ? hits * 100 / shots : 0), "%"); figure(c, 148, n, "OF YOUR SHOTS", ARC_DECK1);
    if (f->r.line) arc_text(c, 28, 200, ARC_T16, ARC_LEFT, f->r.line, ARC_SOFT, 255);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) iv_figure(c, 296 + 34 * (float)k, 76 + 30 * (float)r, 2 - r, (beat + r + k) & 1, KIND[2 - r], 255);      /* they are still there */
}

void iv_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    static const uint8_t KINDS[3] = { 2, 1, 0 }; uint32_t r = 5; int pose = (int)beat & 1; float side = ((int)beat & 7) < 4 ? (float)((int)beat & 3) : 4 - (float)((int)beat & 3), px = 2.3f * z, q[20];
    arc_card(c, x - 88 * z, y - 56 * z, 176 * z, 112 * z, 0, 0x1c0f2c, 0x05060c, 255);
    for (int i = 0; i < 26; i++) { float a = (float)(arc_rand(&r) >> 24) / 256, b = (float)(arc_rand(&r) >> 24) / 256; arc_rect(c, x + (a - 0.5f) * 172 * z, y + (b - 0.5f) * 108 * z, z, z, 0x9aa6d0, 90 + i * 5); }
    for (int row = 0; row < 3; row++) for (int col = 0; col < 4; col++) {
        const uint16_t *f = FIG[KINDS[row]][pose]; float fx = x + ((float)col * 39 - 78 + side * 1.6f) * z, fy = y + ((float)row * 25 - 48) * z;
        for (int l = 0; l < 9; l++) for (int i = 0; f[l] >> i; i++) if (f[l] >> i & 1) { int n = 1; while (f[l] >> (i + n) & 1) n++; arc_rect(c, fx + (float)i * px, fy + (float)l * px, (float)n * px, px, KIND[KINDS[row]], 255); i += n; }
    }
    float sx = x + 18 * arc_sin(beat / 8) * z; for (int i = 0; i < 20; i += 2) { q[i] = sx + HULL[i] * 1.1f * z; q[i + 1] = y + (44 + HULL[i + 1] * 1.1f) * z; }
    float shot = beat - (float)(int)beat; arc_neon(c, sx, y + (30 - 46 * shot) * z, sx, y + (22 - 46 * shot) * z, 2 * z, 3 * z, SHIP[0], 255);
    arc_glow(c, sx, y + 44 * z, 22 * z, 17 * z, SHIP[0], 90); arc_poly(c, q, 10, arc_mix(SHIP[0], ARC_NIGHT, 0.35f), 255);
}
