/* host_dcwheel_test.c -- ExtendRR: host test of src/mods/deckc/dc_wheel.c: what the jog wheel does on deck 3 with VINYL on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/mods/deckc/dc_wheel.h"
static int fails, checks; static char t[200];
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } } while (0)
static struct dc_wheel w; static struct dc_wheel_in in; static struct dc_wheel_do o;
static void fresh(int adjust) { memset(&w, 0, sizeof w); in = (struct dc_wheel_in){ 1000, 1, 1, 180, 330, adjust, 1.03f }; }
static int turn(float v) { in.ms += 2; return dc_wheel_turn(&w, &in, v, &o); }
/* a throw: the wheel slows down by itself, an event every 2 ms. -> ms until the song has its own speed again; *jump: the largest step */
static int throw_(float v, int adjust, double *jump, float *first)
{
    fresh(adjust); dc_wheel_touch(&w, &in, 1, &o); for (int i = 0; i < 20; i++) turn(v);
    dc_wheel_touch(&w, &in, 0, &o); long at = in.ms; float was = v; *jump = 0; *first = o.on ? o.speed : 99;
    for (float a = v; in.ms - at < 3000; ) { a *= 0.994f; if (fabsf(a) < 0.02f) a = 0; turn(a); if (!o.set) return -1; if (!o.on) return (int)(in.ms - at); if (fabs(o.speed - was) > *jump) *jump = fabs(o.speed - was); was = o.speed; }
    return -2;
}
int main(void)
{
    fresh(0); CHECK(!turn(3) && !o.set, "L1 nobody on the top: the wheel only nudges");
    in.vinyl = 0; dc_wheel_touch(&w, &in, 1, &o); CHECK(!o.set && !turn(3), "L1 VINYL off: a hand on the top nudges too");
    fresh(0); dc_wheel_touch(&w, &in, 1, &o); CHECK(o.set && o.on && o.speed == 0 && o.ms == 180, "L2 a hand on it: the song comes to a stand in the TOUCH time");
    CHECK(turn(0.03f) && !o.set, "L2 a finger that trembles does not end that"); CHECK(turn(-1.5f) && o.on && o.speed == -1.5f && !o.ms, "L2 turned back: the song at once"); CHECK(turn(0.02f) && o.on && o.speed == 0, "L2 the hand rests: it stands");
    dc_wheel_touch(&w, &in, 0, &o); CHECK(o.set && !o.on && o.ms == 330 && !turn(2), "L3 let go: it starts in the RELEASE time, and the wheel nudges again");
    fresh(0); dc_wheel_touch(&w, &in, 1, &o); turn(2); in.ms += 90; dc_wheel_look(&w, &in, &o); int early = o.set; in.ms += 20; dc_wheel_look(&w, &in, &o); CHECK(!early && o.on && o.speed == 0, "L4 no word of the wheel for 0.1 s: it stands");
    double j; float f; int ms[17], down = 1, low; for (int x = -8; x <= 8; x++) { ms[x + 8] = throw_(4, x, &j, &f); if (ms[x + 8] < 0 || j > 0.6 || f != 4) down = 0; if (x > -8 && ms[x + 8] < ms[x + 7]) down = 0; }
    low = ms[3]; snprintf(t, sizeof t, "L5 thrown on at 4: %d ms with JOG ADJUST at 0, %d at LOW, %d at HIGH, from the hand's speed and without a step", ms[8], low, ms[13]); CHECK(down && low < ms[8] && ms[13] > ms[8], t);
    int back = throw_(-3, 0, &j, &f); snprintf(t, sizeof t, "L6 thrown back at 3: it runs backwards until the wheel rests, %d ms, and then starts in the RELEASE time (%d)", back, o.ms); CHECK(back > 1200 && j < 0.4 && f == -3 && o.ms == 330, t);
    fresh(0); dc_wheel_touch(&w, &in, 1, &o); for (int i = 0; i < 5; i++) turn(3); dc_wheel_touch(&w, &in, 0, &o); in.ms += 110; dc_wheel_look(&w, &in, &o); CHECK(o.set && !o.on, "L7 a throw of which nothing more is heard ends");
    fresh(0); in.plays = 0; dc_wheel_touch(&w, &in, 1, &o); int none = !o.set; dc_wheel_look(&w, &in, &o); none &= !o.set; in.plays = 1; dc_wheel_look(&w, &in, &o); CHECK(none && o.on && o.speed == 0, "L8 PLAY with a hand on it: it waits for the hand");
    dc_wheel_touch(&w, &in, 0, &o); CHECK(o.set && !o.on, "L8 and starts when that lets go");
    fresh(0); dc_wheel_touch(&w, &in, 1, &o); in.vinyl = 0; dc_wheel_look(&w, &in, &o); CHECK(o.set && !o.on && w.st == DC_WL_OFF, "L9 VINYL is switched off under the hand: it runs on");
    CHECK(dc_wheel_nudge(0.4f) == 0 && fabsf(dc_wheel_nudge(1.5f) - 0.08f) < 1e-6f && fabsf(dc_wheel_nudge(-1.5f) + 0.08f) < 1e-6f && dc_wheel_nudge(30) == 0.42f, "L10 a nudge is as strong as on decks 1 and 2: from half a turn on, 42 % at most");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails); return fails != 0;
}
