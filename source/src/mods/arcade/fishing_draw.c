/* fishing_draw.c -- ExtendRR: RR Arcade, FISHRR: the picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Night. The water belongs to the fish: what a player reads stays in the sky and at their own edge.
 */
#define FK_SMALL
#include "fishing.h"
#include "arc_gfx.h"
#include "fishing_look.h"

#define F(v) ((float)(v))
#define AT(v) (F(v) / 256)                /* a place of the rules in units */
static const arc_rgb DECK[2] = { ARC_DECK1, ARC_DECK2 };
static const struct { arc_rgb top, low, ray; } WATER[5] = {               /* lagoon, reef, house, trench, rapids */
    { 0x0c5a56, 0x03131c, 0x7cf0c0 }, { 0x3a2f86, 0x0a0a2a, 0xff9ae0 }, { 0x0f4f8f, 0x030b22, 0x9fd8ff }, { 0x27365e, 0x04060f, 0xb9c4ff }, { 0x0a5f7c, 0x060a26, 0xa0fff0 } };
#define RED 0xff3b4e
#define WOOD 0x1b2133

static const char *const SAID[FS_SAYS] = { "", "NOT A SOUND", "TOO EARLY", "THANKS FOR THE BAIT", "ON THE BEAT", "HOOKED", "ONLY REVERB", "CLIPPED", "FADED OUT", "HEY! MINE!", "BACK TO BACK", "MIXED OUT", "SOMETHING TOOK IT", "SCRATCH!", "DEAD AIR", "IN THE MIX" };

static void sky(struct arc_canvas *c, const struct fi_game *g, float beat)
{
    uint32_t h = 11;
    arc_rect(c, 0, 0, 400, F(FI_TOP - 2), 0x070818, 255);
    for (int i = 0; i < 26; i++) { uint32_t r = arc_rand(&h); arc_rect(c, F(r % 400), F((r >> 9) % 60), .5f, .5f, ARC_INK, 60 + (int)((r >> 16) % 120)); }
    if (g->players == 2 || g->a[0].phase != FA_CARD) {                    /* the moon is a record */
        float x = g->players == 2 ? 200 : 332, y = 31, a = beat / 8;
        arc_glow(c, x, y, 25, 25, 0x6a6aa8, 80); arc_disc(c, x, y, 16, 0x141828, 255); arc_ring(c, x, y, 16, .7f, 0x8f9cc4, 255);
        arc_ring(c, x, y, 12, .5f, 0x39415c, 255); arc_ring(c, x, y, 9, .5f, 0x39415c, 255); arc_disc(c, x, y, 5.5f, ARC_GOLD, 255); arc_disc(c, x, y, .9f, 0x141828, 255);
        arc_line(c, x + arc_cos(a) * 8, y + arc_sin(a) * 8, x + arc_cos(a) * 14.5f, y + arc_sin(a) * 14.5f, .7f, 0xc9d3ea, 170);
    }
}
/* a big one of its kind looks it */
static float size_of(const struct fi_fish *f)
{
    const struct fi_kind *k = &fi_kinds[f->kind];
    return f->kind == FK_WOBBLE ? 1.8f : k->flags & FF_JUNK ? 1.1f : .95f + .45f * arc_clamp(F((int32_t)(f->grams / 10) - k->small) / F(k->big - k->small + 1), 0, 1);
}
static float wave(float x, float beat, float h) { return F(FI_TOP - 2) + arc_sin(x / 90 + beat / 16) * 1.3f * h + arc_sin(x / 37 - beat / 11) * .6f * h; }

