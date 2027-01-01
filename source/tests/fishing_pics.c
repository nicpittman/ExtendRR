/* fishing_pics.c -- FISHRR's screens and every fish as pictures, each set up by hand.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Usage: fishing_pics <folder>              all of them as PNG
 *        fishing_pics count <scene> <n>     draws that one n times: tests/fishkart_cost.sh
 */
#include "fk_song.h"
#include "../tools/arcade_png.h"
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/fishing.h"
#include "../src/mods/arcade/fishing_look.h"

static struct arc_canvas C; static struct fi_game G; static struct song S; static struct arc_music M;
static void open_at(double bpm, int players, int bar) { memset(&G, 0, sizeof G); song_make(&S, bpm, 128, 9); S.at = bar * 4; song_step(&S, &M); arc_fishing.start(&G, players, 1, 3); struct arc_input in[2] = { 0 }; arc_fishing.step(&G, in, &M); }
static void run(int n) { struct arc_input in[2] = { { .held = ARC_TOUCH }, { .held = ARC_TOUCH } }; if (song_short) n = 1; while (n--) { song_step(&S, &M); arc_fishing.step(&G, in, &M); } }
static struct fi_fish *fish(int i, int kind, int x, int y, int face) { struct fi_fish *f = &G.f[i]; memset(f, 0, sizeof *f); f->kind = (uint8_t)kind; f->mode = FM_SWIM; f->mate = -1; f->want = 2; f->face = (int8_t)face; f->stamina = 1000; f->x = x * 256; f->y = f->lane = y * 256; f->seen = 252; f->seed = (uint16_t)(i * 37); f->grams = fi_kinds[kind].big * 8u; return f; }
static void hooked(int p, int i, int tension) { struct fi_angler *a = &G.a[p]; G.f[i].mode = FM_HOOKED; G.f[i].hooks |= (uint8_t)(1 << p); a->fish = (int8_t)i; a->phase = FA_FIGHT; a->tension = (int16_t)tension; a->pocket = tension >= 420 && tension <= 860; a->x = G.f[i].x; a->y = G.f[i].y; }
static void waits(int p, int x, int y) { struct fi_angler *a = &G.a[p]; a->phase = FA_WAIT; a->t = 2000; a->x = x * 256; a->y = y * 256; }
static const char *only; static int times; static struct arc_final O; static int over;
static void one(void) { arc_canvas_begin(&C, arc_fishing.full); if (over) arc_fishing.summary(&G, &C, &O); else arc_fishing.draw(&G, &C, &M); arc_canvas_end(&C); }
static void shot(const char *dir, const char *name)
{
    char path[600];
    if (only) { if (strcmp(only, name)) return; while (times--) one(); exit(0); }
    one();
    snprintf(path, sizeof path, "%s/%s.png", dir, name); if (png(path, arc_canvas_px(&C), ARC_PX_W, ARC_PX_H)) exit(1);
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "."; arc_canvas_clear(&C); if (argc == 4 && !strcmp(dir, "count")) { only = argv[2]; times = atoi(argv[3]); song_short = 1; }
    open_at(124, 1, 4); run(300); G.a[0].phase = FA_POWER; G.a[0].power = 700; shot(dir, "1-cast");
    open_at(124, 1, 4); run(300); memset(G.f, 0, sizeof G.f); fish(0, FK_EEL, 210, 150, -1); fish(1, FK_SNAPPER, 262, 118, -1); fish(2, FK_HAT, 330, 92, 1); fish(3, FK_FLOUNDER, 130, 205, 1); fish(4, FK_KICK, 90, 160, 1); fish(5, FK_USB, 300, 190, 1); fish(6, FK_MULLET, 360, 140, -1); hooked(0, 1, 700); G.eyes = 255; G.eyes_x = 190 * 256; shot(dir, "2-fight");
    G.f[1].run = 1; G.a[0].tension = 930; G.a[0].pocket = 0; shot(dir, "3-runs");
    G.f[1].run = 0; G.f[1].warn = 1; G.a[0].tension = 560; G.a[0].pocket = 1; shot(dir, "3a-builds");
    G.a[0].tension = 1100; G.a[0].pocket = 0; G.f[1].run = 1; shot(dir, "3b-red");
    G.f[1].run = 0; G.f[1].mode = FM_FLEE; G.f[1].hooks = 0; G.f[1].t = 300; G.a[0].fish = -1; G.a[0].phase = FA_LOST; G.a[0].t = 300; G.a[0].say = FS_SNAP; G.a[0].say_t = 300; shot(dir, "3c-clipped");
    open_at(124, 1, 4); run(500); waits(0, 200, 184); G.a[0].say = 0; M.drop_known = 1; M.drop_beats = 3; shot(dir, "3d-waits");
    open_at(124, 2, 4); run(300); memset(G.f, 0, sizeof G.f); fish(0, FK_TENCH, 150, 140, 1); fish(1, FK_SNAPPER, 290, 170, -1); fish(2, FK_ACID, 215, 105, 1); fish(3, FK_FLOUNDER, 240, 205, 1); fish(4, FK_LOOP, 330, 120, 1); hooked(0, 0, 640); hooked(1, 1, 880); G.f[1].warn = 1; G.a[0].grams = 12440; G.a[1].grams = 8100; shot(dir, "4-two");
    open_at(174, 1, 20); run(300); memset(G.f, 0, sizeof G.f); fish(0, FK_WOBBLE, 230, 150, -1); fish(1, FK_BRILL, 330, 110, 1); fish(2, FK_HAT, 90, 90, 1); G.legend = 2; hooked(0, 0, 780); G.a[0].grams = 31000; shot(dir, "5-legend");
    open_at(110, 1, 4); run(300); G.a[0].phase = FA_CARD; G.a[0].t = 900; G.a[0].card = FK_FLOUNDER; G.a[0].card_grams = 3200; G.a[0].card_hz10 = 487; G.a[0].card_new = 1; G.a[0].say = FS_MIX; G.a[0].say_t = 400; shot(dir, "6-card");
    G.a[0].card = FK_WOBBLE; G.a[0].card_grams = 94200; G.a[0].card_hz10 = 412; G.a[0].grams = 98000; shot(dir, "6a-legend");
    open_at(84, 2, 4); run(300); G.a[0].phase = FA_CARD; G.a[0].t = 900; G.a[0].card = FK_CHUB; G.a[0].card_grams = 2100; G.a[0].card_hz10 = 9200; waits(1, 230, 150); G.a[1].phase = FA_BITE; G.a[1].t = 100; G.a[0].grams = 4100; shot(dir, "7-two-card");
    open_at(124, 1, 4); over = 1; O.ms = 5000; G.a[0].grams = 104300; for (int i = 0; i < FK_KINDS; i++) if (i % 3 != 1 || i == FK_WOBBLE) { G.book[i].n = 1; G.book[i].best = (uint16_t)(fi_kinds[i].big * 3 / 4); } shot(dir, "8-book");
    open_at(124, 2, 4); over = 1; O.ms = 5000; G.a[0].grams = 24300; G.a[1].grams = 19800; G.a[0].landed = G.a[1].landed = 5; G.a[0].card = FK_COD; G.a[1].card = FK_SWORD; shot(dir, "9-scales");
    arc_canvas_begin(&C, 1); arc_ground(&C, 0x0f3a6a, 0x030b22);
    for (int i = 0; i < FK_KINDS; i++) { float x = 34 + (float)(i % 7) * 55, y = 24 + (float)(i / 7) * 46; float r = fi_look_size(i); fi_look(&C, i, x, y, r > 17 ? 17 / r * 1.2f : 1.3f, 1, .15f, 255, 0); arc_text(&C, x, y + 19, ARC_T11, ARC_MID, fi_kinds[i].name, ARC_INK, 255); }
    arc_canvas_end(&C); { char path[600]; snprintf(path, sizeof path, "%s/fish.png", dir); png(path, arc_canvas_px(&C), ARC_PX_W, ARC_PX_H); }
    return 0;
}
