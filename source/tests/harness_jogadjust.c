/* harness_jogadjust.c -- ExtendRR bench: harness modes `jogadjust` and `jogadjust_refused` (src/mods/jog/jogadjust.c:
 * jog_adjust = low / medium / high / -8 .. 8). Included by harness.c after harness_joglog.c, whose fake player and wheel
 * it uses: here every speed that reaches the player is kept, to compare it with the wheel's own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int jw_scan; static float jw_got[4096], jw_sent[4096]; static int jw_n;
static volatile int jw_vin[2] = { 1, 1 }; static int jw_isvinyl(void *dj, int ch) { (void)dj; return jw_vin[ch & 1]; }
static int jw_isscanning(void *dj, int ch) { (void)dj; (void)ch; return jw_scan; }
static void jw_player(const uint8_t *k) { if ((k[8] | k[9] << 8) == 0x4305 && jw_n < 4096) memcpy(&jw_got[jw_n++], k + 16, 4); jl_player(k); }
static void jw_turn(int d, float v) { if (jw_n < 4096) jw_sent[jw_n] = v; jl_key(d, 0x4305, 4, v); }
static void jw_go(int d, float v) { jl_hold(d, v); jl_key(d, 0x4306, 2, 0); jw_n = 0; }       /* the hand lets go at v */
/* throws deck d at v, each event keeps `keep`, until the wheel stands; says how many events the sound followed it */
static int jw_throw(int d, float v, float keep)
{
    int follows = 0; jw_go(d, v);
    while (fabsf(v) >= 0.05f) { jw_turn(d, v); if (jl_state[d] == 2 || jl_state[d] == 3) follows++; v *= keep; usleep(1500); }
    jw_turn(d, 0); return follows;
}
static int jw_is(int x)                                      /* every speed the player got is v0 (v / v0) ^ 2 ^ (-x / 5), checked with the C library */
{
    double p = pow(2, -x / 5.0), v0 = fabsf(jw_sent[0]);
    for (int i = 0; i < jw_n; i++) {
        double a = fabsf(jw_sent[i]), want = a < 0.06 || !x ? a : v0 * pow(a / v0, p);
        if (fabs(fabsf(jw_got[i]) - want) > 1e-4 * v0 || (jw_got[i] < 0) != (jw_sent[i] < 0) || fabsf(jw_got[i]) > v0) { printf("     x %d event %d: wheel %.5f, player got %.5f, not %.5f\n", x, i, jw_sent[i], jw_got[i], want); return 0; }
    }
    return jw_n > 10;
}
static int jw_bits(void) { return jw_n > 0 && !memcmp(jw_got, jw_sent, sizeof *jw_got * (size_t)jw_n); }      /* the very same numbers */
static int jw_raw(int d, float v, int n) { jw_n = 0; for (int i = 0; i < n; i++) { jw_turn(d, v); usleep(1500); } return jw_bits() && jw_n == n; }
static void jw_set(const char *how) { char c[80]; snprintf(c, sizeof c, "rrfx = on\njog_adjust = %s\n", how); SETCFG(c); usleep(1100000); }