static void water(struct arc_canvas *c, const struct fi_game *g, const struct arc_music *m, float beat)
{
    int w = g->water < 5 ? g->water : 0, old = g->water_was < 5 ? g->water_was : 0; float f = arc_clamp(F(g->water_t) / 4000, 0, 1), bass = F(m->low) / 255, dim = g->legend == 1 || g->legend == 2 ? .35f : 0, xy[2 * 46]; int n = 0;
    /* a breakdown is calm and clear, before a drop bubbles rise, at the drop the water lights up and calms again */
    float calm = arc_clamp((F(g->ear.quiet) - 3) / 6, 0, 1), since = g->ear.after < 16 ? F(g->ear.after) + F(m->beat_q8 & 255) / 256 : 16, party = 1 - since / 16, rise = m->drop_known && m->drop_beats > 0 && m->drop_beats <= 16 ? 1 - F(m->drop_beats - 1) / 18 : arc_clamp(1 - since / 6, 0, 1); uint32_t h = 5;
    arc_rgb top = arc_mix(arc_mix(WATER[old].top, WATER[w].top, f), 0x120428, dim), low = arc_mix(WATER[old].low, WATER[w].low, f), ray = arc_mix(WATER[old].ray, WATER[w].ray, f);
    top = arc_mix(top, ray, .22f * party); arc_ground(c, arc_mix(top, 0xffffff, .04f), low);          /* first of all: a ground costs a quarter of a card, and the sky covers the rest */
    sky(c, g, beat);
    for (int i = 0; i < 2; i++) { float x = F(96 + i * 172) + arc_sin(beat / 32 + F(i) * .3f) * 10; arc_strip(c, x, x + 38, FI_TOP, x - 66, x - 6, 212, ray, 9 + (int)(bass * 7 + calm * 12)); }
    if (rise > 0) for (int i = 0; i < 16; i++) { uint32_t r = arc_rand(&h); float y = beat / (8 + F(r >> 28)) + F(r >> 8 & 255) / 256; y -= F((int)y); arc_ring(c, F(r % 392) + 4 + arc_sin(beat / 4 + F(i) * .3f) * 2, F(FI_BED) - y * F(FI_BED - FI_TOP - 4), 1.2f + F(i % 3) * .7f, .6f, ray, (int)(170 * rise)); }
    for (int i = 0; i <= 40; i++) { xy[n++] = F(i * 10); xy[n++] = wave(F(i * 10), beat, 1 - calm * .7f); }
    arc_ribbon(c, xy, 41, 1, 1, arc_mix(ray, 0xffffff, .3f), 230);
    n = 0; for (int i = 0; i <= 16; i++) { xy[n++] = F(i * 25); xy[n++] = F(FI_BED + 3) + arc_sin(F(i) * .37f) * 3 - arc_sin(F(i) * .13f) * 3; }
    xy[n++] = 400; xy[n++] = 241; xy[n++] = 0; xy[n++] = 241; arc_poly(c, xy, n / 2, 0x02040c, 255);
    for (int i = 0; i < 7; i++) {                                         /* weed, and it dances */
        static const int16_t X[7] = { 26, 40, 118, 196, 212, 301, 372 }; float x = X[i], h = F(13 + i * 7 % 11), s = arc_sin(beat / 4 + x / 60) * (2 + bass * 3); const float q[] = { x, FI_BED + 6, x + s * .3f, FI_BED + 4 - h * .5f, x + s, FI_BED + 2 - h };
        arc_ribbon(c, q, 3, 2.2f, .5f, arc_mix(low, ray, .22f), 255);
    }
}

/* Felt, never seen: a darker dark with two eyes */
static void sub_bass(struct arc_canvas *c, const struct fi_game *g)
{
    float x = AT(g->eyes_x), o = F(g->eyes) / 255;
    if (g->eyes < 4) return;
    arc_oval(c, x - 34, F(FI_BED - 9), 62, 13, 0x02040c, (int)(110 * o)); arc_oval(c, x + 2, F(FI_BED - 7), 26, 9, 0x02040c, (int)(110 * o));
    for (int i = 0; i < 2; i++) { arc_oval(c, x + F(i * 11), F(FI_BED - 9), 2.4f, 1.7f * o, ARC_GOLD, (int)(230 * o)); arc_disc(c, x + F(i * 11), F(FI_BED - 9), .7f, 0x02040c, (int)(255 * o)); }
}

