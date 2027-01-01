/* pong.c -- ExtendRR: RR Arcade, Pong. Two bats, a ball, first to 11.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The wheel moves the bat, half a turn from edge to edge. PLAY serves. The ball gets a little faster with every
 * hit and never knows about the music. EXTRAS (off at first): every fourth hit earns one, the pads spend it: BIG
 * bat, CURVE, SLOW ball, DOUBLE ball; CUE hits hard. The computer plays by the same rules as a player: it has a
 * top speed, looks only now and then, and guesses worse the further away the ball is.
 */
#include "arc_small.h"
#include "pong.h"

#define STEP 0.01f
#define PER_JOG 0.55f                     /* units per wheel step: 360 steps, half a turn, are the whole way */
#define TOP PO_BALL
#define LOW (240 - PO_BALL)

/* one line a level: all there is to tune */
static const struct { float speed, grow, most;                        /* the ball: units a second, more per hit, at most */
                      float bat, miss, slip; int look_near, look_far; } LEVEL[ARC_LEVELS] = {  /* the computer: units a second, how wrong it guesses at full distance, how
                                                                                                  often it misreads a ball altogether, ms between looks */
    { 170, 1.050f, 420, 112, 56, 0.225f, 350, 840 },
    { 200, 1.055f, 490, 210, 38, 0.064f, 210, 540 },
    { 228, 1.066f, 570, 300, 25, 0.038f, 120, 360 },
};

static float rnd1(struct pong *s) { return (float)(arc_rand(&s->rnd) >> 8) * (1.0f / 16777216); }      /* 0 .. 1 */
static float fabs_(float v) { return v < 0 ? -v : v; }
float po_half(const struct po_side *s) { return PO_BAT_H / 2 * (s->big_ms > 0 ? 1.6f : 1); }
static float face(int p) { return p ? 400 - PO_BAT_X - PO_BAT_W / 2 - PO_BALL : PO_BAT_X + PO_BAT_W / 2 + PO_BALL; }     /* where a ball touches the bat */

static void serve(struct pong *s, int p)
{
    s->server = p; s->rally = 0; s->speed = LEVEL[s->level].speed; s->ball[1].on = 0;
    s->ball[0] = (struct po_ball){ .on = 1, .x = face(p), .y = s->side[p].y };
    s->serve_ms = s->players == 1 && p ? 900 : 5000;
}
static void start(void *g, int players, int level, uint32_t seed)
{
    struct pong *s = g;
    s->players = players; s->extras = (level & ARC_OPTION) != 0; s->level = level & 15; s->rnd = seed;
    s->side[0].y = s->side[1].y = 120;
    serve(s, 0);
}

