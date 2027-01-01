/* taptap_draw.c -- ExtendRR: RR Arcade, TAPRR: the track, the notes, the hits. What lies around it: taptap_world.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All that matters for playing is sharp and drawn last: ground, world, track, notes, targets, hits, numbers.
 * v is a place along a lane: 0 at the far end, 1 at the targets.
 */
#include "taptap.h"
#include "taptap_draw.h"

#define TOP 46.0f
#define AIM 190.0f
#define NEAR_ 1.17f                       /* the track goes on a little below the targets */
#define TAPER 0.70f                       /* how much narrower the far end is: 0 = straight lanes */
#define LANE tap_lane

struct view { float cx, lw; arc_rgb ac; };
static float depth(float v) { return v > 0 ? v * arc_sqrt(v) : 0; }
static float shrink(float v) { return 1 - TAPER * (1 - depth(v)); }
static float lane_x(const struct view *w, float u, float v) { return w->cx + (u - 1.5f) * w->lw * shrink(v); }
static float edge_x(const struct view *w, float side, float v, float out) { return w->cx + side * (2 * w->lw + out) * shrink(v); }
static float at_y(float v) { return TOP + (AIM - TOP) * depth(v); }
static void quad(struct arc_canvas *c, float x0, float x1, float y0, float x2, float x3, float y1, arc_rgb col, int a) { arc_strip(c, x0, x1, y0, x2, x3, y1, col, a); }
static void across(struct arc_canvas *c, const struct view *w, float v0, float v1, arc_rgb col, int a) { quad(c, edge_x(w, -1, v0, 0), edge_x(w, 1, v0, 0), at_y(v0), edge_x(w, -1, v1, 0), edge_x(w, 1, v1, 0), at_y(v1), col, a); }

