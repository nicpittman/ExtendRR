/* host_loadhand_test.c -- ExtendRR: host test of src/platform/load_hand.h: a LOAD by hand always wins, also over a song that is loading.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player here does what the logs show: it says yes to every load, shows it in the deck's record 54 to 310 ms later (state 7), takes no
 * other one until it has finished (18, or 19 without the file), and with LOAD LOCK none on a deck that plays: then the record never changes.
 */
#include "host.h"
#undef uint32_t
static int player_load(int deck, const uint8_t *mid, int mode);
#define RRP_LOAD_CALL player_load
#define RRP_BYTE_AND(a, m) ((void)(a), (void)(m))
#include "../src/platform/media.h"
#include "../src/platform/decks.c"
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }

/* ---- the player ---- */
#define SW 0x5000u
#define ST(d) (0x6000u + 0x1000u * (unsigned)(d))
static struct { uint32_t state, id; int kind, plays, next_kind, refuse; uint32_t next; long shows, ready; int takes; } P[2];         /* takes: how long a song loads; refuse: so many loads are not taken */
static int p_lock, p_auto, p_asked[2], p_calls, p_stock = 1, p_in = 3, p_wrong; static uint32_t p_last[2];
static int p_cues[2], p_hotload[2] = { 1, 1 }, p_known = 1;             /* saved hot cues; HOT CUE AUTO LOAD; the player is the known one */
int xrr_load_locked(void) { return p_lock; }
int rrp_media_state(int kind) { return p_in >> (kind - 2) & 1 ? RRP_STICK_LIBRARY : RRP_STICK_NONE; }
static int player_load(int d, const uint8_t *mid, int mode)
{
    uint32_t id; memcpy(&id, mid + 4, 4); p_calls++; p_asked[d]++; p_last[d] = id;
    if (mode != 3 || P[d].state == 7) p_wrong++;                     /* never while it loads */
    if (pthread_mutex_trylock(&g_hand_mx)) p_wrong += 100; else pthread_mutex_unlock(&g_hand_mx);          /* never with the lock held */
    if (P[d].refuse) { P[d].refuse--; return 1; }
    if (p_lock == 1 && P[d].plays) return 1;
    P[d].next = id; P[d].next_kind = mid[1]; P[d].shows = xrr_now_ms() + 54 + (long)(id * 37 % 256);
    return 1;
}
static void player(void)
{
    long now = xrr_now_ms();
    for (int d = 0; d < 2; d++) {
        if (P[d].shows && now >= P[d].shows) { P[d].shows = 0; P[d].state = 7; P[d].plays = 0; P[d].id = P[d].next; P[d].kind = P[d].next_kind; P[d].ready = now + P[d].takes; }
        if (P[d].state == 7 && P[d].ready && now >= P[d].ready) { P[d].ready = 0; P[d].state = P[d].id == 404 ? 19 : 18; P[d].plays = P[d].state == 18 && p_auto; }
    }
}
int rrp_peek(uint32_t a, void *o, size_t n)
{
    uint32_t w = 0;
    if (a == A_LOAD_BY_ID) { uint32_t c[4] = { LOAD_FN_W0, LOAD_FN_W1, LOAD_FN_W2, LOAD_FN_W3 + !p_stock }; memcpy(o, c, n); return 0; }
    for (int d = 0; d < 2; d++) {
        uint32_t r = TOTAL_WK + LOAD_REC + (unsigned)d * LOAD_STRIDE;
        if (a >= r && a + n <= r + 16) { uint32_t v[4] = { P[d].state, 0, (uint32_t)P[d].kind << 8 | 1u << 16, P[d].id }; memcpy(o, (uint8_t *)v + (a - r), n); return 0; }
        if (a >= ST(d) && a + n <= ST(d) + 0x400) { uint8_t s[0x400] = { 0 }; int32_t t[3] = { P[d].plays ? 2 : 3, 300000, 1000 }; memcpy(s + PS_MODE, t, sizeof t); for (int i = 0; i < 8; i++) { uint32_t at = i < p_cues[d] ? 1000u * (unsigned)i : RRP_NO_MS; memcpy(s + PS_HOT + i * PS_HOT_N + 4, &at, 4); } memcpy(o, s + (a - ST(d)), n); return 0; }
        if (a == SW + SW_STAT_DECK0 + (unsigned)d * 4) w = ST(d);
    }
    static const uint32_t S[][2] = { { A_SW_MASTER, SW_MASTER_W0 }, { A_SW_MASTER + 4, SW_MASTER_W1 }, { A_SW_HOTIN, SW_HOTIN_W0 }, { A_SW_HOTIN + 4, SW_HOTIN_W1 }, { A_SW_RANGE, SW_RANGE_W0 }, { A_SW_RANGE + 4, SW_RANGE_W1 },
        { PL_HOTLOAD_AT, PL_HOTLOAD_W }, { PE_CELL, 0x9000 }, { 0x9000 + PE_PLAYERS, 0x9100 }, { 0x9100, 0xa000 }, { 0x9104, 0xb000 }, { 0xa000, PLE_VTBL }, { 0xb000, PLE_VTBL } };
    if (n == 1 && (a == 0xa000 + PL_HOTLOAD || a == 0xb000 + PL_HOTLOAD)) { *(uint8_t *)o = (uint8_t)p_hotload[a > 0xb000]; return 0; }
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) if (a == S[i][0]) {
        uint32_t v[2] = { S[i][1] + (a == PL_HOTLOAD_AT && !p_known), i + 1 < sizeof S / sizeof *S ? S[i + 1][1] : 0 };
        if (n > 8) return -1;
        memcpy(o, v, n); return 0;
    }
    if (a == UI_MANAGER_CELL) w = 0x4000; else if (a == 0x4000) w = UI_MANAGER_VT; else if (a == 0x4000 + UIM_STAT_WATCHER) w = SW;
    if (!w || n != 4) return -1;
    memcpy(o, &w, 4);
    return 0;
}

