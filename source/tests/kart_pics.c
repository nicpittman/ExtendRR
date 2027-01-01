/* kart_pics.c -- RACERR's screens as pictures: real races, driven by a simple hand, looked at at the right moment.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Usage: kart_pics <folder>              all of them as PNG
 *        kart_pics count <scene> <n>     draws that one n times: tests/fishkart_cost.sh
 */
#include "fk_song.h"
#include "../tools/arcade_png.h"
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/kart.h"

#include "../src/mods/arcade/kart_look.h"
static char name_[600];
static struct arc_canvas C; static struct ka_game G; static struct song S; static struct arc_music M; static const struct arc_game *A;
static int tempo[2], tempo_is[2];
static const char *only, *dir; static int times, over; static struct arc_final O;
static void drive(int steps, int track)
{
    struct arc_input in[2]; if (song_short) steps /= 4;
    while (steps--) {
        memset(in, 0, sizeof in); song_step(&S, &M); for (int p = 0; p < 2; p++) { in[p].tempo = (int16_t)tempo[p]; in[p].tempo_is = (uint8_t)tempo_is[p]; }
        for (int p = 0; p < G.players; p++) {
            struct ka_kart *k = &G.k[p]; const struct ka_seg *s = ka_at(&G, k->z / KA_SEG + 5); int want = s->curve * 3 + (p * 3000 - 1500 - k->x) / 6; in[p].held = ARC_TOUCH;
            if (G.phase == KP_GRID) { if (G.t == 100 && track >= 0) in[p].down = (uint8_t)(ARC_PAD1 << track); if (G.t == 500) in[p].down = ARC_PLAY; }
            else in[p].jog = fk_clamp((want - k->steer) / 12, -10, 10);
        }
        A->step(&G, in, &M);
    }
}
static void open_at(const struct arc_game *a, double bpm, int players, int track, int bar) { A = a; memset(&G, 0, sizeof G); song_make(&S, bpm, 96, 9); S.at = song_short ? bar : bar * 4; a->start(&G, players, 1, 3); (void)track; }
static int wanted(const char *name) { return !only || !strcmp(only, name); }
static void shot(const char *name)
{
    char path[600]; int n = only ? times : 1;
    while (n--) { arc_canvas_begin(&C, A->full); if (over) A->summary(&G, &C, &O); else A->draw(&G, &C, &M); arc_canvas_end(&C); }
    if (only) exit(0);
    snprintf(path, sizeof path, "%s/%s.png", dir, name); if (png(path, arc_canvas_px(&C), ARC_PX_W, ARC_PX_H)) exit(1);
}
int main(int argc, char **argv)
{
    dir = argc > 1 ? argv[1] : "."; arc_canvas_clear(&C); if (argc == 4 && !strcmp(dir, "count")) { only = argv[2]; times = atoi(argv[3]); song_short = 1; }
    if (wanted("1-grid")) { open_at(&arc_kart, 124, 1, 0, 0); drive(40, 0); shot("1-grid"); }
    if (wanted("2-one")) { open_at(&arc_kart, 124, 1, 0, 0); drive(1500, 0); shot("2-one"); }
    if (wanted("3-boost")) { open_at(&arc_kart, 124, 1, 1, 0); drive(1200, 1); G.k[0].boost = 900; G.k[0].item = KI_ECHO; G.k[0].item_t = 900; shot("3-boost"); }
    if (wanted("4-hill")) { open_at(&arc_kart, 124, 1, 2, 0); drive(1340, 2); G.k[0].drifts = 2; G.k[0].drift = 800; G.k[0].steer = 500; shot("4-hill"); }
    if (wanted("5-two")) { open_at(&arc_kart, 124, 2, 1, 0); drive(900, 1); G.k[0].item = KI_SLIPMAT; G.k[0].item_t = 900; G.k[1].item = KI_AIRHORN; G.k[1].item_t = 5000; shot("5-two"); }
    if (wanted("6-start-two")) { open_at(&arc_kart, 124, 2, 3, 0); drive(300, 3); shot("6-start-two"); }
    if (wanted("7-song-break")) { open_at(&arc_kart_song, 124, 1, 0, 8); drive(4200, 0); shot("7-song-break"); }
    if (wanted("8-song-drop")) { open_at(&arc_kart_song, 124, 2, 0, 30); drive(4350, 0); shot("8-song-drop"); }
    if (wanted("9-song-build")) { open_at(&arc_kart_song, 124, 1, 0, 32); drive(3050, 0); shot("9-song-build"); }
    if (wanted("9a-pads")) { open_at(&arc_kart, 124, 1, 3, 0); drive(400, 3); for (int i = 0; i < 4000 && !(ka_at(&G, G.k[0].z / KA_SEG + 1)->what & KW_PAD); i++) drive(song_short ? 4 : 1, 3); shot("9a-pads"); }
    if (wanted("9b-finish")) { open_at(&arc_kart, 124, 2, 0, 0); drive(2000, 0); for (int i = 0; i < 6; i++) G.k[i].z += G.lap_len * 2; for (int i = 0; i < 4000 && !G.k[0].done; i++) drive(song_short ? 4 : 1, 0); drive(80, 0); shot("9b-finish"); }
    if (wanted("9c-result")) { open_at(&arc_kart, 124, 1, 0, 0); drive(400, 0); static const uint8_t P[5] = { 2, 1, 3, 5, 4 }; for (int i = 0; i < 5; i++) { G.k[i].place = P[i]; G.k[i].done = P[i] == 5 ? 0 : 104300 + (P[i] - 1) * 1730; } over = 1; O.ms = 5000; O.known[0] = 1; O.best[0] = 110000; A->result(&G, &O.r); shot("9c-result"); over = 0; }
    if (wanted("9d-result-two")) { open_at(&arc_kart, 124, 2, 0, 0); drive(400, 0); static const uint8_t P[6] = { 4, 1, 2, 3, 5, 6 }; for (int i = 0; i < 6; i++) { G.k[i].place = P[i]; G.k[i].done = 104300 + (P[i] - 1) * 1730; } over = 1; O.ms = 5000; A->result(&G, &O.r); shot("9d-result-two"); over = 0; }
    if (wanted("9e-song-grid")) { open_at(&arc_kart_song, 124, 1, 0, 8); drive(60, 0); shot("9e-song-grid"); }
    tempo_is[0] = tempo_is[1] = ARC_TEMPO_FREE; tempo[0] = 620; tempo[1] = -450; ka_coats = 34;      /* the sliders, other colours */
    if (wanted("a-tempo-grid")) { open_at(&arc_kart, 124, 1, 2, 0); drive(130, 2); shot("a-tempo-grid"); }
    if (wanted("b-tempo-go")) { open_at(&arc_kart, 124, 1, 2, 0); drive(500, 2); shot("b-tempo-go"); }
    if (wanted("c-tempo-two")) { open_at(&arc_kart, 124, 2, 1, 0); drive(130, 1); shot("c-tempo-two"); drive(500, 1); shot("c2-tempo-two"); drive(1200, 1); shot("c3-tempo-two"); }
    if (wanted("d-tempo-small")) { ka_coats = 56; open_at(&arc_kart, 124, 1, 3, 0); drive(1500, 3); shot("d-tempo-small"); }
    if (wanted("f-song-one")) { open_at(&arc_kart_song, 124, 1, 0, 8); drive(1700, 0); shot("f-song-one"); }
    if (wanted("h-grid-two")) { tempo_is[0] = ARC_TEMPO_FREE; ka_coats = 34; open_at(&arc_kart, 124, 2, 1, 0); drive(40, 1); shot("h-grid-two"); }
    if (wanted("i-grid-song")) { tempo_is[0] = tempo_is[1] = ARC_TEMPO_STILL; open_at(&arc_kart_song, 124, 1, 0, 0); drive(5, 0); shot("i-grid-song"); open_at(&arc_kart_song, 124, 2, 0, 0); drive(5, 0); shot("i-grid-song-two"); }
    if (wanted("g-colours")) {
        arc_canvas_begin(&C, 1); arc_ground(&C, ARC_NIGHT, 0x1b2342);
        for (int i = 0; i < KA_PAINTS; i++) { float x = 45 + 78 * (float)(i % 5), y = 100 + 110 * (float)(i / 5); ka_look(&C, i < KA_WHO ? i : 0, i, x, y, 24, 0, 0, i & 1 ? KL_BRAKE : 0); arc_disc(&C, x, y + 14, 3, ka_colour[i], 255); }
        arc_canvas_end(&C); snprintf(name_, sizeof name_, "%s/g-colours.png", dir); if (png(name_, arc_canvas_px(&C), ARC_PX_W, ARC_PX_H)) return 1;
    }
    return 0;
}