static void a_boat(struct arc_canvas *c, const struct fi_game *g, int p, float beat)
{
    const struct fi_angler *a = &g->a[p]; float s = p ? -1 : 1, x = p ? 348 : 52, y = arc_sin(beat / 8 + F(p) * .4f) * .9f, bend = F(a->tension) / 1000, tx = F(a->tip), ty = F(FI_TIP_Y) + y, nod = arc_sin(beat) * .5f; arc_rgb col = DECK[p];
    const float hull[] = { x - 27, 57 + y, x + 27, 57 + y, x + 20, 71 + y, x - 20, 71 + y };
    if (a->phase == FA_FIGHT) { ty += bend * 5; tx += s * bend * 3; }
    arc_poly(c, hull, 4, WOOD, 255); arc_round(c, x - 29, 55 + y, 58, 3, 1.5f, col, 255); arc_line(c, x - 21, 63 + y, x + 21, 63 + y, .5f, 0x3a4462, 255);
    arc_round(c, x - 7, 41 + y, 14, 15, 5, arc_mix(col, 0x0a0c16, .28f), 255);
    arc_disc(c, x, 34 + y + nod, 6.4f, 0xf0c4a0, 255); arc_arc(c, x, 34 + y + nod, 7.4f, 1.6f, .73f, 1.27f, 0x0a0c16, 255); arc_round(c, x - 9.2f, 32 + y + nod, 3.6f, 6, 1.6f, col, 255); arc_round(c, x + 5.6f, 32 + y + nod, 3.6f, 6, 1.6f, col, 255);
    arc_disc(c, x + s * 3, 33.6f + y + nod, .8f, 0x0a0c16, 255);
    { float rod[14], hx = x + s * 5, hy = 48 + y, mx = x + s * (26 + bend * 5), my = 30 + y - bend * 13;                                  /* one bow from the hand to the tip */
      for (int i = 0; i < 7; i++) { float u = F(i) / 6, v = 1 - u; rod[i * 2] = v * v * hx + 2 * v * u * mx + u * u * tx; rod[i * 2 + 1] = v * v * hy + 2 * v * u * my + u * u * ty; }
      arc_ribbon(c, rod, 7, 1.6f, .6f, 0xe6dcc8, 255); }
    if (a->phase == FA_POWER) { float f = F(a->power) / 1000; arc_arc(c, x, 34 + y, 13, 1.6f, p ? 1 - f * .5f : 0, p ? 1 : f * .5f, f > .97f ? ARC_GOLD : col, 255); }
    if (a->phase >= FA_FLY && a->phase <= FA_FIGHT) {
        const struct fi_fish *f = a->phase == FA_FIGHT ? &g->f[a->fish] : 0; float bx = AT(a->x) + (f ? F(f->face) * fi_look_nose(f->kind) * size_of(f) : 0), by = AT(a->y), sag = a->phase == FA_FIGHT ? (1 - arc_clamp(bend * 1.6f, 0, 1)) * 10 : 5; arc_rgb line = bend > .86f ? RED : arc_mix(0xdfe8ff, ARC_GOLD, arc_clamp(bend * 2 - .8f, 0, 1));
        const float q[] = { tx, ty, tx + (bx - tx) * .33f, ty + (by - ty) * .33f + sag, tx + (bx - tx) * .66f, ty + (by - ty) * .66f + sag, bx, by }; for (int i = 0; i < 6; i += 2) arc_beam(c, q[i], q[i + 1], q[i + 2], q[i + 3], .55f, line, 220);
        if (a->phase != FA_FIGHT) { arc_disc(c, bx, by, 2, col, 255); arc_ring(c, bx, by, 3.2f, .5f, ARC_INK, 200); }
        if (a->phase == FA_BITE) { float f = F(a->t % 350) / 350; arc_ring(c, bx, by, 4 + f * 12, 1, ARC_GOLD, (int)(255 * (1 - f))); }
        if (a->phase == FA_WAIT && a->t < 700) { float f = F(a->t) / 700; arc_hoop(c, bx, F(FI_TOP - 1), 3 + f * 16, 1 + f * 2, .7f, ARC_INK, (int)(220 * (1 - f))); }
    }
}

