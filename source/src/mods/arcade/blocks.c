/* blocks.c -- ExtendRR: RR Arcade, BlockRR. Pieces sink on the beat of the song; full rows go; whoever runs out of headroom clips.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   JOG, PAD 1 / 2    left and right
 *   CUE or PAD 3      turns the piece
 *   PLAY or PAD 4     drops it. On the beat: the rows it fills count double
 *
 * The board is a level meter, 9 wide and 16 high. A piece sinks one row every so many sixteenths of the song: four, three, two, one, and
 * then two rows with each. One player: faster every twelve rows (NORMAL ten, HARD eight), until it clips. Two players get the same pieces, the pace rises with the
 * bars, and full rows go to the other deck as noise: two send one, three two, four four, and one more for a drop on the beat. What is
 * on its way here goes first, and the rest arrives with a bar's first beat, one bar after it was announced.
 */
#define FK_SMALL
#include "blocks.h"
#include "arc_gfx.h"

#define PER_COLUMN 30                     /* wheel steps: a third of a turn is the whole board */
#define FIRST 16                          /* the first column after a rest comes sooner */
#define LIE_MS 450                        /* so long it lies before it stays, moves begin that again, ... */
#define LIE_MOST 2500                     /* ... but not for ever */
#define STAGES 5

/* From its middle, in half cells; the odd ones turn around a corner between cells */
static const int8_t SHAPE[BK_KINDS][4][2] = {
    { { -3, 1 }, { -1, 1 }, { 1, 1 }, { 3, 1 } }, { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } }, { { 0, 0 }, { -2, 0 }, { 2, 0 }, { 0, -2 } },
    { { 0, 0 }, { -2, 0 }, { 0, -2 }, { 2, -2 } }, { { 0, 0 }, { 2, 0 }, { 0, -2 }, { -2, -2 } }, { { 0, 0 }, { -2, 0 }, { 2, 0 }, { 2, -2 } },
    { { 0, 0 }, { -2, 0 }, { 2, 0 }, { -2, -2 } }, { { 0, 0 }, { -2, 0 }, { 2, 0 }, { 0, 0 } }, { { 0, 0 }, { 0, -2 }, { 2, 0 }, { 0, 0 } } };
static const uint8_t PERIOD[STAGES] = { 4, 3, 2, 1, 1 };                  /* sixteenths */

int bk_cells(int kind) { return kind < 7 ? 4 : 3; }
void bk_at(const struct bk_piece *q, int i, int *x, int *y)
{
    int a = SHAPE[q->kind][i][0], b = SHAPE[q->kind][i][1];
    for (int t = q->turn & 3; t; t--) { int c = a; a = -b; b = c; }
    *x = q->x + (a >> 1); *y = q->y + (b >> 1);
}
int bk_fits(const struct bk_side *s, const struct bk_piece *q)
{
    for (int i = 0; i < bk_cells(q->kind); i++) { int x, y; bk_at(q, i, &x, &y); if (x < 0 || x >= BK_W || y < 0 || y >= BK_H || s->cell[y][x]) return 0; }
    return 1;
}
int bk_low(const struct bk_side *s, const struct bk_piece *q) { struct bk_piece t = *q; while (bk_fits(s, &t)) t.y++; return t.y > q->y ? t.y - 1 : q->y; }

