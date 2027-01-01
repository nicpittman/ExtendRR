/* fishing_look.c -- ExtendRR: RR Arcade, FISHRR: what each fish looks like.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One painter for the pond, the card and the catch book. s: size, 1 in the pond; way: 1 looks right, -1 left;
 * at: 0 .. 1 again and again, moves tails; how: FL_ below. All shapes are our own.
 */
#define FK_SMALL
#include "fishing.h"
#include "arc_gfx.h"
#include "fishing_look.h"

enum { S_FISH, S_EEL, S_CRAB, S_RAY, S_SKATE, S_HATS, S_WOBBLE, S_USB, S_PHONE, S_JACK, S_PLUG, S_BAND, S_BIN, S_STAR };
enum { L_FLAT = 1, L_STRIPES = 2, L_LABEL = 4, L_SHADES = 8, L_MULLET = 16, L_SWORD = 32, L_SIGN = 64, L_TWIN = 128, L_CHOPPED = 256, L_SINGS = 512, L_STICKS = 1024, L_THREE = 2048, L_DRUM = 4096, L_SPOTS = 8192, L_RING = 16384 };
struct look { uint8_t shape, len, high, blunt; arc_rgb body, fin; uint16_t with; };      /* len, high: half of them, in tenths; blunt: 0 pointed .. 10 round */
static const struct look LOOK[FK_KINDS] = {
    [FK_SNAPPER]  = { S_FISH,  110, 70, 8, 0xff5a5f, 0xc22f47, 0 },
    [FK_HAT]      = { S_HATS,   70, 30, 0, 0xffce40, 0xb98a1e, 0 },
    [FK_KICK]     = { S_FISH,   95, 78, 10, 0x4f8dff, 0x2a56c4, L_RING },
    [FK_FLOUNDER] = { S_FISH,  120, 34, 5, 0xd9a066, 0x9c6b3c, L_FLAT | L_SPOTS },
    [FK_PLAICE]   = { S_FISH,  115, 54, 6, 0x9a7b56, 0x6e5337, L_FLAT | L_SIGN },
    [FK_CRAB]     = { S_CRAB,   85, 52, 0, 0xff3b3b, 0xb81f2c, 0 },
    [FK_EEL]      = { S_EEL,   190, 30, 0, 0x7cf0c0, 0x2f9c7a, 0 },
    [FK_WHITE]    = { S_FISH,  110, 48, 5, 0xf0f6ff, 0x9fb0cf, L_LABEL },
    [FK_BSIDE]    = { S_FISH,  105, 62, 7, 0xb98cff, 0x6f45c9, L_STRIPES },
    [FK_LOOP]     = { S_FISH,  165, 40, 3, 0x9ade5a, 0x4f8f2c, L_SPOTS },
    [FK_CHUB]     = { S_FISH,  100, 58, 8, 0x6fc7e8, 0x2f7fa6, L_THREE },
    [FK_MULLET]   = { S_FISH,  120, 48, 6, 0xff7ad1, 0xb33a8c, L_MULLET | L_STRIPES },
    [FK_TENCH]    = { S_FISH,  125, 64, 8, 0x5b6b8c, 0x36425e, L_SHADES },
    [FK_HALIBUT]  = { S_FISH,  165, 46, 5, 0x7d9a86, 0x4a6656, L_FLAT | L_SPOTS },
    [FK_BRILL]    = { S_FISH,  120, 60, 7, 0xffa24a, 0xbf6a1e, L_CHOPPED },
    [FK_ACID]     = { S_FISH,   85, 52, 8, 0xe6ff3c, 0x8fb400, L_RING },
    [FK_DETUNA]   = { S_FISH,  160, 58, 4, 0x8fa8ff, 0x4456b8, L_TWIN },
    [FK_CARP]     = { S_FISH,  130, 66, 8, 0xffb36b, 0xc9722c, L_SINGS },
    [FK_COD]      = { S_FISH,  140, 60, 7, 0x58e0a0, 0x2a9a72, L_STICKS },
    [FK_SWORD]    = { S_FISH,  145, 44, 4, 0x3ce07a, 0x1c9150, L_SWORD },
    [FK_RAY]      = { S_RAY,   130, 70, 0, 0xa78bff, 0x5d42c8, 0 },
    [FK_DUBPLATE] = { S_SKATE, 105, 74, 0, 0x23283a, 0xffce40, 0 },
    [FK_DRUM]     = { S_FISH,   95, 64, 9, 0xff4f6d, 0xf0f6ff, L_DRUM },
    [FK_BASS]     = { S_FISH,  130, 70, 8, 0x4a63ff, 0x2836a8, L_RING },
    [FK_WOBBLE]   = { S_WOBBLE, 230, 88, 0, 0xff5fe0, 0x7c54ff, 0 },
    [FK_SUB]      = { S_FISH,  200, 90, 6, 0x05060b, 0x05060b, 0 },
    [FK_USB]      = { S_USB,    70, 28, 0, 0xc9d3ea, 0x7c8aa8, 0 },
    [FK_PHONE]    = { S_PHONE,  48, 80, 0, 0x2a3148, 0x9fe8ff, 0 },
    [FK_JACK]     = { S_JACK,   75, 20, 0, 0xffce40, 0x8e97b0, 0 },
    [FK_PLUG]     = { S_PLUG,   45, 28, 0, 0xff9d3c, 0xf0f6ff, 0 },
    [FK_BAND]     = { S_BAND,   60, 42, 0, 0xff2e94, 0x28e6ff, 0 },
    [FK_HUM]      = { S_BAND,   95, 48, 0, 0x8e97b0, 0xffce40, 0 },
    [FK_BIN]      = { S_BIN,    90, 105, 0, 0x1c2236, 0x8a93ab, 0 },
    [FK_TOP]      = { S_STAR,   50, 50, 0, 0xf0f6ff, 0x9fe8ff, 0 },
};