static void fishes(struct arc_canvas *c, const struct fi_game *g, float beat)
{
    for (int i = 0; i < FI_FISH; i++) {
        const struct fi_fish *f = &g->f[i]; float x = AT(f->x), y = AT(f->y), at = beat / 2 + F(f->seed % 64) / 64, s = size_of(f); int a = f->seen, way = f->face;
        if (!f->mode) continue;
        if (f->mode == FM_HOOKED) { at *= f->run ? 4 : 2; if (f->warn) x += arc_sin(at * 6) * 1.2f; }
        if (f->mode == FM_FLEE) a = (int)(F(a) * arc_clamp(1 - F(f->t - 1200) / 1800, 0, 1));
        if (fi_kinds[f->kind].flags & FF_JUNK && f->mode != FM_HOOKED) way = 1;
        if (fi_kinds[f->kind].flags & FF_RARE || f->kind == FK_WOBBLE) { float r = fi_look_size(f->kind) * s; arc_glow(c, x, y, r * 1.35f, r * .9f, fi_look_colour(f->kind), (f->kind == FK_WOBBLE ? 120 : 60) * a / 255); }
        fi_look(c, f->kind, x, y, s, way, at, a * (f->fake ? 4 - f->fake : 4) / 4, 0);
    }
}

/* The line's tension at the player's own edge, as a level meter. Grey is too quiet, green is right and tires the fish, amber is loud, red clips.
 * The good part keeps a bright line beside it, so that it can be found when the meter is down */
static void gauge(struct arc_canvas *c, const struct fi_game *g, int p, float beat)
{
    const struct fi_angler *a = &g->a[p]; const struct fi_fish *f = &g->f[a->fish]; float x = p ? 386 : 4, y0 = 208, tx = p ? 379 : 21;
    arc_rect(c, x - 1, y0 - 17 * 6.8f, 12, 17 * 6.8f + 1, 0x05060b, 190);
    for (int i = 0; i < 17; i++) {                                        /* 70 each: the rules' 420, 860 and 1000 */
        int on = a->tension >= i * 70 + 35; arc_rgb col = i > 13 ? RED : i > 11 ? 0xffb020 : i > 5 ? 0x3dff8b : on && a->tension > 420 ? 0x1f9c58 : 0x8792ad;
        arc_rect(c, x, y0 - F(i + 1) * 6.8f + 1.4f, 10, 5.4f, on ? col : arc_mix(0x0b0e1a, col, i > 5 && i < 12 ? .3f : .16f), 255);
    }
    arc_rect(c, p ? x - 3.5f : x + 12, y0 - 12 * 6.8f + 1.4f, 1.5f, 6 * 6.8f - 1.4f, 0x3dff8b, 255);
    if (f->warn || f->run) { float w = f->run ? 1 : .5f + .5f * arc_sin(beat * 2); arc_word(c, tx, 86, 7, p ? ARC_RIGHT : ARC_LEFT, f->run ? "IT DROPS" : "BUILD-UP", f->run ? RED : ARC_GOLD, 130 + (int)(125 * w), .12f); }
}
/* Depth is frequency: quiet marks at the edge, and where the bait is */
static void marks(struct arc_canvas *c, const struct fi_game *g, int p, int right)
{
    static const struct { uint32_t hz10; const char *s; } M[4] = { { 100000, "10 kHz" }, { 10000, "1 kHz" }, { 1000, "100 Hz" }, { 400, "40 Hz" } }; const struct fi_angler *a = &g->a[p]; float x = right ? 400 : 0, s = right ? -1 : 1;
    for (int i = 0; i < 4; i++) { float y = AT(fi_depth(M[i].hz10)); arc_rect(c, right ? 395 : 0, y - .5f, 5, 1, ARC_SOFT, 170); arc_text(c, x + s * 8, y, ARC_T11, right ? ARC_RIGHT : ARC_LEFT, M[i].s, ARC_SOFT, 170); }
    if (a->phase == FA_WAIT || a->phase == FA_BITE) { float y = AT(a->y); const float q[] = { x, y - 3.5f, x + s * 6, y, x, y + 3.5f }; arc_poly(c, q, 3, DECK[p], 255); }
}

