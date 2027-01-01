/* kart_draw.c -- ExtendRR: RR Arcade, RACERR: the picture: one view for one player, two side by side for two.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A dark road with edges of light. It brightens with the song: a breakdown is dim, a drop is lit from all sides.
 * The middle of each view belongs to the road; what a player reads is at the top and in the lower corners.
 */
#define FK_SMALL
#include "kart.h"
#include "arc_gfx.h"
#include "kart_rows.h"
#include "kart_look.h"

#define F(v) ((float)(v))
#define NEAR_MM 2500.f                    /* nothing nearer than this to the eye is drawn */
#define ROWS 60                           /* rows of the road that are drawn: each piece near, every fourth far */

struct row { float x, y, s, half, top; int32_t i; uint8_t seen; };        /* middle and height on the screen, units a mm, half width in units; top: a hill up to here hides what is lower */
struct view {
    struct arc_canvas *c; const struct ka_game *g; const struct ka_kart *k; int p, n;
    float x0, w, mid, sky, f, up, back;   /* left edge, width, middle, horizon; the lens; height and distance of the eye, mm */
    float cam_x, cam_y, cam_z, beat, bass, glow; arc_rgb edge, line; int map; struct row r[ROWS];      /* map: 0 none, 1 at its right, 2 at its left */
};
static const arc_rgb PART[5][2] = {       /* the road's edge, and the lines across it */
    { 0x28c8ff, 0x7c54ff }, { 0x4a5aa8, 0x39427a }, { 0xffa53a, 0xff5a7a }, { 0xff2e94, 0x28e6ff }, { 0x8f9cc4, 0x4a5574 } };
static const arc_rgb ON_LINE[5] = { 0x28c8ff, 0x4a5aa8, 0xffa53a, 0xff2e94, 0x8f9cc4 };      /* the first of each: the song's line at the bottom */
static const arc_rgb TRACK[KA_TRACKS][2] = { { 0x28c8ff, 0x7c54ff }, { 0xff7a3a, 0xff2e94 }, { 0x3df0a0, 0x2f8fff }, { 0xffce40, 0x7c54ff } };

static arc_rgb tint(const struct ka_game *g, int who) { return ka_colour[ka_coat(g, who)]; }
static float height_at(const struct ka_game *g, float z) { int32_t i = (int32_t)(z / KA_SEG); float f = z / KA_SEG - F(i); return arc_lerp(F(ka_at(g, i)->y), F(ka_at(g, i + 1)->y), f) * 10; }

/* The road as rows on the screen, from near to far */
static void look_ahead(struct view *v, int most)
{
    int32_t i = (int32_t)(v->cam_z / KA_SEG); float part = v->cam_z / KA_SEG - F(i), x = 0, dx = -F(ka_at(v->g, i)->curve) * part * 2, top = 1000; int n = 0;
    for (int a = 0, by = 1; a < most && n < ROWS; a += by) {
        const struct ka_seg *s = ka_at(v->g, i + a); float dz = (F(a) - part) * KA_SEG; struct row *r = &v->r[n];
        by = a < 28 ? 1 : a < 60 ? 2 : 4;
        if (dz < NEAR_MM) { r->s = v->f / NEAR_MM; if (a) dz = NEAR_MM; } else r->s = v->f / dz;
        r->x = v->mid + (x - v->cam_x) * r->s; r->y = v->sky + (v->cam_y - F(s->y) * 10) * r->s; r->half = F(s->half) * 100 * r->s; r->i = i + a;
        r->seen = r->y < top - .05f; if (r->seen) top = r->y; r->top = top;
        n++;
        for (int b = 0; b < by; b++) { x += dx; dx += F(ka_at(v->g, i + a + b)->curve) * 2; }
    }
    v->n = n;
}
/* A place on the road: false = behind the eye, too far or behind a hill */
static int spot(const struct view *v, float z, float x, float *sx, float *sy, float *s)
{
    float dz = z - v->cam_z, t; int32_t i = (int32_t)(z / KA_SEG); int n = i - v->r[0].i;
    if (dz < NEAR_MM || n < 0) return 0;
    if (n >= 28) n = n < 60 ? 28 + (n - 28) / 2 : 44 + (n - 60) / 4;
    if (n + 1 >= v->n) return 0;
    const struct row *a = &v->r[n], *b = a + 1; if (!a->seen && !b->seen) return 0;
    t = arc_clamp((z - F(a->i) * KA_SEG) / F((b->i - a->i) * KA_SEG), 0, 1);
    *s = v->f / dz;                                                       /* between two rows: not straight on the screen, but in depth */
    { float ax = v->mid + (a->x - v->mid) / a->s * *s, bx = v->mid + (b->x - v->mid) / b->s * *s, ay = v->sky + (a->y - v->sky) / a->s * *s, by = v->sky + (b->y - v->sky) / b->s * *s; *sx = arc_lerp(ax, bx, t) + x * *s; *sy = arc_lerp(ay, by, t); }
    return 1;
}
/* Between two rows: how far down the screen a share a of the way along the road is */
static float deep(const struct row *r, const struct row *q, float a) { float s = 1 / arc_lerp(1 / r->s, 1 / q->s, a); return r->s - q->s > 1e-9f ? (s - r->s) / (q->s - r->s) : a; }
static int32_t whole_z(const struct ka_game *g, const struct ka_kart *me, int32_t z)      /* a mat lies on every lap */
{
    int32_t n = g->lap_len; if (g->song || n <= 0) return z;
    z = me->z - 8000 + ((z - me->z + 8000) % n + n) % n; return z;
}