static void say(struct bk_side *s, int what, int number) { s->say = (uint8_t)what; s->said = (uint8_t)number; s->say_ms = 0; }
/* Every kind once, in any order, then again: both decks from the same seed */
static int draw_one(struct bk_side *s)
{
    if (s->at >= BK_KINDS) {
        for (int i = 0; i < BK_KINDS; i++) s->bag[i] = (uint8_t)i;
        for (int i = BK_KINDS - 1; i > 0; i--) { int j = fk_below(&s->bag_rnd, i + 1); uint8_t k = s->bag[i]; s->bag[i] = s->bag[j]; s->bag[j] = k; }
        s->at = 0;
    }
    return s->bag[s->at++];
}
static void bring(struct bk_side *s)
{
    s->now = (struct bk_piece){ (int8_t)s->next, 0, BK_W / 2, BK_OVER }; if (!bk_fits(s, &s->now)) s->now.y--; s->next = (uint8_t)draw_one(s);
    s->land_ms = s->land_all = 0; s->pushed = s->twice = 0; s->falls = 1;
    if (!bk_fits(s, &s->now)) { s->falls = 0; s->out = 1; }
}
static int shift(struct bk_side *s, int by) { struct bk_piece t = s->now; t.x = (int8_t)(t.x + by); if (!bk_fits(s, &t)) return 0; s->now = t; return 1; }
/* At a wall or beside other cells it steps aside: one cell, two, or up one */
static int turn(struct bk_side *s)
{
    static const int8_t ASIDE[6][2] = { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 0, -1 }, { -2, 0 }, { 2, 0 } };
    for (int i = 0; i < 6; i++) {
        struct bk_piece t = s->now; t.turn = (int8_t)((t.turn + 1) & 3); t.x = (int8_t)(t.x + ASIDE[i][0]); t.y = (int8_t)(t.y + ASIDE[i][1]);
        if (bk_fits(s, &t)) { s->now = t; return 1; }
    }
    return 0;
}
void bk_noise(struct bk_side *s, int rows, int gap)
{
    for (; rows > 0 && !s->out; rows--) {
        for (int x = 0; x < BK_W; x++) if (s->cell[0][x]) s->out = 1;
        for (int y = 0; y < BK_H - 1; y++) for (int x = 0; x < BK_W; x++) s->cell[y][x] = s->cell[y + 1][x];
        for (int x = 0; x < BK_W; x++) s->cell[BK_H - 1][x] = x == gap ? BK_FREE : BK_NOISE;
        s->full >>= 1;
        if (s->falls && !bk_fits(s, &s->now)) { s->now.y--; if (!bk_fits(s, &s->now)) s->out = 1; }
    }
    if (s->out) s->falls = 0;
}

static void stay(struct blocks *g, struct bk_side *s)
{
    int seen = 0, n = 0; s->falls = 0; s->pieces++; s->hit_ms = 0;
    for (int i = 0; i < bk_cells(s->now.kind); i++) { int x, y; bk_at(&s->now, i, &x, &y); s->cell[y][x] = BK_CELL; seen |= y >= BK_OVER; }
    for (int y = 0; y < BK_H; y++) { int all = 1; for (int x = 0; x < BK_W; x++) all &= s->cell[y][x] != 0; if (all) { s->full |= 1u << y; n++; } }
    if (!n) { if (!seen) s->out = 1; else bring(s); return; }
    static const int16_t WORTH[5] = { 0, 100, 250, 450, 700 }; static const uint8_t SENDS[5] = { 0, 0, 1, 2, 4 };
    s->rows = (int16_t)(s->rows + n); s->clear_ms = BK_CLEAR_MS; s->score += WORTH[n] * (g->stage + 1) * (1 + s->twice);
    say(s, s->twice ? BK_SAY_DOUBLE : BK_SAY_ROWS, n);
    if (g->players < 2) return;
    int send = SENDS[n] + s->twice, own = send < s->owed ? send : s->owed; struct bk_side *o = &g->side[s == g->side];
    s->owed = (uint8_t)(s->owed - own); send -= own; if (!send) return;
    if (!o->owed) o->owed_bars = 0;
    s->sent = (int16_t)(s->sent + send); say(s, BK_SAY_SENT, send); o->owed = (uint8_t)fk_clamp(o->owed + send, 0, 12);
}
static void go_away(struct bk_side *s)
{
    int to = BK_H - 1;
    for (int y = BK_H - 1; y >= 0; y--) if (!(s->full >> y & 1)) { for (int x = 0; x < BK_W; x++) s->cell[to][x] = s->cell[y][x]; to--; }
    for (; to >= 0; to--) for (int x = 0; x < BK_W; x++) s->cell[to][x] = BK_FREE;
    s->full = 0; bring(s);
}
static void drop(struct blocks *g, struct bk_side *s, const struct arc_music *m)
{
    int to = bk_low(s, &s->now), lo = BK_W, hi = 0;
    for (int i = 0; i < bk_cells(s->now.kind); i++) { int x, y; bk_at(&s->now, i, &x, &y); if (x < lo) lo = x; if (x > hi) hi = x; }
    s->drop_x0 = (int8_t)lo; s->drop_x1 = (int8_t)hi; s->drop_y0 = s->now.y; s->drop_y1 = (int8_t)to; s->drop_ms = 0;
    s->score += to - s->now.y; s->now.y = (int8_t)to;
    s->twice = fk_off_beat(&g->ear, m) <= BK_BEAT_MS;
    if (s->twice) { s->on_beat++; if (s->streak < 250) s->streak++; s->score += 10; say(s, BK_SAY_BEAT, s->streak); } else s->streak = 0;
    stay(g, s);
}