/* A catch is held up in the sky: nothing in the water is covered */
static void a_card(struct arc_canvas *c, const struct fi_game *g, int p, float beat)
{
    const struct fi_angler *a = &g->a[p]; const struct fi_kind *k = &fi_kinds[a->card]; int two = g->players == 2; char t[32]; float in = arc_ease(F(a->t) / 260), x = two ? (p ? 252 : 148) : 200, y = two ? 20 : 24, r = fi_look_size(a->card), s = arc_clamp((two ? 20 : 30) / r, .8f, 3.4f) * in;
    if (two) { float most = 181 - arc_text_w(ARC_T11, k->name) / 2; if (!p && x > most) x = most; if (p && x < 400 - most) x = 400 - most; }         /* a long name keeps clear of the record in the sky */
    if (a->card_pair) { fi_look(c, FK_DRUM, x - r * s * .8f, y - 4, s * .8f, 1, beat / 2, 255, 0); fi_look(c, FK_BASS, x + r * s * .7f, y + 4, s * .8f, 1, beat / 2 + .3f, 255, 0); }
    else fi_look(c, a->card, x, y, s, p ? -1 : 1, beat / 2, 255, 0);
    fi_weight(arc_cat(fi_hz(t, a->card_hz10), two ? "  " : "    "), a->card_grams); if (!two) { const char *name = a->card_pair ? "Drum & Bass" : k->name; arc_text(c, 246, 14, arc_text_w(ARC_T22, name) > 146 ? ARC_T16 : ARC_T22, ARC_LEFT, name, ARC_INK, 255); }
    if (two) { arc_text(c, x, 43, ARC_T11, ARC_MID, a->card_pair ? "Drum & Bass" : k->name, ARC_INK, 255); arc_text(c, x, 52, ARC_T11, ARC_MID, t, a->card_new ? ARC_GOLD : DECK[p], 255); return; }
    arc_text(c, 246, 29, ARC_T11, ARC_LEFT, a->card_pair ? fi_kinds[FK_BASS].line : k->line, ARC_SOFT, 255);
    arc_text(c, 246, 43, ARC_T16, ARC_LEFT, t, ARC_GOLD, 255);
    if (a->card_new || a->card_best) arc_text(c, 246, 57, ARC_T11, ARC_LEFT, a->card_new ? "NEW IN THE BOOK" : "YOUR BIGGEST", ARC_MINT, 255);
}

static void a_side(struct arc_canvas *c, const struct fi_game *g, int p, float beat)
{
    const struct fi_angler *a = &g->a[p]; float x = p ? 392 : 8; int al = p ? ARC_RIGHT : ARC_LEFT; char t[24], *e;
    e = arc_num(t, a->grams / 1000); *e++ = '.'; *e++ = (char)('0' + a->grams / 100 % 10); if (a->grams < 10000) *e++ = (char)('0' + a->grams / 10 % 10); arc_cat(e, " KG");       /* a stick of 20 g counts, and shows */ arc_word(c, x, 12, 10, al, t, DECK[p], 255, 0);
    if (a->phase == FA_FIGHT) gauge(c, g, p, beat);
    if (g->players == 1 || a->phase != FA_FIGHT) marks(c, g, p, g->players == 1 || p);
    if (a->phase <= FA_BITE && a->phase != FA_FLY) {                      /* the bait: four dots and its name */
        float w = arc_word_w(10, t) + 12, x0 = p ? 392 - w - 21 : 8 + w;
        for (int i = 0; i < FI_BAITS; i++) { float bx = x0 + F(i) * 7; arc_disc(c, bx, 12, i == a->bait ? 2.2f : 1.2f, i == a->bait ? DECK[p] : ARC_SOFT, i == a->bait ? 255 : 130); if (i == a->bait) arc_text(c, p ? x0 - 7 : x0 + 28, 12, ARC_T11, al, fi_baits[i], ARC_INK, 230); }
    }
    if (a->phase == FA_BITE) arc_word(c, x, 98, 11, al, "NOW!", ARC_GOLD, 255, .12f);
    else if (a->say) { float up = arc_ease(F(a->say_t) / 160); int fade = a->say_t > 1300 ? (1600 - a->say_t) * 255 / 300 : 255; float w = p ? 379 : 21; arc_word(c, a->phase == FA_FIGHT ? w : x, (a->phase == FA_FIGHT ? 108 : 98) + (1 - up) * 4, 7, al, SAID[a->say], a->say == FS_SNAP || a->say == FS_THEFT || a->say == FS_ATE || a->say == FS_TOOK || a->say == FS_SLACK ? RED : ARC_INK, (int)(up * F(fade)), .12f); }
}

