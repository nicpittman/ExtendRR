/* kart_rivals.c -- ExtendRR: RR Arcade, RACERR: the four who are always there, and what they say.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define FK_SMALL
#include "kart.h"

const char *const ka_names[KA_WHO] = { "DECK 1", "DECK 2", "DJ Sync Button", "Vinyl Vince", "MC Feedback", "Laptop Larry" };
const char *const ka_items[5] = { "", "SLIPMAT", "AIRHORN", "ECHO", "SYNC LEECH" };
const char *const ka_says[KA_WHO][5] = {
    { 0 }, { 0 },
    { "In time. As always.", "I feel nothing.", "0.00 %.", "Was that a mistake? Interesting.", "You may follow me." },
    { "This road has no warmth.", "We used to push them by hand.", "It was better before the drop.", "Your tyres. Wrong pressing.", "You call that a groove?" },
    { "MAKE SOME ROOM!", "ONE TWO! ONE TWO!", "THIS SIDE! NO, THIS SIDE!", "I CAN'T HEAR YOU!", "WHO IS FASTEST? NOT YOU!" },
    { "Updating. Please do not overtake.", "Nearly done. 99 %.", "It worked at home.", "Running on battery.", "Restarting. Twice." } };

/* thousandths of full speed: each one's own, and each level's */
static const int16_t PACE[4] = { 975, 965, 960, 1015 }, LEVEL[ARC_LEVELS] = { 976, 992, 1025 };
static const uint8_t PADS[ARC_LEVELS] = { 50, 60, 80 };                 /* % of the pads and boxes they see */
#define UPDATE_MS 2600

void ka_speak(struct ka_game *g, struct ka_kart *k, int line)
{
    if (k->who < KA_SYNC || (k->said && k->say_t < 2500)) return;
    k->said = (uint8_t)(line ? line : k->who == KA_LARRY ? 3 + fk_below(&g->rng, 3) : 1 + fk_below(&g->rng, 5)); k->say_t = 0;
}

/* How far of the race it has driven, 0 .. 100 */
static int32_t driven(const struct ka_game *g, const struct ka_kart *k)
{
    if (!g->song) return (k->z - g->lap_len) / 1000 * 100 / (g->lap_len / 1000 * g->laps + 1);
    return g->s.end > g->s.off ? (g->s.road >> 16) * 100 / (g->s.end - g->s.off) : 0;
}

void ka_rival(struct ka_game *g, struct ka_kart *k, const struct arc_music *m)
{
    int32_t base = ka_full(g), pace = PACE[k->who - KA_SYNC] * LEVEL[g->level] / 1000, i = k->z / KA_SEG, ref = g->k[0].z, gap, way, x;
    const struct ka_seg *s = ka_at(g, i), *far = ka_at(g, i + 6); struct ka_kart *near = &g->k[0];
    (void)m;
    if (g->players == 2) { int32_t d = fk_abs(g->k[1].z - k->z) - fk_abs(near->z - k->z); if (g->k[1].z > ref) ref = g->k[1].z; if (d < -2500 || (d < 2500 && (g->ear.beats >> 4 & 1) != g->flip)) near = &g->k[1]; }           /* both as near: they take turns */
    if (g->ear.new_beat || k->who != KA_SYNC) k->lane = far->curve * s->half / 2;       /* the inside of the next bend; Sync Button decides on the beat only */
    if (k->who != KA_SYNC) for (int j = 1; j < 9; j++) {                  /* a pad, or a box if there is a hand free */
        const struct ka_seg *a = ka_at(g, i + j); int lane = a->what & KW_PAD ? (a->what & KW_LANE) - 1 : (int)(k->who + (i + j)) % 3 - 1;
        if (!(a->what & (KW_PAD | (k->item ? 0 : KW_BOX)))) continue;
        if ((uint32_t)((i + j) * 37 + k->who * 61) % 100 < PADS[g->level]) k->lane = lane * a->half * 58;
        break;
    }
    switch (k->who) {
    case KA_VINCE: k->lane += fk_sin(g->t / 9) * s->half * 12 / 1024; pace += fk_sin(g->t * 5 / 9) * 40 / 1024; break;                   /* wow, and flutter */
    case KA_MC: pace += g->ear.beats & 8 ? 75 : -60; if (fk_abs(near->z - k->z) < 22000) k->lane = near->x; break;
    case KA_LARRY:
        if (k->wait > 0) { k->wait = (int16_t)(k->wait - ARC_STEP_MS); pace = 0; if (k->wait <= 0) ka_speak(g, k, 5); }
        else if (k->updates < 2 && !k->done && driven(g, k) >= (k->updates ? 74 : 38)) { k->updates++; k->wait = UPDATE_MS; ka_speak(g, k, k->updates); }
        break;
    default: break;
    }
    if (k->done) pace = 700;
    else if (!g->song) { gap = k->z - ref; pace += gap > 15000 ? -fk_clamp((gap - 15000) / 500, 0, 130) : gap < -15000 && pace ? fk_clamp((-15000 - gap) / 700, 0, 70) : 0; }      /* never far away, before or behind */
    else if (pace) { gap = k->z - g->s.now_z; pace += fk_clamp(-gap / 500, -110, 110) + 30; }
    if (pace < 0) pace = 0;
    if (k->slow > 0) pace = pace * 62 / 100;
    if (k->boost > 0) pace = pace * ka_tune.boost / 100;
    for (int p = 0; p < g->players; p++) if (g->k[p].leech > 0 && &g->k[g->k[p].host] == k) pace = pace * 94 / 100;
    if (k->spin > 0) pace = pace / 4;
    x = base / 1000 * pace;
    k->v = fk_near(k->v, x, k->v < x ? base * 10 / ka_tune.speed_up * 5 / 4 : pace == 0 || k->spin ? base * 10 / 1500 : base * 10 / 3000);
    for (int j = 0; j < g->karts; j++) {                                  /* around whoever is slower, more gently from further away */
        const struct ka_kart *o = &g->k[j]; int32_t dz = o->z - k->z;
        if (o == k || dz < 0 || dz > 16000 || o->v > k->v + 800 || fk_abs(o->x - k->lane) > 1900) continue;
        way = (o->x > 0 ? -2100 : 2100) * (16000 - dz) / 12000; k->lane = o->x + way; break;
    }
    for (int j = 0; j < KA_MATS; j++) if (g->mat[j].on && k->who != KA_LARRY && (g->mat[j].from ^ j ^ k->who) & 1) {        /* some see a slipmat, some do not */
        int32_t dz = ka_place(g, g->mat[j].z) - ka_place(g, k->z);
        if (dz > 0 && dz < 9000 && fk_abs(g->mat[j].x - k->x) < 1200) k->lane = g->mat[j].x + (g->mat[j].x > 0 ? -1800 : 1800);
    }
    x = s->half * 100 - 1100; k->lane = fk_clamp(k->lane, -x, x);
    k->vx += (fk_clamp((k->lane - k->x) * 3, -5500, 5500) - k->vx) / 12; k->steer = fk_clamp(k->vx / 6, -1000, 1000);
    k->x += k->vx * (k->v > base / 5 ? 5 : k->v * 25 / (base + 1)) / 500; k->z += k->v / 100 * (1000 + s->curve * (k->x / 100) / s->half * ka_tune.line / 100) / 1000;
}
