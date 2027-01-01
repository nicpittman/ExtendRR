/* arcade_blocks_test.c -- ExtendRR: RR Arcade, BlockRR: its rules, whether it is fair, whether it always ends, and its pictures.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up people look at a new piece for a while, choose a place (bk_think, some of them badly), wind it there and drop it near the beat.
 * Fixed seeds. arcade_blocks_test [games] [folder for pictures, raw RGB565 800 x 480]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_gfx.h"
#include "../src/mods/arcade/blocks.h"

extern const struct arc_game arc_blocks;
static int g_bad; static long g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c) && g_bad++ < 15) { printf("  BAD line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t mem[ARC_STATE_MAX / 8], twin[ARC_STATE_MAX / 8]; static struct blocks *const G = (struct blocks *)(void *)mem;
static struct arc_music M; static double g_at, g_bpm; static uint32_t g_rnd = 1;
static int r(int n) { return fk_below(&g_rnd, n); }

static void clock_to(void) { double b = g_at * g_bpm / 60000; M.beat = (uint32_t)b; M.beat_q8 = (uint16_t)((b - (double)M.beat) * 256); M.beat_in_bar = (uint8_t)(M.beat % 4 + 1); M.bpm_x100 = (uint32_t)(g_bpm * 100); M.real = 1; }
static void open_(int players, int level, uint32_t seed, double bpm) { memset(mem, 0, sizeof mem); memset(&M, 0, sizeof M); g_at = 0; g_bpm = bpm; clock_to(); arc_blocks.start(G, players, level, seed); }
static int go(const struct arc_input in[2]) { g_at += ARC_STEP_MS; clock_to(); return arc_blocks.step(G, in, &M); }
static void rest(int n) { struct arc_input in[2]; memset(in, 0, sizeof in); while (n-- > 0) go(in); }
static void press(int p, int bits) { struct arc_input in[2]; memset(in, 0, sizeof in); in[p].down = (uint8_t)bits; go(in); }
static void wind(int p, int jog) { struct arc_input in[2]; memset(in, 0, sizeof in); in[p].jog = jog; go(in); }
static void put(int p, int kind, int turn, int x, int y) { struct bk_side *s = &G->side[p]; s->now = (struct bk_piece){ (int8_t)kind, (int8_t)turn, (int8_t)x, (int8_t)y }; s->falls = 1; s->land_ms = s->land_all = 0; s->pushed = 0; }
static void until_beat(int ms) { while (1) { double b = (g_at + ARC_STEP_MS) * g_bpm / 60000, off = (b - (double)(long)b) * 60000 / g_bpm; if (off >= ms && off < ms + ARC_STEP_MS) return; rest(1); } }
static int filled(const struct bk_side *s) { int n = 0; for (int y = 0; y < BK_H; y++) for (int x = 0; x < BK_W; x++) n += s->cell[y][x] != 0; return n; }

static void pieces(void)
{
    int same = 0;
    for (int k = 0; k < BK_KINDS; k++) for (int t = 0; t < 4; t++) {
        struct bk_piece q = { (int8_t)k, (int8_t)t, 5, 5 }; int n = bk_cells(k), at[4][2], joined = 1;
        for (int i = 0; i < n; i++) { bk_at(&q, i, &at[i][0], &at[i][1]); for (int j = 0; j < i; j++) CHECK(at[i][0] != at[j][0] || at[i][1] != at[j][1], "kind %d turn %d: two cells in one place", k, t); }
        for (int again = 0, in = 1; again < 4; again++) for (int i = 0; i < n; i++) if (!(in >> i & 1)) for (int j = 0; j < n; j++) if (in >> j & 1 && abs(at[i][0] - at[j][0]) + abs(at[i][1] - at[j][1]) == 1) { in |= 1 << i; joined++; break; }
        CHECK(joined == n, "kind %d turn %d: %d of %d cells hang together", k, t, joined, n);
    }
    for (int a = 0; a < BK_KINDS; a++) for (int b = 0; b < a; b++) if (bk_cells(a) == bk_cells(b)) for (int t = 0; t < 4; t++) {      /* the same shape twice? */
        struct bk_piece p = { (int8_t)a, (int8_t)t, 0, 0 }, q = { (int8_t)b, 0, 0, 0 }; int n = bk_cells(a), lo[2][2] = { { 9, 9 }, { 9, 9 } }, hit = 0, x, y;
        for (int i = 0; i < n; i++) { bk_at(&p, i, &x, &y); if (x < lo[0][0]) lo[0][0] = x; if (y < lo[0][1]) lo[0][1] = y; bk_at(&q, i, &x, &y); if (x < lo[1][0]) lo[1][0] = x; if (y < lo[1][1]) lo[1][1] = y; }
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { int u, v; bk_at(&p, i, &x, &y); bk_at(&q, j, &u, &v); hit += x - lo[0][0] == u - lo[1][0] && y - lo[0][1] == v - lo[1][1]; }
        same += hit == n;
    }
    CHECK(!same, "%d pieces are another one turned", same);
    int seen[BK_KINDS] = { 0 }; open_(2, 1, 77, 120);
    for (int i = 0; i < 900; i++) {                                       /* both decks get the same ones, and each kind equally often */
        CHECK(G->side[0].now.kind == G->side[1].now.kind && G->side[0].next == G->side[1].next, "piece %d: %d and %d", i, G->side[0].now.kind, G->side[1].now.kind); seen[G->side[0].now.kind]++;
        memset(G->side[0].cell, 0, sizeof G->side[0].cell); memset(G->side[1].cell, 0, sizeof G->side[1].cell); struct arc_input in[2]; memset(in, 0, sizeof in); in[0].down = in[1].down = ARC_PLAY; go(in); G->side[0].owed = G->side[1].owed = 0; rest(1);
    }
    for (int k = 0; k < BK_KINDS; k++) CHECK(seen[k] == 100, "kind %d came %d times in 900", k, seen[k]);
    printf("%s B1 nine pieces, no two alike, both decks get the same ones, each equally often\n", g_bad ? "FAIL" : "PASS");
}

