/* visual_lasers.c -- ExtendRR: the visualiser, scene LASERS: a laser show in smoke, and nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Heads in a row on a stage, seen from the floor. It goes as a real show does: slow, with little in the quiet parts, and the big look is
 * kept for the drop.
 *   quiet   liquid sky: one sheet of light over our heads, the smoke swirls in it, and a slow beam from each side
 *   groove  the sky with two fans that cross under it; for every other 32 beats a curtain (nine beams in a row) or five fans in a wave
 *   build   five heads, their fans close until five beams meet in one point
 *   drop    all of them open at once, and for 64 beats the look is cut hard, on the first beat of a bar
 * A kick runs through a fan from its middle outwards: each beam is as light as the music was a moment ago, the middle one now.
 *
 * Colours: a pair for a deck, one clean colour for its beams and one for the sky. The next pair comes with a drop and every 64 beats, counted
 * back from the drop that comes next, for there a phrase begins for sure; never in between. Deck 1's are cold, deck 2's warm. In a mix the left
 * heads are deck 1's, the right ones deck 2's.
 * The parts are in visual_beams.c; PARTY (visual_party.c) is the same show with the crowd in front of it.
 */
#include "visual_beams.h"

#define STAGE 172                         /* the heads' row: also seen while the decks have the lower half (vis_state.under) */
#define ROW 3                             /* l->a[]: the same, higher when three decks need more room */
enum { TWO, CURTAIN, FIVE, WAVE, CROSS, CHASE, POINT };      /* the looks */
static const struct { uint8_t heads, fan; } SET[] = { [TWO] = { 2, 7 }, [CURTAIN] = { 9, 1 }, [FIVE] = { 5, 5 }, [WAVE] = { 5, 3 }, [CROSS] = { 9, 2 }, [CHASE] = { 5, 5 }, [POINT] = { 5, 5 } };

void vis_lasers_start(struct vis_priv *p) { vis_beams_start(p); }

/* ----------------------------- where in the song ---------------------------- */
struct place { int rel, since, pair; float beat; };           /* beats counted from the next drop, below 0 (after the last one from that, without any from the song's beginning); beats since a strong drop, -1 = none; how many pairs of colours there were */
static int down(int a, int b) { return (a - (a < 0 ? b - 1 : 0)) / b; }      /* a / b, always downwards */
static int up(int a, int b) { return -down(-a, b); }
static int whole(float v) { return (int)(v + (v < 0 ? -0.5f : 0.5f)); }
static struct place place_of(const struct vis_priv *p, int d)
{
    const struct sig *g = &p->m.d[d]; const struct track *k = &p->track[p->voice[d]]; struct place o = { g->beat_no >= 0 ? g->beat_no : p->l.f.no, -1, 0, g->beat };
    float len = g->nbeat > 1 ? (float)(g->beat_at[g->nbeat - 1].at - g->beat_at[0].at) / (float)(g->nbeat - 1) : 0; int from = 0;
    if (g->real && g->beat_no >= 0 && len >= 15) for (uint32_t i = 0; i < k->ndrop; i++) {
        int at = g->beat_no + whole(((float)((int32_t)k->drop[i].at - g->at) - g->frac) / len + g->beat);          /* its beat */
        if (at > g->beat_no) { o.rel = g->beat_no - at; o.pair += up(at - from, 64) - up(-o.rel, 64); return o; }
        o.pair += up(at - from, 64); from = at; o.rel = g->beat_no - at; if (k->drop[i].power >= 90) o.since = o.rel;
    }
    o.pair += down(o.rel, 64);
    return o;
}

