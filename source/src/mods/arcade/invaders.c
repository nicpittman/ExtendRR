/* invaders.c -- ExtendRR: RR Arcade, Invaders. They come down in rows, on the beat, and must not land.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The jog moves the ship, once round is nearly the whole way. PLAY fires, held it goes on firing; two shots of a ship can be
 * under way. The rows step on the beat, on its halves and quarters when few are left, and fire on the beat: longer steps and
 * more shots a beat in a slow song, so that no tempo is easier. Shields break block by block, from both sides. Three
 * ships, one more at 3000 points. CO-OP: two ships against one swarm, each with its own three; who has none left comes back
 * with one at the next wave. It is over when no ship is left, or when they land. VERSUS is in invaders_duel.c.
 */
#include "arc_small.h"
#include "invaders_duel.h"

#define STEP 0.01f
#define PER_JOG 0.5f                      /* units per wheel step */
#define SHIP_V 520.0f                     /* units a second at most: a ship never jumps through a shot */
#define SHOT_V 300.0f
#define EDGE 14.0f
#define DOWN 8.0f
#define SLIDE_MS 60
#define MORE_AT 3000
static const uint8_t WORTH[IV_KINDS] = { 10, 20, 30 };

/* one line a level: all there is to tune. step: units a beat at 128 BPM; fire: of 256, at each beat; most: their shots at once */
static const struct { float step, shot; int fire, most; } LEVEL[ARC_LEVELS] = { { 3.4f, 70, 90, 2 }, { 4.4f, 84, 116, 3 }, { 5.4f, 100, 150, 4 } };
static const char *const LINE[] = { "Somebody told the others.", "They brought friends.", "They want to hear something they know.", "The night bus is gone anyway.",
    "Now with backstage passes.", "One of them has a USB stick.", "They are all on the list.", "Nobody is going home." };

static float fabs_(float v) { return v < 0 ? -v : v; }
static int chance(struct invaders *s, int of256) { return (int)(arc_rand(&s->rnd) >> 24) < of256; }
float iv_wall_x(int w) { return 74 + 108 * (float)w; }
static float slid(const struct invaders *s) { return 1 - (float)s->slide_ms / SLIDE_MS; }
float iv_fig_x(const struct invaders *s, int col) { return arc_lerp(s->from_x, s->x, slid(s)) + 38 * (float)col; }
float iv_fig_y(const struct invaders *s, int row) { return arc_lerp(s->from_y, s->y, slid(s)) + s->pitch * (float)row; }
const char *iv_line(const struct invaders *s) { return LINE[(unsigned)(s->wave - 2) % (sizeof LINE / sizeof *LINE)]; }

static void walls(struct invaders *s) { for (int w = 0; w < IV_WALLS; w++) { s->wall[w][0] = 0x7fe; s->wall[w][1] = s->wall[w][2] = 0xfff; s->wall[w][3] = s->wall[w][4] = 0xf0f; } }
static void wave(struct invaders *s)       /* the next one: more rows, then lower down */
{
    s->wave++; s->rows = s->wave < 3 ? 3 : s->wave < 6 ? 4 : 5; s->pitch = s->rows == 3 ? 25 : s->rows == 4 ? 21 : 18;
    s->x = s->from_x = 48; s->y = s->from_y = 62 + 5 * (float)(s->wave < 3 ? s->wave - 1 : s->wave < 6 ? s->wave - 3 : s->wave < 9 ? s->wave - 6 : 3);
    s->dir = 1; s->slide_ms = 0; s->alive = s->rows * IV_COLS;
    for (int r = 0; r < s->rows; r++) {
        s->kind[r] = r == 0 ? IV_RECORD : r <= s->rows / 2 ? IV_SPEAKER : IV_HEADPHONES;
        for (int k = 0; k < IV_COLS; k++) s->cell[r][k] = 1;
    }
    for (int i = 0; i < IV_SHOTS; i++) s->shot[i].on = 0;
    walls(s); s->state = IV_PLAYS;
}
static void start(void *g, int players, int level, uint32_t seed)
{
    struct invaders *s = g;
    if (players == 2 && (level & 3) == 1) { iv_d_start(g, seed); return; }
    s->players = players; s->level = players == 2 ? ARC_NORMAL : level & 3; s->rnd = seed; s->saucer_ms = 14000;
    for (int p = 0; p < players; p++) { s->ship[p].x = s->ship[p].want = players == 1 ? 200 : p ? 252 : 150; s->ship[p].lives = 3; }
    wave(s);
}
static void bang(struct invaders *s, float x, float y, int kind, int who, int points)
{
    struct iv_bang *b = &s->bang[0];
    for (int i = 1; i < IV_BANGS; i++) if (s->bang[i].ms < b->ms) b = &s->bang[i];
    *b = (struct iv_bang){ kind == IV_KINDS ? 900 : points ? 900 : 380, x, y, (uint8_t)kind, (uint8_t)who, (int16_t)points };
}
static void fire(struct invaders *s, int who, float x, float y, float vy) { for (int i = 0; i < IV_SHOTS; i++) if (!s->shot[i].on) { s->shot[i] = (struct iv_shot){ 1, (uint8_t)who, x, y, vy }; return; } }
static int flying(const struct invaders *s, int who) { int n = 0; for (int i = 0; i < IV_SHOTS; i++) n += s->shot[i].on && s->shot[i].who == who; return n; }
static int plays(const struct invaders *s, int p) { return p < s->players && s->ship[p].lives > 0 && !s->ship[p].down_ms; }

