/* fishkart_draw_test.c -- the pictures of FISHRR and RACERR under the memory and undefined-behaviour checkers.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Whole games by random hands to random songs, a picture every few steps and the results page now and then. Drawing may not write
 * outside its picture, may not change the game, and the same game must give the same picture twice.
 * Usage: fishkart_draw_test [pictures a game]
 */
#include "fk_song.h"
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/kart.h"
#include "../src/mods/arcade/kart_look.h"

static const struct arc_game *const ALL[3] = { &arc_fishing, &arc_kart, &arc_kart_song };
static unsigned r(unsigned n) { return (t_rnd() >> 7) % n; }
static struct arc_canvas C; static uint64_t G[ARC_STATE_MAX / 8], was[ARC_STATE_MAX / 8];
static uint32_t sum(const uint16_t *p, int n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }

/* The deck is unloaded, its data goes, it jumps back, another song comes: the next picture is drawn before the game has heard of it */
static void trouble(void)
{
    static const int WHEN[4] = { 5, 260, 1200, 4000 }; int games = 0; long pics = 0;
    for (int c = 0; c < TROUBLES * 24; c++, games++) {
        const struct arc_game *a = ALL[c / 8 % 3]; struct song s; struct arc_music m; struct arc_input in[2]; const int when = WHEN[c / 2 % 4]; int over = 0;
        t_seed = 901u + (uint32_t)c; song_make(&s, 124, 64, 4); memset(G, 0, sizeof G); song_step(&s, &m); a->start(G, 1 + (c & 1), c % 3, (uint32_t)c);
        for (int k = 0; k < when + 1500 && !over; k++) {
            if (k == when || k == when + 700) song_trouble(&s, c / 24, k != when);
            memset(in, 0, sizeof in); for (int p = 0; p < 2; p++) { in[p].jog = (int)r(21) - 10; if (r(12) == 0) in[p].down = (uint8_t)(1u << r(8)); }
            song_step(&s, &m); int near = k - when; if (near > 350) near -= 700;
            if (near >= -1 && near < 3) { arc_canvas_begin(&C, a->full); a->draw(G, &C, &m); arc_canvas_end(&C); pics++; }
            over = a->step(G, in, &m); if (near >= -1 && near < 3) { arc_canvas_begin(&C, a->full); a->draw(G, &C, &m); arc_canvas_end(&C); pics++; }
        }
        song_free(&s);
    }
    CHECK("D2", pics > games * 8, "stick pulled, beats gone, jumps back, another song in %d games: %ld pictures at that very moment", games, pics);
}

/* The slider in the race: at the edge of its view, further down the faster, and not there when it does nothing. The colours of the cars: as dots on the map nobody takes one for another */
static int apart(uint32_t a, uint32_t b)      /* as eyes see it, roughly: "redmean" */
{
    int r = (int)((a >> 16 & 255) + (b >> 16 & 255)) / 2, dr = (int)(a >> 16 & 255) - (int)(b >> 16 & 255), dg = (int)(a >> 8 & 255) - (int)(b >> 8 & 255), db = (int)(a & 255) - (int)(b & 255);
    return (int)arc_sqrt((float)(((512 + r) * dr * dr >> 8) + 4 * dg * dg + ((767 - r) * db * db >> 8)));
}
static void hud(void)
{
    static uint16_t one[ARC_PX_W * ARC_PX_H]; struct ka_game *g = (struct ka_game *)(void *)G; int ok = 1, shown = 0, least = 999;
    for (int c = 0; c < 8; c++) {
        const struct arc_game *a = c & 1 ? &arc_kart_song : &arc_kart; int players = 1 + (c >> 1 & 1), is = c >> 2; struct song s; struct arc_music m; struct arc_input in[2]; long low[3] = { 0 }, n[3] = { 0 };
        t_seed = 5; song_make(&s, 124, 64, 4); memset(G, 0, sizeof G); song_step(&s, &m); a->start(G, players, 1, 3); memset(in, 0, sizeof in); in[0].tempo_is = in[1].tempo_is = (uint8_t)is;
        for (int k = 0; k < 6000 && !(g->phase == KP_RACE && g->t > 9000); k++) { in[0].down = in[1].down = k == 9 ? ARC_PLAY : 0; song_step(&s, &m); a->step(G, in, &m); }
        for (int t = 0; t < 3; t++) {
            g->tempo[0] = g->tempo[1] = (int16_t)(t * 1000 - 1000); arc_canvas_begin(&C, 1); a->draw(G, &C, &m); arc_canvas_end(&C); const uint16_t *px = arc_canvas_px(&C);
            if (!t) { memcpy(one, px, sizeof one); continue; }
            for (int i = 0; i < ARC_PX_W * ARC_PX_H; i++) if (px[i] != one[i]) { int x = i % ARC_PX_W % (players == 2 ? 402 : 800); n[t]++; low[t] += i / ARC_PX_W; ok &= x < 122; }
        }
        int does = ka_slides(g, 0); shown += does; ok &= does ?      n[1] > 40 && low[2] / n[2] > low[1] / n[1] : !n[1] && !n[2]; song_free(&s);
    }
    CHECK("D3", ok && shown == 4, "TEMPO in the race: in %d of 8 kinds of race, at the edge of the view, lower is faster; in the others there is none", shown);
    for (int i = 0; i < KA_PAINTS; i++) for (int j = 0; j < i; j++) if (apart(ka_colour[i], ka_colour[j]) < least) least = apart(ka_colour[i], ka_colour[j]);
    CHECK("D4", least >= 100, "ten colours of cars, the two most alike are %d apart (of 765)", least);
}

