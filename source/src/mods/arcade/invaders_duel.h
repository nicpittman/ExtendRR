/* invaders_duel.h -- ExtendRR: RR Arcade, Invaders, VERSUS: the game's state, for its rules and its pictures.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#pragma once
#include "invaders.h"

#define IV_VERSUS 9                       /* in place of a level in the first two numbers, which struct invaders has too */
#define IV_D_ROWS 5
#define IV_D_COLS 3
#define IV_D_TOP 52.0f                    /* the ships' and the swarm's room */
#define IV_D_LOW 218.0f
#define IV_D_PITCH 33.0f
#define IV_D_SHIP(p) ((p) ? 376.0f : 24.0f)
#define IV_D_SHIELD_MS 700
#define IV_D_READY_MS 5000
enum { IV_D_PLAYS, IV_D_HIT, IV_D_OVER }; /* HIT: a ship was struck, everything holds its breath */

struct iv_d_shot { uint8_t on, who, theirs; float x, y, vx; };          /* who: deck 1's or deck 2's; theirs: a figure fired it */
struct iv_d_side { float y, want; int lives, fire_ms, safe_ms, shield_ms, ready_ms; int shots, turned, saved; };
struct iv_duel {
    int players, level, state, state_ms, struck, dir, pose, slide_ms, left, drops, drop_ms, first, beats;       /* left: beats to the drop */
    uint32_t rnd, ms, tick;
    uint8_t of[IV_D_ROWS][IV_D_COLS];     /* 0, 1: whose it is now */
    float y, from_y;                      /* the upper row's middle */
    struct iv_d_shot shot[IV_SHOTS];
    struct iv_bang bang[IV_BANGS];
    struct iv_d_side side[2];
};
float iv_d_fig_x(int col);
float iv_d_fig_y(const struct iv_duel *s, int row);
int iv_d_can_fire(const struct iv_duel *s, int p);
void iv_d_start(struct iv_duel *s, uint32_t seed);
int iv_d_step(struct iv_duel *s, const struct arc_input in[2], const struct arc_music *m);
void iv_d_result(const struct iv_duel *s, struct arc_result *r);
void iv_d_draw(const struct iv_duel *s, struct arc_canvas *c);
void iv_d_summary(const struct iv_duel *s, struct arc_canvas *c, const struct arc_final *f);
