/* gro_kit.c -- ExtendRR: the groovebox: four drum kits, calculated. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No recording of anything is in here: sines, squares and noise through filters (gro_synth.h), all of it in the table below. HOUSE is bright
 * and short, 808 round and long, GARAGE wooden and tight, DUB soft and far away. A sound is up to four layers together, then a
 * little drive, then the room. All but the kick have nothing below 200 Hz, so the song keeps its bass to itself.
 */
#include <stdlib.h>
#include "gro_synth.h"

enum { NONE, SINE, SQUARE, NOISE, METAL };        /* what a layer is made of */
enum { FULL, LOW, BAND, HIGH };                    /* which end of its filter is heard */
struct layer {
    uint8_t is, end; float gain, hz, drop, drop_ms;               /* its pitch begins at hz x (1 + drop) and falls to hz */
    float cut, q, rise, stay, fall;                               /* its filter; how loud: ms, ms, down to 1/e after ms */
    uint8_t hands; float gap;                                     /* a clap: so many hands, ms between them */
};
struct sound { float ms, level, drive, room, dark; struct layer l[4]; };          /* room: how much of it; dark: 0..1, 1 = a bright one */
static const struct sound SOUND[GRO_KITS][GRO_SOUNDS] = {
    [GRO_K_HOUSE] = {
        [GRO_HAT]    = { 110, 0.58f, 1.2f, 0.06f, 0.7f, { { METAL, HIGH, 0.8f, 292, 0, 0, 7200, 0.9f, 0, 0, 20 }, { NOISE, HIGH, 0.5f, 0, 0, 0, 8800, 0.8f, 0, 0, 26 } } },
        [GRO_OPEN]   = { 460, 0.52f, 1.2f, 0.08f, 0.7f, { { METAL, HIGH, 0.8f, 292, 0, 0, 6800, 0.9f, 0, 18, 105 }, { NOISE, HIGH, 0.5f, 0, 0, 0, 8200, 0.8f, 0, 10, 130 } } },
        [GRO_CLAP]   = { 340, 0.86f, 1.5f, 0.30f, 0.6f, { { NOISE, BAND, 1.0f, 0, 0, 0, 1250, 1.5f, 0, 0, 52, 4, 8.5f }, { NOISE, BAND, 0.45f, 0, 0, 0, 2700, 1.0f, 0, 0, 34, 4, 8.5f }, { NOISE, HIGH, 0.10f, 0, 0, 0, 5000, 0.7f, 1, 0, 90 } } },
        [GRO_SHAKER] = { 130, 0.44f, 1.0f, 0.10f, 0.7f, { { NOISE, BAND, 1.0f, 0, 0, 0, 6600, 1.3f, 14, 0, 19 }, { NOISE, HIGH, 0.25f, 0, 0, 0, 9500, 0.8f, 9, 0, 11 } } },
        [GRO_TICK]   = { 120, 0.52f, 1.8f, 0.22f, 0.6f, { { SINE, FULL, 0.7f, 1720, 0, 0, 0, 0, 0, 0, 8 }, { SINE, FULL, 0.4f, 2630, 0, 0, 0, 0, 0, 0, 6 }, { SINE, FULL, 0.5f, 480, 0.3f, 3, 0, 0, 0, 0, 4 }, { NOISE, HIGH, 0.4f, 0, 0, 0, 3000, 0.7f, 0, 0, 1 } } },
        [GRO_KICK]   = { 520, 0.95f, 2.0f, 0.03f, 0.4f, { { SINE, FULL, 1.0f, 50, 4.6f, 17, 0, 0, 0, 25, 120 }, { NOISE, HIGH, 0.22f, 0, 0, 0, 2600, 0.7f, 0, 0, 1.6f }, { SINE, FULL, 0.25f, 100, 3, 9, 0, 0, 0, 0, 24 } } } },
    [GRO_K_808] = {
        [GRO_HAT]    = { 150, 0.60f, 1.0f, 0.03f, 0.8f, { { METAL, BAND, 1.0f, 205.3f, 0, 0, 8600, 1.4f, 0, 0, 26 }, { METAL, HIGH, 0.35f, 205.3f, 0, 0, 9800, 0.8f, 0, 0, 16 } } },
        [GRO_OPEN]   = { 760, 0.52f, 1.0f, 0.05f, 0.8f, { { METAL, BAND, 1.0f, 205.3f, 0, 0, 8300, 1.3f, 0, 0, 190 }, { METAL, HIGH, 0.3f, 205.3f, 0, 0, 9600, 0.8f, 0, 0, 70 } } },
        [GRO_CLAP]   = { 460, 0.86f, 1.2f, 0.16f, 0.5f, { { NOISE, BAND, 1.0f, 0, 0, 0, 1020, 1.9f, 0, 0, 30, 3, 10 }, { NOISE, BAND, 0.30f, 0, 0, 0, 1100, 1.2f, 6, 20, 95 }, { NOISE, HIGH, 0.12f, 0, 0, 0, 3200, 0.7f, 0, 0, 22, 3, 10 } } },
        [GRO_SHAKER] = { 60, 0.48f, 1.0f, 0.03f, 0.8f, { { NOISE, HIGH, 1.0f, 0, 0, 0, 5200, 0.8f, 5, 0, 7.5f } } },          /* maracas */
        [GRO_TICK]   = { 90, 0.56f, 1.0f, 0.08f, 0.7f, { { SINE, FULL, 1.0f, 2500, 0, 0, 0, 0, 0, 0, 10 }, { SINE, FULL, 0.2f, 5000, 0, 0, 0, 0, 0, 0, 3 } } },          /* claves */
        [GRO_KICK]   = { 1050, 0.95f, 1.25f, 0.0f, 0.4f, { { SINE, FULL, 1.0f, 47, 1.35f, 11, 0, 0, 1, 40, 270 }, { NOISE, LOW, 0.12f, 0, 0, 0, 3500, 0.7f, 0, 0, 1.4f } } } },
    [GRO_K_GARAGE] = {
        [GRO_HAT]    = { 80, 0.56f, 1.5f, 0.05f, 0.8f, { { NOISE, HIGH, 0.9f, 0, 0, 0, 9000, 1.1f, 0, 0, 10 }, { METAL, HIGH, 0.5f, 341, 0, 0, 8200, 1.0f, 0, 0, 13 } } },
        [GRO_OPEN]   = { 300, 0.50f, 1.4f, 0.08f, 0.8f, { { NOISE, HIGH, 0.8f, 0, 0, 0, 7600, 0.9f, 1, 30, 48 }, { METAL, HIGH, 0.6f, 341, 0, 0, 7400, 1.0f, 0, 20, 55 } } },
        [GRO_CLAP]   = { 300, 0.86f, 2.0f, 0.34f, 0.6f, { { NOISE, BAND, 0.9f, 0, 0, 0, 1900, 0.9f, 0, 0, 42, 2, 6 }, { SINE, FULL, 0.55f, 335, 0.35f, 7, 0, 0, 0, 0, 22 }, { SQUARE, BAND, 0.25f, 510, 0, 0, 1600, 1.2f, 0, 0, 10 }, { NOISE, HIGH, 0.2f, 0, 0, 0, 5200, 0.7f, 0, 0, 55 } } },     /* a snare and a clap */
        [GRO_SHAKER] = { 90, 0.42f, 1.0f, 0.06f, 0.8f, { { NOISE, BAND, 1.0f, 0, 0, 0, 8200, 1.5f, 8, 0, 9 } } },
        [GRO_TICK]   = { 170, 0.54f, 1.6f, 0.26f, 0.5f, { { SINE, FULL, 0.9f, 880, 0.12f, 4, 0, 0, 0, 0, 15 }, { SINE, FULL, 0.45f, 1390, 0, 0, 0, 0, 0, 0, 9 }, { NOISE, BAND, 0.4f, 0, 0, 0, 2400, 1.0f, 0, 0, 1.5f } } },          /* a block of wood */
        [GRO_KICK]   = { 420, 0.95f, 2.3f, 0.05f, 0.4f, { { SINE, FULL, 1.0f, 56, 3.4f, 13, 0, 0, 0, 14, 82 }, { SQUARE, LOW, 0.2f, 112, 1.5f, 8, 900, 0.7f, 0, 0, 18 }, { NOISE, BAND, 0.3f, 0, 0, 0, 3200, 0.9f, 0, 0, 2 } } } },
    [GRO_K_DUB] = {
        [GRO_HAT]    = { 190, 0.50f, 1.0f, 0.22f, 0.4f, { { NOISE, BAND, 1.0f, 0, 0, 0, 7000, 0.8f, 1, 0, 15 }, { METAL, BAND, 0.25f, 260, 0, 0, 6200, 1.0f, 0, 0, 22 } } },
        [GRO_OPEN]   = { 480, 0.46f, 1.0f, 0.28f, 0.4f, { { NOISE, BAND, 1.0f, 0, 0, 0, 6300, 0.7f, 3, 20, 80 }, { METAL, BAND, 0.25f, 260, 0, 0, 5600, 1.0f, 2, 10, 110 } } },
        [GRO_CLAP]   = { 560, 0.80f, 1.2f, 0.62f, 0.35f, { { NOISE, BAND, 1.0f, 0, 0, 0, 900, 1.2f, 0, 0, 48, 3, 11 }, { NOISE, BAND, 0.35f, 0, 0, 0, 2100, 0.9f, 1, 0, 60 } } },
        [GRO_SHAKER] = { 170, 0.40f, 1.0f, 0.22f, 0.4f, { { NOISE, BAND, 1.0f, 0, 0, 0, 5200, 1.1f, 18, 0, 22 } } },
        [GRO_TICK]   = { 380, 0.50f, 1.2f, 0.70f, 0.35f, { { SINE, FULL, 1.0f, 640, 0.3f, 6, 0, 0, 0, 0, 16 }, { SINE, FULL, 0.35f, 960, 0, 0, 0, 0, 0, 0, 9 } } },
        [GRO_KICK]   = { 640, 0.95f, 1.3f, 0.04f, 0.3f, { { SINE, FULL, 1.0f, 46, 1.9f, 24, 0, 0, 2, 30, 150 }, { NOISE, LOW, 0.10f, 0, 0, 0, 1800, 0.7f, 0, 0, 3 } } } },
};
#define FRAMES(k, s) ((uint32_t)(SOUND[k][s].ms * 44.1f))