struct pen { struct arc_canvas *c; float x, y, s, w; int a; arc_rgb flat; };         /* w: s with the way it looks; flat: everything in this colour, if not 0 */
static arc_rgb ink(const struct pen *p, arc_rgb v) { return p->flat ? p->flat : v; }
static void shape(const struct pen *p, const float *q, int n, arc_rgb col)
{
    float xy[80];
    if (n > 40) n = 40;
    for (int i = 0; i < n; i++) { xy[i * 2] = p->x + q[i * 2] * p->w; xy[i * 2 + 1] = p->y + q[i * 2 + 1] * p->s; }
    arc_poly(p->c, xy, n, ink(p, col), p->a);
}
static void dot(const struct pen *p, float x, float y, float r, arc_rgb col) { arc_disc(p->c, p->x + x * p->w, p->y + y * p->s, r * p->s, ink(p, col), p->a); }
static void bar(const struct pen *p, float x0, float y0, float x1, float y1, float w, arc_rgb col) { arc_line(p->c, p->x + x0 * p->w, p->y + y0 * p->s, p->x + x1 * p->w, p->y + y1 * p->s, w * p->s, ink(p, col), p->a); }
static void box(const struct pen *p, float x, float y, float w, float h, float r, arc_rgb col) { arc_round(p->c, p->x + x * p->w - w * p->s / 2, p->y + (y - h / 2) * p->s, w * p->s, h * p->s, r * p->s, ink(p, col), p->a); }
static void eye(const struct pen *p, float x, float y, float r) { if (p->flat) return; dot(p, x, y, r, 0xffffff); dot(p, x + r * .3f, y + r * .1f, r * .55f, 0x0a0c16); }

/* half the height of a fish's body: u from the nose to the tail */
static float belly(const struct look *k, float u) { float b = (float)k->blunt / 10; return arc_sin(.5f * arc_lerp(u, arc_sqrt(u), b)) * .92f + .08f * u; }

