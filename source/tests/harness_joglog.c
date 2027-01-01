/* harness_joglog.c -- ExtendRR bench: harness modes `joglog` and `joglog_refused` (src/mods/jog/joglog.c: how a
 * wheel slows down after the hand let go). Included by harness.c just before main().
 *
 * The fake player keeps Player+0xeb4 as rr108.h describes it (0 no wheel, 1 hand, 2 / 3 follows the free wheel, 4 back at
 * its own speed) from the same key events, after the library has seen them; the getters answer from it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif
#define JLLOG(pat) (system("grep -q -E -- \"" pat "\" /dev/shm/extendrr/extendrr.log") == 0)
static volatile int jl_state[2], jl_play[2] = { 1, 1 }, jl_vinyl = 1, jl_asked; static float jl_v[2]; static uint32_t jl_pulse[2];
static int jl_isplaying(void *dj, int ch) { (void)dj; jl_asked++; return jl_play[ch & 1]; }
static int jl_isspinning(void *dj, int ch) { (void)dj; jl_asked++; return jl_state[ch & 1] >= 2; }
static int jl_isspinning2(void *dj, int ch) { (void)dj; jl_asked++; return jl_state[ch & 1] == 2 || jl_state[ch & 1] == 3; }
static void jl_player(const uint8_t *k)
{
    unsigned id = k[8] | k[9] << 8, op = k[11]; int d = k[10] - 1; if ((id != 0x4305 && id != 0x4306) || d < 0 || d > 1 || !jl_vinyl) return;
    if (id == 0x4306) { if (op == 0) jl_state[d] = 1; else jl_state[d] = fabsf(jl_v[d]) < 0.06f ? 0 : jl_v[d] > 0 ? 2 : 3; }
    else {
        memcpy(&jl_v[d], k + 16, 4); float a = fabsf(jl_v[d]); int s = jl_state[d];
        if (s == 4 && a < 0.4f) s = 0; else if ((s == 2 || s == 3) && a < 0.06f) s = 0; else if (s == 2 && jl_play[d] && a < 1) s = 4;
        jl_state[d] = s;
    }
}
static void jl_key(int d, unsigned id, unsigned op, float v)
{
    uint8_t k[40]; typedef int (*okf)(void *, void *); memset(k, 0, sizeof k); k[8] = (uint8_t)id; k[9] = (uint8_t)(id >> 8); k[10] = (uint8_t)(d + 1); k[11] = (uint8_t)op;
    jl_pulse[d] += (uint32_t)(int32_t)(v * 9); memcpy(k + 16, &v, 4); memcpy(k + 20, &jl_pulse[d], 4); ((okf)(uintptr_t)W32(0x4771d4))((void *)0x1234, k);
}
static int jl_n[2];                                          /* events sent after letting go while the player had not finished with the wheel */
static void jl_hold(int d, float v) { jl_key(d, 0x4306, 0, 0); for (int i = 0; i < 4; i++) { jl_key(d, 0x4305, 4, v); usleep(4000); } }
/* lets go at v; each event keeps `keep` of the speed. Until the player is done, or n events */
static void jl_spin(int d, float v, float keep, int n, int us)
{
    jl_hold(d, v); jl_key(d, 0x4306, 2, 0); jl_n[d] = 0;
    while (jl_n[d] < n && jl_state[d] >= 2) { jl_key(d, 0x4305, 4, v); jl_n[d]++; v *= keep; usleep((useconds_t)us); }
}
static int jl_count(const char *pat) { char c[200]; snprintf(c, sizeof c, "exit $(grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log)", pat); return WEXITSTATUS(system(c)); }
static int jl_has(int spin, const char *fmt, int n) { char p[200], c[400]; snprintf(p, sizeof p, fmt, n); snprintf(c, sizeof c, "grep -E 'JOGSPIN %d ' /dev/shm/extendrr/extendrr.log | grep -q -E -- '%s'", spin, p); return system(c) == 0; }