/* where the ball will be when it reaches player p's bat, with the walls */
static float arrives(const struct po_ball *b, int p)
{
    float t = (face(p) - b->x) / b->vx, y = b->y + b->vy * t + b->bend * t * t / 2, h = LOW - TOP;
    if (!(t > 0) || !(fabs_(y) < 20000)) return 120;
    for (y -= TOP; y < 0 || y > h;) y = y < 0 ? -y : 2 * h - y;
    return y + TOP;
}
static void computer(struct pong *s, int p)
{
    struct po_side *me = &s->side[p]; const struct po_ball *b = NULL; float d = 1e9f;
    for (int i = 0; i < 2; i++) if (s->ball[i].on && (s->ball[i].vx > 0) == p && fabs_(s->ball[i].x - face(p)) < d) { b = &s->ball[i]; d = fabs_(b->x - face(p)); }
    /* a little better when it is behind, a little worse when it leads: never more than a sixth */
    float ease = 1 + 0.04f * arc_clamp((float)(me->score - s->side[!p].score), -4, 4);
    me->look_ms -= ARC_STEP_MS;
    if (b && me->read_ != s->rally + 1) { me->read_ = s->rally + 1; me->slip = rnd1(s) < LEVEL[s->level].slip * ease ? (rnd1(s) < 0.5f ? -1.0f : 1.0f) * (34 + 30 * rnd1(s)) : 0; }
    if (me->look_ms <= 0) {
        float f = arc_clamp(d / 360, 0, 1);
        me->look_ms = (int)((float)LEVEL[s->level].look_near * (1 - f) + (float)LEVEL[s->level].look_far * f) * (int)(ease * 64) / 64;
        if (b) {
            float wrong = LEVEL[s->level].miss * ease * (0.25f + 0.75f * f) * (rnd1(s) + rnd1(s) - 1);
            me->off = (rnd1(s) - 0.5f) * PO_BAT_H * (s->level == ARC_HARD ? 0.8f : 0.5f);
            me->aim = arrives(b, p) + wrong + me->off * (me->slip ? 0 : 1) + me->slip;
        } else me->aim = 120 + (rnd1(s) - 0.5f) * 60;
        if (s->extras && me->charge && b && !(arc_rand(&s->rnd) % 4)) { static const uint8_t ANY[] = { PO_BIG, PO_CURVE, PO_SLOW, PO_POWER }; int w = ANY[arc_rand(&s->rnd) % 4]; me->armed[w] = 1; me->charge--; }
    }
    float want = arc_clamp((me->aim - me->y) * 9, -LEVEL[s->level].bat, LEVEL[s->level].bat);
    me->v += arc_clamp(want - me->v, -14, 14);                         /* it has weight, too */
    me->y += me->v * STEP;
}

static void hit(struct pong *s, struct po_ball *b, int p)
{
    struct po_side *me = &s->side[p]; float at = arc_clamp((b->y - me->y) / (po_half(me) + PO_BALL), -1, 1), fast;
    s->rally++; if (s->rally > s->best_rally) s->best_rally = s->rally;
    s->speed = arc_clamp(s->speed * LEVEL[s->level].grow, 0, LEVEL[s->level].most);
    if (++me->hits % 4 == 0 && me->charge < 3) me->charge++;
    fast = s->speed * (me->armed[PO_POWER] ? 1.45f : 1);
    at = at * 0.13f + (rnd1(s) - 0.5f) * 0.01f;                         /* up to 47 degrees, in turns */
    b->vx = fast * arc_cos(at) * (p ? -1.0f : 1.0f); b->vy = fast * arc_sin(at);
    b->bend = me->armed[PO_CURVE] ? (b->vy > 0 ? -260.0f : 260.0f) : 0;
    b->x = face(p);
    if (me->armed[PO_DOUBLE] && !s->ball[!(b - s->ball)].on) { struct po_ball *o = &s->ball[!(b - s->ball)]; *o = *b; o->vy = b->vy > 0 ? b->vy - fast * 0.5f : b->vy + fast * 0.5f; o->bend = 0; }
    me->armed[PO_POWER] = me->armed[PO_CURVE] = me->armed[PO_DOUBLE] = 0; me->slow_ms = 0;
}
static void move(struct pong *s, struct po_ball *b)
{
    int to = b->vx > 0; float k = STEP * (s->side[to].slow_ms > 0 ? 0.55f : 1), was = b->x;
    b->vy += b->bend * k; b->x += b->vx * k; b->y += b->vy * k;
    if (b->y < TOP) { b->y = 2 * TOP - b->y; b->vy = fabs_(b->vy); b->bend = 0; }
    if (b->y > LOW) { b->y = 2 * LOW - b->y; b->vy = -fabs_(b->vy); b->bend = 0; }
    float f = face(to), back = to ? f + PO_BAT_W : f - PO_BAT_W;       /* a bat that comes late still gets it at its back edge */
    if (to ? b->x >= f && was <= back : b->x <= f && was >= back) if (fabs_(b->y - s->side[to].y) <= po_half(&s->side[to]) + PO_BALL * 0.8f) { hit(s, b, to); return; }
    if (b->x > -12 && b->x < 412) return;
    b->on = 0;
    s->side[!to].score++; s->side[!to].pop_ms = 300;
    if (!s->ball[0].on && !s->ball[1].on) serve(s, to);                /* who lost the point serves */
}