static void a_fish(const struct pen *p, const struct look *k, float at)
{
    float L = (float)k->len / 10, H = (float)k->high / 10, wag = arc_sin(at) * H * .28f, q[60], lift = k->with & L_FLAT ? .35f : 0; int n = 0;
    arc_rgb light = arc_mix(k->body, 0xffffff, .42f), dark = arc_mix(k->body, 0x0a1030, .38f);
    { const float t[] = { -L * .86f, 0, -L * 1.34f, -H * .82f + wag, -L * 1.2f, wag * .8f, -L * 1.34f, H * .82f + wag }; shape(p, t, 4, k->fin); }
    if (k->with & L_DRUM) { const float f[] = { L * .1f, -H * .8f, -L * .3f, -H * 1.35f, -L * .4f, -H * .7f }; shape(p, f, 3, dark); }
    else if (!(k->with & L_FLAT)) { const float f[] = { L * .3f, -H * .84f, -L * .22f, -H * 1.32f, -L * .5f, -H * .6f }; shape(p, f, 3, k->fin); }
    for (int i = 0; i <= 12; i++) { float u = (float)i / 12; q[n++] = L - 2 * L * u; q[n++] = -H * belly(k, u) * (1 + lift); }
    for (int i = 11; i > 0; i--) { float u = (float)i / 12; q[n++] = L - 2 * L * u; q[n++] = H * belly(k, u) * (1 - lift); }
    shape(p, q, n / 2, k->body);
    if (k->with & L_STRIPES) for (int i = 0; i < 4; i++) { float u = .4f + (float)i * .13f, h = H * belly(k, u) * .8f; bar(p, L - 2 * L * u, -h, L - 2 * L * u - H * .12f, h, H * .13f, dark); }
    if (k->with & L_CHOPPED) for (int i = 0; i < 4; i++) { float x = L * (.36f - (float)i * .36f); float h = H * belly(k, (L - x) / (2 * L)) + .8f; bar(p, x, -h, x, h, H * .13f, 0x07122c); }
    if (k->with & L_SPOTS) for (int i = 0; i < 4; i++) dot(p, L * (.2f - (float)i * .27f), (i & 1 ? .22f : -.3f) * H, H * .13f, dark);
    if (k->with & L_RING && !p->flat) { arc_ring(p->c, p->x - L * .12f * p->w, p->y, H * .5f * p->s, H * .12f * p->s, light, p->a); dot(p, -L * .12f, 0, H * .17f, light); }
    if (k->with & L_LABEL) { box(p, -L * .16f, 0, L * .62f, H * .9f, .6f, 0xffffff); bar(p, -L * .36f, -H * .1f, L * .04f, -H * .1f, H * .1f, 0xb9c4dc); }
    if (k->with & L_DRUM) { bar(p, -L * .34f, -H * .84f, -L * .34f, H * .84f, H * .16f, 0xffffff); bar(p, L * .18f, -H * .9f, L * .18f, H * .9f, H * .16f, 0xffffff); }
    if (k->with & L_SWORD) { const float f[] = { L * .9f, -H * .22f, L * 1.95f, -H * .02f, L * .9f, H * .22f }; shape(p, f, 3, 0xf0f6ff); }
    if (k->with & L_MULLET) { const float f[] = { L * .74f, -H * .66f, L * .3f, -H * 1.3f, -L * .2f, -H * 1.18f, -L * .72f, -H * .5f + wag * .5f, -L * .44f, -H * .34f, L * .2f, -H * .84f }; shape(p, f, 6, 0x6b3a1e); }
    if (k->with & L_STICKS) for (int i = 0; i < 2; i++) { float x = L * (.2f - .5f * (float)i), t = wag * (i ? -1.f : 1.f); bar(p, x, -H * .6f, x + t, -H * 1.9f, H * .16f, i ? 0xff2e94 : 0x28e6ff); }
    if (!p->flat && !(k->with & (L_FLAT | L_CHOPPED | L_DRUM))) bar(p, L * .34f, -H * .72f, -L * .26f, -H * .74f, H * .11f, light);
    if (k->with & L_SINGS) dot(p, L * .8f, H * .24f, H * .22f, 0x5a1420); else if (!p->flat) bar(p, L * .9f, H * .24f, L * .66f, H * .34f, H * .08f, dark);
    if (k->with & L_SHADES) { box(p, L * .62f, -H * .22f, L * .34f, H * .32f, H * .08f, 0x0a0c16); bar(p, L * .5f, -H * .3f, L * .06f, -H * .2f, H * .09f, 0x0a0c16); }
    else eye(p, L * .58f, -H * .24f, 1 + H * .13f);
    if (k->with & L_SIGN && !p->flat) for (int i = 0; i < 6; i++) dot(p, L * (.26f - (float)i * .19f), (i % 3 - 1) * (i < 4 ? .42f : .2f) * H, H * (i & 1 ? .15f : .11f), 0xff8a2a);      /* a plaice is known by them */
    if (k->with & L_FLAT) eye(p, L * .34f, -H * .56f, 1 + H * .16f);
}

