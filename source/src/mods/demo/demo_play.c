/* demo_play.c -- ExtendRR: demo mode, RR Arcade playing by itself (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The arcade as it is, with hands made of code: they only see what a player sees and only move what a player moves. Before its
 * first picture a game has been played for a while, at the music of a moment ago, so that something is going on. Its
 * scores are its own and are thrown away.
 */
#include <string.h>
#include "../arcade/arc_shell.h"
#include "../arcade/blocks.h"
#include "../arcade/fishing.h"
#include "../arcade/invaders.h"
#include "../arcade/kart.h"
#include "../arcade/pong.h"
#include "../arcade/taptap.h"
#include "demo_int.h"

static const struct arc_game *const GAMES[DM_GAMES] = { &arc_pong, &arc_taptap, &arc_invaders, &arc_kart, &arc_fishing, &arc_blocks };
static const uint8_t AHEAD_S[DM_GAMES] = { 9, 16, 6, 9, 24, 20 };      /* played before it is seen */
struct dm_game { struct arc_shell shell; struct arc_scores scores; struct arc_deck deck[2]; long clock; uint8_t held; int16_t down_ms[4]; uint64_t canvas[]; };
size_t dm_game_bytes(void) { return sizeof(struct dm_game) + arc_canvas_bytes(); }

static int32_t whole(float v) { return (int32_t)arc_clamp(v, -400, 400); }
static float off(float v) { return v < 0 ? -v : v; }

