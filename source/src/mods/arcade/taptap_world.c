/* taptap_world.c -- ExtendRR: RR Arcade, TAPRR: the world around the track, which answers the streak, and the results.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Heat 0 dark, 1 the edges of the track light up (taptap_draw.c), 2 shapes behind it, 3 sparks fly past, 4 a tunnel of light,
 * 5 hyperspace. In between, each part fades in. It is behind everything, so none of it can hide a note.
 */
#include "taptap.h"
#include "taptap_draw.h"

#define EYE 50.0f                         /* where everything comes from, just above the far end of the track */
static const float HEX[7][2] = { { -1, -.336f }, { -.55f, -.72f }, { .55f, -.72f }, { 1, -.336f }, { 1, .72f }, { -1, .72f }, { -1, -.336f } };

/* A line, without the part of it that lies under the track, which is solid. track: middle, top, half its width there, how
 * much wider it gets a unit down, bottom; NULL: no track. */
static void behind(struct arc_canvas *c, const float *track, float x0, float y0, float x1, float y1, float w, arc_rgb col, int a)
{
    float in = 0, out = 1;                                     /* the part of the line that is hidden */
    if (track) {
        float h0 = track[2] + track[3] * (y0 - track[1]), h1 = track[2] + track[3] * (y1 - track[1]);
        const float d[4][2] = { { y0 - track[1], y1 - track[1] }, { track[4] - y0, track[4] - y1 }, { h0 - x0 + track[0], h1 - x1 + track[0] }, { h0 + x0 - track[0], h1 + x1 - track[0] } };
        for (int i = 0; i < 4; i++) {                          /* how far inside each side, at both ends */
            float u = d[i][0], v = d[i][1], t;
            if (u <= 0 && v <= 0) { out = 0; break; }
            if (u > 0 && v > 0) continue;
            t = u / (u - v);
            if (u <= 0) { if (t > in) in = t; } else if (t < out) out = t;
        }
    } else out = 0;
    if (in >= out) { arc_beam(c, x0, y0, x1, y1, w, col, a); return; }
    float dx = x1 - x0, dy = y1 - y0;
    if (in > 0) arc_beam(c, x0, y0, x0 + dx * in, y0 + dy * in, w, col, a);
    if (out < 1) arc_beam(c, x0 + dx * out, y0 + dy * out, x1, y1, w, col, a);
}
static void light(struct arc_canvas *c, const float *track, float x0, float y0, float x1, float y1, float w, arc_rgb col, int a, int glow)      /* glow: a wide faint line under the sharp one */
{
    if (glow) behind(c, track, x0, y0, x1, y1, w * 4.5f, col, a / 7);
    behind(c, track, x0, y0, x1, y1, w, col, a);
}
void taptap_world(struct arc_canvas *c, const float *track, float cx, int two, arc_rgb ac, float heat, const struct arc_music *m, uint32_t ms)
{
    float shapes = arc_clamp(heat - 1, 0, 1), sparks = arc_clamp(heat - 2, 0, 1), tunnel = arc_clamp(heat - 3, 0, 1), hyper = arc_clamp(heat - 4, 0, 1), left = two ? cx < 200 ? 0 : 200 : 0, wide = two ? 200 : 400;
    float beat = (float)(m->beat & 3) + (float)m->beat_q8 / 256, s; uint32_t r = 7;
    for (int i = 0; i < (two ? 13 : 26); i++) { float x = left + (float)(arc_rand(&r) >> 16) / 65536 * wide, y = (float)(arc_rand(&r) >> 16) / 65536 * 192; arc_rect(c, x, y, 1, 1, 0x96aadc, 90); }
    if (shapes > 0) {                                          /* six-sided frames, one more every two beats, coming closer */
        float f = arc_clamp((beat - (beat >= 2 ? 2 : 0)) / 2, 0, 1); int turn = (int)(m->beat >> 1 & 1), n = tunnel > 0 ? 8 : 6;
        s = 20 * (1 + 0.5f * f);
        for (int k = 0; k < n; k++, s *= 1.5f) {
            arc_rgb col = (k + turn) & 1 ? ARC_VIOLET : ac; float fade = k == 0 ? f : k == n - 1 ? 1 - f : 1; int a = (int)((70 * shapes + 140 * tunnel) * fade);
            for (int q = 0; q < 6; q++) light(c, track, cx + HEX[q][0] * s, EYE + HEX[q][1] * s, cx + HEX[q + 1][0] * s, EYE + HEX[q + 1][1] * s, 0.7f + (float)k * 0.12f, col, a, tunnel > 0.5f && k > (two && hyper > 0 ? 3 : 2));
        }
    }
    for (int q = 0; q < 6 && tunnel > 0; q++) light(c, track, cx + HEX[q][0] * 20, EYE + HEX[q][1] * 20, cx + HEX[q][0] * 420, EYE + HEX[q][1] * 420, 0.8f, q & 1 ? ac : ARC_VIOLET, (int)(180 * tunnel), 0);
    if (sparks > 0) {                                          /* they start in the middle and leave past the edges */
        static const arc_rgb COL[5] = { 0, ARC_VIOLET, ARC_INK, 0xffaa3c, 0x3cffbe }; int n = (int)((two ? 16 : 30) + (two ? 8 : 90) * hyper);
        float speed = 0.35f + 0.25f * tunnel + 0.9f * hyper; uint32_t q = 99;
        for (int i = 0; i < n; i++) {
            float turn = (float)(arc_rand(&q) >> 16) / 65536, f = (float)(arc_rand(&q) >> 16) / 65536 + (float)(ms % 100000) / 1000 * speed, len = 0.10f + (two ? 0.22f : 0.30f) * hyper;
            f -= (float)(int)f; float d = 24 + 230 * f * f, e = d * (1 + len), sx = arc_cos(turn), sy = arc_sin(turn) * 0.8f; arc_rgb col = COL[i % (hyper > 0.5f ? 5 : 3)];
            if (!two && hyper > 0 && i % 4 == 0) behind(c, track, cx + sx * d, EYE + sy * d, cx + sx * e, EYE + sy * e, 6 * f, col ? col : ac, (int)(40 * hyper));      /* some out of focus */
            behind(c, track, cx + sx * d, EYE + sy * d, cx + sx * e, EYE + sy * e, 0.6f + f, col ? col : ac, (int)(230 * sparks * arc_clamp(f * 4, 0, 1)));
        }
    }
    if (hyper > 0) {                                           /* rings that breathe, in all colours */
        static const arc_rgb COL[4] = { 0xff3cc8, 0x785aff, 0x28dcff, 0xffbe3c }; float f = beat / 4; s = 22 * (1 + 0.8f * f);
        for (int k = 0; k < 4; k++, s *= 1.8f) {
            float p[2 * 81]; int n = k < 2 ? 40 : two ? 60 : 80, a = (int)(200 * hyper * (k == 0 ? f : k == 3 ? 1 - f : 1));
            for (int i = 0; i <= n; i++) { float t = (float)i / (float)n, w = s * (1 + 0.13f * arc_sin(t * 5 + (float)k * 0.2f + (float)(ms % 4000) / 4000)); p[2 * i] = cx + w * arc_cos(t); p[2 * i + 1] = EYE + w * 0.8f * arc_sin(t); }
            for (int i = 0; i < n; i++) behind(c, track, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], 1.1f, COL[(uint32_t)(k + 4 - (int)(m->beat >> 2 & 3)) & 3], a);
        }
    }
}