static void hands(struct blocks *g, struct bk_side *s, const struct arc_input *in, const struct arc_music *m)
{
    int moved = 0;
    if (in->jog) { if (s->still_ms >= 150) s->jog = in->jog > 0 ? PER_COLUMN - FIRST : FIRST - PER_COLUMN; s->still_ms = 0; }
    else if ((s->still_ms = (int16_t)fk_clamp(s->still_ms + ARC_STEP_MS, 0, 1000)) >= 150) s->jog = 0;
    s->jog += in->jog;
    if (!s->falls) { s->jog = fk_clamp(s->jog, -PER_COLUMN, PER_COLUMN); return; }      /* what is wound between two pieces is one column at most */
    if (in->down & (ARC_CUE | ARC_PAD3)) moved |= turn(s);
    for (; s->jog >= PER_COLUMN; s->jog -= PER_COLUMN) moved |= shift(s, 1);
    for (; s->jog <= -PER_COLUMN; s->jog += PER_COLUMN) moved |= shift(s, -1);
    for (int k = 0; k < 2; k++) {                                         /* a pad that is held goes on */
        int go = (in->down & ARC_PAD1 << k) != 0;
        if (in->held & ARC_PAD1 << k) { s->held_ms[k] = (int16_t)(s->held_ms[k] + ARC_STEP_MS); if (s->held_ms[k] >= 230) { s->held_ms[k] = 170; go = 1; } } else s->held_ms[k] = 0;
        if (go) moved |= shift(s, k ? 1 : -1);
    }
    if (moved && s->land_ms) { s->land_ms = 0; s->pushed++; }
    if (in->down & (ARC_PLAY | ARC_PAD4)) drop(g, s, m);
}
static void sink(struct bk_side *s, int rows)
{
    struct bk_piece t = s->now;
    while (s->falls && rows-- > 0) { t.y++; if (!bk_fits(s, &t)) return; s->now = t; s->land_ms = 0; }
}
static int lies(const struct bk_side *s) { struct bk_piece t = s->now; t.y++; return !bk_fits(s, &t); }