/* ---------------------------------- colours --------------------------------- */
#define PAIRS 3
static void colours(struct vis_priv *p, const struct place at[2])
{
    static const float HUE[2][PAIRS][2] = { { { 0.585f, 0.745f }, { 0.475f, 0.600f }, { 0.375f, 0.530f } }, { { 0.915f, 0.780f }, { 0.095f, 0.900f }, { 0.850f, 0.055f } } };       /* blue and violet, mint and blue, green and cyan; pink and violet, gold and pink, magenta and amber */
    px_t main[2], sky[2];
    for (int d = 0; d < 2; d++) {
        const struct place *q = &at[d]; int now = (q->pair + p->variant) % PAIRS, was = (now + PAIRS - 1) % PAIRS; unsigned f = q->rel % 64 && q->since ? 256 : (unsigned)(256 * f01(0.4f + q->beat * 6));       /* within a tenth of a second */
        main[d] = px_mix(vis_hsv(HUE[d][was][0], 0.86f, 1), vis_hsv(HUE[d][now][0], 0.86f, 1), f); sky[d] = px_mix(vis_hsv(HUE[d][was][1], 0.80f, 1), vis_hsv(HUE[d][now][1], 0.80f, 1), f);
    }
    vis_beam_colours(p, main, px_mix(sky[0], sky[1], (unsigned)(256 * p->m.share[1])));
}