/* ---- the results ---- */
static const arc_rgb SIDE[2] = { ARC_DECK1, ARC_DECK2 };
static char *percent(char *o, int acc) { o = arc_num(o, acc / 10); o = arc_cat(o, "."); return arc_cat(arc_num(o, acc % 10), "%"); }
static void figure(struct arc_canvas *c, float x, const char *t, const char *what, arc_rgb col) { arc_word(c, x, 162, 13, ARC_LEFT, t, col, 255, 0); arc_text(c, x, 178, ARC_T11, ARC_LEFT, what, ARC_SOFT, 255); }
static void other(struct arc_canvas *c, const struct tap_side *s, int p, int right, const char *head, int behind)       /* the one who did not win; behind 0 = a draw */
{
    float x = right ? 384 : 16; int al = right ? ARC_RIGHT : ARC_LEFT; char t[32], *e;
    arc_word(c, x, 64, 11, al, head, SIDE[p], 255, 0); arc_num(t, s->score); arc_word(c, x, 90, 17, al, t, ARC_INK, 220, 0);
    percent(t, tap_accuracy(s)); arc_text(c, x, 112, ARC_T16, al, t, ARC_SOFT, 255);
    if (!behind) return;
    e = arc_num(t, behind); arc_cat(e, " behind"); arc_text(c, x, 127, ARC_T16, al, t, ARC_SOFT, 255);
    if (behind * 12 < s->score) arc_word(c, x, 200, 11, al, "SO CLOSE", SIDE[p], 255, 0);
}
void taptap_summary(const void *g, struct arc_canvas *c, const struct arc_final *f)
{
    const struct taptap *t = g; struct arc_music m = { .bpm_x100 = 12000 }; int two = t->players == 2, w = f->r.winner == 1, draw = two && f->r.winner < 0; char n[40], *e;
    const struct tap_side *s = &t->side[w]; float up = arc_ease((float)f->ms / 900), x = w ? 204 : 28, mid = two ? w ? 292 : 112 : 312; arc_rgb col = SIDE[w];
    m.beat = f->ms / 500; m.beat_q8 = (uint8_t)(f->ms % 500 * 256 / 500);
    arc_ground(c, ARC_NIGHT, ARC_DUSK);
    if (draw) {
        arc_word(c, 200, 34, 19, ARC_MID, "A DRAW", ARC_INK, 255, 0.12f); other(c, &t->side[0], 0, 0, "DECK 1", 0); other(c, &t->side[1], 1, 1, "DECK 2", 0); arc_text(c, 200, 200, ARC_T16, ARC_MID, f->r.line, ARC_SOFT, 255);
        arc_line(c, 212, 60, 188, 170, 1.2f, ARC_INK, 255);
        return;
    }
    taptap_world(c, NULL, mid, 0, col, arc_clamp((float)tap_heat(s->best), 1, 4) * up, &m, f->ms);
    if (two) {                                                 /* a slanted cut: the winner has most of it */
        const float cut[8] = { w ? 0 : 262, 0, w ? 194 : 400, 0, w ? 138 : 400, 240, w ? 0 : 206, 240 };
        arc_poly(c, cut, 4, arc_mix(ARC_NIGHT, SIDE[!w], 0.08f), 255); arc_line(c, w ? 194 : 262, 0, w ? 144 : 212, 214, 1.4f, ARC_INK, 255);
        other(c, &t->side[!w], !w, !w, w ? "DECK 1" : "DECK 2", s->score - t->side[!w].score);
    }
    arc_round(c, x - 10, 16, two ? 190 : 214, 196, 4, ARC_NIGHT, 205);
    if (two) arc_word(c, x, 34, 19, ARC_LEFT, w ? "DECK 2 WINS" : "DECK 1 WINS", col, 255, 0.12f);
    else arc_word(c, x, 34, 15, ARC_LEFT, f->r.stars > 4 ? "FLAWLESS NIGHT" : f->r.stars > 3 ? "GREAT SET" : f->r.stars > 2 ? "GOOD SET" : "SET OVER", col, 255, 0.12f);
    arc_num(n, (long)((float)s->score * up + 0.5f)); arc_word(c, x, 80, two ? 30 : 33, ARC_LEFT, n, ARC_INK, 255, 0);
    if (f->known[w] && s->score > f->best[w] && f->ms >= 900) {
        arc_round(c, x, 112, 84, 16, 2.5f, ARC_GOLD, 255); arc_word(c, x + 42, 120, 8.5f, ARC_MID, "NEW BEST", 0x120e04, 255, 0);
        arc_num(arc_cat(n, "+"), s->score - f->best[w]); arc_text(c, x + 92, 120, ARC_T16, ARC_LEFT, n, ARC_GOLD, 255);
    } else if (f->known[w]) { arc_num(arc_cat(n, "best "), s->score > f->best[w] ? s->score : f->best[w]); arc_text(c, x, 120, ARC_T16, ARC_LEFT, n, ARC_SOFT, 255); }
    int acc = tap_accuracy(s);
    if (two) { percent(n, acc); figure(c, x, n, "ACCURACY", ARC_INK); arc_num(n, s->perfect); figure(c, x + 68, n, "PERFECT", ARC_GOLD); arc_num(n, s->best); figure(c, x + 124, n, "STREAK", col); }
    else {
        arc_num(n, s->perfect); figure(c, x, n, "PERFECT", ARC_GOLD); arc_num(n, s->good); figure(c, x + 60, n, "GOOD", ARC_MINT); arc_num(n, s->best); figure(c, x + 120, n, "STREAK", col);
        arc_disc(c, 312, 112, 64, ARC_NIGHT, 225); arc_ring(c, 312, 112, 54, 7, 0x222738, 255);          /* the accuracy, as a ring that fills */
        if (acc) arc_arc(c, 312, 112, 54, 7, 0, (float)acc / 1000 * up * 0.9999f, col, 255);
        percent(n, (int)((float)acc * up + 0.5f)); arc_word(c, 312, 108, 17, ARC_MID, n, ARC_INK, 255, 0); arc_text(c, 312, 128, ARC_T11, ARC_MID, "ACCURACY", ARC_SOFT, 255);
    }
    int off = s->late_n > 30 ? (int)(s->late_sum / s->late_n) - s->learnt : 0;            /* more than could be learnt: it is not the hands, it is TIMING */
    if (off > 40 || off < -40) { e = arc_num(n, off < 0 ? -off : off); arc_cat(e, off < 0 ? " ms early: turn BROWSE left in the game" : " ms late: turn BROWSE right in the game"); arc_text(c, x, 200, ARC_T16, ARC_LEFT, n, ARC_GOLD, 255); }
    else if (!two && (s->learnt > 60 || s->learnt < -60)) { e = arc_num(arc_cat(n, "You press "), s->learnt < 0 ? -s->learnt : s->learnt); arc_cat(e, s->learnt < 0 ? " ms early: that counts" : " ms late: that counts"); arc_text(c, x, 200, ARC_T16, ARC_LEFT, n, ARC_SOFT, 255); }      /* learnt: nobody has to change anything */
    else if (f->r.line) arc_text(c, x, 200, two ? ARC_T11 : ARC_T16, ARC_LEFT, f->r.line, ARC_SOFT, 255);
}
