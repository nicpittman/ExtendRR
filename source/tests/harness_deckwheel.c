/* harness_deckwheel.c -- ExtendRR tests: the hand on deck C's jog wheel, through the player's own keys (mode deckc_wheel).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The library's own ARM code, its threads and an audio thread in time: what arrives in the headphones while a hand holds, turns and
 * lets go. How exact the speed and the ramps are is in host_hand_test.c, the rule in host_dcwheel_test.c, being in sync in host_dcsync_test.c. */
static void dv_wheel(float v, int ms) { for (int i = 0; i < ms / 5; i++) { jl_key(0, 0x4305, 4, v); usleep(5000); } }
static int dv_clicks(int ms) { dq_count(); usleep((unsigned)ms * 1000); return dq.clicks; }
static int dv_way(void) { int r = dq.rise, f = dq.fall; printf("    of 100 samples %d rise and %d fall\n", r * 100 / (r + f + 1), f * 100 / (r + f + 1)); return r > f * 8 ? 1 : f > r * 8 ? -1 : 0; }      /* 1 it is heard forwards, -1 backwards */
static void dv_words(void)                       /* the player's wheel settings, as jogadjust and slip check and ask them */
{
    static const struct { uint32_t a; int (*f)(void *, int); } G[5] = { { 0x439e0, jl_isplaying }, { 0x45100, jl_isspinning }, { 0x451b0, jl_isspinning2 }, { 0x447e8, jw_isscanning }, { 0x44c20, jw_isvinyl } };
    dq_page(0x43000); dq_page(0x44000); dq_page(0x45000); dq_page(0x277000);
    for (int i = 0; i < 5; i++) { stub(G[i].a, (void *)G[i].f); W32(G[i].a + 8) = 0xe59f4090u; W32(G[i].a + 12) = 0xe5940000u; }
    W32(0x277ee4) = 0xe5952014u; W32(0x277f00) = 0xe5953010u;
}
static void deckc_wheel(void)
{
    struct xrr_deckc_now w; int n, m;
    cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; cv_cross(0);          /* its volume here: the crossfader, at its silent end all the time */
    dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = mix\n"); dt_wait("DECKC on: in the headphones, and on the crossfader", 5000); usleep(5000000);
    dq_tap(0x4310, 2, 1); dt_wait("DECKC song: [0-9]+ beats", 6000); usleep(1500000); dq_tap(0x4101, 1, 0); usleep(5000000);
    n = dq_intime(6000, 5000); MCHECK(n && dv_way() == 1, "DCV1 it plays on deck 1's beats, forwards"); dq_now(&w); printf("    deck C takes %d of 1000 of its processor\n", w.cost);

    n = g_onkey_calls; jl_key(0, 0x4306, 0, 0); usleep(400000); m = dv_clicks(1500);
    MCHECK(g_onkey_calls == n && !m, "DCV2 VINYL on, a hand on the top: the song stands, and the player gets nothing of it");
    dq_count(); dv_wheel(-1, 2000); n = dq.clicks; dq_now(&w); printf("    %d beats in 2 s backwards at its own speed; deck C takes %d of 1000\n", n, w.cost); MCHECK(n >= 3 && n <= 7 && dv_way() == -1, "DCV3 turned back: it is heard backwards");
    dq_count(); dv_wheel(1, 2000); n = dq.clicks; printf("    %d beats in 2 s forwards\n", n); MCHECK(n >= 3 && n <= 7 && dv_way() == 1, "DCV4 turned on: forwards again");
    jl_key(0, 0x4305, 4, 0); usleep(300000); MCHECK(!dv_clicks(1000), "DCV5 the hand stands still: it stands");
    jl_key(0, 0x4306, 2, 0); usleep(2500000); n = dt_wait("DECKC the wheel led for", 2000); m = dq_intime(8000, 5000); MCHECK(n && m, "DCV6 let go: it plays on, and it is on deck 1's beats again by itself, as deck 1 and 2 with SYNC on");
    for (int i = 0; i < 6; i++) { jl_key(0, 0x4306, 0, 0); dv_wheel(i & 1 ? 1.5f : -1.5f, 250); jl_key(0, 0x4306, 2, 0); usleep(120000); }
    usleep(2500000); MCHECK(dq_intime(8000, 5000) && !DLOG("DECKC STOPPED"), "DCV7 six quick scratches: the guard stops nothing, and it is on the beats after them");

    jw_vin[0] = 0; usleep(300000); jl_key(0, 0x4306, 0, 0); usleep(200000); n = dv_clicks(1500); jl_key(0, 0x4306, 2, 0); MCHECK(n >= 2, "DCV8 VINYL off: a hand on the top holds nothing");
    dv_wheel(2.5f, 400); usleep(400000); dq_count(); usleep(1500000); n = dq.late_us; dq_tap(0x410a, 1, 0); usleep(700000); dq_tap(0x410a, 1, 0); usleep(1500000); m = dq_intime(6000, 5000); printf("    nudged %.1f ms beside\n", n / 1000.0);
    MCHECK(n > 15000 && m, "DCV9 it nudges, and stays there until SYNC off and on"); jw_vin[0] = 1;
    MCHECK(dt_wait("DECKC SYNC: with deck 1.*before it beside, .[0-9]+ ms", 1000), "DCV10 the log says how far beside it was");
    MCHECK(dq.master == 0 && dq.left == 0 && dq.room[0] + dq.room[1] == 0 && W32(MIXCH_SLOT_UPDATE) == A_MIXCH_UPDATE, "DCV11 its volume was closed: the master is deck 1 and nothing else, bit for bit");
    system("grep -a 'DECKC the wheel led' /dev/shm/extendrr/extendrr.log | cut -d' ' -f3- | sed 's/^/    /'"); fflush(stdout);
}