/* The road and its edges one screen row at a time, from far to near. Rows of one colour cost next to nothing; a shape as big as the
 * road costs as much as the whole screen */
static void tarmac(const struct view *v)
{
    int per = v->g->song ? v->g->s.per_beat : 4; const arc_rgb GRASS = 0x070912, DARKER = 0x141a30, LIGHTER = 0x1b2342; const float k2 = v->c->k; const uint32_t edge = spread(to565(v->edge)); const unsigned shine = alpha32(90 + (int)(165 * v->glow));
    for (int n = v->n - 2; n >= 0; n--) {
        const struct row *r = &v->r[n], *q = r + 1; int32_t at = r->i, len = q->i - at, beat = at - at % per; float low = r->top < 240 ? r->top : 240; int first = (int)(q->y * 2 + .5f), last = (int)(low * 2 + .5f), one = beat / per % 4 == 0;
        float fade = arc_clamp(1.1f - F(n) / 44, 0, 1), k = r->y > q->y ? 1 / (r->y - q->y) : 0, l0 = 1, l1 = 0, xa, ha, ea; arc_rgb road = len > 1 ? arc_mix(DARKER, LIGHTER, .5f) : at & 2 ? LIGHTER : DARKER;
        if (beat + (len > 1 ? per : 0) < at + len && (beat == at || len > 1) && n < 46) { l0 = r->y; l1 = arc_lerp(r->y, q->y, deep(r, q, one ? .22f : .13f)); }        /* a line on every beat, brighter on the one */
        { float t = arc_clamp((r->y - F(first) / 2) * k, 0, 1); xa = arc_lerp(r->x, q->x, t); ha = arc_lerp(r->half, q->half, t); ea = arc_lerp(r->s, q->s, t) * 420; }
        for (int y = first; y < last; y++) {
            float yy = F(y) / 2, t = arc_clamp((r->y - yy - .5f) * k, 0, 1), xb = arc_lerp(r->x, q->x, t), hb = arc_lerp(r->half, q->half, t), eb = arc_lerp(r->s, q->s, t) * 420, cover = 0; arc_rgb col = road;
            if (l0 > l1) cover = arc_clamp(((l0 < yy + .5f ? l0 : yy + .5f) - (l1 > yy ? l1 : yy)) * 2, 0, 1) * fade;
            if (cover > .02f) { arc_rect(v->c, v->x0, yy, v->w, .5f, arc_mix(GRASS, v->line, .11f * cover), 255); col = arc_mix(road, v->line, cover * (one ? .55f : .28f) * (.6f + .4f * v->glow)); }
            arc_rect(v->c, (xa + xb - ha - hb) / 2, yy, ha + hb, .5f, col, 255);
            if (eb * k2 < .35f) eb = .35f / k2;                           /* a far edge is thin but there */
            fk_strip(v->c, y, (xa - ha - ea) * k2, (xb - hb - eb) * k2, (xa - ha) * k2, (xb - hb) * k2, edge, shine); fk_strip(v->c, y, (xa + ha) * k2, (xb + hb) * k2, (xa + ha + ea) * k2, (xb + hb + eb) * k2, edge, shine);
            xa = xb; ha = hb; ea = eb;
        }
    }
}
static void road(const struct view *v)
{
    arc_rect(v->c, v->x0, v->sky, v->w, 240 - v->sky, 0x070912, 255); tarmac(v);
    for (int n = v->n - 2; n >= 0; n--) {
        const struct row *r = &v->r[n], *q = r + 1; const struct ka_seg *s = ka_at(v->g, r->i);
        if (!r->seen && !q->seen) continue;
        if (s->what & KW_LINE && r->y - q->y < 1.5f) arc_rect(v->c, r->x - r->half, q->y, r->half * 2, r->y - q->y, ARC_INK, 120);         /* far away its squares run together */
        else if (s->what & KW_LINE) for (int j = 0; j < 12; j++) for (int e = 0; e < 2; e++) {
            float u0 = F(j) / 6 - 1, u1 = u0 + 1.f / 6, a = deep(r, q, F(e) * .5f), b = deep(r, q, F(e) * .5f + .5f), xa = arc_lerp(r->x, q->x, a), ha = arc_lerp(r->half, q->half, a), ya = arc_lerp(r->y, q->y, a), xb = arc_lerp(r->x, q->x, b), hb = arc_lerp(r->half, q->half, b), yb = arc_lerp(r->y, q->y, b);
            if ((j + e) & 1) continue;
            fk_quad(v->c, yb, xb + u0 * hb, xb + u1 * hb, ya, xa + u0 * ha, xa + u1 * ha, ARC_INK, 235);
        }
        if (s->what & KW_PAD && n < 56) for (int j = 0; j < 2; j++) {     /* two arrows */
            static const float A[4] = { 0, .26f, .3f, .56f }; float px[4], py[4], pw[4], lane = F((s->what & KW_LANE) - 1) * .58f;      /* back, back of the tip, front, tip */
            if (!j) {                                                     /* its plate, with a bright rim: gold is good, from far away too */
                float w0 = r->s * 1650, w1 = q->s * 1650, x0 = r->x + lane * r->half, x1 = q->x + lane * q->half, e = arc_clamp(r->s * 160, .5f, 3); int far = r->y - q->y < 2;
                if (far) { arc_rect(v->c, (x0 + x1 - w0 - w1) / 2, q->y, w0 + w1, r->y - q->y, ARC_GOLD, 255); break; }
                fk_quad(v->c, q->y, x1 - w1, x1 + w1, r->y, x0 - w0, x0 + w0, 0x3a2c10, 255); fk_quad(v->c, q->y, x1 - w1 - e, x1 - w1, r->y, x0 - w0 - e, x0 - w0, ARC_GOLD, 255); fk_quad(v->c, q->y, x1 + w1, x1 + w1 + e, r->y, x0 + w0, x0 + w0 + e, ARC_GOLD, 255);
            }
            if (r->y - q->y < 3) break;
            for (int e = 0; e < 4; e++) { float t = deep(r, q, arc_clamp(A[e] + F(j) * .42f, 0, 1)); px[e] = arc_lerp(r->x, q->x, t) + lane * arc_lerp(r->half, q->half, t); py[e] = arc_lerp(r->y, q->y, t); pw[e] = arc_lerp(r->s, q->s, t) * 1100; }
            /* the arrow from top to bottom: its tip, what is solid, and its two legs around the notch */
            float t = py[0] - py[2] > .1f ? (py[1] - py[2]) / (py[0] - py[2]) : 0, wl = arc_lerp(px[2] - pw[2], px[0] - pw[0], t), wr = arc_lerp(px[2] + pw[2], px[0] + pw[0], t); int gold = 170 + (int)(85 * v->bass);
            fk_quad(v->c, py[3], px[3], px[3], py[2], px[2] - pw[2], px[2] + pw[2], ARC_GOLD, gold); fk_quad(v->c, py[2], px[2] - pw[2], px[2] + pw[2], py[1], wl, wr, ARC_GOLD, gold);
            fk_quad(v->c, py[1], wl, px[1], py[0], px[0] - pw[0], px[0] - pw[0], ARC_GOLD, gold); fk_quad(v->c, py[1], px[1], wr, py[0], px[0] + pw[0], px[0] + pw[0], ARC_GOLD, gold);
        }
    }
}

