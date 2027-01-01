/* visual_lite.c -- ExtendRR: the visualiser, the light way to a picture: music, colours, screen (visual_lite.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Per picture: `feel` reads the music, the scene steps, its ramps are mixed from the colours of the decks that play,
 * 3,000 places say how bright that is, the flash limit answers, and then every row goes scene -> 400 codes -> 400
 * colours -> two rows of the screen. Everything between the scene's fields and the screen's picture stays in 5 KB.
 */
#include "visual_int.h"

static const struct { void (*start)(struct vis_priv *); void (*step)(struct vis_priv *, const struct feel *); void (*row)(struct vis_priv *, int, uint8_t *, uint8_t *); } LITE[VIS_SCENES] = {
    #define L(n, f) [n] = { f##_start, f##_step, f##_row }
    L(VIS_LASERS, vis_lasers), L(VIS_WORMHOLE, vis_wormhole), L(VIS_VORTEX, vis_vortex), L(VIS_PRISM, vis_prism), L(VIS_NEBULA, vis_nebula), L(VIS_RIPPLE, vis_ripple),
    L(VIS_PULSAR, vis_pulsar), L(VIS_HYPER, vis_hyper), L(VIS_HIVE, vis_hive), L(VIS_JULIA, vis_julia), L(VIS_CRYSTAL, vis_crystal), L(VIS_PARTY, vis_party),
    #undef L
};
int vis_is_lite(int scene) { return scene > 0 && scene < VIS_SCENES && LITE[scene].step != NULL; }

/* ---------------------------------- the music ------------------------------- */
/* The one place where the light scenes read how loud it is. A sensitivity for VJ View belongs in front of ALL scenes, at the
 * end of visual_music.c: nothing is multiplied here. */

static void feel_of(struct vis_priv *p, struct feel *f)
{
    const struct mus *m = &p->m; const struct sig *g = &m->d[m->lead];
    #define F(x) f->x = f01(m->x)
    F(low); F(mid); F(high); F(kick); F(snap); F(level); F(build); F(drop);
    #undef F
    for (int d = 0; d < 2; d++) {
        const struct sig *q = &m->d[d];
        #define F(x) f->d[d].x = f01(q->x * q->w)
        F(low); F(mid); F(high); F(kick); F(snap); F(level);
        #undef F
        f->d[d].w = fsmooth(q->w * 1.3f);
    }
    f->beat = g->beat; f->bar = g->bar; f->bps = m->bps; f->dt = m->dt; f->t = m->t;
    f->both = f01(4 * (m->share[0] < m->share[1] ? m->share[0] : m->share[1]) * m->w);
    f->drop_s = 1000; for (int d = 0; d < 2; d++) if (m->d[d].w > 0.3f && m->d[d].drop_s < f->drop_s) f->drop_s = m->d[d].drop_s;
    f->no = g->beat_no >= 0 ? g->beat_no : (int)(m->t * m->bps);
    f->tick = f->no != p->l.last_no; p->l.last_no = f->no;
}
/* Every 32 beats another value for each `which`, reached within 8 beats: so a picture goes on changing over a whole song,
 * at the places where the music does. It depends on the place in the song alone. */
float vis_drift(const struct vis_priv *p, unsigned which)
{
    const struct feel *f = &p->l.f; int n = f->no / 32; uint32_t own = p->seed + (uint32_t)p->variant * 977u + which * 7919u;
    #define AT(i) ((float)(int)(vis_hash(own + (uint32_t)(i) * 104729u) & 2047) / 1023.5f - 1)
    return flerp(AT(n - 1), AT(n), fsmooth(((float)(f->no % 32) + f->beat) / 8));
    #undef AT
}
int vis_hit(const struct vis_priv *p, int deck)
{
    const struct sig *g = &p->m.d[deck]; int most = 0;
    for (int i = 0; i < g->nhit; i++) if (g->hit[i].at <= 0 && g->hit[i].at > -g->moved) most = imax(most, g->hit[i].power);
    return (int)((float)most * f01(g->w));
}

