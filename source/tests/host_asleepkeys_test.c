/* host_asleepkeys_test.c -- both SHIFT for half a second: the one rule for it (src/mods/menu/bothshift_rule.h), and the two that go by it.
 * bothshift.c, which switches all mods off and on, and the watcher that wakes ExtendRR (src/loader/asleep_keys.h) get the same keys here, the
 * real files both. What switches the one has to wake the other, once, when both keys are let go.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "../src/loader/asleep_keys.h"           /* first: its clock has 32 bits, as on the player */
#include "host.h"
#include "../src/platform/computer.h"
#include "../src/ui/ui.h"
#undef BOTH_ASLEEP_MARK
#define BOTH_ASLEEP_MARK g_mark
static char g_mark[64] = "/nonexistent/mark";
static uint64_t T;                               /* the clock both have, ms */
static long test_now(void) { return (long)T; }
#define xrr_now_ms test_now
#include "../src/mods/menu/bothshift.c"
#undef xrr_now_ms

static int thrown, mods = 1, computer;
int xrr_mods_on(void) { return mods; }
int xrr_cfg_set(const char *k, const char *v) { if (strcmp(k, "mods")) return -1; mods = !strcmp(v, "on"); thrown++; return 0; }
int rrp_computer_mode(void) { return computer; }
const char *rrp_fb1_lit(void) { return NULL; }
unsigned rrp_fb1_lit_nr(void) { return 0; }
unsigned rrp_fb1_last_nr(void) { return 0; }
void rrp_fb1_dark(void) { }

static int fails, checks;
static void ok(int good, const char *what) { checks++; fails += !good; printf("%s %s\n", good ? "PASS" : "FAIL", what); }
static struct asleep_keys K;
static int woke, menu_runs = 1;                  /* menu_runs: its thread looks too, as every 15 ms on the player */
static void fresh(void) { memset(&K, 0, sizeof K); both_watch(RRP_KEY_SHIFT, 1, 2); both_watch(RRP_KEY_SHIFT, 2, 2); thrown = woke = 0; T += 10000; }
static void key(unsigned id, unsigned ch, unsigned op, unsigned after)
{
    T += after;
    if (menu_runs) both_tick((long)T);
    both_watch(id, ch, op);
    woke += asleep_key(&K, id, ch, op, asleep_clock(&K, id) ? (uint32_t)T : 0xdeadbeefu);      /* asked for the time only when it wants it: a wrong one shows if it used it */
}
static void shift(unsigned ch, unsigned op, unsigned after) { key(RRP_KEY_SHIFT, ch, op, after); }
static void good(void) { shift(1, 0, 900); shift(2, 0, 30); shift(1, 2, 600); shift(2, 2, 40); }
static int both(int n) { return woke == n && thrown == n; }

