/* host_moving_test.c -- ExtendRR: host test of the three looks at a deck in src/platform/decks.c while the player writes the record.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * test16 on the player: one look in about 600 found the time changed between its two reads, said "moving", and the caller took that for a deck that does
 * not play. Four savings were thrown away for it. Here the values move under the read, as often as a check wants, and all the time.
 */
#include "host.h"
#undef uint32_t
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
#include "../src/platform/decks.c"

#define MANAGER 0x200000u
#define WATCHER 0x300000u
#define RECORD  0x400000u
#define RECORD2 0x500000u
static uint8_t t_rec[2][4096];
static int t_reads, t_moves, t_swaps, t_what, t_peeks;           /* t_moves: after so many reads of the record it still changes; t_what: which value */
static void put(int k, unsigned at, uint32_t v) { memcpy(t_rec[k] + at, &v, 4); }
static void moves(void)
{
    static uint32_t n; uint32_t v; n += 33;
    if (t_moves <= 0) return;
    t_moves--;
    for (int k = 0; k < 2; k++) {
        if (t_what == 0) put(k, PS_MODE + 8, 60000 + n);                    /* the time */
        else if (t_what == 1) { if (t_reads % 2) t_rec[k][PS_END_BYTE] ^= PS_END_BIT; }
        else if (t_what == 2) { memcpy(&v, t_rec[k] + PS_BPM, 4); put(k, PS_BPM, v + 1); int16_t r = (int16_t)n; memcpy(t_rec[k] + PS_RATE, &r, 2); }
    }
}
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const uint32_t CODE[][3] = { { A_SW_MASTER, SW_MASTER_W0, SW_MASTER_W1 }, { A_SW_HOTIN, SW_HOTIN_W0, SW_HOTIN_W1 }, { A_SW_RANGE, SW_RANGE_W0, SW_RANGE_W1 }, PS_TEMPO_CODE };
    uint32_t v = 0; t_peeks++;
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) if (a == CODE[i][0]) { memcpy(o, &CODE[i][1], n); return 0; }
    if (a >= RECORD && a + n <= RECORD + sizeof t_rec[0]) { memcpy(o, t_rec[0] + (a - RECORD), n); t_reads++; moves(); return 0; }
    if (a >= RECORD2 && a + n <= RECORD2 + sizeof t_rec[0]) { memcpy(o, t_rec[1] + (a - RECORD2), n); t_reads++; moves(); return 0; }
    if (a == UI_MANAGER_CELL) v = MANAGER; else if (a == MANAGER) v = UI_MANAGER_VT; else if (a == MANAGER + UIM_STAT_WATCHER) v = WATCHER;
    else if (a == WATCHER + SW_STAT_DECK0 || a == WATCHER + SW_STAT_DECK0 + 4) { v = t_swaps > 0 && t_swaps-- % 2 ? RECORD2 : RECORD; }
    else return -1;
    memcpy(o, &v, 4);
    return 0;
}
static void set(uint32_t mode, int32_t total, int32_t at, int end)
{
    memset(t_rec, 0, sizeof t_rec);
    for (int k = 0; k < 2; k++) { put(k, PS_MODE, mode); put(k, PS_MODE + 4, (uint32_t)total); put(k, PS_MODE + 8, (uint32_t)at); t_rec[k][PS_END_BYTE] = end ? PS_END_BIT : 0; put(k, PS_BPM, 12800 + PS_BPM_MORE); put(k, PS_BPM_OWN, 12800 + PS_BPM_MORE); t_rec[k][PS_RANGE] = 10; }
    t_moves = t_swaps = t_what = t_peeks = 0;
}

int main(void)
{
    struct rrp_transport t; struct rrp_status st; struct rrp_tempo te; uint32_t seen; int bad;

    set(2, 300000, 60000, 0);
    CHECK(!rrp_deck_transport(0, &t, &seen) && t.playing && t.elapsed_ms == 60000 && t.total_ms == 300000 && t_peeks <= 10, "MV1 nothing moves: read at once, with as few reads as before");
    bad = 0; for (int n = 1; n <= 8; n++) { set(2, 300000, 60000, 0); t_moves = n; if (rrp_deck_transport(0, &t, &seen) || !t.playing || rrp_deck_plays(1) != 1) bad++; }
    CHECK(!bad, "MV2 the time moves under one read, under two ... under eight: read all the same, and it plays");
    bad = 0; for (int w = 0; w < 2; w++) { set(2, 300000, 60000, 0); t_what = w; t_moves = 1 << 20; if (rrp_deck_transport(0, &t, &seen) != RRP_TR_MOVING) bad++; if (rrp_deck_plays(0) != -1 || !rrp_deck_may_play(0)) bad++; }
    CHECK(!bad, "MV3 it never stands still: MOVING, and that is \"not to be read\", never \"stopped\"");
    set(2, 300000, 60000, 0); t_moves = 1 << 20; rrp_deck_transport(0, &t, &seen);
    CHECK(t_peeks <= 24, "MV4 and it does not look for ever: 24 reads at most");
    set(2, 300000, 60000, 0); t_swaps = 3; CHECK(!rrp_deck_transport(0, &t, &seen) && t.playing, "MV5 the record itself is another one meanwhile: looked at again, not refused");
    set(2, 300000, 60000, 0); t_what = 2; t_moves = 3; CHECK(!rrp_deck_status(0, &st) && st.range == 10, "MV6 the status moves under the read: read all the same");
    set(2, 300000, 60000, 0); t_what = 2; t_moves = 3; CHECK(!rrp_deck_tempo(0, &te) && te.bpm > 12700 && te.range == 10, "MV7 the tempo too");
    set(2, 300000, 60000, 0); t_what = 2; t_moves = 1 << 20; CHECK(rrp_deck_status(0, &st) == RRP_TR_MOVING && rrp_deck_tempo(0, &te) == RRP_TR_MOVING, "MV8 and both say so when they never stand still");

    static const struct { uint32_t mode; int32_t total, at; int end, is; } W[] = { { 2, 300000, 1, 0, 1 }, { 5, 300000, 1, 0, 1 }, { 6, 300000, 1, 0, 1 }, { 3, 300000, 1, 0, 0 }, { 4, 300000, 1, 0, 0 }, { 2, 300000, 299000, 1, 0 }, { 0, 0, 0, 0, 0 }, { 1, 0, 0, 0, 0 },
        { 2, 300000, 300100, 0, -1 }, { 2, 0, 0, 0, -1 }, { 3, 0, 0, 0, 0 } };
    bad = 0; for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { set(W[i].mode, W[i].total, W[i].at, W[i].end); if (rrp_deck_plays(0) != W[i].is) { bad++; printf("     mode %d, %d of %d, end %d: %d\n", (int)W[i].mode, (int)W[i].at, (int)W[i].total, W[i].end, rrp_deck_plays(0)); } }
    CHECK(!bad, "MV9 what the modes mean: it plays, it is stopped, no song; a mode that plays with times that cannot be is not \"stopped\"");
    CHECK(rrp_deck_plays(2) == -2 && !rrp_deck_may_play(2), "MV10 a deck that this player does not know: it does not say, and nothing waits for it");
    RESULT();
}