/* The end: one player gets the catch book, from the highs down to the sub; two the scales */
static void the_book(struct arc_canvas *c, const struct fi_game *g, const struct arc_final *o)
{
    char t[24], *e; int n = 0; uint8_t at[FK_KINDS];
    arc_ground(c, ARC_NIGHT, 0x0d1030);
    for (int i = 0; i < FK_KINDS; i++) { int j = i; n += g->book[i].n != 0; for (; j > 0 && fi_kinds[at[j - 1]].hz10 < fi_kinds[i].hz10; j--) at[j] = at[j - 1]; at[j] = (uint8_t)i; }
    arc_word(c, 14, 17, 12, ARC_LEFT, "CATCH BOOK", ARC_INK, 255, .12f); e = arc_num(t, n); e = arc_cat(e, " / "); arc_num(e, FK_KINDS); arc_word(c, 148, 17, 9, ARC_LEFT, t, ARC_SOFT, 255, 0);
    fi_weight(t, (uint32_t)g->a[0].grams); arc_word(c, 386, 17, 12, ARC_RIGHT, t, ARC_GOLD, 255, 0);
    if (!o->known[0] || g->a[0].grams > o->best[0]) arc_text(c, 386, 30, ARC_T11, ARC_RIGHT, "NEW BEST", ARC_MINT, 255);
    for (int j = 0; j < FK_KINDS; j++) {
        int i = at[j], late = (int)(o->ms > 9000 ? 9000 : o->ms) - j * 40, have = g->book[i].n != 0; float x = 32 + F(j % 7) * 56, y = 47 + F(j / 7) * 37, s = arc_clamp(16 / fi_look_size(i), .5f, 1.3f);
        if (late < 0) break;
        if (i == FK_SUB && have) for (int k = 0; k < 2; k++) { arc_oval(c, x - 5 + F(k * 11), y, 3, 2, ARC_GOLD, 255); arc_disc(c, x - 5 + F(k * 11), y, .8f, 0, 255); }
        else fi_look(c, i, x, y, s, 1, .1f, 255, have ? 0 : i == FK_SUB ? 0x141830 : 0x2b3558);
        fi_hz(t, fi_hz10(i, g->book[i].best * 10u)); arc_text(c, x, y + 13, ARC_T11, ARC_MID, t, have ? ARC_INK : 0x5a6688, 255);       /* also of those that are missing: that is where to look */
        if (have) { if (i == FK_SUB) arc_cat(t, "felt"); else fi_weight(t, g->book[i].best * 10u); arc_text(c, x, y + 21, ARC_T11, ARC_MID, t, ARC_SOFT, 255); }
    }
}
static void the_scales(struct arc_canvas *c, const struct fi_game *g, const struct arc_final *o)
{
    float beat = F(o->ms & 0xffff) / 500;
    int32_t a = g->a[0].grams, b = g->a[1].grams; float f = arc_ease(F(o->ms) / 2200), tilt = a + b ? F(b - a) / F(a + b) * 60 * f : 0; char t[24];
    if (tilt > 34) tilt = 34;
    if (tilt < -34) tilt = -34;
    arc_ground(c, ARC_NIGHT, 0x0d1030); arc_line(c, 200, 88, 200, 206, 2, 0x4a5574, 255); arc_round(c, 168, 205, 64, 5, 2.5f, 0x4a5574, 255); arc_line(c, 96, 96 - tilt, 304, 96 + tilt, 2, 0xc9d3ea, 255); arc_disc(c, 200, 96, 4, ARC_GOLD, 255);
    for (int p = 0; p < 2; p++) {
        float x = p ? 304 : 96, y = 96 + (p ? tilt : -tilt); int best = 0, win = o->ms > 2200 && (p ? b > a : a > b);
        arc_line(c, x, y, x - 34, y + 62, .7f, 0x8f9cc4, 255); arc_line(c, x, y, x + 34, y + 62, .7f, 0x8f9cc4, 255); arc_round(c, x - 40, y + 62, 80, 4, 2, DECK[p], 255); best = g->a[p].card;
        if (g->a[p].landed) fi_look(c, best, x, y + 48, arc_clamp(26 / fi_look_size(best), .6f, 2), p ? -1 : 1, beat / 2, 255, 0);
        fi_weight(t, (uint32_t)(F(p ? b : a) * f)); arc_word(c, x, 28, 18, ARC_MID, t, DECK[p], 255, 0); arc_text(c, x, 48, ARC_T11, ARC_MID, win ? "WINS THE POND" : p ? "DECK 2" : "DECK 1", win ? ARC_GOLD : ARC_SOFT, 255);
    }
}

