/* cdjview_classic.c -- ExtendRR: CDJ View without waveforms (cdjview_look = classic), as players showed a song before they had any. Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What such a player had (its manual, the page about the display): the time in minutes, seconds and frames, 75 to a second; the tempo in
 * percent; the BPM; small words that light up; the playing address, a plain bar that fills from the left, with loops marked above it and
 * cues below it, which flashes gently for the last 30 s and faster for the last 15; and a ring with a mark that turns while the song does,
 * 135 frames once round: 33 1/3 turns a minute. The mark is the place in the song, so it follows the tempo, a scratch and a stop. A second
 * mark is the CUE point: when both are one, the song is a whole number of turns from it.
 * All of it is one light, white, on digits made of seven strokes; what is not lit is just to be seen. Only LOOP and CUE have a colour.
 *
 * It had no phase meter. Ours is large here: four beats of each deck, the one that plays is bright on the beat and fades until the
 * next. STEP and SLIDE as in cdjview_phase.c, and upright in VERTICAL as there: the light falls, and is on the white line with the first
 * beat of a bar. With the meter OFF nothing shows a beat, as it was then: the hardest practice.
 *
 * Nothing here looks at the waveform, and only what moves is drawn again: the ring's mark, two digits, and four times a beat a block.
 */
#include "cdjview_classic.h"

#define T_GHOST  CDJV_RGB(16, 20, 28)      /* strokes and words that are not lit */
#define T_RING   CDJV_RGB(44, 52, 68)
#define TURN_SMP 79380u                    /* 135 / 75 s */
#define R(x, y, w, h) (struct cdjv_rect){ (int16_t)(x), (int16_t)(y), (int16_t)(w), (int16_t)(h) }

/* -------------------------------- places ---------------------------------- */
struct place { struct cdjv_rect num, head, ring, time, tempo, bpm, bar, key, meter, other; int up; };
enum { CAP = 16, FOOT_Y = CDJV_H - 22 };   /* CAP: the small words above digits */
static struct cdjv_rect at(int x, int y, int w, int h) { return R(x, y, w, CAP + h); }          /* digits h high, and their words */
static void place_of(int layout, int i, int extra, struct place *p)
{
    int on = extra & CDJV_X_METER, x = CDJV_PANE_X(i), r = x + CDJV_LANE_W;
    memset(p, 0, sizeof *p);
    if (layout == CDJV_STACKED) {                               /* deck 2 is deck 1 mirrored: the beats of both touch */
        enum { X = 52, W = CDJV_W - 4 - X, HALF = 228 };
        int h = on ? 122 : 176, y = i ? 2 * HALF - 46 - h : 46, d = on ? 120 : 150, q = X + d + 20, dy = y + (on ? 0 : 22);
        p->num = R(0, i ? HALF + 1 : 0, 47, HALF - 1); p->head = R(X, i ? 2 * HALF - 42 : 2, 684, 40); p->key = R(740, i ? 2 * HALF - 42 : 2, 56, 40);
        p->ring = R(X, y + (h - d) / 2, d, d); p->time = at(q, dy, 256, 64); p->tempo = at(on ? 472 : 484, dy, 146, 64); p->bpm = at(CDJV_W - 4 - 164, dy, 164, 64);
        p->bar = R(q, dy + (on ? h - 38 : h - 72), CDJV_W - 4 - q, 38);
        if (on) p->meter = R(X, i ? HALF + 2 : HALF - 52, W, 50);
    } else if (layout == CDJV_VERTICAL) {                       /* the beats stand upright and touch in the middle, the whole song stands outside */
        int m = on ? 84 : 0, in = 250 + (on ? 0 : 84), q = i ? x + m + 12 : x + 42, y = 52, h = on ? 64 : 84;
        p->up = 1; p->num = R(x, 2, 41, 38); p->head = R(x + 41, 2, CDJV_LANE_W - 41 - 62, 40); p->key = R(r - 56, 2, 56, 40);
        p->bar = R(i ? r - 32 : x, 48, 32, FOOT_Y - 6 - 48);
        if (on) p->meter = R(i ? CDJV_W / 2 : CDJV_W / 2 - m - 4, 48, m + 4, FOOT_Y - 4 - 48);
        p->time = at(q, y, in, h); p->bpm = at(q, y + h + CAP + 12, in, 58); p->tempo = at(q, y + h + 58 + 2 * CAP + 24, in, 44);
        y += h + 58 + 44 + 3 * CAP + 40; h = FOOT_Y - 6 - y;
        p->ring = R(q + (in - h) / 2, y, h, h);
    } else if (layout == CDJV_SINGLE) {
        enum { W = CDJV_WIDE_W, BOX_Y = 338, BAR_Y = 408 };
        int d = on ? 280 : 320, y = on ? 118 : 56, q = x + d + 22, h = 120, low = y + CAP + h + (on ? 10 : 32), f = on ? 48 : 62;
        p->num = R(x, 2, 41, 38); p->head = R(x + 41, 2, W - 41, 40); if (on) p->meter = R(x, 48, W, 60);
        p->ring = R(x, on ? y : y + 8, d, d); p->time = at(q, y, x + W - q, h); p->tempo = at(q, low, 170, f); p->bpm = at(x + W - 160, low, 160, f);
        p->other = R(q, BOX_Y, 284, 62); p->key = R(x + W - 80, BOX_Y, 80, 62); p->bar = R(x, BAR_Y, W, FOOT_Y - 6 - BAR_Y);
    } else {                                                    /* DOUBLE: two of them side by side, the display above, the ring below */
        int y = on ? 116 : 54, h = on ? 86 : 98, d = on ? 180 : 204, q = x + d + 20;
        p->num = R(x, 2, 41, 38); p->head = R(x + 41, 2, CDJV_LANE_W - 41, 40); if (on) p->meter = R(x, 48, CDJV_LANE_W, 60);
        p->time = at(x, y, CDJV_LANE_W, h); y += CAP + h + 10; p->bar = R(x, y, CDJV_LANE_W, 38);
        y = FOOT_Y - 6 - d; p->ring = R(x, y, d, d); y += on ? 0 : 12;
        p->bpm = at(q, y, r - q, 60); p->tempo = at(q, y + CAP + 60 + 10, r - q, 42); p->key = R(q, FOOT_Y - 6 - 28, r - q, 28);
    }
}
void cls_layout(const struct cdjv_state *s, int i, struct cdjv_rect *num, struct cdjv_rect *head, struct cdjv_rect *other)
{
    struct place p; place_of(s->layout, i, s->extra, &p);
    *num = p.num; *head = p.head;
    if (s->layout == CDJV_SINGLE) *other = p.other;
}