static void an_eel(const struct pen *p, const struct look *k, float at)
{
    float L = (float)k->len / 10, H = (float)k->high / 10, q[32];
    for (int i = 0; i < 14; i++) { float u = (float)i / 13; q[i * 2] = p->x + (L - 2 * L * u) * p->w; q[i * 2 + 1] = p->y + arc_sin(at - u * 1.3f) * H * (.3f + u) * p->s; }
    arc_ribbon(p->c, q, 14, H * 1.5f * p->s, .6f * p->s, ink(p, k->body), p->a);
    arc_disc(p->c, q[0], q[1], H * .8f * p->s, ink(p, k->body), p->a);
    { struct pen e = *p; e.y = q[1]; eye(&e, L * 1.01f, -H * .2f, 1.2f); }
}
static void a_wobble(const struct pen *p, const struct look *k, float at)                /* its back is its waveform */
{
    float L = (float)k->len / 10, H = (float)k->high / 10, top[26], low[26], swing = arc_sin(at) * H * .3f;
    { const float t[] = { -L * .8f, 0, -L * 1.36f, -H * 1.05f + swing, -L * 1.16f, swing, -L * 1.36f, H * 1.05f + swing }; shape(p, t, 4, k->fin); }
    for (int i = 0; i < 13; i++) { float u = (float)i / 12, h = arc_sin(.5f * arc_sqrt(u)) * H + .5f, w = arc_sin(at + u * 1.5f) * H * .26f * u; top[i * 2] = low[i * 2] = L - 2 * L * u; top[i * 2 + 1] = w - h; low[i * 2 + 1] = w + h; }
    for (int i = 0; i < 12; i++) {
        const float q[] = { top[i * 2], top[i * 2 + 1], top[i * 2 + 2] - .15f, top[i * 2 + 3], low[i * 2 + 2] - .15f, low[i * 2 + 3], low[i * 2], low[i * 2 + 1] };
        shape(p, q, 4, arc_mix(k->fin, k->body, .5f + .5f * arc_sin(at * 2 + (float)i / 6)));
    }
    if (p->flat) return;
    { const float m[] = { L * .97f, H * .2f, L * .7f, H * .44f, L * .5f, H * .3f, L * .7f, H * .3f }; shape(p, m, 4, 0x3a0f5c); }
    eye(p, L * .62f, -H * .22f, H * .27f);
}
static void a_crab(const struct pen *p, const struct look *k, float at)
{
    float L = (float)k->len / 10, H = (float)k->high / 10, up = arc_sin(at) * .9f;
    for (int j = -1; j < 2; j += 2) {
        float f = (float)j;
        for (int i = 0; i < 3; i++) bar(p, f * L * .5f, H * .3f, f * (L * .8f + (float)i * 1.2f), H * (1.1f - (float)i * .3f), .9f, k->fin);
        bar(p, f * L * .7f, 0, f * L * 1.15f, -H * .8f + up * f, 1.4f, k->fin);
        box(p, f * L * 1.2f, -H * 1.1f + up * f, H * .8f, H * .7f, .3f, k->body); box(p, f * L * 1.2f, -H * 1.42f + up * f, H * .22f, H * .36f, 0, 0x07122c);          /* square claws: clipped */
        bar(p, f * L * .24f, -H * .4f, f * L * .24f, -H, .8f, k->fin); eye(p, f * L * .24f, -H * 1.1f, 1.2f);
    }
    box(p, 0, 0, L * 1.6f, H * 1.05f, H * .3f, k->body);
    if (!p->flat) bar(p, -L * .5f, -H * .28f, L * .5f, -H * .28f, .6f, 0xff9a9a);
}
static void a_ray(const struct pen *p, const struct look *k, float at)
{
    float L = (float)k->len / 10, H = (float)k->high / 10, f = arc_sin(at) * H * .5f;
    const float b[] = { L, 0, L * .4f, -H * .34f, -L * .1f, -H - f, -L * .44f, -H * .2f, -L * .6f, 0, -L * .44f, H * .2f, -L * .1f, H + f, L * .4f, H * .34f };
    bar(p, -L * .5f, 0, -L * 1.5f, f * .4f, .7f, k->fin); shape(p, b, 8, k->body);
    if (!p->flat) { bar(p, L * .7f, 0, -L * .4f, 0, .7f, arc_mix(k->body, 0xffffff, .4f)); }
    eye(p, L * .56f, -H * .2f, 1); eye(p, L * .56f, H * .2f, 1);
}
static void junk(const struct pen *p, const struct look *k, float at)
{
    float L = (float)k->len / 10, H = (float)k->high / 10;
    switch (k->shape) {
    case S_USB: box(p, L * .8f, 0, L * .6f, H * 1.1f, .3f, k->fin); box(p, -L * .1f, 0, L * 1.4f, H * 2, 1, k->body); box(p, -L * .1f, 0, L * .7f, H * .8f, .3f, 0xffffff); break;
    case S_PHONE: box(p, 0, 0, L * 2, H * 2, 1.4f, 0x9aa7c4); box(p, 0, 0, L * 1.8f, H * 1.8f, 1, k->body); for (int i = 0; i < 3; i++) box(p, i == 1 ? .8f : -.6f, (float)i * 3.2f - 3.6f, L * 1.1f, 2, .9f, i == 1 ? 0x8a93ab : k->fin); break;
    case S_JACK: box(p, -L * .4f, 0, L * 1.1f, H * 2.2f, .8f, k->fin); box(p, L * .5f, 0, L * .9f, H * 1.1f, .5f, k->body); bar(p, L * .3f, -H * .6f, L * .3f, H * .6f, .5f, 0x0a0c16); break;
    case S_PLUG: { const float c[] = { L, -H * .5f, L, H * .5f, -L * .5f, H, -L * .5f, -H }; shape(p, c, 4, k->body); box(p, -L * .8f, 0, L * .5f, H * 1.2f, .5f, k->fin); break; }
    case S_BAND: arc_hoop(p->c, p->x, p->y, L * p->s, H * p->s, 2 * p->s, ink(p, k->body), p->a); box(p, L * .5f, H * .84f, 4, 2.6f, .5f, k->fin); break;
    case S_BIN: box(p, 0, 0, L * 2, H * 2, 1.4f, k->fin); box(p, 0, 0, L * 1.86f, H * 1.88f, 1, k->body); if (p->flat) break;        /* it still works */
        arc_ring(p->c, p->x, p->y + H * .3f * p->s, L * (.6f + .06f * arc_sin(at * 2)) * p->s, 1.1f * p->s, k->fin, p->a); dot(p, 0, H * .3f, L * .26f, k->fin); dot(p, 0, -H * .56f, L * .22f, k->fin); break;
    case S_STAR: for (int i = 0; i < 2; i++) { float r = L * (i ? .5f : 1) * (.8f + .2f * arc_sin(at + (float)i * .5f)), t = r * .16f, z = i ? L * .9f : 0; const float v[] = { z, z - r, z + t, z - t, z + r, z, z + t, z + t, z, z + r, z - t, z + t, z - r, z, z - t, z - t }; shape(p, v, 8, i ? k->fin : k->body); } break;
    case S_HATS: { float open = 1 + arc_sin(at) * .8f; box(p, -L * .05f, 0, L * 1.1f, open * 2 + H * .7f, .6f, 0x5a4212); for (int j = -1; j < 2; j += 2) { float y = (float)j * (open + H * .3f); const float c[] = { L, y, L * .2f, y + (float)j * H * .8f, -L * .1f, y + (float)j * H * .8f, -L * .9f, y }; shape(p, c, 4, j < 0 ? k->body : k->fin); }
        bar(p, -L * .8f, 0, -L * 1.4f, arc_sin(at * 2) * 1.5f, .9f, k->fin); eye(p, L * .3f, -open - H * .5f, 1.1f); break; }
    default: {                                                            /* a skate that was a record */
        arc_oval(p->c, p->x, p->y, L * p->s, H * p->s, ink(p, k->body), p->a); if (p->flat) break;
        arc_hoop(p->c, p->x, p->y, L * p->s, H * p->s, .8f * p->s, 0x8a93ab, p->a); arc_hoop(p->c, p->x, p->y, L * .68f * p->s, H * .68f * p->s, .4f * p->s, 0x5a637c, p->a);
        arc_oval(p->c, p->x, p->y, L * .32f * p->s, H * .32f * p->s, k->fin, p->a); dot(p, 0, 0, .7f, 0x0a0c16); bar(p, -L * .96f, 0, -L * 1.7f, arc_sin(at) * 2, .9f, 0x8a93ab); eye(p, L * .66f, -H * .3f, 1.1f); eye(p, L * .66f, H * .3f, 1.1f); }
    }
}