/* --------------------------------- the ramps -------------------------------- */
struct family { px_t c[7]; };
static void family_of(const struct sig *g, struct family *f) { f->c[T_BLACK] = 0; f->c[T_DEEP] = g->deep; f->c[T_MAIN] = g->main; f->c[T_HOT] = g->hot; f->c[T_PALE] = g->pale; f->c[T_WHITE] = 0xffffff; f->c[T_ACCENT] = g->accent; }
static void family_mix(const struct family *a, const struct family *b, float w, struct family *o) { for (int i = 0; i < 7; i++) o->c[i] = px_mix(a->c[i], b->c[i], (unsigned)(256 * f01(w))); }
/* one ramp out of the seven tones c[T_BLACK .. T_ACCENT]; as light as the decks count */
void vis_ramp(struct vis_priv *p, int k, const struct stop *s, int n, const px_t c[7])
{
    const float w = fsmooth(p->m.w * 1.2f);
    for (int i = 0, v = 0; i < n; i++) {
        px_t to = px_mul(c[s[i].tone], (unsigned)((float)s[i].light * w * (256.0f / 255))), from = i ? px_mul(c[s[i - 1].tone], (unsigned)((float)s[i - 1].light * w * (256.0f / 255))) : to;
        int end = i == n - 1 ? 255 : s[i].at, first = i ? s[i - 1].at : 0, len = imax((int)s[i].at - first, 1), step = 65536 / len;
        for (; v <= end; v++) p->l.tone[k][v] = px_mix(from, to, (unsigned)imin((v - first) * step >> 8, 256));
    }
}
/* Alone a deck has its own colours and their neighbours: blue goes to violet, pink to gold. In a mix family 0 is deck 1's and
 * 255 deck 2's, and the more one counts the more of the picture has its colours. */
void vis_ramps(struct vis_priv *p, const struct stop *s, int n, int decks)
{
    const struct mus *m = &p->m; struct family own[2], next[2], a, b, q, r; float both = decks ? 1 : fsmooth(p->l.f.both * 1.6f);
    for (int d = 0; d < 2; d++) {
        const struct sig *g = &m->d[d]; family_of(g, &own[d]); next[d] = own[d];
        if (d) { next[d].c[T_DEEP] = px_mix(g->deep, px_mul(g->hot, 150), 150); next[d].c[T_MAIN] = px_mix(g->main, g->hot, 210); next[d].c[T_HOT] = px_mix(g->hot, g->pale, 110); }
        else { next[d].c[T_DEEP] = px_mix(g->deep, px_mul(g->accent, 130), 190); next[d].c[T_MAIN] = px_mix(g->main, g->accent, 200); next[d].c[T_HOT] = px_mix(g->hot, vis_hsv(0.86f, 0.5f, 1), 150); }
    }
    family_mix(&own[0], &own[1], m->share[1], &a); family_mix(&next[0], &next[1], m->share[1], &b);
    for (int k = 0; k < HUES; k++) {
        float at = (float)k / (HUES - 1);
        family_mix(&a, &b, at, &q);                           /* alone */
        family_mix(&own[0], &own[1], decks ? at : fsmooth((at - m->share[0]) * 2.2f + 0.5f), &r);
        family_mix(&q, &r, both, &q);
        vis_ramp(p, k, s, n, q.c);
    }
}