/* Upright or level lines: on whole pixels, for a twentieth of what a free line costs */
static void post(const struct view *v, float x, float y, float h, float w, arc_rgb col, int alpha) { arc_rect(v->c, x - w / 2, y - h, w, h, col, alpha); }
static void beam(const struct view *v, float x0, float x1, float y, float w, arc_rgb col, int alpha) { arc_rect(v->c, x0, y - w / 2, x1 - x0, w, col, alpha); }

/* What stands beside and on the road, from far to near */
static void things(const struct view *v)
{
    const struct ka_game *g = v->g; float x, y, s, said_x = 0; int done = 0, talks = -1, per = g->song ? g->s.per_beat * 2 : 8;
    for (int j = 0, best = 60000; j < g->karts; j++) { int d = fk_abs(ka_place(g, g->k[j].z) - ka_place(g, v->k->z)); if (g->players == 2) { int o = fk_abs(ka_place(g, g->k[j].z) - ka_place(g, g->k[!v->p].z)); if (o < d || (o == d && v->p)) continue; }          /* only to whom it is said */
        if (g->k[j].said && g->k[j].say_t < 2300 && d < best && !v->k->done) { best = d; talks = j; } }           /* one voice at a time: the nearest */
    for (int n = v->n - 2; n >= 0; n--) {
        const struct row *r = &v->r[n]; const struct ka_seg *a = ka_at(g, r->i); int part = g->song ? a->what >> KW_PART : KR_GROOVE; float fade = arc_clamp(1.15f - F(n) / 50, 0, 1);
        if (r->seen && r->i % per == 0) for (int j = -1; j < 2; j += 2) {                          /* lamps; in a drop they close over the road */
            float px = r->x + F(j) * (r->half + 1700 * r->s), h = (part == KR_DROP ? 5200 : part == KR_BREAK ? 1200 : 2300) * r->s;
            if (px < v->x0 - 4 || px > v->x0 + v->w + 4) { if (part != KR_DROP) continue; }
            post(v, px, r->y, h, arc_clamp(150 * r->s, .5f, 4), v->edge, (int)(230 * fade)); if (part != KR_DROP) arc_disc(v->c, px, r->y - h, arc_clamp(260 * r->s, .7f, 7), arc_mix(v->edge, 0xffffff, .5f), (int)(255 * fade));
            else if (j > 0) beam(v, 2 * r->x - px, px, r->y - h, arc_clamp(150 * r->s, .5f, 4), v->line, (int)(230 * fade));
        }
        if (r->seen && a->what & KW_BOX && n < 56 && r->i * KA_SEG > v->k->z - 400) for (int j = -1; j < 2; j++) ka_record(v->c, r->x + F(j) * .58f * r->half, r->y, r->s * 1000, v->beat + F(j) * .7f, 0xb79cff, 255);
        if (r->seen && a->what & KW_LINE && n < 56) {
            float h = 4600 * r->s, e = r->half + 900 * r->s, w = arc_clamp(200 * r->s, .5f, 5); int al = (int)(255 * arc_clamp((r->y - 5500 * r->s - 30) / 14, 0, 1));         /* the gate; gone before it stands over place and lap */
            arc_rect(v->c, r->x - e, r->y - h - 900 * r->s, e * 2, 900 * r->s, 0x10142a, al); beam(v, r->x - e, r->x + e, r->y - h, arc_clamp(120 * r->s, .5f, 4), v->edge, al); post(v, r->x - e, r->y, h, w, v->edge, al); post(v, r->x + e, r->y, h, w, v->edge, al);
            if (r->s * 1000 > 2.5f && al) arc_word(v->c, r->x, r->y - h - 450 * r->s, 560 * r->s, ARC_MID, g->phase == KP_RACE && (g->song || v->k->lap >= g->laps) ? "FINISH" : "START", ARC_INK, al, 0);
        }
        for (int j = 0; j < g->karts; j++) {                              /* the karts of this row */
            const struct ka_kart *k = &g->k[j]; int32_t kz = k->z; if (k == v->k || done >> j & 1) continue;
            if (!g->song && kz - v->k->z > g->lap_len / 2) kz -= g->lap_len; else if (!g->song && v->k->z - kz > g->lap_len / 2) kz += g->lap_len;
            if (kz / KA_SEG < r->i || !spot(v, F(kz), F(k->x), &x, &y, &s)) continue;
            done |= 1 << j; s *= 1000; if (s < 1.2f) { arc_disc(v->c, x, y - 1, 1, tint(g, k->who), 255); continue; }
            ka_look(v->c, k->who, ka_coat(g, k->who), x, y, s, F(k->steer) / 900 + F(ka_at(g, k->z / KA_SEG)->curve) / 130, F(k->spin) / 450, (k->boost > 0) * KL_BOOST | (k->spin > 0 || k->slow > 0) * KL_BRAKE);
            if (k->boost > 0 && s > 4) ka_flame(v->c, x, y, s, F(k->boost > 800 ? 800 : k->boost) / 800, v->beat);
            if (k->who == KA_LARRY && k->wait > 0 && s > 4) { arc_arc(v->c, x, y - 1.9f * s, .32f * s, .1f * s, v->beat / 2, v->beat / 2 + .7f, ARC_INK, 255); }
            if (j == talks) { said_x = x; }
        }
        for (int j = 0; j < KA_MATS; j++) if (g->mat[j].on) { int32_t mz = whole_z(g, v->k, g->mat[j].z); if (mz / KA_SEG != r->i || !spot(v, F(mz), F(g->mat[j].x), &x, &y, &s)) continue; s *= 1000; arc_oval(v->c, x, y, .95f * s, .3f * s, 0x05060b, 255); arc_hoop(v->c, x, y, .95f * s, .3f * s, .1f * s, tint(g, g->k[g->mat[j].from].who), 255); }
    }
    if (said_x > 0) {                                                     /* what a rival says stands in the sky, over them: it never covers the road */
        const struct ka_kart *k = &g->k[talks]; const char *t = ka_says[k->who][k->said - 1]; float w = arc_text_w(ARC_T11, t) / 2 + 4, tx = arc_clamp(said_x, v->x0 + w + 3 + (v->map > 1 ? 30 : 0), v->x0 + v->w - w - 3 - (v->map == 1 ? g->players == 2 ? 30 : 64 : 0)), px = arc_clamp(said_x, tx - w + 6, tx + w - 6), in = arc_ease(F(k->say_t) / 140); const float tip[] = { px - 3, 49, px + 3, 49, px, 54 };
        arc_round(v->c, tx - w, 38, w * 2, 11.5f, 3, 0x05060b, (int)(230 * in)); arc_poly(v->c, tip, 3, ka_colour[k->who], (int)(255 * in)); arc_text(v->c, tx, 44, ARC_T11, ARC_MID, t, ka_colour[k->who], (int)(255 * in));
    }
}