int main(int argc, char **argv)
{
    const int most = argc > 1 ? atoi(argv[1]) : 260; long pics = 0, pages = 0;
    arc_canvas_clear(&C);
    for (int i = 0; i < 48; i++) {
        const struct arc_game *a = ALL[i % 3]; struct song s; struct arc_music m; int players = 1 + i / 3 % 2, level = i / 6 % ARC_LEVELS, over = 0, hand = 0; struct arc_input in[2];
        song_make(&s, 60 + r(140), 24 + (int)r(80), (int)r(24)); s.rate = .84 + r(320) / 1000.; if (a->song != ARC_SONG_MUST) { s.real = r(4) != 0; } s.waves = r(3) != 0; s.hits = r(3) != 0; s.knows = r(3) != 0; s.at = r((unsigned)s.bars * 2);
        memset(G, 0, sizeof G); song_step(&s, &m); a->start(G, players, level, r(1u << 20));
        for (int n = 0, steps = 0; n < most && over < 40; steps++) {
            if (steps % 60 == 0) hand = (int)r(3);                        /* rests, fiddles, or winds like mad */
            memset(in, 0, sizeof in);
            for (int p = 0; p < 2; p++) {
                if (hand) in[p].jog = (int)r(hand == 1 ? 9 : 81) - (hand == 1 ? 4 : 40);
                if (r(3)) in[p].held = (uint8_t)(ARC_TOUCH | (r(6) ? 0 : ARC_CUE));
                if (r(12) == 0) in[p].down = (uint8_t)(1u << r(8));
            }
            if (steps == 30) in[0].down = in[1].down = ARC_PLAY;
            if (r(900) == 0) s.playing = !s.playing;
            if (r(900) == 0) s.at = r((unsigned)s.bars * 4);
            song_step(&s, &m); if (a->step(G, in, &m)) over++;
            if (steps % 23 && !over) continue;
            memcpy(was, G, sizeof G); arc_canvas_begin(&C, a->full); a->draw(G, &C, &m); arc_canvas_end(&C); uint32_t one = sum(arc_canvas_px(&C), ARC_PX_W * ARC_PX_H);
            arc_canvas_begin(&C, a->full); a->draw(G, &C, &m); arc_canvas_end(&C); n++; pics += 2;
            if (sum(arc_canvas_px(&C), ARC_PX_W * ARC_PX_H) != one) { CHECK(a->id, 0, "the same game gave two pictures, game %d", i); break; }
            if (memcmp(was, G, sizeof G)) { CHECK(a->id, 0, "drawing changed the game, game %d", i); break; }
        }
        for (int j = 0; j < 12; j++) {
            struct arc_final f; memset(&f, 0, sizeof f); a->result(G, &f.r); f.players = players; f.level = level; f.ms = j * 333; f.known[0] = f.known[1] = (uint8_t)r(2); f.best[0] = (int32_t)r(200000); f.best[1] = (int32_t)r(200000);
            arc_canvas_begin(&C, a->full); a->summary(G, &C, &f); arc_canvas_end(&C); pages++;
        }
        song_free(&s);
    }
    CHECK("D1", all_pass, "48 random games: %ld pictures, %ld results pages", pics, pages); trouble(); hud(); puts(all_pass ? "ALL_PASS" : "FAILED");
    return !all_pass;
}