static int step(void *g, const struct arc_input in[2], const struct arc_music *m)
{
    struct pong *s = g; (void)m;
    s->ms += ARC_STEP_MS;
    if (s->over_ms) return (s->over_ms += ARC_STEP_MS) > 700 ? ARC_OVER : ARC_RUNS;
    for (int p = 0; p < 2; p++) {
        struct po_side *me = &s->side[p];
        if (s->players == 1 && p) computer(s, p); else me->y += (float)in[p].jog * PER_JOG;
        if (s->extras && me->charge && !(s->players == 1 && p)) {
            static const uint8_t KEY[PO_EXTRAS] = { ARC_PAD1, ARC_PAD2, ARC_PAD3, ARC_PAD4, ARC_CUE };
            for (int e = 0; e < PO_EXTRAS && me->charge; e++) if (in[p].down & KEY[e] && !me->armed[e]) { me->armed[e] = 1; me->charge--; }
        }
        if (me->armed[PO_BIG]) { me->armed[PO_BIG] = 0; me->big_ms = 6000; }
        if (me->armed[PO_SLOW]) { me->armed[PO_SLOW] = 0; me->slow_ms = 3000; }
        if (me->big_ms > 0) me->big_ms -= ARC_STEP_MS;
        if (me->slow_ms > 0) me->slow_ms -= ARC_STEP_MS;
        if (me->pop_ms > 0) me->pop_ms -= ARC_STEP_MS;
        me->y = arc_clamp(me->y, po_half(me), 240 - po_half(me));
    }
    if (s->serve_ms > 0) {
        int p = s->server; struct po_ball *b = &s->ball[0];
        b->x = face(p); b->y = s->side[p].y;
        s->serve_ms -= ARC_STEP_MS;
        if (!(s->players == 1 && p) && in[p].down & ARC_PLAY) s->serve_ms = 0;
        if (s->serve_ms <= 0) { s->serve_ms = 0; b->y += (rnd1(s) - 0.5f) * PO_BAT_H * 0.8f; hit(s, b, p); s->rally = 0; s->side[p].hits--; }
        return ARC_RUNS;
    }
    for (int i = 0; i < 2 && !s->serve_ms; i++) if (s->ball[i].on) move(s, &s->ball[i]);
    if (s->side[0].score >= PO_GOAL || s->side[1].score >= PO_GOAL) { s->over_ms = ARC_STEP_MS; s->ball[0].on = s->ball[1].on = 0; s->serve_ms = 0; }
    return ARC_RUNS;
}

static void result(const void *g, struct arc_result *r)
{
    const struct pong *s = g; int a = s->side[0].score, b = s->side[1].score, w = a >= b ? 0 : 1, by = w ? b - a : a - b;
    r->score[0] = a; r->score[1] = b; r->winner = (int8_t)(a == b ? -1 : w); r->stars = (uint8_t)(by > 7 ? 3 : by > 3 ? 2 : 1);
    r->line = by <= 2 ? "That could have gone either way." : by >= 9 ? w && s->players == 1 ? "It asks if you want to try EASY." : "Somebody check if they are all right." : w && s->players == 1 ? "It has no hands. Think about that." : "A clean mix.";
}
const struct arc_game arc_pong = {
    .id = "pong", .name = "PONGRR", .how = "First to 11. That is all of it.", .state_bytes = sizeof(struct pong), .full = 1,
    .start = start, .step = step, .draw = pong_draw, .result = result,
    .says = { "Still finding its feet", "Makes mistakes, but not many", "Has not missed since soundcheck" },
    .keys = "JOG moves your bat   PLAY serves", .option = "extras", .cover = pong_cover, .tint = ARC_DECK1,
};