/* ---- time: the menu thread every 15 ms, the worker every 200 ---- */
static int t_got[2][16], t_n[2];
static void run(long ms)
{
    static long worker;
    for (long to = xrr_now_ms() + ms; xrr_now_ms() < to; later(15)) {
        player(); rrp_load_go();
        if (xrr_now_ms() - worker >= 200) { worker = xrr_now_ms(); rrp_load_tick(); }
        for (int d = 0; d < 2; d++) { uint32_t id; int r = rrp_load_result(d, &id); if (r && t_n[d] < 16) t_got[d][t_n[d]++] = r; }
    }
}
static void anew(void)
{
    memset(P, 0, sizeof P); memset((void *)g_watch, 0, sizeof g_watch); memset(g_kept, 0, sizeof g_kept); memset(g_over, 0, sizeof g_over); memset(t_n, 0, sizeof t_n); memset(p_asked, 0, sizeof p_asked);
    p_lock = p_auto = p_calls = 0; p_in = 3; p_stock = 1;
    for (int d = 0; d < 2; d++) { P[d].state = 1; P[d].takes = 1000; }
    later(20000);
}
static int got(int d, int a, int b) { return t_n[d] == !!a + !!b && (!a || t_got[d][0] == a) && (!b || t_got[d][1] == b); }
static int is(int d, uint32_t id) { return P[d].state == 18 && P[d].id == id && !rrp_load_by_hand(d) && !rrp_load_waits(); }
static uint32_t g_r = 7; static int rnd(int n) { g_r = g_r * 1103515245u + 12345; return (int)((g_r >> 16) % (unsigned)n); }