/* six squares that do not fit together: the metal in every hat of that time */
static float metal(float *p, float hz)
{
    static const float OF[6] = { 1, 1.4827f, 1.8003f, 2.546f, 2.6303f, 3.8967f }; float x = 0;
    for (int k = 0; k < 6; k++) { x += p[k] < 0.5f ? 1.f : -1.f; p[k] += hz * OF[k] / GRO_RATE; if (p[k] >= 1) p[k] -= 1; }
    return x / 6;
}
static void layer(const struct layer *l, uint32_t seed, float *to, uint32_t n)
{
    struct flt f = { 0 }; float p[6] = { 0 }, down = fall(l->drop_ms), bend = l->drop; seed = seed * 2654435761u + 1;
    struct env e = { .v = 1, .down = fall(l->fall), .quick = fall(3), .rise = (int)(l->rise * 44.1f), .stay = (int)(l->stay * 44.1f), .hands = l->hands, .gap = (int)(l->gap * 44.1f) };
    if (l->end) flt_set(&f, l->cut, l->q);
    for (uint32_t i = 0; i < n; i++) {
        float d = l->hz * (1 + bend) / GRO_RATE, x; bend *= down;
        x = l->is == SINE ? sine(&p[0], d) : l->is == SQUARE ? square(&p[0], d) : l->is == METAL ? metal(p, l->hz) : white(&seed);
        if (l->end) { flt_run(&f, x); x = l->end == LOW ? f.low : l->end == BAND ? f.band : f.high; }
        to[i] += x * l->gain * env_run(&e, (int)i);
    }
}
/* one sound, left and right in turn. work: n x 3 */
static void one(int kit, int snd, int16_t *to, uint32_t n, float *work, struct room *r)
{
    const struct sound *s = &SOUND[kit][snd]; float *dry = work, *out = work + n, top = 1e-6f; struct flt cut[2][2];
    memset(dry, 0, n * sizeof *dry); memset(r, 0, sizeof *r); memset(cut, 0, sizeof cut); r->dark = s->dark;
    for (int k = 0; k < 4; k++) if (s->l[k].is) layer(&s->l[k], (uint32_t)(kit * 64 + snd * 8 + k), dry, n);
    for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) flt_set(&cut[c][k], snd == GRO_KICK ? 22 : 220, 0.7071f);          /* the kick only has to stand in the middle */
    for (uint32_t i = 0; i < n; i++) {
        float x = tanhf(dry[i] * s->drive), w[2] = { 0, 0 }, left = (float)(n - i), end = left < 882 ? left / 882 : 1;
        if (s->room > 0) room_run(r, x, &w[0], &w[1]);
        for (int c = 0; c < 2; c++) {
            float y = x + s->room * w[c];
            flt_run(&cut[c][0], y); y = cut[c][0].high;
            if (snd != GRO_KICK) { flt_run(&cut[c][1], y); y = cut[c][1].high; }
            y *= end; out[2 * i + c] = y; if (fabsf(y) > top) top = fabsf(y);           /* nothing ends with a click */
        }
    }
    for (uint32_t i = 0; i < 2 * n; i++) to[i] = (int16_t)(out[i] / top * s->level * 32767);
}
int gro_kit_begin(int kit, struct gro_kit *k)
{
    uint32_t all = 0;
    memset(k, 0, sizeof *k); k->kit = kit;
    for (int s = 0; s < GRO_SOUNDS; s++) all += FRAMES(kit, s);
    return (k->mem = malloc(2 * all * sizeof *k->mem)) ? 0 : -1;
}
int gro_kit_more(struct gro_kit *k)
{
    if (k->made >= GRO_SOUNDS) return 1;
    uint32_t n = FRAMES(k->kit, k->made), at = 0; for (int s = 0; s < k->made; s++) at += FRAMES(k->kit, s);
    float *work = malloc(3 * n * sizeof *work + sizeof(struct room));
    if (!work) return -1;
    one(k->kit, k->made, k->mem + 2 * at, n, work, (struct room *)(void *)(work + 3 * n)); free(work);
    k->s[k->made] = (struct gro_snd){ k->mem + 2 * at, n };
    return ++k->made == GRO_SOUNDS;
}
int gro_kit_make(int kit, struct gro_kit *k)
{
    int r = gro_kit_begin(kit, k);
    while (!r) r = gro_kit_more(k);
    if (r < 0) gro_kit_free(k);
    return r < 0 ? -1 : 0;
}
void gro_kit_free(struct gro_kit *k) { free(k->mem); memset(k, 0, sizeof *k); }
const char *gro_kit_name(int kit) { static const char *const N[GRO_KITS] = { "HOUSE", "808", "GARAGE", "DUB" }; return N[(unsigned)kit < GRO_KITS ? kit : 0]; }
