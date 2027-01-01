/* doom.c -- ExtendRR: RR Arcade, DoomRR: Doom's picture, and the decks as its controls.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The game itself is a program of its own (doom_share.h says why). Both decks do the same, so that the pads of one and the wheel
 * of the other are two hands; two players share one marine. It is only in the arcade while a stick has a game file (doom_port.c).
 */
#include "arc_small.h"
#include <string.h>
#include "arc_gfx.h"
#include "doom.h"

#define F(v) ((float)(v))
#define RED 0xff4a2au
#define GONE_MS 2500                      /* why it ended stays so long */

const struct doom_table *arc_doom_table;
enum { KNOWS_CUE = 1, KNOWS_MAP = 2 };      /* pressed once: its sign beside the picture is no longer gold */
struct doom { uint32_t ms; int gone_ms; uint8_t knows; };

static void start(void *g, int players, int level, uint32_t seed)
{
    (void)g; (void)players; (void)seed;
    if (arc_doom_table) arc_doom_table->start(2 + (level & 15) % ARC_LEVELS);      /* 2 "Hey, not too rough" .. 4 "Ultra-Violence" */
}
static const char *missing(void) { return arc_doom_table ? arc_doom_table->missing() : NULL; }
static int step(void *g, const struct arc_input in[2], const struct arc_music *m)
{
    static const uint8_t BIT[] = { [DOOM_AHEAD] = ARC_PAD2, [DOOM_BACK] = ARC_PAD3, [DOOM_LEFT] = ARC_PAD1, [DOOM_RIGHT] = ARC_PAD4, [DOOM_FIRE] = ARC_PLAY, [DOOM_USE] = ARC_CUE };
    struct doom *s = g; uint8_t downs[DOOM_KEYS] = { 0 }; uint32_t held = 0; struct doom_look l; (void)m;
    s->ms += ARC_STEP_MS;
    if (!arc_doom_table) return s->ms > GONE_MS ? ARC_OVER : ARC_RUNS;
    for (int p = 0; p < 2; p++) for (unsigned i = 0; i < sizeof BIT; i++) { if (in[p].held & BIT[i]) held |= 1u << i; if (in[p].down & BIT[i]) downs[i]++; }
    if (in[0].knob) downs[in[0].knob > 0 ? DOOM_NEXT : DOOM_PREV]++;
    if (in[0].panel & ARC_PUSH) { downs[DOOM_MAP]++; s->knows |= KNOWS_MAP; }
    if (downs[DOOM_USE]) s->knows |= KNOWS_CUE;
    arc_doom_table->step(held, downs, (int)in[0].jog + (int)in[1].jog);
    arc_doom_table->look(&l);
    if (l.is == DOOM_IS_GONE) s->gone_ms += ARC_STEP_MS;
    return s->gone_ms > GONE_MS ? ARC_OVER : ARC_RUNS;
}
static void result(const void *g, struct arc_result *r) { (void)g; r->winner = -1; r->line = arc_doom_table ? "Doom has ended. The music has not." : "This one needs the player."; }