/* --------------------------------- the scene -------------------------------- */
int vis_noise(const struct vis_priv *p, unsigned x, unsigned y) { return p->l.noise[(y & (NOISE - 1)) * NOISE + (x & (NOISE - 1))]; }
/* Four layers of soft random hills, each half as wide and half as high as the one before; the tile closes on itself */
static void noise_of(struct lite *l)
{
    int lo = 1 << 30, hi = 0; static const uint8_t CELL[4] = { 32, 16, 8, 4 };
    for (int pass = 0; pass < 2; pass++)
        for (int y = 0; y < NOISE; y++)
            for (int x = 0; x < NOISE; x++) {
                float sum = 0, part = 1;
                for (int o = 0; o < 4; o++, part *= 0.5f) {
                    int c = CELL[o], n = NOISE / c, i = x / c, j = y / c; float u = fsmooth((float)(x % c) / (float)c), v = fsmooth((float)(y % c) / (float)c);
                    #define R(a, b) (float)(vis_hash((uint32_t)(((b) % n) * 64 + (a) % n + o * 4096 + 77)) & 1023)
                    sum += part * flerp(flerp(R(i, j), R(i + 1, j), u), flerp(R(i, j + 1), R(i + 1, j + 1), u), v);
                    #undef R
                }
                int s = (int)sum;
                if (!pass) { lo = imin(lo, s); hi = imax(hi, s); } else l->noise[y * NOISE + x] = (uint8_t)((s - lo) * 255 / (hi - lo));
            }
}
void vis_lite_step(const struct vis_state *s, struct vis_priv *p)
{
    struct lite *l = &p->l; (void)s;
    if (!l->ready) { noise_of(l); l->ready = 1; }
    feel_of(p, &l->f);
    if (l->scene != p->scene) {
        memset(&l->b, 0, sizeof l->b); memset(l->hue, 0, sizeof l->hue); memset(l->a, 0, sizeof l->a); memset(&l->s, 0, sizeof l->s); memset(l->line, 0, sizeof l->line);
        l->scene = p->scene; l->front = 0; l->age = 0;
        LITE[l->scene].start(p);
    }
    l->age += l->f.dt;
    LITE[l->scene].step(p, &l->f);
}
void vis_lite_paint(struct vis_priv *p, px_t *to)
{
    struct lite *l = &p->l; uint8_t v[LW + 16], h[LW + 16]; uint16_t code[LW];
    for (int y = 0; y < LH; y++) {
        LITE[l->scene].row(p, y, v, h); vis_codes(v, h, y, code);
        for (int x = 0; x < LW; x++) *to++ = l->tone[code[x] >> 8 & (HUES - 1)][code[x] & 255];
    }
}

/* --------------------------------- the screen ------------------------------- */
static float brightness(struct vis_priv *p)                    /* mean relative luminance, gamma 2, as in visual_post.c */
{
    struct lite *l = &p->l; uint8_t v[LW + 16], h[LW + 16]; uint32_t sum = 0;
    for (int y = 3; y < LH; y += 8) {
        LITE[l->scene].row(p, y, v, h);
        for (int x = y & 3; x < LW; x += 4) { px_t c = l->tone[h[x] >> 5][v[x]]; uint32_t r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; sum += (r * r * 54 + g * g * 183 + b * b * 19) >> 8; }
    }
    return (float)sum * (1.0f / (30 * 100 * 65025.0f));
}
static void pack(struct lite *l, unsigned gain)
{
    for (int k = 0; k < HUES; k++)
        for (int v = 0; v < 256; v++) {
            px_t c = l->tone[k][v]; if (gain < 256) c = px_mul(c, gain);
            px_t e = px_add(c, RGB(2, 1, 2)), o = px_add(c, RGB(6, 3, 6));
            #define TO565(c) (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu))
            l->pal[k << 8 | v] = TO565(e); l->pal[1 << 11 | k << 8 | v] = TO565(o);
            #undef TO565
        }
}
static void line_of(struct vis_priv *p, int y, uint16_t *o)     /* 400 colours of row y, and the last one again */
{
    uint8_t v[LW + 16], h[LW + 16]; uint16_t code[LW]; int foot = LH - p->lift / 2;
    LITE[p->l.scene].row(p, y, v, h); vis_codes(v, h, y, code); vis_look_up(code, p->l.pal, o);
    if (p->title_light > 0 && y > foot - 88) vis_dim565(o, (unsigned)(256 * (1 - 0.72f * fsmooth((float)(y - (foot - 88)) / 50) * p->title_light)), y);       /* behind a title */
    o[LW] = o[LW - 1];
}
void vis_lite_post(struct vis_canvas *c, struct vis_priv *p)
{
    uint16_t row[2][LW + 8]; float now = brightness(p), to = vis_hold_down(p, now); unsigned gain = now > to ? (unsigned)(256 * vis_sqrt(to / now)) : 256;
    c->gain_q8 = (uint16_t)gain; c->light_q16 = (uint32_t)(to * 65536);
    pack(&p->l, gain);
    int first = p->up, end = LH - p->up;
    line_of(p, first, row[first & 1]);
    for (int y = first; y < end; y++) {
        const uint16_t *a = row[y & 1], *b = row[(y + 1) & 1];
        if (y < LH - 1) line_of(p, y + 1, row[(y + 1) & 1]); else b = a;
        vis_twice(a, b, 0, vis_to(c, (y - first) * 2)); vis_twice(a, b, 1, vis_to(c, (y - first) * 2 + 1));
    }
    p->l.only = 1; p->pic = p->fb[p->cur]; p->bursting = 0;
}