void fishing_draw(const void *v, struct arc_canvas *c, const struct arc_music *m)
{
    const struct fi_game *g = v; float beat = F(g->ear.beats & 1023) + F(m->beat_q8 & 255) / 256; char t[48], *e;
    water(c, g, m, beat); sub_bass(c, g); fishes(c, g, beat);
    for (int p = 0; p < g->players; p++) a_boat(c, g, p, beat);
    for (int p = 0; p < g->players; p++) { if (g->a[p].phase == FA_CARD) a_card(c, g, p, beat); a_side(c, g, p, beat); }
    e = arc_cat(t, fi_waters[g->water % 5]); if (g->bars <= 8) e = arc_cat(t, "LAST TRACK"); e = arc_cat(e, "    "); if (g->ear.beats < 12) arc_cat(e, "SOUNDCHECK"); else if (g->phase == FP_LAST) arc_cat(e, "last fight"); else arc_cat(arc_num(e, g->bars), g->bars == 1 ? " bar left" : " bars left");
    arc_text(c, 200, 230, ARC_T11, ARC_MID, t, g->bars <= 8 ? ARC_GOLD : ARC_SOFT, 220);
    if (g->legend == 1) arc_word(c, 200, 84, 8, ARC_MID, "SOMETHING HEAVY IS COMING", ARC_VIOLET, 150 + (int)(100 * arc_sin(beat / 2)), .12f);
    if (!g->a[0].landed && g->a[0].phase < (g->players == 2 ? FA_FLY : FA_CARD) && (g->players == 1 || g->ear.beats < 32)) {  /* until the first catch: what to do now */
        static const char *const DO[FA_CARD] = { "Hold PLAY and let go: cast", "Longer = further", "", "Wait for NOW!, then PLAY", "PLAY!", "Turn the jog, stay in the green" };
        const struct fi_angler *a = &g->a[0]; const char *s = a->fish >= 0 && (g->f[a->fish].run || g->f[a->fish].warn) ? "It drops: hold CUE" : DO[a->phase];
        arc_text(c, g->players == 2 ? 200 : 212, g->players == 2 ? 86 : 13, ARC_T16, ARC_MID, s, ARC_INK, 255);
    }
}
void fishing_summary(const void *g, struct arc_canvas *c, const struct arc_final *f)
{
    if (((const struct fi_game *)g)->players == 2) the_scales(c, g, f); else the_book(c, g, f);
}