/* ---- the hands ---- */
static void play_pong(const struct pong *s, struct arc_input *in)
{
    const struct po_side *me = &s->side[0]; float to = 120;
    if (s->serve_ms > 0 && !s->server && s->serve_ms < 500) in->down |= ARC_PLAY;
    for (int i = 0; i < 2; i++) {
        const struct po_ball *b = &s->ball[i]; if (!b->on || b->vx >= 0) continue;
        float y = b->y + b->vy * ((b->x - 24) / -b->vx);                  /* where it arrives, off the walls */
        for (int k = 0; k < 4 && (y < 6 || y > 234); k++) y = y < 6 ? 12 - y : 468 - y;
        to = b->x > 260 ? (y + 120) / 2 : y + 9 * arc_sin((float)s->rally / 7);        /* not always with the middle of the bat */
    }
    in->jog = whole(arc_clamp((to - me->y) * 0.22f, -7, 7) / 0.55f);
}
static void play_invaders(const struct invaders *s, struct arc_input *in)
{
    const struct iv_ship *me = &s->ship[0]; float to = 200, best = 1e9f, away = 0;
    for (int c = 0; c < IV_COLS; c++) for (int r = 0; r < IV_ROWS; r++) if (s->cell[r][c]) { float x = iv_fig_x(s, c) + 5 * (float)s->dir, d = off(x - me->x); if (d < best) { best = d; to = x; } break; }
    if (s->saucer_v != 0 && off(s->saucer_x - me->x) < 120) to = s->saucer_x + s->saucer_v * 0.55f;
    for (int i = 0; i < IV_SHOTS; i++) { const struct iv_shot *b = &s->shot[i]; if (b->on && b->who == 2 && b->y > 120 && off(b->x - me->x) < 14) away = b->x > me->x ? -26 : 26; }      /* one comes down: aside */
    if (away != 0) to = me->x + (me->x + away < 20 || me->x + away > 380 ? -away : away);
    in->held |= ARC_PLAY; in->jog = whole(arc_clamp((to - me->want) * 0.3f, -4, 4) / 0.5f);
}
static void play_taptap(const struct taptap *t, const struct arc_music *m, struct dm_game *g, struct arc_input *in)
{
    const struct tap_side *s = &t->side[0]; int32_t now = (int32_t)m->pos_smp - tap_timing * 441 / 10;
    for (int l = 0; l < 4; l++) if (g->down_ms[l] > 0) { g->down_ms[l] = (int16_t)(g->down_ms[l] - ARC_STEP_MS); if (g->down_ms[l] <= 0) { in->up |= (uint8_t)(ARC_PAD1 << l); g->held &= (uint8_t)~(ARC_PAD1 << l); } }
    for (uint32_t i = s->next; t->started && i < t->last && (int32_t)t->note[i].smp <= now + 220; i++) {
        const struct tap_note *q = &t->note[i]; uint8_t bit = (uint8_t)(ARC_PAD1 << q->lane);
        if (s->did[i] || in->down & bit || now - (int32_t)q->smp > 4000) continue;
        in->down |= bit; g->held |= bit; g->down_ms[q->lane] = (int16_t)(q->hold_ms ? q->hold_ms - 60 : 70);
    }
    in->held |= g->held;
}
static void play_kart(const struct ka_game *g, struct arc_input *in)
{
    const struct ka_kart *k = &g->k[0]; int32_t at = k->z / KA_SEG, to = 0, bend = ka_at(g, at + 2)->curve;
    if (g->phase == KP_GRID) { in->down |= ARC_PLAY; return; }
    if (g->phase == KP_COUNT) { if (g->count == 1) in->down |= ARC_PLAY; return; }      /* the rocket start */
    for (int i = 2; i < 16; i++) {                                         /* what lies ahead: a boost pad, a row of boxes, else the inside of the bend */
        const struct ka_seg *r = ka_at(g, at + i); int32_t lane = ((r->what & KW_LANE) - 1) * r->half * 100 * 6 / 10;
        if (r->what & KW_PAD) { to = lane; break; }
        if (r->what & KW_BOX && !k->item) { to = k->x > 0 ? 1500 : -1500; break; }
        if (i == 15) to = bend * 25;
    }
    for (int i = 1; i < g->karts; i++) { int32_t dz = g->k[i].z - k->z, dx = g->k[i].x - k->x; if (dz > 0 && dz < 9000 && fk_abs(dx) < 1500) to = k->x + (dx > 0 ? -1800 : 1800); }      /* round whoever is in the way */
    int32_t want = fk_clamp((to - k->x) / 5 + bend * 7, -900, 900);
    in->jog = fk_clamp((want - k->steer) * ka_tune.lock / 4000, -9, 9); in->held |= ARC_TOUCH;
    if (k->item && k->item_t > 1500) in->down |= ARC_PAD1;
}
static void play_fishing(const struct fi_game *g, struct arc_input *in)
{
    const struct fi_angler *a = &g->a[0];
    switch (a->phase) {
    case FA_READY: if (a->t > 300) { in->down |= ARC_PLAY; in->held |= ARC_PLAY; } break;
    case FA_POWER: if (a->power < 620) in->held |= ARC_PLAY; else in->up |= ARC_PLAY; break;
    case FA_WAIT: if (a->t > 9000 && a->t % 60 == 0) in->jog = a->t % 120 ? 3 : -3; break;      /* a little life in the bait */
    case FA_BITE: if (g->ear.new_beat || a->t > 120) in->down |= ARC_PLAY; break;
    case FA_FIGHT: in->jog = a->over || a->tension > 900 ? 0 : a->tension < 600 ? 11 : a->tension < 760 ? 7 : 3; if (a->tension > 960) in->held |= ARC_CUE; break;
    default: break;
    }
}
static void play_blocks(const struct blocks *g, struct arc_input *in)
{
    const struct bk_side *s = &g->side[0]; struct bk_piece to; if (!s->falls || !bk_think(s, &to)) return;
    if (s->now.turn != to.turn) { if (g->ms % 170 == 0) in->down |= ARC_CUE; }
    else if (s->now.x != to.x) in->jog = s->now.x < to.x ? 3 : -3;
    else if (g->ear.new_beat) in->down |= ARC_PLAY;
}
static void hands(struct dm_game *g, int game, struct arc_input in[2])
{
    const struct arc_shell *s = &g->shell; const void *v = s->game;
    memset(in, 0, 2 * sizeof *in);
    if (s->state != SH_PLAY) { if (s->state != SH_COUNT) in[0].down = ARC_PLAY; return; }      /* through its pages */
    switch (game) {
    case 0: play_pong(v, &in[0]); break;
    case 1: play_taptap(v, &s->m, g, &in[0]); break;
    case 2: play_invaders(v, &in[0]); break;
    case 3: play_kart(v, &in[0]); break;
    case 4: play_fishing(v, &in[0]); break;
    default: play_blocks(v, &in[0]);
    }
}

