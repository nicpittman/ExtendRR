/* arcade_kit.c -- every shape, light and letter of RR Arcade's drawing kit on one screen, as a "game" for
 * tools/arcade_preview.sh. Not part of the library.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/arcade/arc_gfx.h"

struct kit { int t, level; };
static void start(void *g, int players, int level, uint32_t seed) { (void)players; (void)seed; ((struct kit *)g)->level = level; }
static int step(void *g, const struct arc_input in[2], const struct arc_music *m) { (void)in; (void)m; ((struct kit *)g)->t++; return ARC_RUNS; }
static void result(const void *g, struct arc_result *r) { (void)g; r->winner = -1; r->line = ""; }
static void paint_note(struct arc_canvas *c, int arg)
{
    static const arc_rgb COL[] = { 0xff4060, 0xffbe28, 0x28f096, 0x3c96ff };
    arc_rgb col = COL[arg & 3];
    arc_oval(c, 20, 19, 17, 12.6f, arc_mix(col, 0, 0.55f), 255); arc_oval(c, 20, 15, 17, 12.6f, col, 255); arc_oval(c, 20, 15, 13.6f, 9.8f, arc_mix(col, 0x04050a, 0.8f), 255); arc_oval(c, 20, 15, 4, 3, arc_mix(col, 0xffffff, 0.35f), 255);
}
static void draw(const void *g, struct arc_canvas *c, const struct arc_music *m)
{
    const struct kit *k = g; float t = (float)k->t * 0.01f; char s[40];
    arc_ground(c, ARC_NIGHT, k->level == 2 ? 0x2a1050 : ARC_DUSK);
    arc_glow(c, 60, 60, 50, 40, ARC_VIOLET, 140); arc_shadow(c, 60, 84, 30, 8, 0, 160);
    arc_disc(c, 24, 24, 12, ARC_DECK1, 255); arc_disc(c, 54, 24, 12, ARC_DECK2, 128); arc_orb(c, 84, 24, 12, ARC_GOLD, 255); arc_disc(c, 104, 24, 0.5f, ARC_INK, 255); arc_disc(c, 108, 24, 1, ARC_INK, 255); arc_disc(c, 112, 24, 2, ARC_INK, 255);
    arc_oval(c, 24, 56, 16, 9, ARC_MINT, 255); arc_ring(c, 60, 56, 12, 1, ARC_INK, 255); arc_hoop(c, 92, 56, 16, 10, 2, ARC_DECK1, 255); arc_arc(c, 124, 56, 12, 4, 0, 0.1f + ((float)(k->t % 100)) * 0.008f, ARC_GOLD, 255);
    arc_round(c, 8, 76, 40, 20, 6, ARC_DECK1, 60); arc_card(c, 54, 76, 40, 20, 10, 0x404a70, 0x202440, 255); arc_rect(c, 100, 76, 20, 20, ARC_DECK2, 255); arc_rect(c, 110, 82, 20, 20, ARC_INK, 90); arc_star(c, 150, 86, 9, ARC_GOLD, 255); arc_star(c, 172, 86, 9, ARC_INK, 50);
    for (int i = 0; i < 12; i++) { float a = (float)i / 12 + t * 0.02f; arc_line(c, 170, 40, 170 + 28 * arc_sin(a), 40 - 28 * arc_cos(a), i % 3 ? 0.5f : 1.5f, ARC_INK, 255); }
    for (int i = 0; i < 6; i++) arc_neon(c, 210, 12, 210 + 30 * arc_sin(0.1f + (float)i * 0.06f), 12 + 60 * arc_cos(0.1f + (float)i * 0.03f), 1, 4, i & 1 ? ARC_VIOLET : ARC_DECK1, 255);
    float road[] = { 276, 10, 296, 10, 330, 96, 250, 96 }, wave[40]; arc_poly(c, road, 4, 0x20253a, 255);
    for (int i = 0; i < 20; i++) { wave[2 * i] = 340 + (float)i * 2.8f; wave[2 * i + 1] = 40 + 20 * arc_sin((float)i * 0.07f + t * 0.3f); }
    arc_ribbon(c, wave, 20, 1, 12, ARC_DECK2, 255);
    for (int i = 0; i < 4; i++) {
        const struct arc_sprite *q = arc_sprite(c, (uint32_t)i, 40, 34, paint_note, i);
        arc_put(c, q, 30 + (float)i * 44, 122, 255, 0); arc_put_zoom(c, q, 210 + (float)i * 26, 122, 0.3f + (float)i * 0.15f, 255, 0); arc_put(c, q, 330 + (float)i * 14, 122, i == 3 ? 120 : 255, i == 2 ? ARC_WHITE : 0);
    }
    arc_word(c, 8, 156, 15, ARC_LEFT, "182 400", ARC_INK, 255, 0); arc_word(c, 110, 156, 19, ARC_LEFT, "DECK 1 WINS", ARC_DECK1, 255, 0.12f); arc_word(c, 392, 156, 9, ARC_RIGHT, "Perfect! 98.2% +3-1?", ARC_GOLD, 255, 0);
    arc_word(c, 8, 176, 8, ARC_LEFT, "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 .,:%+-!?/'", ARC_SOFT, 255, 0);
    arc_text(c, 8, 192, ARC_T11, ARC_LEFT, "Small: 203 STREAK  98.2 %  Caf\xc3\xa9 Zo\xc3\xab \xc5\x81\xc3\xb3" "d\xc5\xba", ARC_SOFT, 255);
    arc_text(c, 8, 208, ARC_T16, ARC_LEFT, "Middle: PLAY  again   CUE  another song", ARC_INK, 255); arc_text(c, 8, 226, ARC_T22, ARC_LEFT, "Large: Night Ferry, Winner!", ARC_INK, 255);
    arc_text(c, 392, 226, ARC_T44, ARC_RIGHT, arc_num(s, 7) ? s : s, ARC_INK, 255);
    char *e = arc_cat(s, "beat "); e = arc_num(e, (long)m->beat); e = arc_cat(e, "  drop in "); arc_num(e, m->drop_known ? m->drop_beats : -1); arc_text(c, 392, 198, ARC_T11, ARC_RIGHT, s, ARC_MINT, 255);
    arc_clip(c, 300, 180, 40, 8); arc_ground(c, ARC_DECK2, ARC_DECK1); arc_unclip(c);
}
const struct arc_game arc_kit = { .id = "kit", .name = "KIT", .how = "", .state_bytes = sizeof(struct kit), .full = 1, .start = start, .step = step, .draw = draw, .result = result };