static void moves(void)
{
    int bad = g_bad;
    for (int k = 0; k < BK_KINDS; k++) for (int t = 0; t < 4; t++) for (int side = 0; side < 2; side++) {
        open_(1, 0, 5, 120); put(0, k, t, 4, 8); struct bk_side *s = &G->side[0]; int y = s->now.y;
        for (int i = 0; i < 12; i++) press(0, side ? ARC_PAD2 : ARC_PAD1);
        int edge = 0, cx, cy; for (int i = 0; i < bk_cells(k); i++) { bk_at(&s->now, i, &cx, &cy); edge |= cx == (side ? BK_W - 1 : 0); }
        CHECK(edge && bk_fits(s, &s->now), "kind %d turn %d does not get to the wall", k, t); (void)y;
        for (int n = 1; n < 9; n++) { int was = s->now.turn; press(0, n & 1 ? ARC_CUE : ARC_PAD3); CHECK(s->now.turn == ((was + 1) & 3) && bk_fits(s, &s->now), "kind %d at the %s wall: turn %d stays %d", k, side ? "right" : "left", was, s->now.turn); }
    }
    /* the wheel: a third of a turn is the whole board, whatever the speed; the first column comes sooner; a touch is nothing */
    for (int speed = 1; speed < 80; speed += 7) for (int way = -1; way < 2; way += 2) {
        open_(1, 0, 5, 120); put(0, 1, 0, 5, 3); rest(20); put(0, 1, 0, 5, 3); int x0 = G->side[0].now.x, sum = 0; while (sum < 76) { int j = 76 - sum < speed ? 76 - sum : speed; wind(0, way * j); sum += j; }
        CHECK(G->side[0].now.x == x0 + 3 * way, "76 steps at %d a time: %d columns", speed, G->side[0].now.x - x0);
        rest(30); wind(0, way * 15); rest(30); wind(0, way * 15); CHECK(G->side[0].now.x == x0 + 3 * way, "two small touches moved it");
    }
    { open_(1, 0, 5, 120); put(0, 1, 0, 1, 3); struct arc_input in[2]; memset(in, 0, sizeof in); in[0].down = in[0].held = ARC_PAD2; go(in); in[0].down = 0; CHECK(G->side[0].now.x == 2, "one press: %d", G->side[0].now.x); for (int i = 0; i < 80; i++) go(in); CHECK(G->side[0].now.x == 8, "held: %d", G->side[0].now.x); }
    /* a wall of cells: a turn never lands in one */
    for (int c = 0; c < 20000; c++) {
        if (c % 50 == 0) { open_(1, 0, (uint32_t)c, 120); for (int y = 4; y < BK_H; y++) for (int x = 0; x < BK_W; x++) G->side[0].cell[y][x] = r(3) == 0; }
        struct bk_piece q = { (int8_t)r(BK_KINDS), (int8_t)r(4), (int8_t)r(BK_W), (int8_t)r(BK_H) }; if (!bk_fits(&G->side[0], &q)) continue;
        put(0, q.kind, q.turn, q.x, q.y); int was = filled(&G->side[0]); G->ear.slot = 0; press(0, ARC_CUE | (r(2) ? ARC_PAD1 : ARC_PAD2)); if (G->side[0].falls && filled(&G->side[0]) == was) CHECK(bk_fits(&G->side[0], &G->side[0].now), "turned into a cell");
    }
    printf("%s B2 moves and turns: to both walls, every piece turns there, never into a cell; the wheel counts the same at any speed\n", g_bad > bad ? "FAIL" : "PASS");
}