int main(void)
{
    anew();
    CHECK(rrp_load_id(0, 2, 42, "") == 1, "LH0 a load to time");
    run(2000);
    CHECK(log_has("BRW_LOAD_TIME deck=1") == 1 && log_has("record_ms=") && log_has("ready_ms="), "LH0 one timing sample per successful load");
    CHECK(log_has("hot=0 hot_load=1") == 1, "LH0b and what it is measured by: no saved hot cue, HOT CUE AUTO LOAD on");
    anew(); p_cues[1] = 5; p_hotload[1] = 0; rrp_load_id(1, 2, 43, ""); run(2000); CHECK(log_has("hot=5 hot_load=0") == 1, "LH0c deck 2: five hot cues, HOT CUE AUTO LOAD off");
    anew(); p_known = 0; rrp_load_id(1, 2, 44, ""); run(2000); CHECK(log_has("hot=5 hot_load=-1") == 1, "LH0d an unknown player: it says that it does not know"); p_known = 1;
    anew(); CHECK(rrp_load_id(0, 2, 229, "ours") == 1 && rrp_load_by_itself(0, 2, 229) && !rrp_load_by_itself(1, 2, 229) && !rrp_load_by_itself(0, 3, 229) && !rrp_load_by_itself(0, 2, 0), "LH00 a song of Automix's: no hand loaded it"); run(9000);
    CHECK(is(0, 229) && rrp_load_by_itself(0, 2, 229), "LH00 also when it is there"); rrp_load_hand(0, 2, 50, "the DJ's"); run(9000); CHECK(is(0, 50) && !rrp_load_by_itself(0, 2, 50) && !rrp_load_by_itself(0, 2, 229), "LH00 the DJ's is not"); anew();
    anew(); int a = rrp_load_id(0, 2, 229, "ours"); run(400); int st = (int)P[0].state, b = rrp_load_hand(0, 2, 50, "the DJ's");
    CHECK(a == 1 && st == 7 && b == 2 && rrp_load_waits() && rrp_load_by_hand(0) && !rrp_load_by_hand(1), "LH1 Automix loads, LOAD comes 0.4 s later: it is kept (the evening of 26 December)");
    int no = 0, n = 0; for (int i = 0; i < 30; i++) { run(45); if (P[0].id != 50 || P[0].state != 18) { n++; no += rrp_load_id(0, 2, 300 + i, "ours") == -5; } }
    CHECK(n > 10 && no == n, "LH2 nobody else gets that deck meanwhile, before and after it was asked for");
    run(2000); CHECK(is(0, 50) && p_asked[0] == 2 && got(0, RRP_LOAD_ASKED, RRP_LOAD_THERE), "LH3 the deck has finished: the DJ's song is loaded, once, and it is said");
    CHECK(rrp_load_id(0, 2, 301, "ours") == 1, "LH4 and then the deck is anybody's again");

    int bad = 0; for (int ms = 0; ms < 400; ms += 5) { anew(); rrp_load_id(1, 2, 229, ""); run(ms); int r = rrp_load_hand(1, 3, 51, ""); run(4000); bad += r != 2 || !is(1, 51) || P[1].kind != 3 || p_asked[1] != 2; }
    CHECK(!bad, "LH5 at any moment after it was asked for, also before the player shows it: kept, and there in the end");
    anew(); rrp_load_id(0, 2, 229, ""); run(300); rrp_load_hand(0, 2, 60, ""); run(100); rrp_load_hand(0, 2, 61, ""); run(100); rrp_load_hand(0, 2, 62, ""); run(4000);
    CHECK(is(0, 62) && p_asked[0] == 2, "LH6 three presses: the newest one counts, the others are never asked for");
    anew(); rrp_load_hand(0, 2, 60, ""); run(300); b = rrp_load_hand(0, 2, 61, ""); run(4000); CHECK(b == 2 && is(0, 61), "LH7 also after a press of the DJ's own that is loading");
    anew(); rrp_load_hand(0, 2, 60, ""); run(200); b = rrp_load_hand(0, 2, 60, ""); run(4000); CHECK(b == 1 && is(0, 60) && p_asked[0] == 1, "LH8 pressed twice on one song: it loads once");
    anew(); rrp_load_hand(0, 2, 60, ""); run(300); rrp_load_hand(0, 2, 61, ""); run(100); b = rrp_load_hand(0, 2, 60, ""); run(4000); CHECK(b == 1 && is(0, 60) && p_asked[0] == 1, "LH9 and back to the first one: that one stays");
    anew(); rrp_load_id(0, 2, 60, ""); run(200); b = rrp_load_hand(0, 2, 60, ""); CHECK(b == 1 && rrp_load_by_hand(0), "LH10 Automix had the same idea: it is the DJ's now"); run(3000); CHECK(is(0, 60) && p_asked[0] == 1, "LH10b and there");
    anew(); a = rrp_load_hand(1, 2, 60, ""); b = rrp_load_id(1, 2, 229, ""); run(100); int c = rrp_load_id(1, 2, 229, ""); run(4000); CHECK(a == 1 && b == -5 && c == -5 && is(1, 60) && got(1, RRP_LOAD_THERE, 0), "LH11 a deck that is free takes it at once, and Automix right after it gets nothing");

    anew(); rrp_load_id(0, 2, 229, ""); run(300); rrp_load_hand(0, 2, 60, ""); run(100); a = rrp_load_drop(); b = rrp_load_drop(); run(4000);
    CHECK(a == 1 && !b && is(0, 229) && p_asked[0] == 1 && got(0, RRP_LOAD_THERE, 0), "LH12 BACK takes it back: the song that was loading stays");
    anew(); P[1].takes = 20000; rrp_load_id(1, 2, 229, ""); run(300); rrp_load_hand(1, 2, 60, ""); run(7500); a = rrp_load_waits(); run(1000);
    CHECK(a && !rrp_load_waits() && t_n[1] && t_got[1][t_n[1] - 1] == RRP_LOAD_LATE, "LH13 a deck that never finishes: after 8 s it is over, and it is said"); run(14000); CHECK(P[1].id == 229 && p_asked[1] == 1, "LH13b nothing comes later on");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); P[0].id = 88; run(3000); CHECK(is(0, 88) && p_asked[0] == 1 && got(0, RRP_LOAD_OTHER, 0), "LH14 another song came there another way: that is newer, it stays");
    anew(); P[0].state = 18; P[0].id = 12; P[0].kind = 2; P[0].refuse = 1; rrp_load_id(0, 2, 229, ""); run(100); b = rrp_load_hand(0, 2, 60, ""); run(4000); CHECK(b == 2 && is(0, 60), "LH15 the first load was not taken at all: the DJ's comes over the old song");
    anew(); rrp_load_id(0, 2, 404, ""); run(400); rrp_load_hand(0, 2, 60, ""); run(4000); CHECK(is(0, 60), "LH16 the song that was loading has no file: the DJ's comes");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 404, ""); run(4000); CHECK(P[0].state == 19 && got(0, RRP_LOAD_ASKED, RRP_LOAD_NO_FILE) && !rrp_load_by_hand(0), "LH17 the DJ's has none: said, and the deck is free");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 3, 60, ""); p_in = 1; run(4000); CHECK(is(0, 229) && p_asked[0] == 1 && t_n[0] == 2 && (t_got[0][0] == RRP_LOAD_OUT || t_got[0][1] == RRP_LOAD_OUT), "LH18 its stick went out meanwhile: not asked for, and said");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); P[0].refuse = 2; run(6000); CHECK(is(0, 60) && p_asked[0] == 4, "LH19 the deck does not take it at the first moment: asked for once more");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); P[0].refuse = 9; run(9000); CHECK(is(0, 229) && p_asked[0] == 4 && t_got[0][t_n[0] - 1] == RRP_LOAD_NOT, "LH20 nor later: three times, then it is over, and said");

    anew(); p_lock = p_auto = 1; rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); run(1100); a = P[0].plays && p_asked[0] == 1; P[0].plays = 0; run(300); b = P[0].id == 60; p_auto = 0; run(3000);
    CHECK(a && b && is(0, 60), "LH21 LOAD LOCK, and the song starts by itself: not over a deck that plays, but as soon as Automix has stopped it");
    anew(); p_lock = p_auto = 1; rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); run(6000);
    CHECK(P[0].id == 229 && P[0].plays && p_asked[0] == 1 && t_got[0][t_n[0] - 1] == RRP_LOAD_NOT && !rrp_load_by_hand(0), "LH22 LOAD LOCK, and it plays on: never loaded over, over after 1.5 s, and said"); P[0].plays = 0; run(3000); CHECK(P[0].id == 229, "LH22b also not when it is stopped later");
    { int k = 0; uint32_t id = 0; anew(); int none = rrp_load_asked(0, &k, &id); rrp_load_id(0, 2, 229, ""); a = rrp_load_asked(0, &k, &id) && k == 2 && id == 229; run(400); rrp_load_hand(0, 3, 60, "");
      b = rrp_load_asked(0, &k, &id) && k == 3 && id == 60; int l = rrp_deck_loads(0, &k, &id), hole = 0; for (int t = 0; t < 40 && !is(0, 60); t++) { run(50); hole += rrp_deck_loads(0, NULL, NULL) > RRP_LOADS; } run(4000);
      CHECK(!none && a && b && l == RRP_LOADS && !hole && is(0, 60) && !rrp_load_asked(0, &k, &id), "LH23 a kept press is the song that was asked for: AUTO PLAY takes no other deck to it, and no screen says NOT LOADED meanwhile"); }
    { int k = 0; uint32_t id = 0; anew(); rrp_load_id(0, 2, 404, ""); run(3000); a = rrp_deck_loads(0, NULL, NULL); run(5000); b = rrp_deck_loads(0, &k, &id);
      CHECK(a == RRP_NO_FILE && !b, "LH24 a song without a file: every screen says so for 4 s, then no more"); }
    anew(); p_auto = 1; rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); run(5000); CHECK(P[0].id == 60, "LH23 LOAD LOCK off: as the player lets it, over a deck that plays");
    anew(); rrp_load_id(0, 2, 229, ""); run(200); rrp_load_hand(0, 2, 60, ""); rrp_load_hand(1, 2, 61, ""); run(4000); CHECK(is(0, 60) && is(1, 61) && p_asked[1] == 1, "LH24 each deck for itself");
    anew(); p_stock = 0; CHECK(rrp_load_hand(0, 2, 60, "") == -3 && rrp_load_id(0, 2, 60, "") == -3 && !p_calls && !rrp_load_waits() && !rrp_load_by_hand(0), "LH25 the function is not the known one: refused, nothing is kept");
    anew(); rrp_load_id(0, 2, 229, ""); run(400); rrp_load_hand(0, 2, 60, ""); p_stock = 0; run(4000); p_stock = 1; CHECK(p_asked[0] == 1 && !rrp_load_waits() && t_n[0] == 2 && (t_got[0][0] == RRP_LOAD_NOT || t_got[0][1] == RRP_LOAD_NOT), "LH25b looked at again before a kept press is carried out");
    CHECK(rrp_load_hand(2, 2, 60, "") == -2 && rrp_load_hand(-1, 2, 60, "") == -2 && rrp_load_hand(0, 1, 60, "") == -2 && !rrp_load_by_hand(2), "LH26 no such deck, no such stick");

    bad = 0; for (int i = 0; i < 1500; i++) {                        /* whatever comes: the last press is what is there in the end */
        anew(); P[0].takes = 600 + rnd(1400); uint32_t want = 0; int steps = 1 + rnd(12);
        for (int k = 0; k < steps; k++) { if (rnd(3)) rrp_load_id(0, 2, 500u + (unsigned)rnd(5), ""); else { uint32_t id = 100u + (unsigned)rnd(4); if (rrp_load_hand(0, 2, id, "") > 0) want = id; } run(rnd(500)); }
        if (want) { run(200); if (rrp_load_by_hand(0)) { run(7000); bad += !is(0, want); } }
        run(9000); if (rrp_load_waits() || rrp_load_by_hand(0)) bad += 1000;
    }
    CHECK(!bad && !p_wrong, "LH27 1500 evenings of presses and loads: as long as a press waits or is on its way, it is the song that is there in the end; never asked while the deck loads or with the lock held");
    if (bad || p_wrong) printf("INFO bad %d, wrong %d\n", bad, p_wrong);
    RESULT();
}