static int jogadjust_mode(const char *mode)
{
    static const struct { uint32_t a; int (*f)(void *, int); } G[5] = { { 0x439e0, jl_isplaying }, { 0x45100, jl_isspinning }, { 0x451b0, jl_isspinning2 }, { 0x447e8, jw_isscanning }, { 0x44c20, jw_isvinyl } };
    map_page(0x43000); map_page(0x44000); map_page(0x45000); map_page(0x277000);
    for (int i = 0; i < 5; i++) { stub(G[i].a, (void *)G[i].f); W32(G[i].a + 8) = 0xe59f4090u; W32(G[i].a + 12) = 0xe5940000u; }
    W32(0x277ee4) = 0xe5952014u; W32(0x277f00) = 0xe5953010u; g_onkey_extra = jw_player;
    int refused = !strcmp(mode, "jogadjust_refused");
    if (refused) W32(0x451b0 + 12) = 0xe5940004u;
    SETCFG(refused ? "rrfx = on\njog_adjust = high\n" : "rrfx = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(800000);
    if (refused) {
        jw_throw(0, 4, 0.9f);
        MCHECK(JLLOG("JOGADJUST_REFUSED 0x451bc holds e5940004, expected e5940000") && JLLOG("MODULE jogadjust REFUSED"), "JA1 not stock: refused, and it says which word");
        MCHECK(jw_bits(), "JA2 refused: the player gets the wheel's own speed");
        MCHECK(JLLOG("CORE_READY") && JLLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    static const struct { const char *s; int x; } SET[] = { { "low", -5 }, { "high", 5 }, { "-8", -8 }, { "8", 8 }, { "+3", 3 }, { "-1", -1 } };
    int asked = jl_asked, fw[7], bw[7], ok, n; float v, was, r;
    fw[0] = jw_throw(0, 4, 0.95f); ok = jw_bits(); bw[0] = jw_throw(1, -4, 0.95f);
    MCHECK(JLLOG("JOG_ADJUST 0: the player's own feel") && ok && jw_bits() && jl_asked == asked, "JA3 no setting: medium, every speed bit for bit the wheel's, the player is not asked anything");
    for (unsigned i = 0; i < sizeof SET / sizeof *SET; i++) {
        char t[80]; jw_set(SET[i].s); fw[i + 1] = jw_throw(0, 4, 0.95f); ok = jw_is(SET[i].x); int rest = jl_state[0] == 0; bw[i + 1] = jw_throw(1, -4, 0.95f); ok = ok && jw_is(SET[i].x) && rest;
        snprintf(t, sizeof t, "JA4 jog_adjust = %s: the right speed at every event, both ways, until the wheel rests", SET[i].s); MCHECK(ok, t);
    }
    printf("     events the sound follows a throw at 4 times the speed, -8 -5 -1 0 3 5 8: forwards %d %d %d %d %d %d %d, backwards %d %d %d %d %d %d %d\n",
           fw[3], fw[1], fw[6], fw[0], fw[5], fw[2], fw[4], bw[3], bw[1], bw[6], bw[0], bw[5], bw[2], bw[4]);
    MCHECK(fw[3] < fw[1] && fw[1] < fw[6] && fw[6] < fw[0] && fw[0] < fw[5] && fw[5] < fw[2] && fw[2] < fw[4], "JA5 every step up lasts longer");
    jw_set("medium"); asked = jl_asked; jw_throw(0, 4, 0.95f); ok = jw_bits() && jl_asked == asked; jw_set("0"); jw_throw(0, -4, 0.95f);
    MCHECK(ok && jw_bits() && jl_asked == asked, "JA6 back to medium, and 0: bit for bit the wheel's again");
    /* never the player's hand */
    jw_set("high");
    jl_key(0, 0x4306, 0, 0); ok = jw_raw(0, 3, 20) && jw_raw(0, -2.5f, 20); jl_key(0, 0x4305, 4, 0); jl_key(0, 0x4306, 2, 0); jl_state[0] = 0;
    MCHECK(ok, "JA7 the hand on the wheel: untouched");
    usleep(600000); MCHECK(jw_raw(0, 0.3f, 20) && jw_raw(0, -0.7f, 20), "JA8 nudging without a touch: untouched");
    jl_vinyl = 0; jl_state[0] = 0; jw_go(0, 3); ok = jw_raw(0, 2, 20); jl_vinyl = 1; MCHECK(ok, "JA9 VINYL off: untouched");
    jw_go(0, 4); jw_scan = 1; ok = jw_raw(0, 3, 10); jw_scan = 0; jl_state[0] = 0; MCHECK(ok, "JA10 in a search: untouched");
    jw_go(0, 4); jw_turn(0, 4); jw_turn(0, 2); ok = jw_got[1] > 2.8f && jw_raw(0, 3.2f, 10); jl_state[0] = 0; MCHECK(ok, "JA11 the wheel gets faster by itself: a hand, untouched from there");
    jw_go(0, 4); jw_turn(0, 4); jw_turn(0, 2); ok = jw_raw(0, -1, 10); jl_state[0] = 0; MCHECK(ok, "JA12 it turns round: a hand, untouched");
    jw_go(0, 4); jw_turn(0, 4); jw_turn(0, 2); usleep(600000); ok = jw_raw(0, 1, 10); jl_state[0] = 0; MCHECK(ok, "JA13 half a second without an event: something new, untouched");
    jw_go(0, 4); jw_turn(0, 4); jw_turn(0, 4.2f); jw_turn(0, 4.1f); jw_turn(0, 2); ok = jw_got[1] == 4.2f && jw_got[2] <= 4.2f && fabsf(jw_got[3] - sqrtf(2 * 4.2f)) < 1e-3f; jl_state[0] = 0; MCHECK(ok, "JA14 a little faster just after letting go: that is where it begins, never above");
    /* changed while a wheel runs: it counts, and nothing jumps */
    jw_go(0, 4); SETCFG("rrfx = on\njog_adjust = -8\n");
    for (v = 4, was = 4, ok = 1, n = 0; v > 1.0f; v *= 0.997f, n++) { jw_turn(0, v); r = jw_got[jw_n - 1]; if (r > was + 1e-4f || was - r > 0.06f) { printf("     jump from %.4f to %.4f at wheel %.4f\n", was, r, v); ok = 0; } was = r; usleep(4000); }
    printf("     ok %d, %d events, event 3: %.4f, last %.4f\n", ok, n, jw_got[3], was);
    MCHECK(ok && n > 400 && JLLOG("JOG_ADJUST -8") && fabsf(jw_got[3] - 4 * sqrtf(jw_sent[3] / 4)) < 1e-3f && was < 0.8f, "JA15 high to -8 during a throw: it counts at once, without a jump"); jl_state[0] = 0;
    jw_set("high"); jw_go(0, 4); SETCFG("rrfx = on\njog_adjust = medium\n");
    for (v = 4, was = 4, ok = 1; v > 0.3f; v *= 0.995f) { jw_turn(0, v); r = jw_got[jw_n - 1]; if (r > was + 1e-4f || was - r > 0.06f) ok = 0; was = r; usleep(4000); }
    MCHECK(ok, "JA16 to medium during a throw: no jump either"); jl_state[0] = 0;
    jw_throw(0, 4, 0.9f); MCHECK(jw_bits(), "JA17 the next throw is bit for bit the wheel's");
    jw_go(0, 4); SETCFG("rrfx = on\njog_adjust = 8\n"); for (v = 4; v > 0.3f; v *= 0.995f) { jw_turn(0, v); usleep(3000); }
    MCHECK(JLLOG("JOG_ADJUST 8") && jw_bits(), "JA18 a throw that began at medium stays the player's own to its end"); jl_state[0] = 0;
    /* what else can stand in ExtendRR.txt */
    static const struct { const char *s; int x; } ODD[] = { { "heavy", 0 }, { "12", 8 }, { "-99999999999", -8 }, { "3x", 0 }, { "-", 0 } };
    for (unsigned i = 0, all = 1; i < sizeof ODD / sizeof *ODD; i++) { jw_set(ODD[i].s); jw_throw(0, 3, 0.93f); if (!(ODD[i].x ? jw_is(ODD[i].x) : jw_bits())) { all = 0; printf("     %s\n", ODD[i].s); } if (i == 4) MCHECK(all, "JA19 unknown words are medium, numbers beyond the end are the end"); }
    MCHECK(JLLOG("CORE_READY"), "M4 core ready");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
