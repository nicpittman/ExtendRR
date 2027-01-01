/* arcade_pages.c -- RR Arcade's own pages as pictures: the list, the start screens, the song, the pause, the results.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Built by tools/arcade_pages.sh <folder>. Decks and songs are made up; the entries without a game here only lend their names.
 */
#include "arcade_png.h"
#include "arcade_song.h"
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/arc_shell.h"
#include "../src/mods/arcade/pong.h"
#include "../src/mods/arcade/invaders_duel.h"
#include "../src/mods/arcade/taptap.h"
#define FK_SMALL
#include "../src/mods/arcade/kart.h"

static struct arc_canvas g_c; static struct arc_shell g_s; static struct arc_scores g_best; static struct made_song g_made[2]; static struct arc_deck g_d[2];
static const struct arc_game *const g_list[] = { &arc_taptap, &arc_kart, &arc_pong, &arc_invaders, &arc_fishing, &arc_blocks };
static const char *g_out;
static void deck(int k, int which, uint32_t at_ms, int playing)
{
    struct made_song *m = &g_made[k]; struct arc_deck *d = &g_d[k]; song_make(m, which);
    uint32_t end = (uint32_t)((uint64_t)m->nbands * 20 / 3);
    *d = (struct arc_deck){ .loaded = 1, .playing = (uint8_t)playing, .key = 15, .level = 256, .gen = (uint32_t)(which + 1 + k * 10), .pos_smp = (uint32_t)((uint64_t)at_ms * 441 / 10), .bpm_x100 = m->bpm_x100, .rate_q16 = 65536,
        .left_ms = end - at_ms, .total_ms = end, .left_known = 1, .title = m->title, .bands = m->bands, .nbands = m->nbands, .beats = m->beats, .nbeats = m->nbeats };
}
static void go(int ms, int p, uint8_t down, int jog)
{
    struct arc_input in[2] = { { 0 } }; in[p].down = in[p].held = down; in[p].jog = jog;
    for (int i = 0; i < ms; i += ARC_STEP_MS) {
        arc_shell_step(&g_s, in, g_d, 0); in[p].down = 0; in[p].jog = 0;
        for (int k = 0; k < 2; k++) if (g_d[k].playing) { g_d[k].pos_smp += 441; g_d[k].left_ms = g_d[k].left_ms > 10 ? g_d[k].left_ms - 10 : 0; }
    }
}
static void key(int knob, int panel)      /* the browse knob or BACK, then a moment */
{
    struct arc_input in[2] = { { 0 } }; in[0].knob = (int8_t)knob; in[0].panel = (uint8_t)panel;
    arc_shell_step(&g_s, in, g_d, 0); go(900, 0, 0, 0);
}
static void open_(const struct arc_game *const *list, int n) { memset(&g_s, 0, sizeof g_s); arc_canvas_clear(&g_c); arc_shell_open(&g_s, list, n, 4, &g_best); go(30, 0, 0, 0); }
static void until(int two, int level) { while (g_s.state == SH_LIST || (g_s.state == SH_START && g_s.ask != ASK_READY)) { int at, n; if (g_s.state == SH_START) { n = arc_shell_options(&g_s, &at); int want = g_s.ask == ASK_PLAYERS ? two : g_s.ask == ASK_LEVEL ? level : 0; if (want < n && want != at) key(want - at, 0); } key(0, ARC_PUSH); } }      /* to START */
__attribute__((noinline)) void cost_mark(void) { __asm__ volatile("" ::: "memory"); }      /* where a counter that reads qemu's log begins and ends */
static int g_save;                            /* tools/arcade_pages.sh cost: every page's state to a file, and one drawn from its file */
static void state(const char *path, int out)
{
    struct { void *p; size_t n; } all[] = { { &g_c, sizeof g_c }, { &g_s, sizeof g_s }, { &g_best, sizeof g_best }, { g_made, sizeof g_made }, { g_d, sizeof g_d } };
    FILE *f = fopen(path, out ? "wb" : "rb"); if (!f) exit(3);
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if ((out ? fwrite(all[i].p, 1, all[i].n, f) : fread(all[i].p, 1, all[i].n, f)) != all[i].n) exit(3);
    fclose(f);
}
static void shot(const char *name)
{
    char path[600]; snprintf(path, sizeof path, "%s/%s.%s", g_out, name, g_save ? "state" : "png");
    arc_shell_draw(&g_s, &g_c, g_d); arc_shell_draw(&g_s, &g_c, g_d);
    if (g_save) { state(path, 1); return; }
    png(path, g_c.px, ARC_PX_W, ARC_PX_H);
}
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    g_out = argv[1]; g_save = argc == 3;
    if (argc == 4) { state(argv[2], 0); for (int i = 0; i < atoi(argv[3]); i++) { cost_mark(); arc_shell_draw(&g_s, &g_c, g_d); cost_mark(); } return 0; }
    open_(g_list, 6); deck(0, 0, 40000, 1); go(100, 0, 0, 0); shot("1-list");
    for (int i = 1; i < 6; i++) { static const char *const N[] = { "", "1-list-kart", "1-list-pong", "1-list-invaders", "1-list-fishing", "1-list-blocks" }; key(1, 0); shot(N[i]); }
    key(-4, 0); key(0, ARC_PUSH); shot("2-kart-which"); key(0, ARC_PUSH); shot("2-kart-players"); key(1, 0); key(0, ARC_PUSH); shot("2-kart-level"); key(0, ARC_PUSH); shot("2-kart-ready");
    open_(g_list, 6); key(0, ARC_PUSH); key(0, ARC_PUSH); key(0, ARC_PUSH); shot("3-tap-song"); key(0, ARC_PUSH); shot("3-tap-ready");
    g_d[0].playing = 0; open_(g_list + 2, 1); until(0, 1); shot("4-pong-ready"); { struct arc_input in[2] = { { .panel = ARC_PUSH } }; arc_shell_step(&g_s, in, g_d, 0); } go(700, 0, 0, 0); shot("4-count"); go(2000, 0, 0, 0);
    struct pong *p = (struct pong *)g_s.game; go(300, 0, ARC_PLAY, 60); p->side[0].score = 7; p->side[1].score = 5; go(400, 0, 0, 0); shot("5-pong");
    arc_shell_away(&g_s); go(50, 0, 0, 0); shot("6-pause");
    deck(0, 0, 0, 1); g_d[0].left_ms = 24000; go(50, 0, 0, 0); shot("7-song-ends"); g_d[0].left_ms = 90000; g_d[0].alarm = "E-8302 SONG IS NOT READY"; go(50, 0, 0, 0); shot("8-alarm"); g_d[0].alarm = NULL;
    go(30, 0, ARC_PLAY, 0); go(1900, 0, 0, 0); struct arc_best had = { .game = "pong", .who = 1, .level = 1, .score = 9, .keep = 1 }; arc_score_add(&g_best, &had); p->side[0].score = 11; p->side[1].score = 9; p->ball[0].on = 0; p->over_ms = 10; go(2200, 0, 0, 0); shot("9-result");
    g_d[0].playing = 0; deck(1, 1, 0, 0); open_(g_list, 6); until(0, 1); if (g_s.state != SH_SONG) return 5; shot("b-song");
    open_(g_list + 5, 1); until(0, 1); shot("r-blocks-ready"); go(20, 0, ARC_PLAY, 0); go(4200, 0, 0, 0); shot("s-blocks");
    /* TAPRR: the results of one player, of two with either as the winner, a draw */
    static const struct { const char *name; int two, a, b, best, late; } R[] = { { "c-tap-one", 0, 94, 0, 0, 2 }, { "d-tap-one-best", 0, 99, 0, 1, 3 }, { "e-tap-deck1", 1, 98, 95, 1, 0 }, { "f-tap-deck2", 1, 71, 88, 1, 22 }, { "g-tap-draw", 1, 90, 90, 0, 0 } };
    for (int i = 0; i < 5; i++) {
        deck(1, 0, 0, 0); g_d[1].artist = "Made Up"; memset(&g_best, 0, sizeof g_best); open_(g_list, 1); until(R[i].two, 1); go(20, 1, ARC_PLAY, 0); g_d[1].playing = 1; go(2600, 0, 0, 0);
        struct taptap *t = (struct taptap *)g_s.game; int32_t pts[2] = { R[i].a, R[i].b };
        for (int q = 0; q < 2; q++) { struct tap_side *z = &t->side[q]; z->perfect = pts[q] * 4; z->good = 60 - z->perfect % 40; z->missed = (100 - pts[q]) * 3 / 2; z->score = pts[q] * pts[q] * 8 + pts[q] % 10 * 25; z->best = pts[q] * pts[q] / 40; z->late_n = 100; z->late_sum = R[i].late * 100; }
        t->last = 1; t->note[0].smp = 0; go(20, 0, 0, 0);
        if (R[i].best) { for (int q = 0; q < 2; q++) { g_s.fin.known[q] = 1; g_s.fin.best[q] = t->side[R[i].b > R[i].a].score - 1240; } }
        go(1500, 0, 0, 0); if (g_s.state != SH_RESULT) printf("%s: state %d\n", R[i].name, g_s.state);
        shot(R[i].name);
    }
    printf("state %d, %d sprites\n", g_s.state, g_c.nsprites);
    /* Invaders: both start screens, the line between two waves, the results of one ship and of two */
    for (int two = 0; two < 2; two++) {
        memset(&g_best, 0, sizeof g_best); deck(0, 0, 0, 0); g_d[0].playing = g_d[1].playing = 0; open_(g_list + 3, 1); until(two, two ? 0 : 1);
        shot(two ? "j-inv-start-two" : "h-inv-start-one"); go(20, 0, ARC_PLAY, 0); go(2600, 0, 0, 0);
        struct invaders *v = (struct invaders *)g_s.game; v->wave = 3 + two; v->state = IV_BETWEEN; v->state_ms = 1200; v->alive = 0; memset(v->cell, 0, sizeof v->cell); memset(v->shot, 0, sizeof v->shot); go(20, 0, 0, 0); shot(two ? "k-inv-between-two" : "i-inv-between");
        v->ship[0].score = 2840; v->ship[0].shots = 212; v->ship[0].hits = 121; v->ship[1].score = two ? 3120 : 0; v->ship[1].shots = two ? 240 : 0; v->ship[1].hits = two ? 133 : 0; if (!two) v->ship[0].lives = 0;
        v->state = IV_LOST; v->state_ms = 1590; go(40, 0, 0, 0); g_s.fin.known[0] = 1; g_s.fin.best[0] = 2310; go(1500, 0, 0, 0); shot(two ? "m-inv-result-two" : "l-inv-result-one");
        if (!two) { go(20, 0, ARC_CUE, 0); go(400, 0, 0, 0); shot("q-inv-start-best"); }
    }
    /* VERSUS: chosen, before a drop, the winner */
    open_(g_list + 3, 1); until(1, 1);
    shot("n-inv-start-versus"); go(20, 0, ARC_PLAY, 0); go(3600, 0, 0, 0);
    struct iv_duel *d = (struct iv_duel *)g_s.game; printf("versus: level %d\n", d->level); if (d->level != IV_VERSUS) return 4;
    d->left = 4; d->side[0].lives = 2; d->side[1].shield_ms = 500; d->side[1].ready_ms = 4800; d->of[0][0] = 0; d->of[3][1] = 0; go(10, 0, ARC_PLAY, 60); go(150, 1, ARC_PLAY, -50); shot("o-inv-versus-drop");
    d->side[0].lives = 0; d->side[1].lives = 2; d->side[0].turned = 21; d->side[0].shots = 48; d->side[0].saved = 3; d->side[1].turned = 26; d->side[1].shots = 55; d->side[1].saved = 5;
    d->state = IV_D_OVER; d->state_ms = 1390; go(40, 0, 0, 0); go(1500, 0, 0, 0); shot("p-inv-versus-result");
    return 0;
}
