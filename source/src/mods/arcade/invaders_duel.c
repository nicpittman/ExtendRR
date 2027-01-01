/* invaders_duel.c -- ExtendRR: RR Arcade, Invaders, VERSUS: deck against deck, the swarm between them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Deck 1's ship is on the left, deck 2's on the right; the jog moves it up and down. A figure fires at the other deck, whoever's
 * it is; hit one of theirs and it is yours. A shot goes through your own figures, and through the gaps to the other ship. CUE
 * is a shield for a moment, ready again after five seconds. Three hits lose. The swarm steps and fires on the beat, and at every
 * drop of the song (every 64 beats if none is known) all of it gets faster, so that no duel goes on for ever.
 */
#include "arc_small.h"
#include "invaders_duel.h"

#define STEP 0.01f
#define PER_JOG 0.3f                      /* units per step of the jog */
#define SHIP_V 420.0f
#define SHOT_V 260.0f
#define THEIR_V 84.0f
#define MARCH 4.0f                        /* units a beat at 128 BPM */
#define SLIDE_MS 60
#define DROP_EVERY 64
#define FASTEST 5

static float fabs_(float v) { return v < 0 ? -v : v; }
static float faster(const struct iv_duel *s) { return 1 + 0.22f * (float)s->drops; }
float iv_d_fig_x(int col) { return 164 + 36 * (float)col; }
float iv_d_fig_y(const struct iv_duel *s, int row) { return arc_lerp(s->from_y, s->y, 1 - (float)s->slide_ms / SLIDE_MS) + IV_D_PITCH * (float)row; }
static int flying(const struct iv_duel *s, int who, int theirs) { int n = 0; for (int i = 0; i < IV_SHOTS; i++) n += s->shot[i].on && s->shot[i].who == who && s->shot[i].theirs == theirs; return n; }
int iv_d_can_fire(const struct iv_duel *s, int p) { return s->state == IV_D_PLAYS && s->side[p].fire_ms <= 0 && flying(s, p, 0) < 2; }