int main(void)
{
    ok(BOTH_HOLD_MS == 500 && HOLD_MS == BOTH_HOLD_MS, "K0 half a second, in one place");
    fresh(); good(); ok(both(1), "K1 both SHIFT for 600 ms, then both let go: once");
    fresh(); shift(2, 0, 9); shift(1, 0, 3); shift(1, 2, 501); ok(!woke && thrown == 1, "K2 one let go: the mods are switched, but it is not woken yet"); shift(2, 2, 2000); ok(both(1), "K2b the second let go 2 s later: now, and once");
    fresh(); shift(1, 0, 9); shift(2, 0, 30); shift(1, 2, 499); shift(2, 2, 700); ok(both(0), "K3 499 ms together: no");
    fresh(); shift(1, 0, 9); shift(2, 0, 30); shift(1, 2, 60000); shift(2, 2, 9); ok(both(1), "K4 a whole minute: it counts, as it does for all mods");
    fresh(); shift(1, 0, 9); shift(1, 2, 900); shift(2, 0, 10); shift(2, 2, 900); ok(both(0), "K5 one after the other: no");
    fresh(); shift(1, 0, 9); shift(2, 0, 9); shift(1, 2, 300); shift(1, 0, 60); shift(1, 2, 300); shift(2, 2, 60); ok(both(0), "K6 twice 0.3 s: that is not 0.5 s");
    fresh(); key(0x4112, 1, 0, 5); good(); ok(both(1), "K7 a hot cue held from before does not matter, to neither of them"); key(0x4112, 1, 2, 5);
    for (unsigned op = 0; op < 8; op++) {
        char w[96]; const int ends = op == RRP_OP_DOWN || op == RRP_OP_TURN;
        snprintf(w, sizeof w, "K8 op %u of another key %s the hold", op, ends ? "ends" : "does not end");
        fresh(); shift(1, 0, 9); shift(2, 0, 9); key(0x4120, 2, op, 100); shift(1, 2, 600); shift(2, 2, 9); ok(both(!ends), w);
    }
    fresh(); shift(1, 0, 9); key(0x4305, 1, RRP_OP_TURN, 5); shift(2, 0, 9); shift(1, 2, 600); shift(2, 2, 9); ok(both(0), "K9 the jog between the first and the second SHIFT: no");
    fresh(); shift(1, 0, 9); shift(2, 0, 9); key(RRP_KEY_AUXLV, 0, 5, 50); shift(1, 2, 600); shift(2, 2, 9); ok(both(0), "K10 the AUX knob: no"); fresh(); shift(1, 0, 9); shift(2, 0, 9); key(RRP_KEY_LVDEPTH, 0, 5, 50); shift(1, 2, 600); shift(2, 2, 9); ok(both(0), "K10b LEVEL/DEPTH: no");
    fresh(); shift(1, 0, 9); shift(2, 0, 9); for (int i = 0; i < 40; i++) key(0x448f, 0, 5, 10); shift(1, 2, 300); shift(2, 2, 9); ok(both(1), "K11 a fader that reports by itself: yes");
    fresh(); shift(1, 0, 9); shift(2, 0, 9); shift(1, 2, 600); key(0x4101, 1, 0, 9); shift(2, 2, 9); ok(both(1), "K12 PLAY after the half second: it counted before");
    fresh(); shift(1, 0, 9); for (int i = 0; i < 5; i++) shift(1, 0, 20); shift(2, 0, 9); shift(2, 1, 400); shift(1, 2, 200); shift(2, 2, 9); ok(both(1), "K13 the player says a held SHIFT again: no new press");
    fresh(); shift(1, 2, 9); shift(2, 2, 9); ok(both(0), "K14 let go, pressed before we were there: no");
    fresh(); shift(1, 0, 9); shift(3, 0, 9); shift(1, 2, 600); shift(3, 2, 9); ok(both(0), "K15 a SHIFT of a third side is not the other one");
    fresh(); T = 0xfffffe00ull; shift(1, 0, 0); shift(2, 0, 9); shift(1, 2, 600); shift(2, 2, 9); ok(both(1), "K16 the watcher's clock starts again from 0 in the middle");
    fresh(); T = 0x500000000ull; shift(1, 0, 0); shift(2, 0, 0); shift(1, 2, 600); shift(2, 2, 9); ok(both(1), "K17 pressed at 0 ms of the watcher's clock");
    fresh(); good(); good(); ok(both(2), "K18 the watcher is gone after the first (host_asleepwatch_test.c); the rule itself counts each");

    unsigned s = 20261226, bad = 0, yes = 0; enum { ROUNDS = 300000 };
    static const unsigned ID[] = { RRP_KEY_SHIFT, RRP_KEY_SHIFT, RRP_KEY_SHIFT, RRP_KEY_SHIFT, RRP_KEY_SHIFT, RRP_KEY_SHIFT, RRP_KEY_SHIFT, 0x4112, 0x448f, RRP_KEY_AUXLV };
    #define R(n) ((s = s * 1103515245u + 12345u) >> 16) % (n)
    for (int r = 0; r < ROUNDS && !bad; r++) {
        int n = 3 + (int)(R(9)), few = (int)(R(3));
        fresh();
        for (int i = 0; i < n; i++) {
            const unsigned id = ID[R(few ? 10 : 7)];
            const int w0 = woke;
            key(id, 1 + R(2), id == 0x448f || id == RRP_KEY_AUXLV ? 5 : R(12) ? R(2) * 2 : R(6), R(3) ? R(40) : 470 + R(60));
            const int down = K.side[1] || K.side[2];
            if (down) { if (woke != w0) bad++; continue; }                        /* never while one is held */
            if (woke != !!thrown) { bad++; printf("round %d, key %d: woken %d times, switched %d times\n", r, i, woke, thrown); break; }
            yes += (unsigned)woke; woke = thrown = 0;
        }
    }
    menu_runs = 0; fresh(); good(); ok(both(1), "K18b its other threads hang: the key thread itself switches them, and the watcher has the same rule"); menu_runs = 1;
    char w[160]; snprintf(w, sizeof w, "K19 %d random runs of keys, %u gestures in them: whatever switches all mods wakes it, and nothing else does", ROUNDS, yes); ok(!bad && yes > 5000, w);

    /* after it woke ExtendRR: 5 s without the gesture, for whoever presses twice */
    both_start(); ok(!g_deaf, "K20 a normal start: the gesture works from the first moment");
    snprintf(g_mark, sizeof g_mark, "/tmp/rr_asleepkeys.%d", (int)getpid()); { FILE *f = fopen(g_mark, "w"); if (f) fclose(f); }
    fresh(); both_start(); thrown = 0; mods = 1; good(); ok(!thrown && mods, "K21 woken by both SHIFT: the same gesture 0.9 s later does nothing");
    T = (uint64_t)g_deaf - 1500; good(); ok(!thrown, "K21b 4.4 s later: nothing"); T = (uint64_t)g_deaf - 100; shift(1, 0, 0); shift(2, 0, 90); for (int i = 0; i < 100; i++) { T += 100; both_tick((long)T); both_poll(); } shift(1, 2, 0); shift(2, 2, 0);
    ok(!thrown, "K22 a hold that began within the 5 s does nothing, however long it is held");
    good(); ok(thrown == 1 && !mods, "K23 after that it switches all mods off"); good(); ok(thrown == 2 && mods, "K23b and on again");
    unlink(g_mark);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