static void my_kart(const struct view *v)
{
    const struct ka_kart *k = v->k; float x, y, s, q = v->beat - F((int)v->beat), hop = (1 - q) * (1 - q) * (.02f + .06f * v->bass), lean = F(k->steer) / 1100 + F(ka_at(v->g, k->z / KA_SEG)->curve) / 130 * arc_clamp(F(k->v) / 20000, 0, 1), turn = F(k->spin) / 450;
    if (!spot(v, F(k->z), F(k->x), &x, &y, &s)) return;
    s *= 1000;
    if (k->drifts) {                                                      /* sparks from the outer wheel; gold = let go now */
        float side = k->drifts == 2 ? -1 : 1, wx = x + side * 1.05f * s; arc_rgb col = k->drift >= 1000 ? ARC_GOLD : k->drift >= 300 ? ARC_DECK1 : ARC_SOFT; lean += side * -.7f; ka_smoke(v->c, x, y, s, (int)side, v->beat);
        for (int i = 0; i < 4; i++) { float t = v->beat * 5 + F(i) * .27f, l = t - F((int)t); arc_line(v->c, wx + side * l * .5f * s, y - l * (.15f + .16f * F(i)) * s, wx + side * (l + .22f) * .6f * s, y - (l + .2f) * (.15f + .16f * F(i)) * s, .06f * s, col, (int)(255 * (1 - l))); }
    }
    ka_look(v->c, k->who, ka_coat(v->g, k->who), x, y - hop * s, s, lean, turn, (v->g->players == 1) * KL_SMOOTH | (k->boost > 0) * KL_BOOST | (k->lit || k->spin > 0 || k->slow > 0) * KL_BRAKE);         /* it turns into bends and hops a little on the kick */
    if (k->boost > 0) ka_flame(v->c, x, y - hop * s, s, F(k->boost > 800 ? 800 : k->boost) / 800, v->beat);
    if (k->drifts) { arc_arc(v->c, x, y - .5f * s, 1.5f * s, 1.6f, .375f, .625f, 0x2a3047, 255); arc_arc(v->c, x, y - .5f * s, 1.5f * s, 1.6f, .625f - .25f * F(k->drift) / 1000, .625f, k->drift >= 1000 ? ARC_GOLD : k->drift >= 300 ? ARC_DECK1 : ARC_SOFT, 255); }
    if (k->slow > 0) for (int i = 0; i < 3; i++) arc_arc(v->c, x, y - 1.1f * s, (.5f + F(i) * .22f) * s, .06f * s, .85f, 1.15f, 0xff4a3d, 220 - i * 60);
}

