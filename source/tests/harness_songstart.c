/* harness_songstart.c -- ExtendRR bench: harness modes `songstart` and `songstart_refused` (src/mods/songstart).
 * Included by harness.c after harness_gate.c; the player's settings (Autoplay) are harness_acue.c's.
 *
 * Stand-ins behind the player's own first words: the search for the first sound, AUTO CUE, the wait for the decoder, the cue standby and the
 * getters. qs_load() goes the player's way through a LOAD in its order (rr108.h SS_CODE): what the screen's side asks and decides, the load on the
 * deck's thread, and then the PLAY or PAUSE that was decided. The three calls are made through the words that stand at their sites.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define QS_B(d, o) (((volatile uint8_t *)qs_pl[d])[o])
#define QS_W(d, o) (*(volatile uint32_t *)((char *)qs_pl[d] + (o)))
#define QS_MS(x) ((uint32_t)((uint64_t)(x) * 441 / 10))
static uint32_t qs_pl[2][0x1000 / 4], qs_rd[2][64], qs_ac[2][8], qs_bp[2][8], qs_cues[2][16], qs_vec[2], qs_pe[8], qs_track;
static struct { uint16_t bar, bpm; uint32_t ms; } qs_beat[2][400];
static struct { int acue, level, rc, mem, play_in, play_late, wait_rc, twice, bad; uint32_t sound, given; } qs;     /* the song and the player's settings; play_in: PLAY comes while it loads */
static int qs_asked, qs_jumps, qs_auto, qs_stand;
static int qs_d(uint32_t ac) { return ac == (uint32_t)(uintptr_t)qs_ac[1]; }
static uint32_t qs_to(uint32_t site) { uint32_t w = W32(site); return site + 8 + (uint32_t)((int32_t)(w << 8) >> 6); }      /* where the bl there goes */
static int qs_isauto(void *dj, int ch) { (void)dj; (void)ch; return qs.acue; }
static int qs_wait(uint32_t rd, uint32_t track, int cue, int x) { (void)rd; (void)cue; (void)x; qs_track = track; int d = track == (uint32_t)(uintptr_t)qs_pl[1] + 0x134; if (qs.play_in) QS_B(d, 0xe76) = QS_B(d, 0xe77) = 1; return qs.wait_rc; }
static int qs_sound(uint32_t ac, const int *level, uint32_t *at) { (void)ac; (void)level; qs_asked++; *at = qs.rc == -2 ? 0 : qs.sound; return qs.rc; }
static void qs_jump(uint32_t rd, uint32_t at) { qs_jumps++; ((uint32_t *)(uintptr_t)rd)[20] = at; }
static int qs_ring(uint32_t ac, const uint32_t *at) { (void)ac; return qs.bad && *at != qs.sound ? qs.bad : 0; }
static uint32_t qs_getcue(uint32_t rd, int k) { (void)k; return (uint32_t)(uintptr_t)qs_cues[rd == (uint32_t)(uintptr_t)qs_rd[1]]; }
static int qs_search(uint32_t ac, const int *level)          /* searchAutoCuePoint, with the call at its site */
{
    int d = qs_d(ac); uint32_t at = 0; qs_auto++;
    if (*level == 8 && qs.mem) at = QS_MS(qs.mem);
    else { int r = ((int (*)(uint32_t, const int *, uint32_t *))(uintptr_t)qs_to(0xa2720))(ac, level, &at); if (r && r != -2) return r; }
    qs_rd[d][20] = at; qs_cues[d][8] = at;
    if (qs.play_late) QS_B(d, 0xe76) = QS_B(d, 0xe77) = 1;
    return 0;
}
static void qs_cuestand(uint32_t pl, int x) { int d = pl == (uint32_t)(uintptr_t)qs_pl[1]; (void)x; qs_stand++; QS_B(d, 0xe76) = QS_B(d, 0xe77) = 0; QS_B(d, 0xecc) = 1; QS_W(d, 0xe78) = qs_cues[d][8]; }
static void qs_setpos(uint32_t pl, int32_t at, int x) { int d = pl == (uint32_t)(uintptr_t)qs_pl[1]; (void)x; QS_W(d, 0xe78) = (uint32_t)at; qs_rd[d][20] = (uint32_t)at; }
static uint32_t qs_beats(uint32_t rd) { return (uint32_t)(uintptr_t)qs_bp[rd == (uint32_t)(uintptr_t)qs_rd[1]]; }
static int32_t qs_len(uint32_t rd) { (void)rd; return 300 * 44100; }
static void qs_go(uint32_t at, uint32_t pop, void *fn) { if (pop) { W32(at) = pop; at += 4; } stub(at, fn); }      /* what the first word pushed comes off again, then the stand-in */
static uint32_t qs_page[24]; static int qs_pages;
static void qs_standins(void)
{
    static const uint32_t W[][2] = { SS_CODE };
    for (unsigned i = 0; i < sizeof W / sizeof *W + 3; i++) {
        uint32_t a = (i < sizeof W / sizeof *W ? W[i][0] : i % 3 == 0 ? 0x2759b8u : i % 3 == 1 ? 0x88f88u : 0xa2720u) & ~0xfffu; int k = 0;
        while (k < qs_pages && qs_page[k] != a) k++;
        if (k == qs_pages) qs_page[qs_pages++] = a;
        up_page(a);
    }
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x2759b8) = pf_bl(0x2759b8, 0x47dfc); W32(0x88f88) = pf_bl(0x88f88, 0x39350); W32(0xa2720) = pf_bl(0xa2720, 0xa241c);
    qs_go(0x47e00, 0xe8bd40f8, qs_isauto); qs_go(0x39354, 0, qs_wait); W32(0xa2420) = 0xea000002u; qs_go(0xa2430, 0xe8bd47f0, qs_sound);      /* b over the word that is checked */
    W32(0xa2244) = 0xea000001u; qs_go(0xa2250, 0xe8bd4038, qs_ring); qs_go(0xa26b4, 0xe8bd4ff0, qs_search); qs_go(0x385c8, 0xe8bd4038, qs_jump); qs_go(0x3caf0, 0, qs_getcue);
    qs_go(0x85848, 0xe8bd47f0, qs_cuestand); qs_go(0x7c548, 0xe8bd40f8, qs_setpos); qs_go(0x7e930, 0, qs_beats); qs_go(0x7c4a8, 0xe8bd4008, qs_len);
    for (int i = 0; i < qs_pages; i++) __builtin___clear_cache((char *)(uintptr_t)qs_page[i], (char *)(uintptr_t)qs_page[i] + 4096);
    up_page(0x10d68b0);
    for (int d = 0; d < 2; d++) {
        qs_vec[d] = (uint32_t)(uintptr_t)qs_pl[d]; qs_pl[d][0] = 0x3c9a70; QS_W(d, 0xc8) = (uint32_t)(uintptr_t)qs_rd[d]; QS_W(d, 0xf10) = (uint32_t)(uintptr_t)qs_ac[d];
        qs_rd[d][0] = 0x3a7cc0; qs_ac[d][0] = qs_vec[d]; qs_ac[d][1] = (uint32_t)(uintptr_t)qs_rd[d];
        qs_bp[d][0] = 400; qs_bp[d][4] = (uint32_t)(uintptr_t)qs_beat[d]; qs_bp[d][5] = (uint32_t)(uintptr_t)(qs_beat[d] + 400);
        for (int i = 0; i < 400; i++) { qs_beat[d][i].bar = (uint16_t)(i % 4 + 1); qs_beat[d][i].bpm = 12000; qs_beat[d][i].ms = 50u + 500u * (unsigned)i; }
    }
    qs_pe[3] = (uint32_t)(uintptr_t)&qs_vec[0]; qs_pe[4] = (uint32_t)(uintptr_t)&qs_vec[2]; W32(0x10d68b0) = (uint32_t)(uintptr_t)qs_pe;
}
enum { QS_EMPTY, QS_PAUSED, QS_PLAYS, QS_ATCUE };
static void qs_deck(int d, int how) { QS_B(d, 0xe66) = how != QS_EMPTY; QS_B(d, 0xe64) = 0; QS_B(d, 0xe76) = QS_B(d, 0xe77) = how == QS_PLAYS; QS_B(d, 0xecc) = how == QS_ATCUE; QS_B(d, 0xf14) = 0; QS_W(d, 0xe78) = 7; }
static int qs_buzz;                              /* the last LOAD ended with a pause beside 0:00: in jog mode CDJ that place is heard again and again */
/* a LOAD as the player does it -> where the deck stands or begins, in ms; -1 = it came apart */
static int qs_load(int d)
{
    int plays = QS_B(d, 0xe76), atcue = QS_B(d, 0xecc), there = QS_B(d, 0xe66) || QS_B(d, 0xe64), then = 0, r;
    if (!((int (*)(void *, int))(uintptr_t)qs_to(0x2759b8))(fake_dj, d) && !qs.given) then = !there || plays || atcue ? 1 : 2;      /* 1 PLAY, 2 PAUSE after the load */
    QS_B(d, 0xe64) = 1; QS_B(d, 0xe66) = 0; QS_B(d, 0xecc) = 0; QS_W(d, 0xe78) = 0; qs_rd[d][20] = 0; QS_B(d, 0x47c) = (uint8_t)(qs.given != 0); qs_ac[d][2] = (uint32_t)qs.acue; qs_ac[d][3] = (uint32_t)qs.level; qs_buzz = 0;
    for (int k = qs.twice; k >= 0; k--) { qs.wait_rc = k ? -1 : qs.wait_rc == -1 && qs.twice ? 0 : qs.wait_rc;      /* twice: the load before this one is cut short, after this one was asked for */
    r = ((int (*)(uint32_t, uint32_t, int, int))(uintptr_t)qs_to(0x88f88))((uint32_t)(uintptr_t)qs_rd[d], qs_vec[d] + 0x134, 0, 1); }
    if (r) return -1;
    if (qs.given) { qs_cues[d][8] = qs.given; qs_cuestand(qs_vec[d], 1); }
    else if (qs.acue) { QS_B(d, 0xe76) = QS_B(d, 0xe77) = 0; int lv = qs.level; if (!qs_search((uint32_t)(uintptr_t)qs_ac[d], &lv)) { QS_B(d, 0xf14) = 1; qs_cuestand(qs_vec[d], 1); } }
    QS_B(d, 0xe66) = 1; QS_B(d, 0xe64) = 0;
    if (then == 1) QS_B(d, 0xe76) = QS_B(d, 0xe77) = 1;
    if (then == 2) { QS_B(d, 0xe76) = QS_B(d, 0xe77) = 0; qs_buzz = QS_W(d, 0xe78) != 0; }
    return (int)(((uint64_t)QS_W(d, 0xe78) * 10 + 440) / 441);
}
static void qs_song(int acue, int level, uint32_t sound_ms, int mem) { memset(&qs, 0, sizeof qs); qs.acue = acue; qs.level = level; qs.sound = QS_MS(sound_ms); qs.mem = mem; qs_asked = qs_jumps = qs_auto = qs_stand = 0; }
#define QS_WAITS(d) (!QS_B(d, 0xe76) && QS_B(d, 0xecc) && QS_B(d, 0xf14))
static int qs_stock(void)                        /* eight loads as the player does them without us; 1 = just so */
{
    int ok = 1;
    for (int d = 0; d < 2; d++) {
        qs_song(0, 8, 1700, 3000); qs_deck(d, QS_PAUSED); ok &= qs_load(d) == 0 && !QS_B(d, 0xe76) && !QS_B(d, 0xecc) && !QS_B(d, 0xf14) && !qs_auto;
        qs_deck(d, QS_PLAYS); ok &= qs_load(d) == 0 && QS_B(d, 0xe76); qs_deck(d, QS_ATCUE); ok &= qs_load(d) == 0 && QS_B(d, 0xe76); qs_deck(d, QS_EMPTY); ok &= qs_load(d) == 0 && QS_B(d, 0xe76);
        qs_song(1, 8, 1700, 3000); qs_deck(d, QS_PLAYS); ok &= qs_load(d) == 3000 && QS_WAITS(d); qs_song(1, 4, 1700, 3000); ok &= qs_load(d) == 1700 && QS_WAITS(d) && !qs_jumps;
        qs_song(1, 8, 1700, 0); ok &= qs_load(d) == 1700; qs_song(1, 4, 0, 0); qs.rc = -2; ok &= qs_load(d) == 0 && QS_WAITS(d);
    }
    return ok;
}
#define QS_CFG "rrfx = on\nbrowse = off\nsplash = off\n"
static int songstart_mode(const char *mode)
{
    static uint32_t before[24][1024]; int refused = !strcmp(mode, "songstart_refused"), ok = 1, same = 1;
    ac_standins(); AC_AP = 144; qs_standins();
    MCHECK(qs_stock(), "SS0 bench: the stand-in player loads as rr108.h says it does");
    if (refused) W32(0x894c4) = 0xe5c41f15u;                       /* eventLoadFile notes AUTO CUE somewhere else */
    for (int i = 0; i < qs_pages; i++) memcpy(before[i], (void *)(uintptr_t)qs_page[i], 4096);
    if (refused) SETCFG(QS_CFG "song_start = first beat\n"); else SETCFG(QS_CFG);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    for (int i = 0; i < qs_pages; i++) same &= !memcmp(before[i], (void *)(uintptr_t)qs_page[i], 4096);
    if (refused) {
        MCHECK(ALOG("SONGSTART_REFUSED 0x894c4 holds e5c41f15, expected e5c41f14") && ALOG("MODULE song_start REFUSED"), "SR1 one word of the player is not stock: refused, the log names it");
        MCHECK(same && qs_stock(), "SR2 no word is changed, every song loads as before"); MCHECK(ALOG("CORE_READY") && ALOG("MODULE rrfx ON"), "SR3 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    MCHECK(same && qs_stock() && !ALOG("SONGSTART ready"), "SS1 not set: no word of the player is changed, every song loads as before");
    SETCFG(QS_CFG "song_start = first beat\n"); usleep(1500000); MCHECK(ALOG("SONGSTART ready") && ALOG("SONGSTART at the first beat"), "SS2 switched on while the player runs: ready");
    for (int d = 0; d < 2; d++) {
        char t[160];
#define SC(cond, what) do { snprintf(t, sizeof t, "%s, deck %d", what, d + 1); MCHECK(cond, t); } while (0)
        qs_song(1, 4, 1700, 0); qs_deck(d, QS_PLAYS); int at = qs_load(d); SC(at == 2050 && QS_WAITS(d) && qs_stand == 1, "SS3 AUTO CUE on, the first sound at 1.7 s: it waits at the beat at 2.05 s, one cue");
        qs_song(1, 8, 1700, 0); at = qs_load(d); SC(at == 2050 && QS_WAITS(d), "SS3 at MEMORY, a song without a memory cue: the same");
        qs_song(1, 8, 1700, 3210); at = qs_load(d); SC(at == 3210 && !qs_asked, "SS4 at MEMORY, with one: the memory cue wins");
        qs_song(1, 4, 2070, 0); at = qs_load(d); SC(at == 2050, "SS5 the sound begins 20 ms behind its beat: that beat"); qs_song(1, 4, 2050, 0); at = qs_load(d); SC(at == 2050 && !qs_jumps, "SS5 on it: nobody moves anything");
        qs_song(0, 4, 1700, 0); qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 2050 && QS_WAITS(d) && !qs_buzz && qs_stand == 1, "SS6 AUTO CUE off, a paused deck: it waits at the beat, in cue standby and not in pause");
        at = qs_load(d); SC(at == 2050 && QS_WAITS(d), "SS7 the next song onto that deck: it waits too and does not start by itself");
        qs_song(0, 8, 1700, 3210); qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 3210 && QS_WAITS(d), "SS8 AUTO CUE off, level MEMORY: a memory cue wins");
        qs_song(0, 4, 1700, 0); qs_deck(d, QS_PLAYS); at = qs_load(d); SC(at == 0 && QS_B(d, 0xe76) && !qs_auto, "SS9 AUTO CUE off, the deck plays: the new song goes on from 0:00, as before");
        qs_deck(d, QS_EMPTY); at = qs_load(d); ok = at == 0 && QS_B(d, 0xe76) && !qs_auto; qs_deck(d, QS_ATCUE); at = qs_load(d); SC(ok && at == 0 && QS_B(d, 0xe76) && !qs_auto, "SS9 an empty deck, and one at somebody's own cue point: they start it, as before");
        qs_song(0, 4, 1700, 0); qs.given = QS_MS(9000); qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 9000 && !qs_auto, "SS10 a song that is loaded with a cue: that cue");
        qs_song(0, 4, 1700, 0); qs.play_in = 1; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 0 && QS_B(d, 0xe76) && !qs_stand, "SS11 PLAY while it loads: it plays, nobody stops it");
        qs_song(0, 4, 1700, 0); qs.play_late = 1; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 2050 && QS_B(d, 0xe76) && !qs_stand, "SS11 PLAY during the search: it plays from the beat");
        qs_song(0, 4, 1700, 0); qs.rc = -1; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 0 && !qs_stand && !qs_jumps, "SS12 another load comes meanwhile: nothing is set");
        qs_song(0, 4, 1700, 0); qs.twice = 1; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 2050 && QS_WAITS(d) && qs_stand == 1, "SS12 LOAD twice in a row: the second song waits at its beat");
        qs_song(1, 4, 1700, 0); qs.bad = -4; at = qs_load(d); SC(at == 1700 && QS_WAITS(d) && qs_jumps == 2, "SS13 the beat cannot be decoded: back to the first sound"); qs.bad = -1; qs_stand = 0; qs_load(d); SC(!qs_stand, "SS13 another load comes during the step: nothing is set");
        qs_song(0, 4, 1700, 0); qs.rc = -4; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 0 && !qs_stand && !QS_B(d, 0xe76), "SS13 a song that cannot be decoded: 0:00, it stands");
        qs_song(0, 4, 0, 0); qs.rc = -2; qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 0 && QS_WAITS(d), "SS14 no sound in 20 s: 0:00");
        qs_song(1, 4, 1700, 0); qs_bp[d][0] = 0; qs_bp[d][5] = qs_bp[d][4]; at = qs_load(d); SC(at == 1700, "SS15 a song without beats: its first sound"); qs_bp[d][0] = 400; qs_bp[d][5] = qs_bp[d][4] + 3200;
        qs_bp[d][1] = 30; at = qs_load(d); SC(at == 2080, "SS15 GRID ADJUST by 30 ms counts"); qs_bp[d][1] = 0;
        AC_AP = 145; usleep(400000); qs_song(0, 4, 1700, 0); qs_deck(d, QS_PAUSED); at = qs_load(d); SC(at == 0 && !qs_auto, "SS16 Autoplay is on: as before"); AC_AP = 144;
        qs_song(0, 4, 1700, 0); qs_deck(d, QS_PAUSED); qs_deck(!d, QS_PLAYS); QS_W(!d, 0xe78) = 123456; uint32_t was[0x1000 / 4]; memcpy(was, qs_pl[!d], sizeof was); qs_load(d); SC(!memcmp(was, qs_pl[!d], sizeof was), "SS17 the other deck plays: not one word of it is touched");
    }
    SETCFG(QS_CFG "song_start = first bar\n"); usleep(1500000);
    { qs_song(1, 4, 700, 0); int a = qs_load(0); qs_song(0, 4, 700, 0); qs_deck(1, QS_PAUSED); int b = qs_load(1); MCHECK(a == 2050 && b == 2050, "SS18 FIRST BAR, the sound begins on beat 2: beat 1 of the next bar, both decks"); }
    qs_song(0, 4, 1700, 0); qs_deck(0, QS_PAUSED); qs_load(0); ok = QS_B(0, 0xf14) == 1;
    SETCFG(QS_CFG "song_start = stock\n"); usleep(1500000); QS_B(0, 0xecc) = 0; qs_load(0);
    MCHECK(ok && !QS_B(0, 0xf14) && !QS_B(0, 0xe76), "SS19 back to STOCK: the note that AUTO CUE set the cue goes with the next load"); MCHECK(qs_stock(), "SS20 and every song loads as before");
    MCHECK(ALOG("SONGSTART deck 1: at 2.0(49|50) s, the first beat; the first sound is at 1.(699|700) s") && ALOG("CORE_READY") && ALOG("MODULE rrfx ON"), "SS21 the log says where, core ready, other modules on");
    if (fails) system("grep SONGSTART /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