static void rows(void)
{
    int bad = g_bad; static const int WORTH[5] = { 0, 100, 250, 450, 700 };
    for (int c = 0; c < 4000; c++) {                                      /* any board, any place: what stays is what was, without the full rows */
        open_(1, r(3), (uint32_t)c, 120); struct bk_side *s = &G->side[0]; uint8_t want[BK_H][BK_W]; int n = 0, on = r(2);
        for (int y = 8; y < BK_H; y++) { int gap = r(BK_W); for (int x = 0; x < BK_W; x++) s->cell[y][x] = r(5) ? x == gap ? 0 : 1 : r(2); }
        for (int y = 0; y < BK_H; y++) { int all = 1; for (int x = 0; x < BK_W; x++) all &= s->cell[y][x] != 0; if (all) s->cell[y][0] = 0; }
        struct bk_piece q; put(0, r(BK_KINDS), 0, 4, 3); if (r(2)) CHECK(bk_think(s, &q), "no place"); else { q = s->now; q.turn = (int8_t)r(4); q.x = (int8_t)(1 + r(7)); if (!bk_fits(s, &q)) continue; q.y = (int8_t)bk_low(s, &q); }
        put(0, q.kind, q.turn, q.x, 3); if (!bk_fits(s, &s->now)) continue;
        memcpy(want, s->cell, sizeof want); q.y = (int8_t)bk_low(s, &s->now); for (int i = 0; i < bk_cells(q.kind); i++) { int x, y; bk_at(&q, i, &x, &y); want[y][x] = 1; }
        for (int y = 0; y < BK_H; y++) { int all = 1; for (int x = 0; x < BK_W; x++) all &= want[y][x]; if (all) { n++; for (int k = y; k > 0; k--) memcpy(want[k], want[k - 1], BK_W); memset(want[0], 0, BK_W); } }
        until_beat(on ? 10 : 250); put(0, q.kind, q.turn, q.x, 3); int was = s->score, fell = q.y - 3, st = G->stage; press(0, ARC_PLAY);
        CHECK(s->rows == n && s->score == was + fell + (on ? 10 : 0) + WORTH[n] * (st + 1) * (on ? 2 : 1), "%d rows, on the beat %d: %d rows, %d points", n, on, s->rows, s->score - was);
        for (int i = 0; i < BK_CLEAR_MS / ARC_STEP_MS + 1 && s->full; i++) rest(1);
        CHECK(!s->full && !memcmp(want, s->cell, sizeof want), "board %d is not what it should be after %d rows", c, n);
    }
    printf("%s B3 full rows: every board is the old one without them, points as written, twice as many on the beat\n", g_bad > bad ? "FAIL" : "PASS");
}