void fi_look(struct arc_canvas *c, int kind, float x, float y, float s, int way, float at, int alpha, arc_rgb flat)
{
    const struct look *k = &LOOK[kind]; struct pen p = { c, x, y, s, way < 0 ? -s : s, alpha, flat };
    if (k->shape == S_FISH && k->with & L_THREE && !flat) for (int i = 2; i > 0; i--) { struct pen e = p; e.x -= (float)i * 3.4f * p.w; e.a = alpha / (i * 3); e.flat = k->body; a_fish(&e, k, at); }
    if (k->shape == S_FISH && k->with & L_TWIN && !flat) { struct pen e = p; e.a = alpha * 2 / 3; e.x -= 1.1f * s; e.y -= .5f * s; e.flat = 0xff2e60; a_fish(&e, k, at); e.x += 2.2f * s; e.y += s; e.flat = 0x28e6ff; a_fish(&e, k, at); }
    switch (k->shape) {
    case S_FISH: a_fish(&p, k, at); break;
    case S_EEL: an_eel(&p, k, at); break;
    case S_CRAB: a_crab(&p, k, at); break;
    case S_RAY: a_ray(&p, k, at); break;
    case S_WOBBLE: a_wobble(&p, k, at); break;
    default: junk(&p, k, at); break;
    }
}
float fi_look_nose(int kind) { return (float)LOOK[kind].len * (LOOK[kind].with & L_SWORD ? .195f : .092f); }
float fi_look_size(int kind) { const struct look *k = &LOOK[kind]; return (float)(k->len > k->high * 2 ? k->len : k->high * 2) / 10; }
arc_rgb fi_look_colour(int kind) { return LOOK[kind].body; }