static void disc(struct arc_canvas *c, float x, float y, float r, arc_rgb col, int white)      /* a raised one: side, coloured edge, dark middle; white: a bright one, 2: with a bright heart, the head of a long note */
{
    float ry = r * 0.74f, h = r * 0.26f;
    arc_rim(c, x, y, r, ry, h, arc_mix(col, 0, 0.55f), 255);
    arc_oval(c, x, y, r, ry, col, 255);
    arc_oval(c, x, y, r * 0.80f, ry * 0.78f, white == 1 ? ARC_INK : arc_mix(col, 0x04050a, 0.80f), 255);
    if (white == 2) arc_oval(c, x, y, r * 0.50f, ry * 0.48f, ARC_INK, 255);
    arc_oval(c, x, y, r * 0.24f, ry * 0.24f, white ? col : arc_mix(col, ARC_INK, 0.35f), 255);
    if (r < 7.5f || white) return;                             /* far away nobody sees it */
    float px = 0, py = 0; arc_rgb shine = arc_mix(col, ARC_INK, 0.7f);      /* the light comes from the far end: a thin bright line on that side of the edge */
    for (int i = 0; i <= 6; i++) { float t = ((float)i - 3) / 17, qx = x + r * 0.91f * arc_sin(t), qy = y - ry * 0.90f * arc_cos(t); if (i) arc_beam(c, px, py, qx, qy, r * 0.085f, shine, 255 - 36 * (i < 4 ? 4 - i : i - 3)); px = qx; py = qy; }
}
static void track(struct arc_canvas *c, const struct view *w, const struct tap_side *s, const struct arc_music *m, int32_t now, float ahead)
{
    float beat_v = m->bpm_x100 ? 6000000.0f / (float)m->bpm_x100 / ahead : 0.3f;
    quad(c, edge_x(w, -1, 0, 15), edge_x(w, 1, 0, 15), TOP, edge_x(w, -1, NEAR_, 15), edge_x(w, 1, NEAR_, 15), at_y(NEAR_), 0x141722, 255);
    across(c, w, 0, NEAR_, 0x08090f, 255);
    /* the bars of the song come down with the notes */
    uint32_t i = 0, hi = m->note_count;
    while (i < hi) { uint32_t mid = (i + hi) / 2; if ((int32_t)m->notes[mid].smp < now - 44100) i = mid + 1; else hi = mid; }
    for (int n = 0; m->notes && i < m->note_count && n < 16; i++) {
        const struct arc_note *q = &m->notes[i]; float v = 1 - (float)((int32_t)q->smp - now) / 44.1f / ahead;
        if (!q->in_bar) continue;
        if (v < -0.5f * beat_v) break;
        n++;
        across(c, w, arc_clamp(v, 0, NEAR_), arc_clamp(v + beat_v / 2, 0, NEAR_), 0x10121c, 255);
        if (v < 0.02f || v > NEAR_) continue;
        int one = q->in_bar == 1; float k = shrink(v), y = at_y(v);
        arc_line(c, edge_x(w, -1, v, 0), y, edge_x(w, 1, v, 0), y, one ? 1.3f * k : 0.6f, one ? w->ac : 0x5c6688, one ? 200 : 255);
        for (int e = -1; one && e < 2; e += 2) { float t[6] = { edge_x(w, (float)e, v, 2), y, edge_x(w, (float)e, v, 11), y - 3 * k, edge_x(w, (float)e, v, 11), y + 3 * k }; arc_poly(c, t, 3, w->ac, 255); }
    }
    for (int u = 0; u < 3; u++) {
        float a = lane_x(w, (float)u + 0.5f, 0), b = lane_x(w, (float)u + 0.5f, NEAR_), f = (float)((m->beat + (uint32_t)u) % 2 * 256u + m->beat_q8) / 512.0f * 1.1f, g = f + 0.07f;
        arc_beam(c, a, TOP, b, at_y(NEAR_), 0.7f, 0x424a68, 255);
        arc_beam(c, lane_x(w, (float)u + 0.5f, f), at_y(f), lane_x(w, (float)u + 0.5f, g), at_y(g), 1.2f, ARC_INK, 200);      /* a light that runs along with the beat */
    }
    /* the streak climbs both rails */
    float x = arc_clamp((float)s->streak / 256.0f, 0, 1), fill = arc_sqrt(x) * arc_sqrt(arc_sqrt(x)) * 18;
    for (int e = -1; e < 2; e += 2) {
        for (int q = 0; q < 18; q++) {
            float a = 1.14f - (float)q * 0.0611f, b = a - 0.044f, si = (float)e; int on = (float)q < fill;
            quad(c, edge_x(w, si, b, 4), edge_x(w, si, b, 12), at_y(b), edge_x(w, si, a, 4), edge_x(w, si, a, 12), at_y(a), on ? w->ac : 0x222738, 255);
        }
        int lit = (int)(arc_clamp(s->heat, 0, 1) * 255);
        if (lit) arc_neon(c, edge_x(w, (float)e, 0, 1), TOP, edge_x(w, (float)e, NEAR_, 1), at_y(NEAR_), 0.9f, 3.5f, arc_mix(w->ac, ARC_INK, 0.4f), lit);
    }
}
static void lane_bar(struct arc_canvas *c, const struct view *w, int u, float v0, float v1, float half, arc_rgb col, int a)
{
    quad(c, lane_x(w, (float)u - half, v0), lane_x(w, (float)u + half, v0), at_y(v0), lane_x(w, (float)u - half, v1), lane_x(w, (float)u + half, v1), at_y(v1), col, a);
}
static void lane_blade(struct arc_canvas *c, const struct view *w, int u, arc_rgb col, int a)      /* light from the far end down to the target */
{
    quad(c, lane_x(w, (float)u - 0.12f, 0.12f), lane_x(w, (float)u + 0.12f, 0.12f), at_y(0.12f), lane_x(w, (float)u - 0.42f, 1), lane_x(w, (float)u + 0.42f, 1), AIM, col, a);
}
static void target(struct arc_canvas *c, float x, float y, float r, int u, int down)
{
    arc_oval(c, x, y, r, r * 0.74f, down ? arc_mix(LANE[u], 0x04050a, 0.65f) : 0x030408, 255);
    arc_hoop(c, x, y, r, r * 0.74f, 1.7f, LANE[u], 255); arc_hoop(c, x, y, r * 0.6f, r * 0.44f, 0.8f, arc_mix(LANE[u], 0x08090f, 0.6f), 255);
}
static void paint_target(struct arc_canvas *c, int arg) { float r = (float)(arg >> 3) / 256; target(c, r + 2, r * 0.74f + 2, r, arg & 3, arg >> 2 & 1); }      /* arg: size in 1/256, held, lane */
/* A long note: a band from its head to its end, with an edge, and across its end a white bar: let go there. Held it is bright and gets shorter; let go too
 * soon, what is left of it goes by grey. v: where its head is */