/* n rows with one gap at x, for an upright bar */
static void nearly(struct bk_side *s, int n, int gap) { memset(s->cell, 0, sizeof s->cell); for (int y = BK_H - n; y < BK_H; y++) for (int x = 0; x < BK_W; x++) s->cell[y][x] = x != gap; }
static void noise(void)
{
    int bad = g_bad; static const int SENDS[5] = { 0, 0, 1, 2, 4 };
    for (int on = 0; on < 2; on++) for (int n = 1; n <= 4; n++) for (int owed = 0; owed < 7; owed += 3) for (int p = 0; p < 2; p++) {
        open_(2, 0, 9, 120); rest(30); struct bk_side *a = &G->side[p], *b = &G->side[!p]; int send = SENDS[n] + on;
        nearly(a, n, 4); a->owed = (uint8_t)owed; a->owed_bars = 0; until_beat(on ? 10 : 250); put(p, 0, 1, 5, 4); { int x, y; bk_at(&a->now, 0, &x, &y); a->now.x = (int8_t)(a->now.x + 4 - x); } press(p, ARC_PAD4);
        CHECK(a->rows == n, "%d rows of %d", a->rows, n); CHECK(a->owed == (owed > send ? owed - send : 0) && b->owed == (send > owed ? send - owed : 0), "%d rows, on %d, %d on their way: %d stay, %d go over", n, on, owed, a->owed, b->owed);
        if (!b->owed) continue;
        int had = b->owed, bars = 0; memset(b->cell, 0, sizeof b->cell); put(!p, 1, 0, 4, 2); double from = g_at;
        while (filled(b) < BK_W - 1 && g_at - from < 9000) { rest(1); if (G->ear.new_16 && !G->ear.slot) bars++; memset(a->cell, 0, sizeof a->cell); if (b->now.y > 9) b->now.y = 2; }
        CHECK(bars == 2 && G->ear.slot == 0 && b->owed == (had > 4 ? had - 4 : 0) && filled(b) == (had > 4 ? 4 : had) * (BK_W - 1), "it came after %d bars, at sixteenth %d, %d cells", bars, G->ear.slot, filled(b));
    }
    /* from below: the gap is one column, what lies there goes up, the falling piece is never inside a cell; over the edge is out */
    for (int c = 0; c < 5000; c++) {
        open_(2, 1, (uint32_t)c, 120); struct bk_side *s = &G->side[0]; int high = r(BK_ROWS), n = 1 + r(4), gap = r(BK_W); uint8_t was[BK_H][BK_W];
        for (int y = BK_H - high; y < BK_H; y++) for (int x = 0; x < BK_W; x++) s->cell[y][x] = r(3) != 0;
        memcpy(was, s->cell, sizeof was);
        put(0, r(BK_KINDS), r(4), 4, 1 + r(6)); if (!bk_fits(s, &s->now)) s->falls = 0;
        bk_noise(s, n, gap); if (s->out) { CHECK(high + n > BK_ROWS || !s->falls, "out at %d rows", high + n); continue; }
        CHECK(!memcmp(s->cell[0], was[n], (size_t)(BK_H - n) * BK_W), "what lay there did not go up by %d", n); CHECK(!s->falls || bk_fits(s, &s->now), "the piece is inside a cell");
        for (int y = BK_H - n; y < BK_H; y++) for (int x = 0; x < BK_W; x++) CHECK(s->cell[y][x] == (x == gap ? BK_FREE : BK_NOISE), "row of noise");
    }
    printf("%s B4 noise: 0, 1, 2, 4 rows for 1 to 4, one more on the beat; what was coming here goes first; it arrives on a bar's first beat, a bar after it was announced\n", g_bad > bad ? "FAIL" : "PASS");
}