/* ------------------------------ seven strokes ----------------------------- */
/* a stroke n long and t thick, its ends pointed; lying or standing */
static void stroke(struct cv *v, int x, int y, int n, int t, int up, uint16_t c)
{
    int cut = (t - 1) / 2;
    for (int k = 0; up && k < cut; k++) { cv_rect(v, x + cut - k, y + k, t - 2 * (cut - k), 1, c); cv_rect(v, x + cut - k, y + n - 1 - k, t - 2 * (cut - k), 1, c); }
    if (up) cv_rect(v, x, y + cut, t, n - 2 * cut, c);
    for (int k = 0; !up && k < t; k++) { int in = k < t - 1 - k ? cut - k : cut - (t - 1 - k); if (in < 0) in = 0; cv_rect(v, x + in, y + k, n - 2 * in, 1, c); }
}
static int seg_w(int h) { return h / 2; }
static int seg_t(int h) { return h / 8 < 3 ? 3 : h / 8; }
static int seg_gap(int h) { return h / 7 < 3 ? 3 : h / 7; }
static void digit(struct cv *v, int x, int y, int h, int ch, uint16_t on, uint16_t off)
{
    /* bits: top, upper right, lower right, bottom, lower left, upper left, middle */
    static const uint8_t N[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    int w = seg_w(h), t = seg_t(h), b = ch >= '0' && ch <= '9' ? N[ch - '0'] : ch == '-' ? 0x40 : 0, a = t / 2 + 1, m = (h - t) / 2, n = m - 2;
    for (int lit = 0; lit < 2; lit++) for (int k = 0; k < 7; k++) {             /* the lit ones over the others */
        if ((b >> k & 1) != lit) continue;
        uint16_t c = lit ? on : off;
        if (k == 0 || k == 3 || k == 6) stroke(v, x + a, k == 0 ? y : k == 3 ? y + h - t : y + m, w - 2 * a, t, 0, c);
        else stroke(v, k == 1 || k == 2 ? x + w - t : x, k == 1 || k == 5 ? y + a : y + m + a, n, t, 1, c);
    }
}
/* digits, '-', '+', '~' (minus as a sign), '.' and ' ' (a digit that is not lit). v NULL = measure. -> where the next one stands */
static int seg_text(struct cv *v, int x, int y, int h, const char *s, uint16_t on, uint16_t off)
{
    int w = seg_w(h), t = seg_t(h), g = seg_gap(h);
    for (; *s; s++) {
        if (*s == '.') { if (v) cv_rect(v, x, y + h - t, t, t, on); x += t + g; continue; }
        if (*s == '+' || *s == '~') {
            int l = w * 3 / 4 | 1; if (v) { cv_rect(v, x + (l - t) / 2, y + (h - l) / 2, t, l, *s == '+' ? on : off); cv_rect(v, x, y + (h - t) / 2, l, t, on); }
            x += l + g; continue;
        }
        if (v) digit(v, x, y, h, *s, on, off);
        x += w + g;
    }
    return x;
}
static int seg_len(const char *s, int h) { return *s ? seg_text(NULL, 0, 0, h, s, 0, 0) - seg_gap(h) : 0; }
/* a small word that lights up; -> where the next one stands */
static int word(struct cv *v, int x, int y, const char *t, int lit, uint16_t c) { return cv_text(v, x, y, t, T_CHIP, lit ? c : T_GHOST) + 9; }

/* ------------------------------- the ring --------------------------------- */
static int sine(int a)                     /* 1024 = once round; x 16384. Bhaskara's: to 0.2 % */
{
    int x = a & 511; int64_t q = 4 * (int64_t)x * (512 - x);
    int s = (int)(4 * q * 16384 / (5 * 512 * 512 - q));
    return a & 512 ? -s : s;
}
static unsigned share(int a) { return a < 0 ? 0 : a > 256 ? 256 : (unsigned)a; }
static int ring_t(int d) { return d / 9 < 6 ? 6 : d / 9; }      /* how wide the ring is */
static struct cdjv_rect mark_box(const struct cdjv_rect *r, int a)              /* the box round a mark: its middle, and what reaches out of it */
{
    int o = r->w / 2, t = ring_t(r->w), m = o - t / 2, cx = r->x + o + m * sine(a) / 16384, cy = r->y + o - m * sine(a + 256) / 16384;
    int along = t / 2 + 2, across = r->w / 24 + 5, e = along > across ? along + across * 27 / 64 : across + along * 27 / 64; e += 2;          /* at least as far as its corner: sqrt(along^2 + across^2) */
    return R(cx - e, cy - e, 2 * e + 1, 2 * e + 1);
}
/* only what lies in v's box. Lengths in half pixels, so that the middle can lie between two */
static void ring_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_ring *g)
{
    int d = r->w, q = d - 2 * ring_t(d), n = 0; const int out = d * d, in = q * q, half = d / 24 < 3 ? 6 : d / 24 * 2;
    struct { int s, c, half; uint16_t ink; } m[2];
    if (g->cue != 0xffff) { m[n].s = sine(g->cue); m[n].c = sine(g->cue + 256); m[n].half = half * 2 / 3; m[n++].ink = T_CUE; }
    if (g->on) { m[n].s = sine(g->at); m[n].c = sine(g->at + 256); m[n].half = half; m[n++].ink = T_TEXT; }
    for (int y = v->y0 > r->y ? v->y0 : r->y; y < v->y1 && y < r->y + d; y++) {
        int dy = 2 * (y - r->y) + 1 - d; uint16_t *px = v->px + y * CDJV_W;
        for (int x = v->x0 > r->x ? v->x0 : r->x; x < v->x1 && x < r->x + d; x++) {
            int dx = 2 * (x - r->x) + 1 - d, r2 = dx * dx + dy * dy; uint16_t c = T_BG;
            if (r2 < out + 2 * d && r2 > in - 2 * q) {
                unsigned cover = share((out - r2) * 64 / d + 128), hole = share((r2 - in) * 64 / q + 128);
                if (hole < cover) cover = hole;
                uint16_t ink = g->on ? T_RING : T_PANEL;
                for (int k = 0; k < n; k++) {                   /* a bar across the ring: how far beside its middle, on its side of the centre */
                    int beside = (dx * m[k].c + dy * m[k].s) >> 7, along = dx * m[k].s - dy * m[k].c; if (beside < 0) beside = -beside;       /* x 128 */
                    if (along <= 0) continue;
                    if (beside < (m[k].half + 8) * 128) ink = cv_mix(ink, T_BG, share((m[k].half + 7) * 128 - beside + 128));      /* dark on both sides of it */
                    ink = cv_mix(ink, m[k].ink, share(m[k].half * 128 - beside + 128));
                }
                c = cv_mix(T_BG, ink, cover);
            }
            px[x] = c;
        }
    }
    v->n += (uint32_t)((v->x1 - v->x0) * (v->y1 - v->y0));
    int s = d / 6, x = r->x + d / 2, y = r->y + d / 2;          /* in the middle: it plays, or it stands */
    if (g->play == 2) for (int k = 0; k < s; k++) cv_rect(v, x - s / 3 + k, y - s / 2 + k / 2, 1, s - 2 * (k / 2), T_OK);
    if (g->play == 1) { cv_rect(v, x - s / 2, y - s / 2, s / 3, s, T_WARN); cv_rect(v, x + s / 2 - s / 3, y - s / 2, s / 3, s, T_WARN); }
}
static const struct cdjv_cue *cue_point(const struct cdjv_deck *k)
{
    for (uint32_t i = 0; k->cues && i < k->ncues && i < CDJV_MAX_CUES; i++) if (k->cues[i].kind == CDJV_CUE_POINT && cue_known(k, &k->cues[i])) return &k->cues[i];
    return NULL;
}
static uint16_t turned(uint32_t smp) { return (uint16_t)((uint64_t)(smp % TURN_SMP) * 1024 / TURN_SMP); }
static void ring_resolve(const struct cdjv_deck *k, struct cls_ring *g)
{
    const struct cdjv_cue *c = k->loaded ? cue_point(k) : NULL;
    g->cue = c ? turned(c->smp) : 0xffff;
    if (!k->loaded) return;
    g->play = (uint8_t)(k->have & CDJV_PLAY ? k->playing ? 2 : 1 : 0);
    if (k->have & CDJV_POS) { g->on = 1; g->at = turned(k->pos_smp); }
}