enum { LONG_COMES, LONG_HELD, LONG_GREY };
static void long_note(struct arc_canvas *c, const struct view *w, const struct tap_note *q, float v, float ahead, int how)
{
    float tail = v - (float)q->hold_ms / ahead, a = arc_clamp(tail, 0, 1), b = how != LONG_COMES ? 1 : arc_clamp(v, 0, NEAR_), k = shrink(a), y = at_y(a);
    arc_rgb own = how == LONG_GREY ? 0x4a5068 : LANE[q->lane], edge = how == LONG_HELD ? ARC_INK : own;
    if (b <= a) return;
    lane_bar(c, w, q->lane, a, b, 0.25f, arc_mix(own, how == LONG_HELD ? ARC_INK : 0x04050a, how == LONG_HELD ? 0.30f : 0.50f), 255);
    for (int e = -1; e < 2; e += 2) arc_beam(c, lane_x(w, (float)q->lane + 0.25f * (float)e, a), y, lane_x(w, (float)q->lane + 0.25f * (float)e, b), at_y(b), 1.3f, edge, 255);
    if (tail <= 0) return;                                     /* its end is not in sight yet */
    float x = lane_x(w, q->lane, a), half = w->lw * 0.36f * k, high = 2.6f * k + 0.5f;
    arc_round(c, x - half - 1, y - high - 1, 2 * half + 2, 2 * high + 2, high, 0x04050a, 255);
    arc_round(c, x - half, y - high, 2 * half, 2 * high, high, how == LONG_GREY ? 0x8a90a8 : ARC_INK, 255);
}
static const float CLOSE[ARC_LEVELS] = { 420, 420, 280 };      /* ms: a ring closes round the target and meets it when the note is due: when to press is to be seen without guessing. HARD has more of them */
static void notes(struct arc_canvas *c, const struct view *w, const struct taptap *t, const struct tap_side *s, int32_t now, float ahead)
{
    uint32_t from = s->next, to = from; int32_t due[4] = { 0 }; const float close = CLOSE[t->level];
    while (to < t->last && (float)((int32_t)t->note[to].smp - now) / 44.1f < ahead) to++;
    for (uint32_t i = from; i < to; i++) {                     /* long ones lie on the track, under all others */
        const struct tap_note *q = &t->note[i]; int32_t in = (int32_t)q->smp - now;
        if (s->did[i]) continue;
        if (in > 0 && (float)in < close * 44.1f && !due[q->lane]) due[q->lane] = in;
        if (q->hold_ms) long_note(c, w, q, 1 - (float)in / 44.1f / ahead, ahead, LONG_COMES);
    }
    for (int k = 0; k < 2; k++) {                              /* the one that is held, and what is left of the one that was let go */
        int i = k ? s->hold : s->gone;
        if (i >= 0) long_note(c, w, &t->note[i], 1 - (float)((int32_t)t->note[i].smp - now) / 44.1f / ahead, ahead, k ? LONG_HELD : LONG_GREY);
    }
    for (int u = 0; u < 4; u++) {                              /* the targets */
        float x = lane_x(w, (float)u, 1), r = w->lw * 0.405f; int down = s->held & ARC_PAD1 << u;
        int arg = (int)(r * 256) << 3 | (down != 0) << 2 | u; const struct arc_sprite *q = arc_sprite(c, 0x7a000000u | (uint32_t)arg, 2 * r + 4, 2 * r * 0.74f + 4, paint_target, arg);
        if (q) arc_put(c, q, x, AIM, 255, 0); else target(c, x, AIM, r, u, down != 0);
        if (due[u]) { float f = (float)due[u] / 44.1f / close, z = r * (1 + 0.5f * f); arc_hoop(c, x, AIM, z, z * 0.74f, 1.4f, arc_mix(LANE[u], ARC_INK, 0.5f), (int)(230 * (1 - f)) + 25); }
        if (s->hold >= 0 && t->note[s->hold].lane == u) {      /* it counts: a light that beats with what is paid, on a white disc */
            float in = (float)(now - (int32_t)t->note[s->hold].smp) / 44.1f / 250, f = arc_clamp(in - (float)(int)in, 0, 1);
            arc_glow(c, x, AIM, r * 2.2f, r * 1.6f, LANE[u], (int)(200 - 110 * f)); disc(c, x, AIM - 1, w->lw * 0.36f, LANE[u], 1);
            arc_hoop(c, x, AIM, r * (1.1f + 0.5f * f), r * (1.1f + 0.5f * f) * 0.74f, 1.2f, ARC_INK, (int)(220 * (1 - f)));
        }
    }
    for (uint32_t i = to; i-- > from;) {                       /* the far ones first */
        const struct tap_note *q = &t->note[i]; float v = 1 - (float)((int32_t)q->smp - now) / 44.1f / ahead;
        if (s->did[i] || v < 0 || v > NEAR_ + 0.05f) continue;
        disc(c, lane_x(w, q->lane, v), at_y(v), w->lw * 0.36f * shrink(v), LANE[q->lane], q->hold_ms ? 2 : 0);
    }
}
static void ripple(struct arc_canvas *c, float x, float y, float r, float width, arc_rgb col, int a)      /* a ring that spreads: exact while it is fresh and strong, then thin lines */
{
    if (width > 1.35f) { arc_hoop(c, x, y, r, r * 0.62f, width, col, a); return; }
    float px = x, py = y - r * 0.62f;
    for (int i = 1; i <= 32; i++) { float t = (float)i / 32, qx = x + r * arc_sin(t), qy = y - r * 0.62f * arc_cos(t); arc_beam(c, px, py, qx, qy, width, col, a); px = qx; py = qy; }
}
static void hits(struct arc_canvas *c, const struct view *w, const struct tap_side *s, int two)
{
    for (int u = 0; u < 4; u++) {
        float x = lane_x(w, (float)u, 1), r = w->lw * 0.36f; int ms = s->lane_ms[u];
        if (ms >= 320) continue;
        float f = (float)ms / 320, left = 1 - f; arc_rgb pale = arc_mix(LANE[u], ARC_INK, 0.45f); int perfect = s->lane_how[u] == TAP_HIT_PERFECT; uint32_t r_ = (uint32_t)(s->perfect + s->good) * 4 + (uint32_t)u + 1;
        if (ms < 200) arc_glow(c, x, AIM, r * 2.5f, r * 1.8f, LANE[u], (int)(190 * left * left));
        lane_blade(c, w, u, LANE[u], (int)(70 * left * left));
        arc_beam(c, lane_x(w, (float)u, 0.1f), at_y(0.1f), x, AIM, 1.2f, pale, (int)(220 * left * left));
        if (ms < 130) disc(c, x, AIM - 1, r * 1.05f, LANE[u], 1);
        ripple(c, x, AIM, r * (1.2f + 1.1f * f), 1.6f * left + 0.3f, pale, (int)(255 * left));
        if (perfect && (!two || s->heat < 4)) ripple(c, x, AIM, r * (1.2f + 1.9f * f), 0.8f, pale, (int)(200 * left));
        for (int k = 0; k < (perfect ? 9 : 4); k++) {          /* sparks, up and away */
            float a = (float)(arc_rand(&r_) >> 24) / 128 - 1, h = 0.7f + (float)(arc_rand(&r_) >> 24) / 128, y = AIM - r * (0.5f + 2.6f * f * h);
            arc_beam(c, x + r * a * (0.7f + 0.6f * f), y, x + r * a * (0.8f + 0.7f * f), y - r * (0.2f + 0.5f * left), 1, pale, (int)(255 * left));
        }
    }
}
/* With two players the figures of the score and the word of a hit are painted once and copied from then on. */
static const char *const SAY[] = { "", "PERFECT", "GOOD", "MISS", "", "GOOD, EARLY", "GOOD, LATE", "HELD", "LET GO TOO SOON" };
static const arc_rgb SAY_COL[] = { 0, ARC_GOLD, ARC_MINT, 0x8a90a8, 0, ARC_MINT, ARC_MINT, ARC_GOLD, 0xff7864 };
static void paint_figure(struct arc_canvas *c, int arg) { const char t[2] = { (char)(arg & 127), 0 }; float h = (float)(arg >> 7); arc_word(c, 2, h / 2 + 2, h, ARC_LEFT, t, ARC_INK, 255, 0); }
static void paint_say(struct arc_canvas *c, int arg) { arc_word(c, 2, 7, 10, ARC_LEFT, SAY[arg], SAY_COL[arg], 255, 0.12f); }
static void figures(struct arc_canvas *c, float x, float y, int h, const char *t, int keep)      /* x: their middle */
{
    if (!keep) { arc_word(c, x, y, (float)h, ARC_MID, t, ARC_INK, 255, 0); return; }
    float one = arc_word_w((float)h, "0"), w = one + 4; x -= arc_word_w((float)h, t) / 2;
    for (; *t; t++) {
        const char next[3] = { *t, '0', 0 }, self[2] = { *t, 0 }; int arg = h << 7 | *t; const struct arc_sprite *q = *t == ' ' ? NULL : arc_sprite(c, 0x7b000000u | (uint32_t)arg, w, (float)h + 4, paint_figure, arg);
        if (q) arc_put(c, q, x - 2 + w / 2, y, 255, 0); else arc_word(c, x, y, (float)h, ARC_LEFT, self, ARC_INK, 255, 0);
        x += arc_word_w((float)h, next) - one;
    }
}
static void say_word(struct arc_canvas *c, float x, float y, float h, int what, int alpha, int keep)
{
    const struct arc_sprite *q = NULL; float w = arc_word_w(10, SAY[what]);
    if (keep && h == 10) q = arc_sprite(c, 0x7c000000u | (uint32_t)what, w + 6, 14, paint_say, what);
    if (q) arc_put(c, q, x - w / 2 - 2 + (w + 6) / 2, y, alpha, 0); else arc_word(c, x, y, h, ARC_MID, SAY[what], SAY_COL[what], alpha, 0.12f);
}
static void head(struct arc_canvas *c, const struct view *w, const struct tap_side *s, int two)
{
    char n[32], a[40]; float half = two ? 44 : 52;
    int acc = tap_accuracy(s); char *e = arc_num(a, s->streak); e = arc_cat(e, " STREAK   "); e = arc_num(e, acc / 10); e = arc_cat(e, "."); arc_cat(arc_num(e, acc % 10), "%");
    int size = two ? ARC_T11 : ARC_T16; float wide = arc_text_w(size, a) / 2 + 6;      /* a dark ground as wide as the text: no line of the world runs through it */
    if (wide > half) half = wide;
    quad(c, w->cx - half + 8, w->cx + half - 8, 2, w->cx - half, w->cx + half, 43, ARC_NIGHT, 240);
    arc_num(n, s->score); figures(c, w->cx, 16, two ? 14 : 16, n, two);
    arc_text(c, w->cx, 34, size, ARC_MID, a, ARC_SOFT, 255);
    if (s->time_ms < 2500) {
        e = arc_cat(a, tap_timing > 0 ? "TIMING +" : "TIMING "); e = arc_num(e, tap_timing); arc_cat(e, " ms"); arc_round(c, w->cx - 62, 98, 124, 34, 3, ARC_NIGHT, 240);
        arc_text(c, w->cx, 108, ARC_T16, ARC_MID, a, ARC_GOLD, 255); arc_text(c, w->cx, 122, ARC_T11, ARC_MID, "Notes come too early: turn right", ARC_SOFT, 255);
    }
    if (s->word && s->word_ms < 600) {
        float f = (float)s->word_ms / 600, pop = s->word_ms < 80 ? 1.25f - (float)s->word_ms / 320 : 1;
        say_word(c, w->cx, 225, 10 * pop, s->word, f < 0.6f ? 255 : (int)(255 * (1 - f) / 0.4f), two);
    }
}
static void lead(struct arc_canvas *c, int a, int b)           /* who leads, and by how much */
{
    int d = a - b; arc_rgb col = d >= 0 ? ARC_DECK1 : ARC_DECK2; float f = (float)d / ((float)(a + b) * 0.12f + 600), h; char n[20];
    f = arc_clamp(f, -1, 1); h = -f * 46;
    arc_round(c, 193, 52, 14, 128, 3, ARC_DUSK, 235); arc_round(c, 198.4f, 58, 3.2f, 116, 1.6f, 0x282d40, 255);
    if (d) {
        float y = 116 + h, s = d > 0 ? -1.0f : 1.0f; const float t[6] = { 193, y, 207, y, 200, y + s * 8 };
        arc_rect(c, 198.4f, h < 0 ? y : 116, 3.2f, h < 0 ? -h : h, col, 255); arc_poly(c, t, 3, col, 255);
        *arc_num(arc_cat(n, "+"), d > 0 ? d : -d) = 0; float w = arc_word_w(8.5f, n) + 8;
        arc_round(c, 200 - w / 2, 186, w, 17, 3, ARC_DUSK, 240); arc_word(c, 200, 194.5f, 8.5f, ARC_MID, n, col, 255, 0);
    }
    arc_rect(c, 195.5f, 115, 9, 2, ARC_INK, 255);
}
void taptap_draw(const void *g, struct arc_canvas *c, const struct arc_music *m)
{
    static const float AHEAD[ARC_LEVELS] = TAP_AHEAD;
    const struct taptap *t = g; int two = t->players == 2; int32_t now = (int32_t)t->was + m->seen_smp - tap_timing * 441 / 10;      /* where the song is heard to be when this picture is seen */
    arc_ground(c, ARC_NIGHT, ARC_DUSK);
    for (int p = 0; p < t->players; p++) {
        struct view w = { two ? p ? 303 : 97 : 200, two ? 38 : 46, p ? ARC_DECK2 : ARC_DECK1 }; const struct tap_side *s = &t->side[p];
        if (two) arc_clip(c, p ? 200 : 0, 0, 200, 240);
        float wide = 2 * w.lw + 15; const float solid[5] = { w.cx, TOP + 3, (wide - 3) * (1 - TAPER), wide * TAPER / (AIM - TOP), at_y(NEAR_) - 3 };      /* the track, a little smaller: a line's own width */
        taptap_world(c, solid, w.cx, two, w.ac, s->heat, m, t->ms);
        track(c, &w, s, m, now, AHEAD[t->level]);
        notes(c, &w, t, s, now, AHEAD[t->level]);
        hits(c, &w, s, two);
        head(c, &w, s, two);
    }
    arc_unclip(c);
    if (m->title && m->title[0]) { if (two) arc_fit(c, 200, 234, ARC_T11, ARC_MID, m->title, 108, ARC_SOFT); else { arc_text(c, 10, 12, ARC_T11, ARC_LEFT, m->deck ? "DECK 2" : "DECK 1", m->deck ? ARC_DECK2 : ARC_DECK1, 255); arc_fit(c, 10, 25, ARC_T16, ARC_LEFT, m->title, 122, ARC_INK); } }
    if (two) lead(c, t->side[0].score, t->side[1].score);
}