/* blocks of the shields inside a box are gone; how many */
static int chew(struct invaders *s, float x0, float y0, float x1, float y1)
{
    int n = 0;
    for (int w = 0; w < IV_WALLS; w++) for (int j = 0; j < 5; j++) for (int i = 0; i < 12; i++) {
        float x = iv_wall_x(w) + (float)(i * IV_BLOCK), y = IV_WALL_Y + (float)(j * IV_BLOCK);
        if (s->wall[w][j] >> i & 1 && x < x1 && x + IV_BLOCK > x0 && y < y1 && y + IV_BLOCK > y0) { s->wall[w][j] = (uint16_t)(s->wall[w][j] & ~(1u << i)); n++; }
    }
    return n;
}
static void lost(struct invaders *s) { if (s->state != IV_LOST) { s->state = IV_LOST; s->state_ms = 0; } }
static void hit_ship(struct invaders *s, int p)
{
    struct iv_ship *me = &s->ship[p];
    me->lives--; me->down_ms = 1400; bang(s, me->x, IV_SHIP_Y, IV_KINDS, p, 0);
    if (s->players == 1) s->still_ms = 900;                            /* everything holds its breath */
    if (s->ship[0].lives <= 0 && s->ship[1].lives <= 0) lost(s);
}
static void score(struct invaders *s, int p, int n)
{
    struct iv_ship *me = &s->ship[p]; me->score += n; me->hits++;
    if (!me->more && me->score >= MORE_AT) { me->more = 1; me->lives++; }
}
static void march(struct invaders *s, float by)
{
    int first = IV_COLS, last = -1, low = -1;
    for (int r = 0; r < s->rows; r++) for (int k = 0; k < IV_COLS; k++) if (s->cell[r][k]) { if (k < first) first = k; if (k > last) last = k; low = r; }
    if (last < 0) return;
    s->from_x = s->x; s->from_y = s->y; s->slide_ms = SLIDE_MS; s->pose = !s->pose;
    float left = s->x + 38 * (float)first - IV_HALF_W, right = s->x + 38 * (float)last + IV_HALF_W;
    if (s->dir > 0 ? right + by > 400 - EDGE : left - by < EDGE) { s->dir = -s->dir; s->y += DOWN; } else s->x += by * (float)s->dir;
    float y = s->y + s->pitch * (float)low;
    if (y + IV_HALF_H > IV_WALL_Y) for (int r = 0; r < s->rows; r++) for (int k = 0; k < IV_COLS; k++) if (s->cell[r][k]) chew(s, s->x + 38 * (float)k - IV_HALF_W, s->y + s->pitch * (float)r - IV_HALF_H, s->x + 38 * (float)k + IV_HALF_W, s->y + s->pitch * (float)r + IV_HALF_H);
    if (y > IV_LAND) { for (int p = 0; p < s->players; p++) if (plays(s, p)) bang(s, s->ship[p].x, IV_SHIP_Y, IV_KINDS, p, 0); lost(s); }
}
static void they_fire(struct invaders *s, float slow)
{
    int two = s->players == 2, more = (s->wave > 6 ? 2 : s->wave > 3) + two, best = -1; float near = 1e9f;
    if (flying(s, 2) >= LEVEL[s->level].most + more || !chance(s, (int)((float)(LEVEL[s->level].fire + 50 * two) * slow))) return;
    if (chance(s, 128)) {                                              /* half of them aim: from the column over a ship */
        int p = plays(s, 1) && (!plays(s, 0) || chance(s, 128));
        for (int k = 0; k < IV_COLS; k++) for (int r = 0; r < s->rows; r++) if (s->cell[r][k] && fabs_(iv_fig_x(s, k) - s->ship[p].x) < near) { near = fabs_(iv_fig_x(s, k) - s->ship[p].x); best = k; }
    } else for (int n = (int)(arc_rand(&s->rnd) >> 8) % s->alive, k = 0; k < IV_COLS && best < 0; k++) for (int r = 0; r < s->rows; r++) if (s->cell[r][k] && n-- == 0) best = k;
    if (best < 0) return;
    int r = s->rows - 1; while (r > 0 && !s->cell[r][best]) r--;
    fire(s, 2, iv_fig_x(s, best), iv_fig_y(s, r) + IV_HALF_H, LEVEL[s->level].shot + 5 * (float)(s->wave < 9 ? s->wave : 9));
}
static void on_the_beat(struct invaders *s, const struct arc_music *m)
{
    uint32_t tick = m->beat * 4 + (m->beat_q8 >> 6 & 3);               /* quarters of a beat */
    if (tick == s->tick) return;
    s->tick = tick;
    float slow = arc_clamp(12800.0f / (float)(m->bpm_x100 ? m->bpm_x100 : 12000), 0.6f, 1.7f), by = LEVEL[s->level].step * slow;
    int all = s->rows * IV_COLS, every = s->alive * 10 > all * 6 ? 4 : s->alive * 4 > all ? 2 : 1;
    if (tick % (unsigned)every == 0) march(s, by * (s->alive == 1 ? 1.3f : every == 4 ? 1.0f : 0.8f));
    if (tick % 4 == 0 && s->state == IV_PLAYS) they_fire(s, slow);
}
static int hit_figure(struct invaders *s, struct iv_shot *b)
{
    for (int r = 0; r < s->rows; r++) for (int k = 0; k < IV_COLS; k++) {
        if (!s->cell[r][k]) continue;
        float x = iv_fig_x(s, k), y = iv_fig_y(s, r);
        if (fabs_(b->x - x) > IV_HALF_W + 0.8f || fabs_(b->y - y) > IV_HALF_H + 3) continue;
        s->cell[r][k] = 0; s->alive--; bang(s, x, y, s->kind[r], b->who, 0); score(s, b->who, WORTH[s->kind[r]]);
        return 1;
    }
    if (s->saucer_v == 0 || fabs_(b->y - IV_SAUCER_Y) > 8 || fabs_(b->x - s->saucer_x) > 14) return 0;
    static const int16_t GIVES[] = { 100, 50, 150, 100, 300 }; int n = GIVES[s->ship[b->who].shots % 5];
    bang(s, s->saucer_x, IV_SAUCER_Y, IV_KINDS + 1, b->who, n); score(s, b->who, n); s->saucer_v = 0; s->saucer_ms = 16000 + (int)(arc_rand(&s->rnd) >> 19);
    return 1;
}
static void shots(struct invaders *s)
{
    for (int i = 0; i < IV_SHOTS; i++) {
        struct iv_shot *b = &s->shot[i]; if (!b->on) continue;
        b->y += b->vy * STEP;
        if (b->y < 22 || b->y > 236) { b->on = 0; continue; }
        if (b->y > IV_WALL_Y - 5 && b->y < IV_WALL_Y + 20) {           /* a hole two blocks wide where it struck */
            float tip = b->vy > 0 ? b->y + 4 : b->y - 4; int in = 0;
            for (int w = 0; w < IV_WALLS && !in; w++) { int c = (int)((b->x - iv_wall_x(w)) / IV_BLOCK), j = (int)((tip - IV_WALL_Y) / IV_BLOCK); in = b->x >= iv_wall_x(w) && c < 12 && tip >= IV_WALL_Y && j < 5 && s->wall[w][j] >> c & 1; }
            if (in) { chew(s, b->x - 2.2f, tip - 1.5f, b->x + 2.2f, tip + 1.5f); b->on = 0; continue; }
        }
        if (b->who < 2) {
            if (hit_figure(s, b)) { b->on = 0; continue; }
            for (int k = 0; k < IV_SHOTS; k++) { struct iv_shot *o = &s->shot[k]; if (o->on && o->who == 2 && fabs_(o->x - b->x) < 3 && fabs_(o->y - b->y) < 8) { o->on = b->on = 0; break; } }
        } else for (int p = 0; p < s->players; p++) if (plays(s, p) && !s->ship[p].safe_ms && fabs_(b->x - s->ship[p].x) < 8 && fabs_(b->y + 3 - IV_SHIP_Y) < 8) { b->on = 0; hit_ship(s, p); break; }
    }
}
static void ship(struct invaders *s, int p, const struct arc_input *in)
{
    struct iv_ship *me = &s->ship[p];
    if (me->lives <= 0 || s->state == IV_LOST) return;
    me->want = arc_clamp(me->want + (float)in->jog * PER_JOG, EDGE, 400 - EDGE);
    if (me->down_ms) { me->down_ms -= ARC_STEP_MS; if (me->down_ms <= 0) { me->down_ms = 0; me->safe_ms = 1600; } return; }
    me->x += arc_clamp(me->want - me->x, -SHIP_V * STEP, SHIP_V * STEP);
    if (me->safe_ms > 0) me->safe_ms -= ARC_STEP_MS;
    if (me->fire_ms > 0) me->fire_ms -= ARC_STEP_MS;
    if (s->state == IV_PLAYS && (in->down | in->held) & ARC_PLAY && me->fire_ms <= 0 && flying(s, p) < 2) { fire(s, p, me->x, IV_SHIP_Y - 10, -SHOT_V); me->fire_ms = 240; me->shots++; }
}
static void saucer(struct invaders *s)
{
    if (s->saucer_v != 0) { s->saucer_x += s->saucer_v * STEP; if (s->saucer_x < -20 || s->saucer_x > 420) { s->saucer_v = 0; s->saucer_ms = 16000 + (int)(arc_rand(&s->rnd) >> 19); } return; }
    if ((s->saucer_ms -= ARC_STEP_MS) > 0 || s->alive < 6) return;
    s->saucer_v = s->saucers++ & 1 ? -58.0f : 58.0f; s->saucer_x = s->saucer_v > 0 ? -18 : 418;
}
static int step(void *g, const struct arc_input in[2], const struct arc_music *m)
{
    struct invaders *s = g;
    if (s->level == IV_VERSUS) return iv_d_step(g, in, m);
    s->ms += ARC_STEP_MS;
    for (int i = 0; i < IV_BANGS; i++) if (s->bang[i].ms > 0) s->bang[i].ms -= ARC_STEP_MS;
    if (s->slide_ms > 0) s->slide_ms -= ARC_STEP_MS;
    if (s->state == IV_LOST) return (s->state_ms += ARC_STEP_MS) > 1600 ? ARC_OVER : ARC_RUNS;
    if (s->still_ms > 0) { s->still_ms -= ARC_STEP_MS; ship(s, 0, &in[0]); return ARC_RUNS; }
    for (int p = 0; p < s->players; p++) ship(s, p, &in[p]);
    if (s->state == IV_BETWEEN) {
        if ((s->state_ms -= ARC_STEP_MS) > 0) return ARC_RUNS;
        for (int p = 0; p < s->players; p++) if (s->ship[p].lives <= 0) { s->ship[p].lives = 1; s->ship[p].down_ms = 0; s->ship[p].safe_ms = 1600; }
        s->wave--; wave(s); return ARC_RUNS;
    }
    on_the_beat(s, m);
    if (s->state != IV_PLAYS) return ARC_RUNS;
    saucer(s); shots(s);
    if (!s->alive && s->state == IV_PLAYS) { s->state = IV_BETWEEN; s->state_ms = 2200; s->wave++; s->saucer_v = 0; for (int i = 0; i < IV_SHOTS; i++) s->shot[i].on = 0; }
    return ARC_RUNS;
}
static void result(const void *g, struct arc_result *r)
{
    const struct invaders *s = g; int n = s->wave - (s->state == IV_BETWEEN);
    if (s->level == IV_VERSUS) { iv_d_result(g, r); return; }
    r->score[0] = s->ship[0].score; r->score[1] = s->ship[1].score; r->winner = -1; r->stars = (uint8_t)(n > 6 ? 3 : n > 3 ? 2 : 1);
    r->line = n <= 1 ? "They only wanted to dance." : n <= 3 ? "The door is open now." : n <= 6 ? "They will talk about this one." : "They have started asking for you by name.";
}
static void draw(const void *g, struct arc_canvas *c, const struct arc_music *m) { if (((const struct invaders *)g)->level == IV_VERSUS) iv_d_draw(g, c); else iv_draw(g, c, m); }
static void summary(const void *g, struct arc_canvas *c, const struct arc_final *f) { if (((const struct invaders *)g)->level == IV_VERSUS) iv_d_summary(g, c, f); else iv_summary(g, c, f); }
const struct arc_game arc_invaders = {
    .id = "invaders", .name = "INVADERR", .how = "They must not land.", .keys = "JOG ship   PLAY fire", .state_bytes = sizeof(struct invaders) > sizeof(struct iv_duel) ? sizeof(struct invaders) : sizeof(struct iv_duel),
    .full = 1, .start = start, .step = step, .draw = draw, .result = result, .summary = summary, .cover = iv_cover, .tint = 0xffaa32,
    .two = { "CO-OP", "VERSUS" }, .two_says = { "Both ships against all of them", "Hit theirs and it is yours. CUE is your shield" },
    .says = { "They are in no hurry", "They came to dance", "They know the promoter" },
};