static void said(struct arc_canvas *c, float x, float y, const char *key, const char *does, int gold)
{
    arc_text(c, x, y, ARC_T16, ARC_MID, key, gold ? ARC_GOLD : ARC_INK, 255);
    arc_text(c, x, y + 10, ARC_T11, ARC_MID, does, gold ? ARC_GOLD : ARC_SOFT, 255);
}
static void controls(struct arc_canvas *c)      /* while it reads the game there is time to learn them */
{
    static const char *const KEY[8] = { "PAD 2, 3", "PAD 1, 4", "JOG", "PLAY", "CUE", "PUSH", "TURN", "BACK" };
    static const char *const DOES[8] = { "walk, back", "step left, right", "turns", "fires, aims up and down for you", "opens doors, starts again", "map", "weapon", "pause" };
    for (int i = 0; i < 8; i++) {
        const float x = i & 1 ? 208 : 16, y = 118 + F(i / 2) * 19;
        arc_text(c, x, y, ARC_T16, ARC_LEFT, KEY[i], i == 4 || i == 5 ? ARC_GOLD : ARC_INK, 255);
        arc_text(c, x + 62, y, ARC_T11, ARC_LEFT, DOES[i], ARC_SOFT, 255);
    }
}
static void draw(const void *g, struct arc_canvas *c, const struct arc_music *m)
{
    struct doom_look l = { .is = DOOM_IS_GONE, .why = "Only on the player" }; const struct doom *s = g; (void)m;
    if (arc_doom_table) arc_doom_table->look(&l);
    if (l.px && l.is != DOOM_IS_GONE) {
        arc_rect(c, 0, 0, 40, 240, ARC_NIGHT, 255); arc_rect(c, 360, 0, 40, 240, ARC_NIGHT, 255);
        arc_film(c, 40, 0, l.px, DOOM_W, DOOM_H, l.pal, ARC_PX_H);
        said(c, 20, 40, "PAD 1", "left", 0); said(c, 20, 72, "PAD 2", "walk", 0); said(c, 20, 104, "PAD 3", "back", 0); said(c, 20, 136, "PAD 4", "right", 0);
        said(c, 380, 40, "JOG", "turn", 0); said(c, 380, 72, "PLAY", "fire", 0); said(c, 380, 104, "CUE", "doors", !(s->knows & KNOWS_CUE)); said(c, 380, 136, "PUSH", "map", !(s->knows & KNOWS_MAP));
        said(c, 380, 168, "TURN", "weapon", 0); said(c, 380, 200, "BACK", "pause", 0);
        if (l.waits) said(c, 20, 184, "WAIT", "music first", 0);
        return;
    }
    arc_ground(c, ARC_NIGHT, ARC_DUSK);
    arc_word(c, 200, l.is == DOOM_IS_GONE ? 84 : 44, 26, ARC_MID, "DOOMRR", RED, 255, 0);
    if (l.is == DOOM_IS_GONE) { arc_fit(c, 200, 128, ARC_T16, ARC_MID, l.why ? l.why : "", 380, ARC_GOLD); return; }
    arc_text(c, 200, 76, ARC_T16, ARC_MID, l.waits ? "Waiting: the music first" : l.is == DOOM_IS_COMING ? "Starting" : l.percent < 100 ? "Reading the game from the stick" : "Opening the gates", ARC_INK, 255);
    arc_text(c, 200, 214, ARC_T11, ARC_MID, "The engine is id Software's DOOM of 1993, free since 1999 (GPL)", ARC_SOFT, 255);
    arc_text(c, 200, 226, ARC_T11, ARC_MID, "Made portable by Chocolate Doom, fbDOOM and doomgeneric", ARC_SOFT, 255);
    controls(c);
    arc_rect(c, 120, 90, 160, 4, 0x2a1412, 255); arc_rect(c, 120, 90, 1.6f * F(l.percent), 4, RED, 255);
}
static void summary(const void *g, struct arc_canvas *c, const struct arc_final *f)      /* nobody has won, and there are no points */
{
    (void)g; arc_ground(c, ARC_NIGHT, ARC_DUSK); arc_word(c, 200, 84, 26, ARC_MID, "DOOMRR", RED, 255, 0);
    if (f->r.line) arc_fit(c, 200, 128, ARC_T16, ARC_MID, f->r.line, 380, ARC_INK);
}
/* A door at the end of a hall, and somebody behind it who hears the beat. Drawn here: nothing of the game's own pictures */
static void cover(struct arc_canvas *c, float x, float y, float z, float beat)
{
    float near = 1 - (beat - F((int)beat)), l = x - 88 * z, t = y - 56 * z, w = 176 * z, h = 112 * z, dx = 26 * z, dy = 24 * z, my = y + 4 * z;
    arc_card(c, l, t, w, h, 0, 0x2a0805, 0x120403, 255);
    arc_poly(c, (float[]){ l, t + h, x - dx, my + dy, x + dx, my + dy, l + w, t + h }, 4, 0x3a1a12, 255);
    arc_poly(c, (float[]){ l, t, x - dx, my - dy, x - dx, my + dy, l, t + h }, 4, 0x54201a, 255);
    arc_poly(c, (float[]){ l + w, t, x + dx, my - dy, x + dx, my + dy, l + w, t + h }, 4, 0x461812, 255);
    for (int i = 1; i < 4; i++) {
        float f = F(i * i) / 16, px = dx + (88 * z - dx) * f, py = dy + (56 * z - dy) * f;
        arc_line(c, x - px, my - py, x - px, my + py, z, 0x1a0806, 255);
        arc_line(c, x + px, my - py, x + px, my + py, z, 0x1a0806, 255);
    }
    arc_rect(c, x - dx, my - dy, 2 * dx, 2 * dy, 0x070203, 255);
    arc_glow(c, x, my, 46 * z, 36 * z, RED, 60 + (int)(90 * near));
    for (int p = -1; p <= 1; p += 2) {      /* two eyes */
        arc_glow(c, x + F(p) * 8 * z, my - 3 * z, 9 * z, 7 * z, ARC_GOLD, 120 + (int)(120 * near));
        arc_poly(c, (float[]){ x + F(p) * 3 * z, my - z, x + F(p) * 13 * z, my - 7 * z, x + F(p) * 11 * z, my + z }, 3, ARC_GOLD, 255);
    }
    arc_word(c, x, y - 40 * z, 18 * z, ARC_MID, "DOOMRR", RED, 255, 0);
}
static const uint32_t PADS[4] = { 0xff5030, 0xffffff, 0xff5030, 0xff5030 };      /* the one that goes ahead is white */
const struct arc_game arc_doom = {
    .id = "doom", .name = "DOOMRR", .how = "Hell has no sync button.", .state_bytes = sizeof(struct doom), .full = 1,
    .start = start, .missing = missing, .step = step, .draw = draw, .result = result, .summary = summary, .level2 = 1,
    .says = { "The demons are still warming up", "As it was meant to be", "They have the whole guest list in" },
    .keys = "PADS walk   JOG turns   PLAY fires   CUE doors   PUSH map", .cover = cover, .tint = RED, .pad_light = PADS,
};