static int joglog_mode(const char *mode)
{
    static const struct { uint32_t a; int (*f)(void *, int); } G[3] = { { 0x439e0, jl_isplaying }, { 0x45100, jl_isspinning }, { 0x451b0, jl_isspinning2 } };
    map_page(0x43000); map_page(0x45000); map_page(0x277000);
    for (int i = 0; i < 3; i++) { stub(G[i].a, (void *)G[i].f); W32(G[i].a + 8) = 0xe59f4090u; W32(G[i].a + 12) = 0xe5940000u; }
    W32(0x277ee4) = 0xe5952014u; W32(0x277f00) = 0xe5953010u;
    g_onkey_extra = jl_player;
    int refused = !strcmp(mode, "joglog_refused");
    if (refused) W32(0x277f00) = 0xe5953014u;                 /* the speed is somewhere else */
    SETCFG(refused ? "rrfx = on\ndebug = on\n" : "rrfx = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(800000);
    if (refused) {
        jl_spin(0, 4, 0.9f, 200, 2000); usleep(900000);
        MCHECK(JLLOG("JOGLOG_REFUSED 0x277f00 holds e5953014, expected e5953010") && JLLOG("MODULE joglog REFUSED"), "JL1 onKey_Jog is not stock: refused, and it says which word");
        MCHECK(jl_count("JOGSPIN") == 0 && jl_asked == 0 && W32(0x277f00) == 0xe5953014u, "JL2 refused: nothing is measured, asked or changed");
        MCHECK(JLLOG("CORE_READY") && JLLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
        return fails ? 1 : 0;
    }
    /* debug off: nobody listens */
    jl_spin(0, 4, 0.9f, 200, 2000); usleep(900000);
    MCHECK(jl_count("JOGSPIN") == 0 && jl_asked == 0, "JL3 debug off: nothing is measured, the player is not asked anything");
    SETCFG("rrfx = on\ndebug = on\n"); usleep(1200000);
    MCHECK(JLLOG("JOGSPIN_LOG ON"), "JL4 debug switched on while it runs: it listens");
    int sent = g_onkey_calls;
    jl_spin(0, 4, 0.95f, 400, 8000); int a = jl_n[0], got = g_onkey_calls - sent; usleep(900000);
    system("grep JOGSPIN /dev/shm/extendrr/extendrr.log");
    /* 4 * 0.95^i: below 1 at event 28 (0.951), below 0.4 at event 45 (0.398) */
    MCHECK(a == 46 && jl_has(1, "deck 1 forwards, playing: %d events in", a) && jl_has(1, "song.s own speed from [0-9]+ ms \\(0.951\\), wheel done at [0-9]+ ms \\(0.398\\)$", 0),
           "JL5 a spin forwards: one line, every event, where the song's own speed came back and where the wheel was done");
    MCHECK(jl_has(1, "speed x 1000 [0-9]+:4000 [0-9]+:34(29|30) .* [0-9]+:398;", 0), "JL6 its curve, the first and the last event in it");
    MCHECK(got == a + 6, "JL7 every key still reaches the player");
    jl_spin(1, -3, 0.9f, 400, 5000); a = jl_n[1]; usleep(900000);
    MCHECK(jl_has(2, "deck 2 backwards, playing: %d events in", a) && jl_has(2, "song.s own speed from ([0-9]+) ms \\(-0.05[0-9]\\), wheel done at \\1 ms", 0), "JL8 backwards: it is followed down to 0.06");
    jl_spin(0, 5, 0.97f, 20, 4000); jl_hold(0, 0.5f); usleep(900000);
    MCHECK(jl_has(3, "deck 1 forwards, playing: %d events in .*; hand on the wheel again at [0-9]+ ms$", 20), "JL9 the hand stops it: it says so");
    jl_state[0] = 0; jl_play[1] = 0; jl_spin(1, 2, 0.9f, 400, 4000); a = jl_n[1]; jl_play[1] = 1; usleep(900000);
    MCHECK(jl_has(4, "deck 2 forwards, not playing: %d events", a) && jl_has(4, "wheel done at [0-9]+ ms \\(0.05[0-9]\\)$", 0), "JL10 a deck that does not play follows the wheel to the end");
    jl_spin(0, 6, 0.99f, 12, 4000); usleep(900000);                    /* the events just stop */
    MCHECK(jl_has(5, "deck 1 forwards, playing: %d events in .*; no more events$", 12), "JL11 no more events: the line comes all the same");
    jl_state[0] = 0;
    /* both decks at once */
    jl_hold(0, 4); jl_hold(1, -4); jl_key(0, 0x4306, 2, 0); jl_key(1, 0x4306, 2, 0); int n0 = 0, n1 = 0; float v0 = 4, v1 = -4;
    while (jl_state[0] >= 2 || jl_state[1] >= 2) { if (jl_state[0] >= 2) { jl_key(0, 0x4305, 4, v0); n0++; v0 *= 0.93f; } if (jl_state[1] >= 2) { jl_key(1, 0x4305, 4, v1); n1++; v1 *= 0.93f; } usleep(3000); }
    usleep(900000);
    MCHECK(jl_has(6, "deck 1 forwards, playing: %d events", n0) + jl_has(7, "deck 1 forwards, playing: %d events", n0) == 1 && jl_has(6, "deck 2 backwards, playing: %d events", n1) + jl_has(7, "deck 2 backwards, playing: %d events", n1) == 1,
           "JL12 both wheels at once: a line each, no event in the wrong one");
    /* what is no spin */
    int lines = jl_count("JOGSPIN [0-9]");
    jl_hold(0, 0.01f); jl_key(0, 0x4306, 2, 0); for (int i = 0; i < 5; i++) { jl_key(0, 0x4305, 4, 0.01f); usleep(3000); }
    jl_vinyl = 0; jl_state[0] = 0; jl_hold(0, 3); jl_key(0, 0x4306, 2, 0); for (int i = 0; i < 9; i++) { jl_key(0, 0x4305, 4, 2); usleep(3000); } jl_vinyl = 1;
    for (int i = 0; i < 30; i++) jl_key(1, 0x4305, 4, 0.3f);                /* nudging without a touch */
    for (int i = 0; i < 6; i++) { jl_key(0, 0x4306, 0, 0); jl_key(0, 0x4306, 2, 0); }
    jl_key(2, 0x4305, 4, 1); jl_key(-1, 0x4306, 2, 0); usleep(900000);
    MCHECK(jl_count("JOGSPIN [0-9]") == lines, "JL13 a still wheel, nudging, VINYL off, taps, other channels: no line");
    MCHECK(!JLLOG("were not kept"), "JL18 taps do not use up the places for spins");
    /* a very long one: more events than there is room for */
    jl_spin(0, 7, 0.9999f, 1500, 100); jl_state[0] = 0; jl_key(0, 0x4305, 4, 0); usleep(900000);
    MCHECK(jl_has(lines + 1, "deck 1 forwards, playing: %d events", 1500), "JL14 more events than there is room for: counted, no crash");
    /* no more than 40, and only from the poll thread */
    for (int i = 0; i < 50 && jl_count("JOGSPIN [0-9]") < 40; i++) { jl_spin(i & 1, 3, 0.6f, 50, 1000); usleep(300000); }
    int asked = jl_asked; jl_spin(0, 3, 0.8f, 50, 1000); usleep(900000);
    MCHECK(jl_count("JOGSPIN [0-9]") == 40 && jl_count("JOGSPIN_LOG 40 spins are written") == 1 && jl_asked == asked, "JL15 40 lines, then it stops listening");
    char c[200]; snprintf(c, sizeof c, "! grep JOGSPIN /dev/shm/extendrr/extendrr.log | grep -q 'tid=%ld '", (long)syscall(SYS_gettid));
    MCHECK(system(c) == 0, "JL16 the key thread writes nothing into the log");
    MCHECK(system("awk '/JOGSPIN/ && length($0) > 700 { b = 1 } END { exit b }' /dev/shm/extendrr/extendrr.log") == 0, "JL17 every line fits");
    MCHECK(JLLOG("CORE_READY"), "M4 core ready");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