static void beat(void)
{
    int bad = g_bad; static const int EVERY[5] = { 4, 3, 2, 1, 1 };
    for (int bpm = 62; bpm < 200; bpm += 19) for (int l = 0; l < 3; l++) {
        open_(1, l, 3, bpm); put(0, 1, 0, 4, 2); int y = G->side[0].now.y, sank = 0;
        for (int i = 0; i < 2000 && G->side[0].pieces == 0; i++) { rest(1); if (G->side[0].pieces == 0 && G->side[0].now.y != y) { CHECK(G->ear.new_16 && G->ear.slot % EVERY[l] == 0, "sank at sixteenth %d (new %d), level %d", G->ear.slot, G->ear.new_16, l); y = G->side[0].now.y; sank++; } }
        CHECK(sank == 15 || (bpm < 90 && sank > 5), "%d BPM, level %d: %d rows", bpm, l, sank);
        for (int ms = 0; ms < 60000 / bpm - 10; ms += 10) { open_(1, l, 3, bpm); until_beat(ms); put(0, 1, 0, 4, 4); press(0, ARC_PLAY); int off = ms < 30000 / bpm ? ms : 60000 / bpm - ms; if (off < 60 || off > 90) CHECK(G->side[0].on_beat == (off < 75), "%d BPM, %d ms after the beat: %d", bpm, ms, G->side[0].on_beat); }
    }
    open_(1, 0, 3, 120); { struct arc_input in[2]; memset(in, 0, sizeof in); int n = 0; for (; n < 60000 && !arc_blocks.step(G, in, &M); n++) {} CHECK(n < 60000 && n > 2000, "the song stands still: over after %d s", n / 100); }
    printf("%s B5 sinks on the song's sixteenths only, 62 to 195 BPM; a drop counts as on the beat within 75 ms; a song that stands still does not stop the game\n", g_bad > bad ? "FAIL" : "PASS");
}