/* ---------------------------------- the show -------------------------------- */
/* A beam's angle, in turns from straight up. at: the head's place in the row, r: the beam's in its fan, both -1 .. 1; h: the head's number; bar: 0 .. 4 over 16 beats; open: how far a fan is */
static float angle(const struct vis_priv *p, int look, float at, float r, int h, float bar, float open)
{
    const float side = at < 0 ? -1.0f : 1.0f, out = at * side, lean = at * -0.045f;
    switch (look) {
    case TWO:     return side * (-0.07f + 0.02f * fsin(p, bar * 0.25f)) + fclamp(open, 0, 0.11f) * 1.15f * r;        /* they cross in the middle; never flat */
    case CURTAIN: return 0.035f * fsin(p, bar * 0.25f + at * 0.12f) + (h & 1 ? 0.055f : -0.055f) * fsin(p, bar * 0.25f + 0.25f);       /* side by side, then across each other */
    case CROSS:   return r * (0.085f + 0.02f * fsin(p, bar * 0.5f)) + at * 0.01f;
    case WAVE:    return lean + open * r + 0.055f * fsin(p, bar * 0.5f + at * 0.25f + r * 0.12f);
    case POINT:   return at * -0.105f + 0.05f * fsin(p, bar * 0.25f) + open * 0.35f * r;
    default:      return lean + open * r + side * out * 0.05f * fsin(p, bar * 0.5f + 0.25f);
    }
}
/* One look, for one deck: w: how much of it is seen; share: how much of the row is this deck's, both: 0 = one deck has all heads, 1 = each its side */
static void look_of(struct vis_priv *p, int look, int d, const struct place *q, float w, float share, float both)
{
    const struct sig *g = &p->m.d[d]; const int heads = SET[look].heads, fan = SET[look].fan; const float build = g->build, quiet = f01((0.5f - g->level) * 4) * (1 - build), full = 1 - quiet;
    const float bar = (float)(q->rel & 15) / 4 + q->beat / 4, shut = fsmooth(build * 1.1f), open = (0.095f + 0.015f * g->low + 0.035f * g->drop + 0.05f * f01(1 - g->drop_s * 2)) * (1 - 0.96f * shut);
    if (w * share <= 0.02f) return;
    for (int h = 0; h < heads; h++) {
        const float at = (float)(2 * h - heads + 1) / (float)(heads - 1), out = at < 0 ? -at : at, x = LW / 2 + 156 * at, part = w * (out < 0.01f ? share : (at > 0) == d ? flerp(share, 1, both) : share * (1 - both)); float shine = 0, lit = heads > 5 ? 0.6f : 1;
        if (part <= 0.02f) continue;
        for (int i = 0; i < fan; i++) {
            float r = fan > 1 ? (float)(2 * i - fan + 1) / (float)(fan - 1) : 0, far = r < 0 ? -r : r, v = vis_heard(g, (int)(far * 2 + (float)(fan < 3 ? h % 3 : 0) + 0.5f) % 3, (int)(far * 12) + (int)(out * 9)), a = angle(p, look, at, r, h, bar, open), s = 1;
            if (build > 0) a = flerp(a, at * -0.12f + open * r, shut);                      /* all to one point */
            if (look == CHASE) { float turn = ffrac(bar * 0.5f) * 4 - out * 2 - (float)(i & 1); s = turn >= 0 && turn < 2 ? 1.15f - turn * 0.35f : 0.35f; }       /* from the middle outwards, once in two beats */
            if (heads != 2 || r != 0) s *= full;               /* in the quiet a beam from each side is left */
            if (part < 0.5f && i & 1) continue;                /* half faded: every other one, another look or the other deck is there too */
            vis_beam(p, x, p->l.a[ROW], a, 430, part * s * (0.18f + 0.55f * quiet + 0.34f * build + 0.75f * v * v * full + 0.2f * g->drop), 0.45f + 0.3f * v, 1.7f + 0.7f * v, d ? BM_D2 : 0);
            shine += v;
        }
        vis_beam_head(p, x, p->l.a[ROW], part * lit * (heads == 2 ? 1 : full) * (0.20f + 0.34f * shine / (float)fan * full + 0.17f * build + 0.14f * g->drop + 0.12f * quiet), d ? BM_D2 : 0);
    }
}
static void show_of(struct vis_priv *p, int d, const struct place *q, float share, float both)
{
    static const uint8_t SLOW[4] = { TWO, CURTAIN, TWO, WAVE }, HARD[8] = { FIVE, CROSS, TWO, POINT, FIVE, CROSS, CHASE, TWO };
    const struct sig *g = &p->m.d[d]; const float w = p->l.f.d[d].w, close = fsmooth(g->build * 2.5f); const int n = down(q->rel, 32) + 32, in = q->rel - down(q->rel, 32) * 32;
    if (q->since >= 0 && q->since < 64 && g->build < 0.01f) { look_of(p, HARD[q->since / 4 % 8], d, q, w, share, both); return; }
    const float into = fsmooth(((float)in + q->beat) / 6);     /* slowly from one look into the next */
    look_of(p, SLOW[n & 3], d, q, w * into * (1 - close), share, both); look_of(p, SLOW[(n + 3) & 3], d, q, w * (1 - into) * (1 - close), share, both); look_of(p, FIVE, d, q, w * close, share, both);
}
void vis_lasers_step(struct vis_priv *p, const struct feel *f)
{
    const struct mus *m = &p->m; const struct sig *g = &m->d[m->lead]; struct place at[2] = { place_of(p, 0), place_of(p, 1) }; uint8_t rays[256];
    float quiet = f01((0.5f - g->level) * 4) * (1 - g->build), both = f01(4 * m->share[0] * m->share[1] * 1.3f), slow = p->l.a[BM_CLOCK];
    vis_beams_clear(p, f); colours(p, at);
    p->l.a[ROW] = (float)imin(STAGE, imin(LH - p->lift / 2 - 6, LH - p->up - 8));
    vis_beam_rays(p, g, rays, 0.46f + 0.24f * quiet, 0.75f * (1 - quiet));
    vis_beam_sky(p, LW / 2, p->l.a[ROW], rays, fsmooth(m->w * 1.3f) * (0.85f + 1.0f * quiet + 0.2f * f->drop + 0.12f * f->kick) * (1 - 0.8f * g->build), 2.9f * (1 - 0.8f * fsmooth(g->build)), 0.2f * fsin(p, slow * 0.7f), 30 + 5 * fsin(p, slow));
    for (int d = 0; d < 2; d++) show_of(p, d, &at[d], m->share[d], both);
    vis_beams_join(p);
}
void vis_lasers_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h) { vis_beams_row(p, y, v, h, (int)p->l.a[ROW] + 2); }
