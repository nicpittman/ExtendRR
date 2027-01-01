/* host_fxtime_test.c -- ExtendRR: host test of the Beat FX time arithmetic (src/mods/fxtime/fxtime.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A long has 32 bits on the unit, so it has here too: UBSan stops the test at the first sum or conversion that
 * does not fit. See tests/host.h.
 */
#include "host.h"
int xrr_onkey_install(void) { return -1; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { (void)f; }
void *xrr_dj(void) { return NULL; }
void xrr_say_fx_time(int v, int pct) { (void)v; (void)pct; }
int xrr_say_ok(void) { return 0; }
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int ms) { (void)who; (void)fn; (void)arg; (void)ms; return 0; }
static char t_said[16]; void xrr_say(const char *t) { snprintf(t_said, sizeof t_said, "%s", t); }
static float t_level = -1.f; float xrr_beatfx_level(void) { return t_level; }
#define long int
#include "../src/mods/fxtime/fxtime.c"
#undef long

static void shift(int down) { uint8_t b[24] = { 0 }; fxt_key(RRP_KEY_SHIFT, 1, down ? RRP_OP_DOWN : RRP_OP_UP, b); }
static int level(int raw) { uint8_t b[24] = { 0 }; memcpy(b + 12, &(int32_t){ raw }, 4); return fxt_key(RRP_KEY_LVDEPTH, 0, RRP_OP_ANALOG, b); }

int main(void)
{
    CHECK(xrr_fxtime_step(500, 256, 1, 4000, 0) == 1000 && xrr_fxtime_step(500, -256, 1, 4000, 0) == 250, "S10 a quarter turn doubles or halves the time");
    CHECK(xrr_fxtime_step(500, 1, 1, 4000, 0) == 501 && xrr_fxtime_step(10, 1, 1, 4000, 0) == 11 && xrr_fxtime_step(10, -1, 1, 4000, 0) == 9, "S10 the smallest move changes it by 1 ms at least");
    CHECK(xrr_fxtime_step(500, 1023, 1, 4000, 0) == 4000 && xrr_fxtime_step(4000, 5, 1, 4000, 0) == 4000 && xrr_fxtime_step(1, -5, 1, 4000, 0) == 1, "S10 the ends hold");
    CHECK(xrr_fxtime_step(50, 512, 0, 100, 1) == 100 && xrr_fxtime_step(50, -102, 0, 100, 1) == 41 && xrr_fxtime_step(50, 1, 0, 100, 1) == 51, "S10 percent: the range over one full turn");
    static const int D[] = { 1023, 5000, 16383, 16384, 100000, 30000000, INT32_MAX };
    int ok = 1;
    for (unsigned i = 0; i < sizeof D / sizeof *D; i++)
        ok &= xrr_fxtime_step(3000, D[i], 1, 32000, 0) == 32000 && xrr_fxtime_step(50, D[i], 0, 100, 1) == 100 && xrr_fxtime_step(50, -D[i], 0, 100, 1) == 0 &&
              (xrr_fxtime_step(3000, -D[i], 1, 32000, 0) == 1 || D[i] == 1023) && xrr_fxtime_step(3000, -D[i], 200, 32000, 0) == 200;
    CHECK(ok && xrr_fxtime_step(50, INT32_MIN, 0, 100, 1) == 0 && xrr_fxtime_step(3000, INT32_MIN, 1, 32000, 0) == 1, "S10 any piled up movement ends at the end of the range, nothing overflows");
    char t[16]; g_on = 1;
    int none = xrr_fxtime_says(t, sizeof t); g_says = 2 * 4 + 2; int beat = xrr_fxtime_says(t, sizeof t) && !strcmp(t, "1/4 BEAT");
    g_says = 312 * 4; int ms = xrr_fxtime_says(t, sizeof t) && !strcmp(t, "312 ms"); g_says = 50 * 4 + 1;
    CHECK(!none && beat && ms && xrr_fxtime_says(t, sizeof t) && !strcmp(t, "50 %"), "S11 the value in words, as the player shows it: a beat, a time, percent; nothing before it was read");
    msg_read(NULL); CHECK(!xrr_fxtime_says(t, sizeof t), "S11 no engine to ask: no value");
    /* SHIFT + LEVEL/DEPTH leaves the knob somewhere else: the level waits for it */
    level(200); int stock = level(205) + level(210); shift(1); int kept = level(400) + level(700); shift(0);
    CHECK(!stock && kept == 2, "S12 without SHIFT the knob is the player's, with SHIFT it is not");
    int waits = level(690) + level(600) + level(300); CHECK(waits == 3 && !strcmp(t_said, "LEVEL 21%"), "S13 then it waits, and the screen says which level there is");
    CHECK(!level(215) && !level(500) && !level(1023), "S14 it comes by the old level: the player's again, wherever it goes");
    shift(1); level(100); shift(0); int one = level(120), jump = level(1020); CHECK(one == 1 && jump == 0, "S15 a fast turn jumps over the old place: that counts too");
    shift(1); level(300); shift(0); fxt_live(0); int off = level(310); fxt_live(1); CHECK(!off && !level(320), "S16 switched off while it waits: the player's at once, and on again nothing waits");
    g_level = (xrr_pickup){ 0.5f, 1, 0, 0.5f, 0 }; g_level_known = 0; g_last_raw = -1; t_level = 0.8f; shift(1); level(100); level(300); shift(0); int first = level(310);
    CHECK(first == 1 && !level(820), "S17 never turned before: the player says which level it has");
    g_level = (xrr_pickup){ 0.5f, 1, 0, 0.5f, 0 }; g_level_known = 0; g_last_raw = -1; t_level = -1.f; shift(1); level(100); level(300); shift(0); CHECK(!level(310), "S18 and if it can not say, nothing waits");
    RESULT();
}