/* ------------------------------- the beats -------------------------------- */
static uint8_t glow(const struct cdjv_deck *k)                  /* bright on the beat, then less: five steps in eighths of a beat, and it stays easy to see */
{
    static const uint8_t G[8] = { 128, 128, 108, 88, 74, 64, 64, 64 }; int64_t q; uint8_t bar;
    return grid_at(k, k->pos_smp, &q, &bar) ? G[q >> 13 & 7] : 0;
}
static void beats_resolve(const struct cdjv_state *s, int d, int length, struct cls_beat b[2])
{
    struct meter_view m; const struct cdjv_rect r = R(0, 0, length, 10);       /* so low that it has no numbers and no words */
    meter_resolve(s, d, &r, &m); memset(b, 0, 2 * sizeof *b);
    for (int i = 0; i < 2; i++) {
        int n = i ? d : 1 - d; const struct cdjv_deck *k = &s->deck[n];
        b[i].beat = m.beat[i]; b[i].run = m.run[i]; b[i].master = m.master[i]; b[i].off = i ? m.off : 0; b[i].deck = (uint8_t)n;
        if (m.run[i]) b[i].glow = glow(k);
        if (k->loaded) b[i].says = k->hide > 1 ? 2 : k->have & CDJV_GRID && k->beats && k->nbeats > 1 ? 0 : 1;
    }
}
static void beats_draw(struct cv *v, const struct cdjv_rect *r, int up, const struct cls_beat *b)
{
    int n = (up ? r->h : r->w) / 4, now = r->h * 2 / 3, at = up ? ((now / n + b->beat - 1) & 3) * n + b->off : (b->beat - 1) * n + b->off;
    uint16_t c = b->tone == CLS_OUT ? T_MEM : b->master ? T_MASTER : !b->tone || xrr_deck_set ? xrr_deck_color(b->deck) : b->tone == CLS_HAND ? T_TEXT : T_BEAT; c = b->run ? cv_mix(T_PANEL, c, b->glow * 2u) : cv_mix(T_BG, c, 90);
    struct cv w = *v; w.n = 0;
    if (w.x0 < r->x) w.x0 = r->x;
    if (w.y0 < r->y) w.y0 = r->y;
    if (w.x1 > r->x + r->w) w.x1 = r->x + r->w;
    if (w.y1 > r->y + r->h) w.y1 = r->y + r->h;
    #define CELL(a, c) (up ? cv_rect(&w, r->x + 2, r->y + (a), r->w - 4, n - 4, c) : cv_rect(&w, r->x + (a), r->y, n - 4, r->h, c))
    cv_rect(&w, r->x, r->y, r->w, r->h, T_BG);
    for (int q = 0; q < 4; q++) CELL(q * n, T_PANEL);
    for (int q = -1; q <= 1 && b->beat; q++) {                  /* what leaves at one end comes in at the other */
        int a = at + q * 4 * n, e = a + n - 4; if (a < 0) a = 0; if (e > 4 * n - 4) e = 4 * n - 4;
        if (e > a && up) cv_rect(&w, r->x + 2, r->y + a, r->w - 4, e - a, c); else if (e > a) cv_rect(&w, r->x + a, r->y, e - a, r->h, c);
    }
    if (up) { cv_rect(&w, r->x, r->y + now - 2, r->w, 6, T_BG); cv_rect(&w, r->x, r->y + now, r->w, 2, T_HEAD); }       /* where a bar begins: the white line, as in the waveforms */
    else cv_rect(&w, r->x, r->y, 3, r->h, T_BAR);               /* or red, as there */
    if (b->says) {
        const char *t = b->says == 2 ? "BY EAR" : "NO BEAT GRID"; int font = cv_text_w(t, T_S) + 12 > r->w ? T_CHIP : T_S, tw = cv_text_w(t, font);
        if (tw + 4 > r->w) { t = b->says == 2 ? "EAR" : "NO GRID"; tw = cv_text_w(t, font); }
        cv_rect(&w, r->x + (r->w - tw) / 2 - 8, r->y + r->h / 2 - 11, tw + 16, 22, T_BG); cv_text(&w, r->x + (r->w - tw) / 2, r->y + (r->h - cv_text_h(font)) / 2, t, font, T_DIM);
    }
    v->n += w.n;
}
#define MARK_W 16
static void pair_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_beat b[2])          /* DOUBLE, SINGLE: both decks' rows, each with its number */
{
    int h = (r->h - 4) / 2;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    for (int i = 0; i < 2; i++) {
        const char t[2] = { (char)('1' + b[i].deck), 0 }; const struct cdjv_rect row = R(r->x + MARK_W, r->y + i * (h + 4), r->w - MARK_W, h);
        beats_draw(v, &row, 0, &b[i]); cv_text_mid(v, r->x - 2, row.y, MARK_W, h, t, T_S, i ? T_TEXT : T_DIM);
    }
}