static const char *const WORD[KS_WORDS] = { "", "ROCKET START", "ON THE BEAT", "DRIFT", "", "SLIPPED", "AIRHORN", "LEECHED", "IN THE LEAD", "LAST LAP", "BREAKDOWN", "BUILD-UP", "DROP", "TOWED BY THE TEMPO", "LAST METRES", "GOOD SHIFT" };
char *ka_clock(char *o, int32_t ms) { *o++ = (char)('0' + ms / 60000 % 10); *o++ = ':'; *o++ = (char)('0' + ms / 10000 % 6); *o++ = (char)('0' + ms / 1000 % 10); *o++ = '.'; *o++ = (char)('0' + ms / 100 % 10); *o = 0; return o; }

static void paint_item(struct arc_canvas *c, int item) { arc_disc(c, 16, 16, 15, 0x0a0c16, 235); ka_item(c, item, 16, 16, 13, .25f); }
/* How fast, in km/h; the ring: how far this gear is used. The kart changes gears by itself. Beside it the TEMPO slider: ka_tempo() */
static void speedo(const struct view *v)
{
    const struct ka_game *g = v->g; const struct ka_kart *k = v->k; float x = v->x0 + 25, y = 206, r = 19, rev = F(ka_revs(k, ka_full(g))) / 1000; char t[8];
    arc_disc(v->c, x, y, r + 3, 0x05060b, 215);
    arc_arc(v->c, x, y, r, 3, .625f, 1.375f, 0x2a3047, 255);
    if (rev > .02f) arc_arc(v->c, x, y, r, 3, .625f, .625f + .75f * (rev > 1 ? 1 : rev), v->edge, 255);
    *arc_num(t, k->v * 36 / 10000) = 0; arc_text(v->c, x, y - 2, ARC_T16, ARC_MID, t, ARC_INK, 255);
    t[0] = (char)('0' + (k->gear ? k->gear : 1)); t[1] = 0; arc_text(v->c, x, y + 12, ARC_T11, ARC_MID, t, ARC_SOFT, 255);
}
static void read_out(const struct view *v)
{
    static const char *const TH[7] = { "", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH" };
    const struct ka_game *g = v->g; const struct ka_kart *k = v->k; float l = v->x0 + 8, r = v->x0 + v->w - 8, in_l = l + (v->map == 2 ? 32 : 0), in_r = r - (v->map == 1 && g->players == 2 ? 32 : 0); char t[24], *e; arc_rgb col = tint(g, k->who);
    if (g->phase == KP_RACE && !k->done) {
        speedo(v);
        arc_word(v->c, in_l, 17, 16, ARC_LEFT, TH[k->place], k->place == 1 ? ARC_GOLD : col, 255, .12f);
        if (!g->song) { e = arc_cat(t, "LAP "); *e++ = (char)('0' + fk_clamp(k->lap, 1, g->laps)); *e++ = '/'; *e++ = (char)('0' + g->laps); *e = 0; arc_word(v->c, in_r, 13, 8, ARC_RIGHT, t, ARC_INK, 255, .12f); ka_clock(t, g->t); arc_text(v->c, in_r, 26, ARC_T11, ARC_RIGHT, t, ARC_SOFT, 255); }
        if (k->item) { float in = arc_ease(F(k->item_t) / 200), x = r - 13, y = 211; const struct arc_sprite *it = arc_sprite(v->c, 0x4b410000u + k->item, 32, 32, paint_item, k->item);
            if (!it) { arc_disc(v->c, x, y, 15 * in, 0x0a0c16, 235); ka_item(v->c, k->item, x, y, 13 * in, .25f); } else if (in < 1) arc_put_zoom(v->c, it, x, y, in, 255, 0); else arc_put(v->c, it, x, y, 255, 0);
            arc_ring(v->c, x, y, 15 * in, 1.3f, col, 255); if (k->item_t < 2500) arc_text(v->c, x - 20, y, ARC_T11, ARC_RIGHT, ka_items[k->item], ARC_INK, 255); }
    }
    if (k->done) { arc_word(v->c, v->mid, 16, 9, ARC_MID, "FINISH", ARC_INK, 255, .12f); arc_word(v->c, v->mid, 50, 34, ARC_MID, TH[k->place], k->place == 1 ? ARC_GOLD : col, 255, .12f); ka_clock(t, k->done); arc_text(v->c, v->mid, 78, ARC_T16, ARC_MID, t, ARC_INK, 255); }
    else if (k->say && *WORD[k->say]) { float in = arc_ease(F(k->say_t) / 140), h = v->w > 250 ? 11 : arc_word_w(10, WORD[k->say]) > v->w - 20 ? 7 : 10; arc_word(v->c, v->mid, 66 - (1 - in) * 5, h, ARC_MID, WORD[k->say], k->say == KS_SLIP || k->say == KS_HORN || k->say == KS_LEECHED ? 0xff4a3d : k->say == KS_BEAT || k->say == KS_DROP || k->say == KS_SHIFT ? ARC_GOLD : ARC_INK, (int)(255 * in * arc_clamp(F(1700 - k->say_t) / 300, 0, 1)), .12f); }
}

static void one_view(struct arc_canvas *c, const struct ka_game *g, const struct arc_music *m, int p, float beat)
{
    struct view v; const struct ka_kart *k = &g->k[p]; int two = g->players == 2, part = g->song ? g->s.part : KR_GROOVE; float push = arc_clamp(F(k->boost) / 400, 0, 1);
    v.c = c; v.g = g; v.k = k; v.p = p; v.map = g->song ? 0 : 1 + p; v.w = two ? 199 : 400; v.x0 = two && p ? 201 : 0; v.mid = v.x0 + v.w / 2; v.sky = 92; v.beat = beat; v.bass = F(m->low) / 255;
    v.f = (two ? 122 : 180) * (1 - .08f * push); v.up = two ? 3500 : 2950; v.back = two ? 3850 : 4350;
    v.edge = g->song ? PART[part][0] : TRACK[g->track][0]; v.line = g->song ? PART[part][1] : TRACK[g->track][1]; v.glow = (part == KR_BREAK ? .25f : part == KR_DROP ? .8f : .55f) + .2f * v.bass;
    if (part == KR_BUILD) { int n = 0, most = g->s.per_beat * 32; while (n < most && ka_at(g, k->z / KA_SEG + n)->what >> KW_PART == KR_BUILD) n++; v.glow = .3f + .6f * (1 - F(n) / F(most)) + .1f * v.bass; }       /* it gets lighter towards the drop */
    v.cam_z = F(k->z) - v.back; if (v.cam_z < 0 && g->song) v.cam_z = 0;
    v.cam_x = F(k->x) * .84f; v.cam_y = height_at(g, F(k->z)) * .35f + height_at(g, v.cam_z) * .65f + v.up;
    arc_clip(c, v.x0, 0, v.w, 240); look_ahead(&v, two ? 96 : 116); ka_sky(c, v.x0, v.w, v.sky, k->head, beat, v.bass, v.glow, v.edge, v.line); road(&v); things(&v); my_kart(&v);
    read_out(&v); if (!k->done) ka_tempo(c, g, p, v.x0, beat);
    arc_unclip(c);
}

void kart_draw(const void *gv, struct arc_canvas *c, const struct arc_music *m)
{
    const struct ka_game *g = gv; if (g->song && !g->s.per_beat) { arc_ground(c, ARC_NIGHT, ARC_DUSK); return; }        /* its road is laid in the first step: before that there is nothing to divide by */
    float beat = F(g->ear.beats & 1023) + F(m->beat_q8 & 255) / 256; arc_rgb edge = g->song ? PART[g->s.part][0] : TRACK[g->track][0];
    for (int p = 0; p < g->players; p++) one_view(c, g, m, p, beat);
    if (g->players == 2) arc_rect(c, 199, 0, 2, 240, 0x02030a, 255);
    if (g->players == 2 && g->phase != KP_GRID) ka_map(c, g, 200, 25, 58, 40, edge); else ka_map(c, g, 364, 58, 52, 44, edge);      /* two look at the same one, between their views; before the start the track's name is there */
    if (g->phase == KP_GRID) {
        arc_round(c, 90, 7, 220, 60, 6, 0x05060b, 225);
        arc_word(c, 200, 24, 14, ARC_MID, g->song ? "SONG RACE" : ka_tracks[g->track], edge, 255, .12f);
        if (!g->song) for (int i = 0; i < KA_TRACKS; i++) arc_disc(c, 200 + (F(i) - 1.5f) * 10, 41, i == g->track ? 2.6f : 1.5f, i == g->track ? edge : ARC_SOFT, 255);
        arc_text(c, 200, 55, ARC_T11, ARC_MID, g->song && g->tempo_is[0] == ARC_TEMPO_FREE ? "PLAY: ready" : g->song ? "The song sets the speed     PLAY: ready" : "JOG or PADS: track     PLAY: ready", ARC_INK, 255);
        for (int p = 0; p < g->players; p++) { float x = g->players == 1 ? 200 : F(100 + 200 * p); arc_round(c, x - 66, 217, 132, 17, 5, 0x05060b, 225); ka_coat_row(c, g, p, x, 225.5f); }
        return;
    }
    if (g->song && (g->phase == KP_RACE || g->count)) ka_line(c, g, edge, ON_LINE);
    if (g->phase == KP_COUNT || (g->phase == KP_RACE && g->t < 700)) {
        char t[4] = { (char)('0' + g->count), 0 }; const char *w = g->phase == KP_RACE ? "GO" : g->count ? t : "WAIT FOR THE ONE"; arc_word(c, 200, 66, g->count || g->phase == KP_RACE ? 40 : 12, ARC_MID, w, g->phase == KP_RACE ? ARC_GOLD : ARC_INK, 255, .12f);
    }
}