/* Its picture on the arcade's first page */
void fishing_cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    static const struct { uint8_t kind; int8_t way; float at, y, s, v; } SWIM[] = { { FK_HAT, 1, .1f, -8, 1.5f, .035f }, { FK_ACID, -1, .7f, 10, 1.9f, .022f }, { FK_RAY, 1, .45f, 24, 1.7f, .015f }, { FK_KICK, -1, .2f, 34, 2, .012f } };
    float l = x - 88 * z, sea = y - 22 * z, bob = arc_sin(beat / 4) * z, bx = x - 38 * z;
    arc_card(c, l, y - 56 * z, 176 * z, 36 * z, 0, 0x0a1030, 0x24306a, 255); arc_disc(c, x + 58 * z, y - 40 * z, 8.5f * z, 0xffe9b0, 255); arc_disc(c, x + 58 * z, y - 40 * z, 2.4f * z, 0x24306a, 255);
    arc_card(c, l, sea, 176 * z, 78 * z, 0, 0x1a72b4, 0x06122e, 255);
    for (int i = 0; i < 3; i++) { float at = ((float)i * 58 - 60) * z; arc_strip(c, x + at, x + at + 14 * z, sea, x + at - 22 * z, x + at + 8 * z, y + 56 * z, 0x7ec8ff, 26); }
    for (unsigned i = 0; i < sizeof SWIM / sizeof SWIM[0]; i++) { float at = SWIM[i].at + beat * SWIM[i].v; at -= (float)(int)at; fi_look(c, SWIM[i].kind, x + (float)SWIM[i].way * (at * 230 - 115) * z, y + SWIM[i].y * z, SWIM[i].s * z, SWIM[i].way, beat, 255, 0); }
    float hull[] = { bx - 24 * z, sea - 6 * z + bob, bx + 26 * z, sea - 6 * z + bob, bx + 18 * z, sea + 4 * z + bob, bx - 18 * z, sea + 4 * z + bob };
    arc_round(c, bx - 6 * z, sea - 20 * z + bob, 12 * z, 15 * z, 4 * z, 0x1fa4b8, 255); arc_disc(c, bx, sea - 25 * z + bob, 5.4f * z, 0xf4b58c, 255);
    arc_arc(c, bx, sea - 25 * z + bob, 6 * z, 1.8f * z, -.25f, .25f, ARC_DECK1, 255); arc_disc(c, bx + 5 * z, sea - 24.5f * z + bob, 2.6f * z, ARC_DECK1, 255); arc_poly(c, hull, 4, 0x2a3358, 255); arc_rect(c, bx - 25 * z, sea - 7.5f * z + bob, 52 * z, 2.4f * z, ARC_DECK1, 255);
    arc_line(c, bx + 4 * z, sea - 14 * z + bob, bx + 40 * z, sea - 30 * z + bob, 1.4f * z, 0xf0e2c0, 255); arc_beam(c, bx + 40 * z, sea - 30 * z + bob, bx + 48 * z, y + 26 * z, .6f * z, 0xffffff, 170);
}