/* people */
struct person { const char *who; int look, each, wrong, beats; };      /* ms before it moves, wheel steps a step, chooses badly (percent), hits the beat (percent) */
static const struct person WHO[] = { { "beginner", 900, 2, 26, 30 }, { "average", 520, 4, 10, 50 }, { "good", 300, 7, 2, 80 } };
struct mind { int piece, wait, beat; struct bk_piece to; uint32_t rnd; };
static void person(const struct person *w, struct mind *h, int p, struct arc_input *in)
{
    const struct bk_side *s = &G->side[p]; if (!s->falls || G->over_ms) { h->piece = -1; return; }
    if (h->piece != s->pieces) { h->piece = s->pieces; h->wait = w->look; h->to = s->now; if (fk_below(&h->rnd, 100) < w->wrong) { h->to.x = (int8_t)fk_below(&h->rnd, BK_W); h->to.turn = (int8_t)fk_below(&h->rnd, 4); } else bk_think(s, &h->to); h->beat = fk_below(&h->rnd, 100) < w->beats; }
    if ((h->wait -= 10) > 0) return;
    if (s->now.turn != h->to.turn) { in->down = ARC_CUE; h->wait = 160; return; }
    if (s->now.x < h->to.x && h->to.x - s->now.x < 9) { in->jog = w->each; if (h->wait < -1500) in->down = ARC_PLAY; return; }
    if (s->now.x > h->to.x) { in->jog = -w->each; if (h->wait < -1500) in->down = ARC_PLAY; return; }
    int off = fk_off_beat(&G->ear, &M); if (h->beat ? off < 40 : off > 110) in->down = ARC_PLAY;
}
static int play(int a, int b, int level, uint32_t seed, int *ms)
{
    struct mind h[2] = { { .piece = -1, .rnd = seed * 7 + 1 }, { .piece = -1, .rnd = seed * 13 + 5 } }; open_(b < 0 ? 1 : 2, level, seed, 100 + seed % 60); int n = 0, over = 0;
    for (; n < 360000 && !over; n++) { struct arc_input in[2]; memset(in, 0, sizeof in); if (a >= 0) person(&WHO[a], &h[0], 0, &in[0]); if (b >= 0) person(&WHO[b], &h[1], 1, &in[1]); over = go(in); }
    CHECK(over, "no end after an hour"); *ms = n * 10; struct arc_result res; memset(&res, 0, sizeof res); arc_blocks.result(G, &res); CHECK(res.line && strlen(res.line) < 44, "no line, or a long one"); return res.winner;
}
static void people(int n)
{
    int bad = g_bad; long rows[3][3] = { { 0 } }; static const char *const L[] = { "easy", "normal", "hard" };
    for (int l = 0; l < 3; l++) {
        printf("     %-6s", L[l]);
        for (int w = 0; w < 3; w++) { long t = 0, pts = 0; for (int i = 0; i < n; i++) { int ms; play(w, -1, l, 100u + (uint32_t)i, &ms); t += ms; rows[l][w] += G->side[0].rows; pts += G->side[0].score; } printf("  %s: %ld rows, %ld points, %ld s", WHO[w].who, rows[l][w] / n, pts / n, t / n / 1000); }
        puts("");
        CHECK(rows[l][0] < rows[l][1] && rows[l][1] < rows[l][2], "%s: the better one does not last longer", L[l]);
    }
    for (int w = 0; w < 3; w++) CHECK(rows[0][w] >= rows[2][w], "%s gets further on hard", WHO[w].who);
    int win[3] = { 0 }, better = 0; long t = 0; for (int i = 0; i < 6 * n; i++) { int ms, w = play(1, 1, i % 3, 900u + (uint32_t)i, &ms); win[w < 0 ? 2 : w]++; t += ms; }
    CHECK(abs(win[0] - win[1]) < 2 + 6 * n / 3, "two equal players: %d to %d", win[0], win[1]);
    for (int i = 0; i < 4 * n; i++) { int ms; better += play(i & 1 ? 2 : 1, i & 1 ? 1 : 2, i % 3, 4000u + (uint32_t)i, &ms) == !(i & 1); }
    printf("     two equal players: deck 1 %d, deck 2 %d, both out %d, %ld s; good against average: %d of %d\n", win[0], win[1], win[2], t / (6 * n) / 1000, better, 4 * n); CHECK(better > 4 * n * 6 / 10, "the better one wins %d of %d", better, 4 * n);
    int ms; for (int l = 0; l < 3; l++) { play(-1, -1, l, 5, &ms); CHECK(ms > 10000 && ms < 300000, "nobody there: %d s", ms / 1000); }
    printf("%s B6 people: the better one gets further on every level and wins; two equal ones share; alone it ends too\n", g_bad > bad ? "FAIL" : "PASS");
}

static struct arc_canvas *C;
static void wild(int n)
{
    int bad = g_bad; long steps = 0, pics = 0;
    for (int i = 0; i < n; i++) for (int again = 0; again < 2; again++) {
        g_rnd = 4000u + (uint32_t)i; int players = 1 + r(2), over = 0, most[2] = { 0 }; open_(players, r(3), (uint32_t)r(1 << 20), 60 + r(140)); struct arc_input in[2]; memset(in, 0, sizeof in);
        for (int k = 0; k < 60000 && !over; k++, steps++) {
            for (int p = 0; p < 2; p++) { in[p].down = (uint8_t)(r(9) ? 0 : r(128)); in[p].held = (uint8_t)(r(40) ? in[p].held : r(128)); in[p].up = (uint8_t)r(128); in[p].jog = r(30) ? r(9) - 4 : r(1441) - 720; in[p].tempo = (int16_t)(r(2001) - 1000); }
            if (r(700) == 0) g_at = r(400000);                            /* the song jumps */
            if (r(3000) == 0) g_bpm = 40 + r(300);
            over = go(in);
            for (int p = 0; p < players; p++) { const struct bk_side *s = &G->side[p]; CHECK(!s->falls || bk_fits(s, &s->now), "game %d: a piece inside a cell", i); CHECK(s->score >= most[p] && s->owed <= 12, "game %d: score %d after %d, %d owed", i, s->score, most[p], s->owed); most[p] = s->score; for (int y = 0; y < BK_H; y++) for (int x = 0; x < BK_W; x++) CHECK(s->cell[y][x] <= BK_NOISE, "cell"); }
            if (C && !again && k % 211 == 0) { static uint64_t was[ARC_STATE_MAX / 8]; memcpy(was, mem, sizeof was); arc_canvas_begin(C, 1); arc_blocks.draw(G, C, &M); arc_canvas_end(C); pics++; CHECK(!memcmp(was, mem, sizeof was), "drawing changed the game"); }
        }
        CHECK(over, "game %d has no end", i); if (!again) memcpy(twin, mem, sizeof mem); else CHECK(!memcmp(twin, mem, sizeof mem), "game %d: the same hands gave another game", i);
    }
    printf("%s B7 %d games by random keys, jumping songs: %ld steps, %ld pictures, never a piece in a cell, always an end, the same game twice\n", g_bad > bad ? "FAIL" : "PASS", n, steps, pics);
}