/* ---------------------------- the playing address ------------------------- */
enum { STEP = 8, LETTER = 14 };
/* a: along the song, t: across it from its outer side: letters and loop, the bar, cues */
static void put(struct cv *v, const struct cdjv_rect *r, int up, int a, int t, int n, int th, uint16_t c)
{
    if (!up) cv_rect(v, r->x + a, r->y + t, n, th, c);
    else cv_rect(v, r->x < CDJV_W / 2 ? r->x + t : r->x + r->w - t - th, r->y + r->h - a - n, th, n, c);
}
static void bar_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, int up, struct over_cols *q, struct cls_bar *b)
{
    static struct cdjv_state one; const struct cdjv_rect lying = R(0, 0, up ? r->h : r->w, OVER_FRAME + 8);
    one = *s; one.deck[d].have &= ~(uint32_t)(CDJV_WAVE | CDJV_WAVE_SOON); one.deck[d].bands = NULL; one.deck[d].stock = one.deck[d].stock_whole = NULL;       /* its waveform is not looked at */
    over_resolve(&one, d, &lying, NULL, q, &b->o); b->o.gen = b->o.wave = 0;
    const struct cdjv_deck *k = &s->deck[d]; uint32_t left = k->total_ms - k->elapsed_ms;
    if (k->loaded && k->have & CDJV_ELAPSED && k->have & CDJV_TOTAL && k->have & CDJV_PLAY && k->playing && k->total_ms >= k->elapsed_ms && left < 30000) b->end = (uint8_t)(left / (left < 15000 ? 250 : 500) & 1 ? 1 : 2);      /* with the title's red (cdjview_draw.c, end_of) */
}
static void bar_draw(struct cv *v, const struct cdjv_rect *r, int up, const struct cls_bar *b)
{
    const struct over_view *o = &b->o; int n = up ? r->h : r->w, deep = up ? r->w : r->h, top = deep < 30 ? 6 : LETTER + 3, th = deep - top - 8, now = o->pos == 0xffff ? 0 : o->pos;
    uint16_t lit = b->end == 2 ? T_PANEL : b->end ? T_TEXT : cv_mix(T_BG, T_TEXT, 188);
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    for (int a = 0; a < n; a += STEP) {
        int w = n - a < STEP - 2 ? n - a : STEP - 2, in = o->loop_b && a + STEP > o->loop_a && a < o->loop_b;
        put(v, r, up, a, top, w, th, o->len_ms && a + STEP / 2 <= now ? lit : in ? cv_mix(T_BG, T_LOOP, 110) : T_PANEL);
    }
    if (!o->len_ms) return;
    for (int i = 0; i < o->nparts; i++) put(v, r, up, o->part[i].x, top + th + 2, o->part[i].end - o->part[i].x - 1, 4, cv_mix(T_BG, phr_color(o->part[i].kind), i < o->now ? 115 : 230));
    if (o->loop_b) { put(v, r, up, o->loop_a, top - 4, o->loop_b - o->loop_a, 3, T_LOOP); put(v, r, up, o->loop_a, top - 4, 2, th + 4, T_LOOP); put(v, r, up, o->loop_b - 2, top - 4, 2, th + 4, T_LOOP); }
    if (o->plan.t[0]) for (int t = top; t < top + th; t += 6) put(v, r, up, o->plan.x, t, 2, 4, T_TEXT);
    if (o->pos != 0xffff) { put(v, r, up, now - 2, top - 2, 6, th + 4, T_BG); put(v, r, up, now, top - 3, 2, th + 6, T_HEAD); }
    for (int i = o->n; i-- > 0;) {
        int x = o->mark[i].x; uint16_t c = o->mark[i].c;
        if (o->mark[i].kind == CDJV_CUE_HOT) { put(v, r, up, x, top - 3, o->small ? 1 : 2, th + 3, c); continue; }
        int big = o->mark[i].kind == CDJV_CUE_POINT ? 6 : 4; if (x < big) x = big;
        for (int j = 0; j < big; j++) put(v, r, up, x - j, top + th + 1 + j, 2 * j + 2, 1, c);
    }
    for (int i = 0; i < 8 && deep >= 30; i++) {
        if (o->flag[i].x < 0) continue;
        const char t[2] = { (char)('A' + i), 0 }; int x = up ? r->x < CDJV_W / 2 ? r->x : r->x + r->w - LETTER : r->x + o->flag[i].x, y = up ? r->y + r->h - o->flag[i].x - LETTER : r->y;
        cv_rect(v, x, y, LETTER, LETTER, o->flag[i].c); cv_text_mid(v, x, y, LETTER, LETTER, t, T_CHIP, T_INK);
    }
}

