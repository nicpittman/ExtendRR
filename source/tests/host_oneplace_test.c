/* host_oneplace_test.c -- ExtendRR: two mods that both want the one place on the screen do not take it from each other in turn.
 * 25 December: the strip of deck 3 and the last words of the Groovebox, a hundred times in two seconds.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "../src/mods/menu/one_place.h"
static int fails, checks;
#define CHECK(c, w) do { int ok_ = (c); checks++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", w); if (!ok_) fails++; } while (0)
static uint16_t pa[4], pb[4], pc[4];
static const rrp_view STRIP = { 536, 80, 132, 100, 255, pa, 0, "deck 3", 1 }, THIN = { 536, 20, 132, 141, 255, pa, 0, "deck 3", 1 }, GROOVE = { 792, 22, 4, 458, 255, pb, 0, "groovebox line", 1 },
    RADIO = { 536, 18, 132, 142, 255, pc, 0, "radio line", 1 }, WARN = { 536, 18, 132, 142, 255, pc + 1, 0, "warning line", 1 }, BARE = { 8, 8, 0, 0, 255, pc + 2, 0, 0, 1 },
    FX = { 792, 400, 2, 45, 255, pa, 0, "FX page", 1 }, FULL = { 800, 480, 0, 0, 255, pa + 1, 0, "FX page, full screen", 1 }, RESULT = { 300, 100, 146, 168, 255, pb, 0, "practice result", 1 };
/* as menu.c has it */
static const rrp_view *is; static long at; static int took;
static int line(const rrp_view *v, long now) { if (!place_line(v, is, now - at)) return 0; took += v != is; is = v; at = now; return 1; }
static const rrp_view *volatile out; static volatile long out_at;
static int box(const rrp_view *v, long now) { if (!place_box(v, is, now - at, &out, &out_at, now)) return 0; took += v != is; is = v; at = now; return 1; }
int main(void)
{
    long t;
    is = NULL; took = 0; for (t = 0; t < 2000; t += 16) { line(&GROOVE, t); line(&STRIP, t + 5); }
    CHECK(took == 1 && is == &GROOVE, "OP1 two lines, both said again at each look: the first one keeps the place");
    line(&STRIP, 1984 + 1000); CHECK(is == &GROOVE, "OP2 a second later it still has it");
    line(&STRIP, 1984 + PLACE_ALIVE); CHECK(is == &STRIP, "OP3 it has let go: the other one is there");
    line(&THIN, 3500); line(&STRIP, 3510); line(&THIN, 3520); CHECK(is == &THIN, "OP4 one mod's own pictures follow each other at once");
    is = NULL; took = 0; line(&RADIO, 0); for (t = 0; t < 2000; t += 16) { line(&RADIO, t); line(&STRIP, t + 5); }
    CHECK(took == 2 && is == &STRIP, "OP5 what the DJ works with goes before what is only told, and keeps the place");
    for (t = 2000; t < 4000; t += 16) { line(&STRIP, t); line(&WARN, t + 5); line(&RADIO, t + 6); }
    CHECK(took == 3 && is == &WARN, "OP6 a warning goes before all of them, once");
    is = NULL; line(&BARE, 0); CHECK(!line(&RADIO, 10) && line(&WARN, 20), "OP7 a line without a name is one like any other");

    is = NULL; took = 0; box(&RESULT, 0); for (t = 16; t < 2000; t += 16) { box(&RESULT, t); if (t > 500) box(&FX, t + 5); }
    CHECK(took == 2 && is == &FX, "OP8 a box that a key opens takes the place; the one that was there waits, however often it asks");
    box(&FULL, 2000); box(&FX, 2010); box(&FULL, 2020); CHECK(is == &FULL, "OP9 one page in two sizes: at once, back and forth");
    is = NULL; box(&RESULT, 2030); CHECK(is == &RESULT, "OP10 it goes, and the one that waited is there");
    printf("\nRESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