static void shot(const char *dir, const char *name)
{
    char path[600]; if (!dir) return; snprintf(path, sizeof path, "%s/%s.565", dir, name); FILE *f = fopen(path, "wb"); if (!f) { CHECK(0, "cannot write %s", path); return; } fwrite(arc_canvas_px(C), 2, ARC_PX_W * ARC_PX_H, f); fclose(f);
}
static void draw_(void) { arc_canvas_begin(C, 1); arc_blocks.draw(G, C, &M); arc_canvas_end(C); }
static void pictures(const char *dir)
{
    int bad = g_bad, ms; struct mind h[2] = { { .piece = -1, .rnd = 3 }, { .piece = -1, .rnd = 8 } };
    for (int players = 1; players < 3; players++) {
        open_(players, players - 1, 21, 124); char name[40];
        for (int k = 0, n = 0; k < 9000 && !G->over_ms; k++) {
            struct arc_input in[2]; memset(in, 0, sizeof in); for (int p = 0; p < players; p++) person(&WHO[p ? 1 : 2], &h[p], p, &in[p]); go(in);
            if (k == 60 || k == 2500 || (n < 6 && k > 2500 && (G->side[0].full || (players == 2 && G->side[1].owed && !(k % 30))))) { draw_(); snprintf(name, sizeof name, "b%d-%d", players, n++); shot(dir, name); }
        }
    }
    for (int players = 1; players < 3; players++) {
        play(players == 1 ? 1 : 2, players == 1 ? -1 : 1, 0, 33, &ms); draw_(); shot(dir, players == 1 ? "b1-end" : "b2-end");
        struct arc_final f; memset(&f, 0, sizeof f); arc_blocks.result(G, &f.r); f.players = players; f.ms = 3000; f.known[0] = 1; f.best[0] = players == 1 ? 900 : 100; arc_canvas_begin(C, 1); arc_blocks.summary(G, C, &f); arc_canvas_end(C); shot(dir, players == 1 ? "b1-result" : "b2-result");
    }
    arc_canvas_begin(C, 1); arc_ground(C, 0, 0); arc_blocks.cover(C, 200, 120, 2, 3.2f); arc_canvas_end(C); shot(dir, "b-cover");
    printf("%s B8 pictures of the game, its end and its results\n", g_bad > bad ? "FAIL" : "PASS");
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 12;
    CHECK(sizeof(struct blocks) < 2048 && arc_blocks.state_bytes == sizeof(struct blocks), "%u bytes", (unsigned)sizeof(struct blocks));
    C = calloc(1, arc_canvas_bytes()); if (!C) return 1; arc_canvas_clear(C);
    pieces(); moves(); rows(); noise(); beat(); people(n); wild(n * 3); pictures(argc > 2 ? argv[2] : NULL); free(C);
    printf("%s BlockRR: %ld checks, %u bytes of memory\n", g_bad ? "FAIL" : "ALL_PASS", g_checks, (unsigned)sizeof(struct blocks));
    return g_bad != 0;
}