void taptap_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    static const uint8_t WHERE[8] = { 0, 2, 1, 3, 2, 0, 3, 1 }; float gone = beat - (float)(int)beat, top = y - 56 * z, aim = y + 36 * z; int first = (int)beat;
#define LANE_X(u, f) (x + ((float)(u) - 1.5f) * (12 + 30 * (f)) * z)
#define LANE_Y(f) (top + (f) * (aim - top))
    arc_card(c, x - 88 * z, top, 176 * z, 112 * z, 0, 0x0a2630, 0x04060c, 255);
    arc_strip(c, LANE_X(-0.6f, 0), LANE_X(3.6f, 0), top, LANE_X(-0.6f, 1.22f), LANE_X(3.6f, 1.22f), LANE_Y(1.22f), 0x05070e, 255);
    for (int u = 0; u < 4; u++) {
        arc_strip(c, LANE_X((float)u - 0.04f, 0), LANE_X((float)u + 0.04f, 0), top, LANE_X((float)u - 0.04f, 1), LANE_X((float)u + 0.04f, 1), aim, LANE[u], 110);
        target(c, LANE_X(u, 1), aim, 17 * z, u, WHERE[first & 7] == u && gone < 0.3f);
    }
    if (gone < 0.4f) arc_glow(c, LANE_X(WHERE[first & 7], 1), aim, 30 * z, 23 * z, LANE[WHERE[first & 7]], (int)(230 * (1 - gone / 0.4f)));
    for (int i = 4; i > 0; i--) { float f = 1 - ((float)i - gone) / 4.2f; if (f <= 0.02f) continue; int u = WHERE[(first + i) & 7]; f *= 0.35f + 0.65f * f; disc(c, LANE_X(u, f), LANE_Y(f), (5 + 11 * f) * z, LANE[u], 0); }
}