/* ------------------------------- the digits ------------------------------- */
#define DIGIT_H(r) ((r)->h - CAP)
static int time_h(const struct cdjv_rect *r, const char *t) { return strlen(t) > 4 ? DIGIT_H(r) * 4 / 5 : DIGIT_H(r); }         /* 100 minutes and more: a little smaller */
static struct cdjv_rect frames_at(const struct cdjv_rect *r, const char *t)
{
    int h = time_h(r, t), f = h * 2 / 3, x = r->x + seg_len(t, h) + 2 * (h / 5 + 6) - seg_gap(h);
    return R(x, r->y + r->h - f, 2 * seg_w(f) + seg_gap(f), f);
}
static void time_resolve(const struct cdjv_state *s, int d, struct cls_time *t, char fr[4])
{
    const struct cdjv_deck *k = &s->deck[d];
    if (!k->loaded) { t->msg = k->loading ? 2 : 1; t->load = k->loading ? 0 : k->third ? (uint8_t)(2 + k->third) : (uint8_t)(d + 1); return; }
    t->on = 1;
    t->left = k->have & CDJV_TOTAL && k->have & CDJV_ELAPSED && k->total_ms >= k->elapsed_ms && !(s->show_elapsed >> d & 1);
    memcpy(t->t, "----", 5); memcpy(fr, "--", 3);
    if (k->have & CDJV_ELAPSED) {
        uint32_t ms = t->left ? k->total_ms - k->elapsed_ms : k->elapsed_ms, m = ms / 60000;
        put_num(put_num(t->t, m > 999 ? 999 : m, 2), ms / 1000 % 60, 2); put_num(fr, ms % 1000 * 75 / 1000, 2);
    }
    const struct cdjv_cue *c = cue_point(k);
    if (c && k->have & CDJV_POS && k->have & CDJV_PLAY && !k->playing) t->cue = (c->smp > k->pos_smp ? c->smp - k->pos_smp : k->pos_smp - c->smp) < 588;          /* it stands there: less than a frame beside it */
    if (k->have & CDJV_LOOP && k->loop_active) loop_text(t->loop, sizeof t->loop, k->have & CDJV_LOOP_BEATS ? k->loop_beats_x32 : 0);
}
static void time_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_time *t)
{
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (t->msg) {
        const char *w = t->msg == 2 ? "LOADING" : "NO SONG"; int y = r->y + CAP + DIGIT_H(r) / 2 - (t->load ? 20 : 9);
        cv_text(v, r->x, y, w, T_M, T_DIM); if (t->load) cv_text(v, r->x, y + 26, t->load == 4 ? "BROWSE, THEN SHIFT + LOAD 2" : t->load == 3 ? "BROWSE, THEN SHIFT + LOAD 1" : t->load == 1 ? "BROWSE, THEN LOAD 1" : "BROWSE, THEN LOAD 2", T_S, T_DIM);
        return;
    }
    int h = time_h(r, t->t), n = (int)strlen(t->t) - 2, x = r->x, y = r->y + r->h - h, sep = h / 5 + 6; char m[4];
    word(v, word(v, word(v, x, r->y, "REMAIN", t->left, T_TEXT), r->y, "CUE", t->cue, T_CUE), r->y, t->loop[0] ? t->loop : "LOOP", t->loop[0], T_LOOP);
    copy_text(m, sizeof m, t->t, (size_t)n);
    x = seg_text(v, x, y, h, m, T_TEXT, T_GHOST) - seg_gap(h); cv_text_mid(v, x, r->y + r->h - 11, sep, 11, "M", T_CHIP, T_DIM); x += sep;
    x = seg_text(v, x, y, h, t->t + n, T_TEXT, T_GHOST) - seg_gap(h); cv_text_mid(v, x, r->y + r->h - 11, sep, 11, "S", T_CHIP, T_DIM);
    const struct cdjv_rect f = frames_at(r, t->t);              /* and F behind the frames, as on such a player */
    if (f.x + f.w + sep <= r->x + r->w) cv_text_mid(v, f.x + f.w, r->y + r->h - 11, sep, 11, "F", T_CHIP, T_DIM);
}
static void tempo_resolve(const struct cdjv_deck *k, struct cls_tempo *t)
{
    if (!k->loaded) return;
    t->on = 1; t->hidden = k->hide != 0; if (k->have & CDJV_RANGE) t->range = k->range;
    if (k->hide || !(k->have & CDJV_PITCH) || k->pitch_x100 <= -100000 || k->pitch_x100 >= 100000) return;
    uint32_t a = (uint32_t)(k->pitch_x100 < 0 ? -k->pitch_x100 : k->pitch_x100); char *p = t->t;
    *p++ = k->pitch_x100 < 0 ? '~' : '+'; p = put_num(p, a / 100, 1); if (a < 10000) *p++ = '.';
    if (a < 1000) put_num(p, a % 100, 2); else if (a < 10000) put_num(p, a / 10 % 10, 1);
}
static void tempo_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_tempo *t)
{
    int h = DIGIT_H(r) * 2 / 3, x; char n[8];
    if (h < 34) h = DIGIT_H(r);
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!t->on) return;
    x = word(v, r->x, r->y, "TEMPO", 1, T_DIM);
    if (t->range == 100) word(v, x, r->y, "WIDE", 1, T_TEXT);
    else if (t->range) { put_num(n, t->range, 1); cv_rect(v, x, r->y + 4, 8, 2, T_TEXT); cv_rect(v, x + 3, r->y + 1, 2, 8, T_TEXT); cv_rect(v, x, r->y + 10, 8, 1, T_TEXT); word(v, x + 11, r->y, n, 1, T_TEXT); }
    if (t->hidden) { cv_text(v, r->x, r->y + CAP + 6, "HIDDEN", T_S, T_DIM); return; }
    x = seg_text(v, r->x, r->y + r->h - h, h, t->t[0] ? t->t : " ---", T_TEXT, T_GHOST);
    cv_text(v, x, r->y + r->h - cv_text_h(T_S), "%", T_S, T_DIM);
}
static void bpm_resolve(const struct cdjv_deck *k, struct cls_bpm *b)
{
    if (!k->loaded) return;
    b->on = 1; b->hidden = k->hide || k->no_bpm; b->master = k->have & CDJV_MASTER && k->master; b->sync = k->have & CDJV_SYNC && k->sync;
    uint32_t t = k->bpm_x100 / 10 + (k->bpm_x100 % 10 >= 5); char n[12];
    if (b->hidden || !(k->have & CDJV_BPM) || !t || t > 9999) return;
    put_num(n, t / 10, 1); int pad = 3 - (int)strlen(n);
    for (int i = 0; i < 3; i++) b->whole[i] = i < pad ? ' ' : n[i - pad];
    put_num(b->part, t % 10, 1);
}
static void bpm_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_bpm *b)
{
    int h = DIGIT_H(r), f = h * 2 / 3, y = r->y + r->h - h, x; uint16_t c = b->master ? T_MASTER : T_TEXT;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!b->on) return;
    word(v, word(v, word(v, r->x, r->y, "BPM", 1, T_DIM), r->y, "MASTER", b->master, T_MASTER), r->y, "SYNC", b->sync, T_TEXT);
    if (b->hidden) { cv_text(v, r->x, r->y + CAP + 6, "HIDDEN", T_S, T_DIM); return; }
    x = seg_text(v, r->x, y, h, b->whole[0] ? b->whole : "---", c, T_GHOST);
    if (b->part[0]) seg_text(v, seg_text(v, x, y, h, ".", c, T_GHOST) - seg_gap(h) + seg_gap(f), y + h - f, f, b->part, c, T_GHOST);
}
static void key_resolve(const struct cdjv_state *s, const struct cdjv_deck *k, const struct cdjv_rect *r, struct cls_key *v)
{
    if (!k->loaded) return;
    v->on = 1; v->quantize = k->have & CDJV_QUANTIZE && k->quantize; v->mtempo = k->have & CDJV_MTEMPO && k->master_tempo;
    v->fits = s->extra & CDJV_X_KEY && s->key_fits && !(k->have & CDJV_MASTER && k->master);
    if (!(k->have & CDJV_KEY)) return;
    copy_text(v->key, sizeof v->key, k->key, sizeof k->key);
    for (char *p = v->key; cv_text_w(v->key, T_M) > r->w - (r->w > 100 ? 60 : 0) && *p; p++) if (*p == '/' && p != v->key) memset(p, 0, (size_t)(v->key + sizeof v->key - p));       /* the first name */
}
static void key_draw(struct cv *v, const struct cdjv_rect *r, const struct cls_key *k)
{
    int wide = r->w > 100, font = !wide && r->h < 50 ? T_M : cv_text_w(k->key, T_KEY) <= r->w - (wide ? 60 : 0) ? T_KEY : T_M, right = r->x + r->w;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!k->on) return;
    int y = wide ? r->y + r->h - 11 : r->y + 1, at = wide ? r->x : right - 11 - cv_text_w("Q", T_CHIP) - cv_text_w("MT", T_CHIP);
    word(v, word(v, at, y, "Q", k->quantize, T_TEXT), y, "MT", k->mtempo, T_TEXT);
    cv_text(v, right - cv_text_w(k->key, font), r->y + r->h - cv_text_h(font) - (wide ? 0 : 3), k->key, font, k->fits ? T_OK : T_TEXT);
}