/* ---- the music, as arcade.c hands it on ---- */
static void decks(const struct cdjv_state *s, struct arc_deck d[2])
{
    for (int i = 0; i < 2; i++) {
        const struct cdjv_deck *k = &s->deck[i]; struct arc_deck *o = &d[i];
        *o = (struct arc_deck){ .gen = k->load_gen + 1, .rate_q16 = 65536 };
        if (!(k->have & CDJV_POS) || !k->loaded) continue;
        o->loaded = 1; o->playing = k->have & CDJV_PLAY && k->playing; o->pos_smp = k->pos_smp; o->level = k->have & CDJV_MIX ? k->level : 256;
        if (k->have & CDJV_BPM) o->bpm_x100 = k->bpm_x100;
        if (k->have & CDJV_PITCH && k->pitch_x100 > -10000 && k->pitch_x100 <= 10000) o->rate_q16 = (uint32_t)((int64_t)(10000 + k->pitch_x100) * 65536 / 10000);
        if (k->have & CDJV_ELAPSED && k->have & CDJV_TOTAL && k->total_ms >= k->elapsed_ms) { o->left_ms = k->total_ms - k->elapsed_ms; o->total_ms = k->total_ms; o->left_known = 1; }
        if (k->have & CDJV_WAVE) { o->bands = k->bands; o->nbands = k->band_count; }
        if (k->have & CDJV_GRID) { o->beats = (const struct arc_beat *)(const void *)k->beats; o->nbeats = k->nbeats; }
    }
}
static uint32_t back(uint32_t smp, uint32_t rate, uint32_t ms) { uint64_t by = (uint64_t)ms * 441 * rate / 655360; return smp > by ? smp - (uint32_t)by : 0; }

uint16_t *dm_game(void *room, int game, int first, const struct cdjv_state *cs, long now)
{
    struct dm_game *g = room; struct arc_canvas *c = (struct arc_canvas *)(void *)g->canvas; struct arc_input in[2]; struct arc_shell *s = &g->shell; const int16_t his = tap_learnt;
    decks(cs, g->deck);
    if (first) {
        uint32_t ahead = AHEAD_S[game] * 1000u, at[2] = { g->deck[0].pos_smp, g->deck[1].pos_smp }, left[2] = { g->deck[0].left_ms, g->deck[1].left_ms };
        for (int d = 0; d < 2; d++) if (g->deck[d].playing) { uint32_t can = (uint32_t)((uint64_t)at[d] * 10 / 441); if (can < ahead) ahead = can; }      /* not from before the song began */
        memset(&g->scores, 0, sizeof g->scores); g->held = 0; memset(g->down_ms, 0, sizeof g->down_ms);
        arc_canvas_clear(c); arc_shell_open(s, GAMES + game, 1, 20261224u + (uint32_t)game, &g->scores);
        for (uint32_t t = ahead > 3000 ? ahead : 3000; t; t -= ARC_STEP_MS) {
            for (int d = 0; d < 2; d++) { g->deck[d].pos_smp = back(at[d], g->deck[d].rate_q16, t); g->deck[d].left_ms = left[d] + t; }
            hands(g, game, in); arc_shell_step(s, in, g->deck, 0);
            const void *v = s->game; const struct fi_game *f = v;
            if (game == 4 && s->state == SH_PLAY && f->a[0].phase == FA_FIGHT) break;      /* a fish is on: from here on it is worth a look */
            t -= t % ARC_STEP_MS;
        }
        decks(cs, g->deck); g->clock = now - ARC_STEP_MS;
    }
    if (now - g->clock > 400) g->clock = now - 400;
    while (g->clock + ARC_STEP_MS <= now) { g->clock += ARC_STEP_MS; hands(g, game, in); arc_shell_step(s, in, g->deck, (uint32_t)(now - g->clock)); }
    tap_learnt = his;                                          /* hands made of code teach TAPRR nothing about the DJ's */
    if (s->state != SH_PLAY && s->state != SH_RESULT && s->state != SH_COUNT) return NULL;
    arc_shell_draw(s, c, g->deck);
    return arc_canvas_px(c);
}