static void start(void *v, int players, int level, uint32_t seed)
{
    struct blocks *g = v; g->players = (uint8_t)players; g->level = (uint8_t)level; g->rnd = seed ^ 0x51ab07; g->winner = 2;
    g->stage = (uint8_t)level; g->period = PERIOD[g->stage];
    for (int p = 0; p < 2; p++) { struct bk_side *s = &g->side[p]; s->bag_rnd = seed; s->at = BK_KINDS; s->next = (uint8_t)draw_one(s); s->say_ms = s->drop_ms = s->hit_ms = 9999; s->still_ms = 1000; if (p < players) bring(s); }
}
static int step(void *v, const struct arc_input in[2], const struct arc_music *m)
{
    struct blocks *g = v; int tick, bar, stage;
    g->ms += ARC_STEP_MS; fk_hear(&g->ear, m);
    for (int p = 0; p < 2; p++) { struct bk_side *s = &g->side[p]; if (s->say_ms < 9999) s->say_ms += ARC_STEP_MS; if (s->drop_ms < 9999) s->drop_ms += ARC_STEP_MS; if (s->hit_ms < 9999) s->hit_ms += ARC_STEP_MS; }
    if (g->over_ms) return (g->over_ms = (int16_t)(g->over_ms + ARC_STEP_MS)) > 1400 ? ARC_OVER : ARC_RUNS;
    g->quiet_ms = (int16_t)(g->ear.new_16 ? 0 : g->quiet_ms + ARC_STEP_MS);
    tick = g->ear.new_16 && g->ear.slot % g->period == 0; bar = g->ear.new_16 && !g->ear.slot;
    if (g->quiet_ms >= 1500) { g->quiet_ms = (int16_t)(1500 - 125 * g->period); tick = 1; }      /* the song stands still: the game does not */
    if (bar) g->bars++;
    stage = g->level + (g->players == 2 ? (int)(g->bars / 24) : g->side[0].rows / (12 - 2 * g->level)); if (stage >= STAGES) stage = STAGES - 1;
    if (stage > g->stage) { g->stage = (uint8_t)stage; g->period = PERIOD[stage]; for (int p = 0; p < g->players; p++) if (g->side[p].say_ms > 400) say(&g->side[p], BK_SAY_FASTER, 0); }
    for (int p = 0; p < g->players; p++) {
        struct bk_side *s = &g->side[p]; if (s->out) continue;
        if (s->clear_ms > 0) { s->clear_ms = (int16_t)(s->clear_ms - ARC_STEP_MS); if (s->clear_ms <= 0) go_away(s); }
        hands(g, s, &in[p], m);
        if (s->falls && tick) sink(s, g->stage == STAGES - 1 ? 2 : 1);
        if (s->falls && lies(s)) {
            s->land_ms = (int16_t)(s->land_ms + ARC_STEP_MS); s->land_all = (int16_t)(s->land_all + ARC_STEP_MS);
            if ((s->land_ms >= LIE_MS && tick) || s->land_ms >= 2 * LIE_MS || s->land_all >= LIE_MOST || s->pushed > 12) stay(g, s);
        }
    }
    if (bar) for (int p = 0; p < g->players; p++) {
        struct bk_side *s = &g->side[p]; if (!s->owed || s->out || s->full) continue;
        if (++s->owed_bars < 2) continue;
        int n = s->owed > 4 ? 4 : s->owed; bk_noise(s, n, fk_below(&g->rnd, BK_W)); s->owed = (uint8_t)(s->owed - n); s->hit_ms = 0;
    }
    int out = g->side[0].out + (g->players == 2 ? g->side[1].out : 0);
    if (out) {
        g->over_ms = ARC_STEP_MS;
        if (g->players == 2) { int a = g->side[0].rows, b = g->side[1].rows; g->winner = (uint8_t)(out == 1 ? g->side[0].out : a == b ? 2 : a < b); }
    }
    return ARC_RUNS;
}

static void result(const void *v, struct arc_result *r)
{
    const struct blocks *g = v; const struct bk_side *s = g->side; int w = g->winner, by = s[0].rows;
    r->score[0] = s[0].score; r->score[1] = s[1].score; r->winner = (int8_t)(g->players == 1 || w > 1 ? -1 : w);
    if (g->players == 1) { r->stars = (uint8_t)(by >= 40 ? 3 : by >= 20 ? 2 : by >= 8); r->line = by >= 40 ? "Loud and clear." : by >= 20 ? "Plenty of headroom, for a while." : by >= 8 ? "The limiter had a long night." : "Straight into the red."; return; }
    r->stars = (uint8_t)(w > 1 ? 1 : s[w].sent >= 12 ? 3 : 2); r->line = w > 1 ? "Both clipped. The neighbours called." : s[w].sent >= 12 ? "That was a lot of noise." : "One of you still has headroom.";
}
static const uint32_t PADS[4] = { 0x28e6ff, 0x28e6ff, 0xff2e94, 0xffce40 };
const struct arc_game arc_blocks = {
    .id = "blocks", .name = "BLOCKRR", .how = "Fill rows before the meter clips. It sinks on the beat.", .state_bytes = sizeof(struct blocks), .full = 1,
    .start = start, .step = step, .draw = blocks_draw, .result = result,
    .says = { "One row a beat, with time to think", "Quicker than the beat", "Two rows a beat from the start" },
    .keys = "JOG move   CUE turn   PLAY drop: on the beat counts double", .level2 = 1, .song = ARC_SONG_ANY, .summary = blocks_summary, .cover = blocks_cover, .pad_light = PADS, .tint = 0x6ee65a,
};