/* -------------------------------- a frame --------------------------------- */
struct frame { struct cdjv_canvas *c; struct cv *v; int full; };
static int begin(const struct frame *f, void *last, const void *now, size_t n, const struct cdjv_rect *r)      /* as in cdjview_draw.c */
{
    int same = !f->full && !memcmp(last, now, n);
    memcpy(last, now, n);
    if (same || !r->w || !r->h) return 0;
    f->v->x0 = r->x; f->v->y0 = r->y; f->v->x1 = r->x + r->w; f->v->y1 = r->y + r->h;
    if (!f->full) cdjv_changed(f->c, *r);
    return 1;
}
static void ring_step(const struct frame *f, const struct cdjv_deck *k, const struct cdjv_rect *r, struct cls_ring *was)
{
    struct cls_ring g, same; struct cdjv_rect box = *r; memset(&g, 0, sizeof g); ring_resolve(k, &g); same = *was; same.at = g.at;
    if (!f->full && !memcmp(&same, &g, sizeof g)) {             /* only the mark moved: the box round both places */
        struct cdjv_rect a = mark_box(r, was->at), b = mark_box(r, g.at); int x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y, x1 = (a.x > b.x ? a.x : b.x) + a.w, y1 = (a.y > b.y ? a.y : b.y) + a.h;
        if (x0 < r->x) x0 = r->x;
        if (y0 < r->y) y0 = r->y;
        if (x1 > r->x + r->w) x1 = r->x + r->w;
        if (y1 > r->y + r->h) y1 = r->y + r->h;
        box = R(x0, y0, x1 - x0, y1 - y0);
    }
    if (begin(f, was, &g, sizeof g, &box)) ring_draw(f->v, r, &g);
}
static void bar_step(const struct frame *f, const struct cdjv_state *s, int d, const struct cdjv_rect *r, int up, struct cls_bar *was, struct over_cols *q)
{
    struct cls_bar b, same = *was; struct cdjv_rect box = *r; memset(&b, 0, sizeof b);
    bar_resolve(s, d, r, up, q, &b); int from = same.o.pos, to = b.o.pos; same.o.pos = b.o.pos;
    if (!f->full && !memcmp(&same, &b, sizeof b) && from != 0xffff && to != 0xffff) {          /* only the place moved */
        int n = up ? r->h : r->w, lo = (from < to ? from : to) - STEP, hi = (from < to ? to : from) + STEP + 2;
        if (lo < 0) lo = 0;
        if (hi > n) hi = n;
        box = up ? R(r->x, r->y + r->h - hi, r->w, hi - lo) : R(r->x + lo, r->y, hi - lo, r->h);
    }
    if (begin(f, was, &b, sizeof b, &box)) bar_draw(f->v, r, up, &b);
}
void cls_pane(const struct cdjv_state *s, int i, int d, struct cdjv_canvas *c, struct cv *v, struct cls_shown *o, struct over_cols *q, int full)
{
    struct place p; const struct frame f = { c, v, full }; const struct cdjv_deck *k = &s->deck[d]; int both = s->layout == CDJV_DOUBLE || s->layout == CDJV_SINGLE;
    place_of(s->layout, i, s->extra, &p);
    if (p.meter.w) {                                            /* STACKED, VERTICAL: deck 1's stands, deck 2's moves beside it, each on its own half */
        struct cls_beat b[2]; beats_resolve(s, both ? d : 1, p.up ? p.meter.h : p.meter.w - (both ? MARK_W : 0), b);
        if (both) { if (begin(&f, o->beat, b, sizeof b, &p.meter)) pair_draw(v, &p.meter, b); }
        else if (begin(&f, o->beat, &b[d], sizeof *b, &p.meter)) beats_draw(v, &p.meter, p.up, &b[d]);
    }
    ring_step(&f, k, &p.ring, &o->ring);
    struct cls_time t; char fr[4] = ""; memset(&t, 0, sizeof t); time_resolve(s, d, &t, fr);
    if (begin(&f, &o->time, &t, sizeof t, &p.time)) { time_draw(v, &p.time, &t); memset(o->fr, 0, sizeof o->fr); }          /* over the frames as well */
    if (t.on) { struct cdjv_rect r = frames_at(&p.time, t.t); if (begin(&f, o->fr, fr, sizeof fr, &r)) { cv_rect(v, r.x, r.y, r.w, r.h, T_BG); seg_text(v, r.x, r.y, r.h, fr, T_TEXT, T_GHOST); } }
    struct cls_tempo te; memset(&te, 0, sizeof te); tempo_resolve(k, &te); if (begin(&f, &o->tempo, &te, sizeof te, &p.tempo)) tempo_draw(v, &p.tempo, &te);
    struct cls_bpm b; memset(&b, 0, sizeof b); bpm_resolve(k, &b); if (begin(&f, &o->bpm, &b, sizeof b, &p.bpm)) bpm_draw(v, &p.bpm, &b);
    struct cls_key kv; memset(&kv, 0, sizeof kv); key_resolve(s, k, &p.key, &kv); if (begin(&f, &o->key, &kv, sizeof kv, &p.key)) key_draw(v, &p.key, &kv);
    bar_step(&f, s, d, &p.bar, p.up, &o->bar, q);
}
void cls_deck(const struct cdjv_state *s, int d, int n, int tone, const struct cdjv_rect *lane, const struct cdjv_rect *whole, int up, struct cdjv_canvas *c, struct cv *v, struct cls_shown *o, struct over_cols *q, int full)
{
    enum { UP_RING = 104, UP_ROW = 44 };          /* four decks beside each other: a smaller ring, so that the beats have room */
    const struct frame f = { c, v, full }; int r = !up ? lane->h : lane->w < UP_RING + 12 + UP_ROW ? lane->w - 12 - UP_ROW : UP_RING;
    const struct cdjv_rect ring = R(lane->x, up ? lane->y + (lane->h - r) / 2 : lane->y, r, r), row = up ? R(lane->x + r + 12, lane->y, lane->w - r - 12, lane->h) : R(lane->x + r + 12, lane->y, lane->w - r - 16, lane->h);
    ring_step(&f, &s->deck[d], &ring, &o->ring);
    if (s->extra & CDJV_X_METER) { struct cls_beat b[2]; beats_resolve(s, d, up ? row.h : row.w, b); b[1].deck = (uint8_t)n; b[1].tone = (uint8_t)tone; if (begin(&f, o->beat, &b[1], sizeof *b, &row)) beats_draw(v, &row, up, &b[1]); }
    if (whole->w) { const struct cdjv_rect r = up ? R(whole->x + 21, whole->y, 32, whole->h) : *whole; bar_step(&f, s, d, &r, up, &o->bar, q); }
}