void iv_d_start(struct iv_duel *s, uint32_t seed)
{
    s->players = 2; s->level = IV_VERSUS; s->rnd = seed; s->dir = 1; s->left = DROP_EVERY; s->y = s->from_y = IV_D_TOP + 12;
    for (int r = 0; r < IV_D_ROWS; r++) for (int k = 0; k < IV_D_COLS; k++) s->of[r][k] = (uint8_t)(k == 1 ? r & 1 : k == 0);      /* half each: the nearest ones are the other deck's */
    s->first = 1; if (arc_rand(&s->rnd) >> 31) { s->first = 0; for (int r = 0; r < IV_D_ROWS; r++) s->of[r][1] ^= 1; }      /* fifteen of them: chance says who has one more; the other deck's fire first */
    for (int p = 0; p < 2; p++) { s->side[p].y = s->side[p].want = 138; s->side[p].lives = 3; }
}
static void bang(struct iv_duel *s, float x, float y, int kind, int who)
{
    struct iv_bang *b = &s->bang[0];
    for (int i = 1; i < IV_BANGS; i++) if (s->bang[i].ms < b->ms) b = &s->bang[i];
    *b = (struct iv_bang){ kind == IV_KINDS ? 900 : 380, x, y, (uint8_t)kind, (uint8_t)who, 0 };
}
static void fire(struct iv_duel *s, int who, int theirs, float x, float y, float v)
{
    for (int i = 0; i < IV_SHOTS; i++) if (!s->shot[i].on) { s->shot[i] = (struct iv_d_shot){ 1, (uint8_t)who, (uint8_t)theirs, x, y, who ? -v : v }; return; }
}
/* each deck's figures fire by themselves: the more a deck has, the more often, but never as much more as it has more of them */
static void they_fire(struct iv_duel *s, int p, float slow)
{
    int n = 0, at = -1; float near = 1e9f, to = s->side[!p].y;
    for (int r = 0; r < IV_D_ROWS; r++) for (int k = 0; k < IV_D_COLS; k++) n += s->of[r][k] == p;
    if (!n || flying(s, p, 1) >= 2 + s->drops / 2 || (float)(arc_rand(&s->rnd) >> 24) >= (float)(56 + 9 * n) * slow) return;
    int aims = (int)(arc_rand(&s->rnd) >> 31), nth = (int)(arc_rand(&s->rnd) >> 8) % n;
    for (int r = 0; r < IV_D_ROWS; r++) for (int k = 0; k < IV_D_COLS; k++) {
        if (s->of[r][k] != p) continue;
        float d = fabs_(iv_d_fig_y(s, r) - to);
        if (aims ? d < near : nth-- == 0) { near = d; at = r * IV_D_COLS + k; }
    }
    if (at >= 0) fire(s, p, 1, iv_d_fig_x(at % IV_D_COLS) + (p ? -IV_HALF_W : IV_HALF_W), iv_d_fig_y(s, at / IV_D_COLS), THEIR_V * faster(s));
}
static void on_the_beat(struct iv_duel *s, const struct arc_music *m)
{
    uint32_t tick = m->beat * 2 + (m->beat_q8 >> 7 & 1);               /* halves of a beat */
    if (tick == s->tick) return;
    s->tick = tick;
    float slow = arc_clamp(12800.0f / (float)(m->bpm_x100 ? m->bpm_x100 : 12000), 0.6f, 1.7f);
    if (tick % (s->drops > 1 ? 1u : 2u) == 0) {
        float by = MARCH * slow * (s->drops > 1 ? 0.6f * faster(s) : faster(s)), low = s->y + IV_D_PITCH * (IV_D_ROWS - 1);
        s->from_y = s->y; s->slide_ms = SLIDE_MS; s->pose = !s->pose;
        if (s->dir > 0 ? low + by > IV_D_LOW - 2 : s->y - by < IV_D_TOP + 2) s->dir = -s->dir;
        s->y += by * (float)s->dir;
    }
    if (tick & 1) return;
    int p = (s->first + s->beats++) & 1; they_fire(s, p, slow); if (s->drops) they_fire(s, !p, slow);      /* in turn, after a drop both */
    if (--s->left <= 0) { s->left = DROP_EVERY; if (s->drops < FASTEST) s->drops++; s->drop_ms = 1000; }
    if (m->drop_known && m->drop_beats > 0 && m->drop_beats <= 2 * DROP_EVERY) s->left = m->drop_beats;      /* the song's own */
}
static void struck(struct iv_duel *s, int p)
{
    struct iv_d_side *me = &s->side[p];
    me->lives--; s->state = IV_D_HIT; s->state_ms = 0; s->struck = p; bang(s, IV_D_SHIP(p), me->y, IV_KINDS, p);
}
static void shots(struct iv_duel *s)
{
    for (int i = 0; i < IV_SHOTS; i++) {
        struct iv_d_shot *b = &s->shot[i]; if (!b->on) continue;
        b->x += b->vx * STEP;
        if (b->x < 4 || b->x > 396) { b->on = 0; continue; }
        for (int k = 0; k < IV_SHOTS && b->on; k++) { struct iv_d_shot *o = &s->shot[k]; if (o->on && o->who != b->who && !(o->theirs && b->theirs) && fabs_(o->y - b->y) < 3.5f && fabs_(o->x - b->x) < 6) o->on = b->on = 0; }      /* a ship's shot stops one that comes at it */
        for (int r = 0; r < IV_D_ROWS && b->on && !b->theirs; r++) for (int k = 0; k < IV_D_COLS && b->on; k++) {
            if (s->of[r][k] == b->who || fabs_(b->x - iv_d_fig_x(k)) > IV_HALF_W + 1 || fabs_(b->y - iv_d_fig_y(s, r)) > IV_HALF_H + 1) continue;
            s->of[r][k] = b->who; s->side[b->who].turned++; b->on = 0; bang(s, iv_d_fig_x(k), iv_d_fig_y(s, r), r % IV_KINDS, b->who);
        }
        int at = !b->who; struct iv_d_side *q = &s->side[at];
        if (!b->on || q->safe_ms > 0 || fabs_(b->x - IV_D_SHIP(at)) > (q->shield_ms > 0 ? 17 : 8) || fabs_(b->y - q->y) > (q->shield_ms > 0 ? 15 : 8.5f)) continue;
        b->on = 0; if (q->shield_ms > 0) { q->saved++; continue; }
        struck(s, at); return;
    }
}
static void ship(struct iv_duel *s, int p, const struct arc_input *in)
{
    struct iv_d_side *me = &s->side[p];
    me->want = arc_clamp(me->want + (float)in->jog * PER_JOG, IV_D_TOP, IV_D_LOW);
    if (s->state != IV_D_PLAYS) return;
    me->y += arc_clamp(me->want - me->y, -SHIP_V * STEP, SHIP_V * STEP);
    if (me->safe_ms > 0) me->safe_ms -= ARC_STEP_MS;
    if (me->fire_ms > 0) me->fire_ms -= ARC_STEP_MS;
    if (me->shield_ms > 0) me->shield_ms -= ARC_STEP_MS;
    if (me->ready_ms > 0) me->ready_ms -= ARC_STEP_MS;
    if (in->down & ARC_CUE && me->ready_ms <= 0) { me->shield_ms = IV_D_SHIELD_MS; me->ready_ms = IV_D_READY_MS; }
    if ((in->down | in->held) & ARC_PLAY && iv_d_can_fire(s, p)) { fire(s, p, 0, IV_D_SHIP(p) + (p ? -10 : 10), me->y, SHOT_V); me->fire_ms = 260; me->shots++; }
}
int iv_d_step(struct iv_duel *s, const struct arc_input in[2], const struct arc_music *m)
{
    s->ms += ARC_STEP_MS;
    for (int i = 0; i < IV_BANGS; i++) if (s->bang[i].ms > 0) s->bang[i].ms -= ARC_STEP_MS;
    if (s->slide_ms > 0) s->slide_ms -= ARC_STEP_MS;
    if (s->drop_ms > 0) s->drop_ms -= ARC_STEP_MS;
    if (s->state == IV_D_OVER) return (s->state_ms += ARC_STEP_MS) > 1400 ? ARC_OVER : ARC_RUNS;
    for (int p = 0; p < 2; p++) ship(s, p, &in[p]);
    if (s->state == IV_D_HIT) {
        if ((s->state_ms += ARC_STEP_MS) < 900) return ARC_RUNS;
        for (int i = 0; i < IV_SHOTS; i++) s->shot[i].on = 0;          /* both begin again from nothing */
        s->state_ms = 0; s->state = s->side[s->struck].lives > 0 ? IV_D_PLAYS : IV_D_OVER;
        s->side[s->struck].safe_ms = 1500; return ARC_RUNS;
    }
    on_the_beat(s, m); shots(s); return ARC_RUNS;
}
void iv_d_result(const struct iv_duel *s, struct arc_result *r)
{
    int a = s->side[0].lives, b = s->side[1].lives, by = a > b ? a - b : b - a;
    r->score[0] = r->score[1] = 0; r->winner = (int8_t)(a == b ? -1 : b > a); r->stars = (uint8_t)by;
    r->line = by == 0 ? "Nobody blinked." : by == 1 ? "That could have gone either way." : by == 2 ? "Somebody has been practising." : "Not a scratch on the paint.";
}
