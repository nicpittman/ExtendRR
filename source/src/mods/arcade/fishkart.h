/* fishkart.h -- ExtendRR: what FISHRR, RACERR and BlockRR share: whole-number maths and an ear for the song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whole numbers only, so that a game is the same on the player, in the tests and in the browser.
 */
#ifndef XRR_FISHKART_H
#define XRR_FISHKART_H
#include "arcade.h"
#if defined __GNUC__ && !defined __clang__ && defined FK_SMALL
#pragma GCC optimize("Os")                /* the rules run 100 times a second and are short: small matters more than fast */
#endif

/* A turn of the jog wheel in steps. From the player's code, not measured: JogPulse counts one step as 110.25
 * samples of a record that takes 1.8 s to turn. */
#define FK_TURN 720

static inline int32_t fk_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t fk_abs(int32_t v) { return v < 0 ? -v : v; }
static inline int32_t fk_near(int32_t v, int32_t to, int32_t by) { return v < to ? (to - v > by ? v + by : to) : (v - to > by ? v - by : to); }
static inline uint32_t fk_rnd(uint32_t *s) { uint32_t x = *s ? *s : 0x9e3779b9u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline int32_t fk_below(uint32_t *s, int32_t n) { return (int32_t)((uint64_t)fk_rnd(s) * (uint32_t)n >> 32); }

/* sine: 1024 = a full turn, +-1024. Two parabolas, made rounder: at most 1 in 1000 off */
static inline int32_t fk_sin(int32_t a)
{
    int32_t x = (a & 511) - 256, y;
    y = 1024 - (x * x >> 6);
    y = y + ((y * y >> 10) - y) * 231 / 1024;
    return a & 512 ? -y : y;
}
static inline int32_t fk_root(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
    return (int32_t)r;
}

/* What the games hear. fk_hear() once a step. A song that is moved, changed or stopped only ever counts as one more beat. */
struct fk_ear {
    uint32_t last_beat, beats;            /* beats heard since the start */
    int32_t  low, slow;                   /* the bass now, and over some seconds; x 256 */
    uint16_t quiet, after;                /* beats a breakdown has lasted; beats since a drop, 0xffff = none yet */
    int16_t  beat_ms;                     /* 240 .. 1500 */
    uint8_t  on, new_beat, new_16, slot, dropped, lead;                 /* slot: sixteenth in the bar, 0 .. 15 */
};
static inline void fk_hear(struct fk_ear *e, const struct arc_music *m)
{
    int bar = (m->beat_in_bar - 1) & 3, slot = bar * 4 + (m->beat_q8 >> 6 & 3), first = !e->on;
    e->beat_ms = (int16_t)(6000000u / (uint32_t)fk_clamp((int32_t)(m->bpm_x100 > 25000 ? 25000 : m->bpm_x100), 4000, 25000));
    e->new_beat = first || m->beat != e->last_beat; e->new_16 = first || slot != e->slot; e->slot = (uint8_t)slot; e->dropped = 0;
    if (first) { e->on = 1; e->low = e->slow = m->low << 8; e->after = 0xffff; }
    e->low += ((m->low << 8) - e->low) / 32; e->slow += ((m->low << 8) - e->slow) / 400;
    if (e->new_beat) {
        e->last_beat = m->beat; e->beats++;
        if (e->after != 0xffff) e->after++;
        if (m->drop_known ? m->drop_beats == 0 && e->lead : e->quiet >= 8 && e->low > 100 << 8) { e->dropped = 1; e->after = 0; }
        e->lead = m->drop_known && m->drop_beats > 0;
        e->quiet = (uint16_t)(e->slow < 56 << 8 ? e->quiet + (e->quiet < 999) : e->low > 100 << 8 ? 0 : e->quiet);
    }
}
/* ms to the nearest beat, before or after */
static inline int32_t fk_off_beat(const struct fk_ear *e, const struct arc_music *m)
{
    int32_t q = m->beat_q8 & 255;
    return (q < 128 ? q : 256 - q) * e->beat_ms / 256;
}
#endif
