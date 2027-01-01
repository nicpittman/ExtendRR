/* host_deck3_signs.h -- ExtendRR, part of host_deck3_test.c: with three decks CDJ View says of each what it says with two (dc_three.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <unistd.h>
enum { SG_LOOP, SG_SLIP, SG_SLIPS, SG_REV, SG_SYNC, SG_RANGE, SG_Q, SG_MT, SG_ALL };
static const char *const SG_NAME[] = { "LOOP", "SLIP", "it slips", "REV", "SYNC", "the slider's range", "Q", "MT" };
static void sg_set(struct cdjv_deck *d, int what)
{
    d->have |= CDJV_LOOP | CDJV_LOOP_BEATS | CDJV_SLIP | CDJV_SYNC | CDJV_RANGE | CDJV_QUANTIZE | CDJV_MTEMPO | CDJV_MASTER;
    if (what == SG_LOOP) { d->loop_active = 1; d->loop_beats_x32 = 128; } if (what == SG_SLIP) d->slip_armed = 1; if (what == SG_SLIPS) d->slip_armed = d->slipping = 1;
    if (what == SG_REV) d->reverse = 1; if (what == SG_SYNC) d->sync = 1; if (what == SG_RANGE) d->range = 10; if (what == SG_Q) d->quantize = 1; if (what == SG_MT) d->master_tempo = 1;
}
static int sg_in(int lay, int x, int y)          /* a pixel of deck 2's, in the two layouts with panels side by side */
{
    if (lay == CDJV_DOUBLE && y < 227) return y >= 76 && y < 152;
    return y < 434 && x >= 269 && x < 531;
}
static int sg_meter(int lay, int x, int y) { return lay == CDJV_DOUBLE ? y >= 348 && y < 359 : y >= 332 && y < 348; }          /* every deck has a row for deck 2 */
static int sg_ink(int x, int y, int w, int h, uint16_t c) { int n = 0; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) n += a.px[j * CDJV_W + i] == c; return n; }
static void signs(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL }; static uint16_t was[PX];
    for (int l = 0; l < 4; l++) {
        int ok = 1, seen = 0, beside = 0, big = 1, side = LAY[l] == CDJV_DOUBLE || LAY[l] == CDJV_VERTICAL;
        for (int w = 0; w < SG_ALL; w++) {
            stage(); s.layout = LAY[l]; s.extra |= CDJV_X_METER; sg_set(&s.deck[1], SG_ALL); memset(a.priv, 0, sizeof a.priv); for (int i = 0; i < 4; i++) three_draw(&s, &three, &desk, big, &a);
            memcpy(was, a.px, sizeof was);
            sg_set(&s.deck[1], w); ok &= same(big, SG_NAME[w], NAME[l]); int n = differ(a.px, was); seen += n > 60; if (n <= 60) printf("    %s: %s is not to be seen\n", NAME[l], SG_NAME[w]);
            for (int i = 0; i < PX && side; i++) beside += a.px[i] != was[i] && !sg_in(LAY[l], i % CDJV_W, i / CDJV_W);
        }
        CHECK(ok && seen == SG_ALL && !beside, "S1 %s: deck 2's LOOP, SLIP, REV, SYNC, range, Q and MT each show, on its own part of the screen", NAME[l]);
        /* the master says MASTER in its colour, where SYNC stands on another deck, and never both (Nic, 18i) */
        stage(); s.layout = LAY[l]; sg_set(&s.deck[1], SG_ALL); s.deck[1].master = 1; board_real(&desk.d[1], 1, &s.deck[1], 256, 1); memset(a.priv, 0, sizeof a.priv); ok = same(big, "it is the master", NAME[l]); const int gold = sg_ink(0, 0, CDJV_W, 432, T_MASTER);
        memcpy(was, a.px, sizeof was); s.deck[1].sync = 1; ok &= same(big, "the master with SYNC on", NAME[l]); CHECK(ok && gold > 500 && !differ(a.px, was), "S5 %s: MASTER in orange (%d px), and with its SYNC on the same one word", NAME[l], gold);
        /* a song without a real length, as a player on its way to one may say it: the picture is done all the same */
        stage(); s.layout = LAY[l]; s.deck[1].total_ms = 0xffffffffu; alarm(60); memset(a.priv, 0, sizeof a.priv); ok = same(big, "no real length", NAME[l]); alarm(0); CHECK(ok, "S4 %s: a length that is none does not keep it", NAME[l]);
        /* the phase meter: deck 2 moves against the master, and nothing of it is seen beside its place */
        stage(); s.layout = LAY[l]; s.deck[0].have |= CDJV_MASTER; s.deck[0].master = 1; memset(a.priv, 0, sizeof a.priv); three_draw(&s, &three, &desk, big, &a); memcpy(was, a.px, sizeof was); s.extra |= CDJV_X_METER; ok = same(big, "the meter comes", NAME[l]);
        int there = differ(a.px, was) > 200; beside = 0; int moves = 0;
        for (int i = 0; i < 12; i++) {
            memcpy(was, a.px, sizeof was); s.deck[1].pos_smp += 44100 / 25; ok &= same(big, "the meter moves", NAME[l]); moves += differ(a.px, was) > 0;
            for (int j = 0; j < PX && side; j++) beside += a.px[j] != was[j] && !sg_in(LAY[l], j % CDJV_W, j / CDJV_W) && !sg_meter(LAY[l], j % CDJV_W, j / CDJV_W);
        }
        CHECK(ok && there && moves == 12 && !beside, "S2 %s: the phase meter, in its own place (%d px beside it)", NAME[l], beside);
        /* the last 30 s: the time flashes with the title, by the same rule as with two decks; amber where the deck stands */
        static const struct { int left, plays; uint16_t c; } E[] = { { 31000, 1, T_TEXT }, { 28100, 1, T_MEM }, { 28700, 1, T_END }, { 12300, 1, T_END }, { 12100, 1, T_MEM }, { 22000, 0, T_WARN } }; static const struct cdjv_rect AT[] = { { 474, 146, 86, 24 }, { 269, 281, 150, 36 }, { 22, 222, 150, 36 }, { 268, 349, 116, 28 } };
        int right = 0; stage(); s.layout = LAY[l]; memset(a.priv, 0, sizeof a.priv); ok = 1;
        for (int i = 0; i < 6; i++) {
            const struct cdjv_rect *r = &AT[l]; s.deck[1].elapsed_ms = s.deck[1].total_ms - (uint32_t)E[i].left; s.deck[1].playing = (uint8_t)E[i].plays; board_real(&desk.d[1], 1, &s.deck[1], 256, 1); ok &= same(big, "near its end", NAME[l]);
            int n = sg_ink(r->x, r->y, r->w, r->h, E[i].c); right += n > 60 && (E[i].c == T_END) == (sg_ink(r->x, r->y, r->w, r->h, T_END) > 0); if (n <= 60) printf("    %s, %d ms left: %d px of its colour\n", NAME[l], E[i].left, n);
        }
        CHECK(ok && right == 6, "S3 %s: the last 30 s: the time is red and flashes with the title, faster from 15 s on, and is amber where the deck stands", NAME[l]);
    }
}
