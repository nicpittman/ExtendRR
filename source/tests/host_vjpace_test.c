/* host_vjpace_test.c -- ExtendRR: host test of src/mods/visual/visual_pace.h: VJ View draws less often when time is short, and the
 * pictures on SHIFT + pad. The clock and the time a picture takes are made up.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdlib.h>
#include "../src/mods/visual/visual_pace.h"
static int g_bad;
#define CHECK(ok, ...) do { int k = !!(ok); g_bad += !k; printf(k ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

static int g_least, g_full = 50;         /* the shortest time from one picture to the next; what the view is asked for */
static int ms_of(const struct vis_pace *p) { return vis_pace_step(g_full, p->down); }
/* CDJ View's loop: a look every `step` ms (0: as VJ View asks for it, visual.c vis_step), later when the picture took longer.
 * light, heavy: what a picture takes while it is slowed down, and else. -> changes; *drawn: pictures */
static int run(struct vis_pace *p, long *now, long secs, int step, int light, int heavy, int *drawn)
{
    int changes = 0; long end = *now + secs * 1000;
    while (*now < end) {
        long took = 0; int look = step ? step : p->down && p->ms > g_full ? p->ms > 100 ? 100 : p->ms : g_full;
        if (vis_pace_due(p, *now, g_full, g_least)) { took = p->down ? light : heavy; changes += vis_pace_took(p, took, *now, g_full); (*drawn)++; }
        *now += took + 8 > look ? took + 8 + 1 : look;         /* 8: the decks' data and the copy to the screen */
    }
    return changes;
}
#define NEW() (memset(&p, 0, sizeof p), n = 0)
int main(void)
{
    struct vis_pace p; long now = 1000; int n = 0, c;
    NEW(); c = run(&p, &now, 60, 50, 22, 22, &n); CHECK(!c && !p.down && n == 1200, "V1 22 ms of 50: nothing changes, 20 pictures a second (%d in a minute)", n);
    g_full = 100; NEW(); c = run(&p, &now, 60, 100, 44, 44, &n); CHECK(!c && n == 600, "V2 stems, 44 ms of 100: nothing changes, 10 a second"); g_full = 50;
    int went[8], k = 0; g_full = 33; NEW(); for (int t = 20; t <= 160; t += 20) { run(&p, &now, 40, 0, t, t, &n); went[k++] = ms_of(&p); }
    CHECK(went[0] == 33 && went[1] == 67 && went[2] == 100 && went[3] == 200 && went[7] == 200, "V3 from 30 a second: 20 ms a picture 30, 40 ms 15, 60 ms 10, 80 ms and more 5 (%d %d %d %d %d ms)", went[0], went[1], went[2], went[3], went[7]);
    g_full = 50; NEW(); c = run(&p, &now, 60, 0, 42, 42, &n); CHECK(c == 1 && ms_of(&p) == 67 && n > 870 && n < 920, "V4 42 ms of 50: one step down, 15 a second from then on, no lower (%d in a minute, %d change)", n, c);
    c = run(&p, &now, 60, 0, 10, 10, &n); CHECK(!p.down && c == 1, "V5 time again: all of them again, by itself");
    NEW(); run(&p, &now, 60, 50, 42, 42, &n); CHECK(n > 870 && n < 920, "V5b looked at 20 times a second, for the decks under it: 15 a second all the same (%d)", n);
    NEW(); c = run(&p, &now, 600, 0, 12, 48, &n); CHECK(c >= 4 && c < 24, "V6 heavy when it draws all, light when it does not: ten minutes with %d changes, not one every few seconds", c);
    c = run(&p, &now, 200, 0, 10, 10, &n); CHECK(!p.down && !p.wait, "V6b light from then on: all of them, and after a quiet minute the long waits are forgotten");
    NEW(); run(&p, &now, 5, 50, 20, 20, &n); now += 3600000; c = run(&p, &now, 5, 50, 20, 20, &n); CHECK(!c && !p.down, "V7 an hour on another screen is not a slow picture");
    NEW(); run(&p, &now, 20, 0, 42, 42, &n); g_full = 100; run(&p, &now, 20, 0, 42, 42, &n); int low = ms_of(&p); g_full = 50; run(&p, &now, 60, 0, 10, 10, &n);
    CHECK(low == 100 && !p.down, "V7b an extra deck needs the core meanwhile, 10 a second are asked for: 10, not 5; and 20 when it is gone");
    now = 0x7fffffff - 2000; NEW(); int ok = 1; srand(5);
    for (int i = 0; i < 200000; i++) { long t = rand() % 5 ? rand() % 60 : rand(); g_full = rand() % 9 ? g_full : (int[]){ 25, 33, 50, 100, 200 }[rand() % 5]; if (vis_pace_due(&p, now, g_full, rand() % 3 ? 0 : 100)) vis_pace_took(&p, t, now, g_full); now += rand() % 7 ? rand() % 90 : (long)(rand() % 5000) - 2500; int m = ms_of(&p); ok &= p.down >= 0 && p.down <= 5 && m >= g_full && m <= 200; }
    CHECK(ok, "V8 200,000 odd times, the clock back and forth, the rate asked for changed: never faster than asked for, never under 5 a second");
    now += 1000; long gone = now; g_full = 50; memset(&p, 0, sizeof p); vis_pace_due(&p, now, 50, 0); vis_pace_took(&p, 10, now, 50); CHECK(vis_pace_due(&p, gone - 60000, 50, 0) && !vis_pace_due(&p, gone - 59990, 50, 0), "V8b the clock goes back a minute: it goes on at once, and at its pace");

    now = 5000; g_least = 100;
    NEW(); c = run(&p, &now, 60, 50, 22, 22, &n); CHECK(!c && n > 590 && n <= 601, "V9 both decks stand: 10 a second (%d in a minute)", n);
    NEW(); c = run(&p, &now, 60, 100, 22, 22, &n); CHECK(!c && n > 590 && n <= 601, "V10 and still 10 when the view itself only looks 10 times a second (%d)", n);
    NEW(); run(&p, &now, 60, 0, 160, 160, &n); CHECK(p.down && n > 100, "V11 too slow even then: it goes on slower, and does not stop (%d)", n);
    g_least = 0; n = 0; run(&p, &now, 90, 0, 10, 10, &n); run(&p, &now, 10, 50, 10, 10, &n); CHECK(!p.down, "V12 one plays again, and there is time: all of them");
    struct vis_still q = { { 0, 0 }, 0 }; int pl[2] = { 0, 1 }, w[5]; uint32_t at[2] = { 7, 9 }; now = 100000;
    vis_stands(&q, pl, at, now); w[0] = vis_stands(&q, pl, at, now += 9000); pl[1] = 0; w[1] = vis_stands(&q, pl, at, now += 2900); w[2] = vis_stands(&q, pl, at, now += 200); at[0]++; w[3] = vis_stands(&q, pl, at, now += 50); w[4] = vis_stands(&q, pl, at, now += 3100);
    CHECK(!w[0] && !w[1] && w[2] && !w[3] && w[4], "V13 both stand for 3 s: calm. One plays, or is moved by hand: at once not");

    uint8_t f[VIS_FAVS] = { 1, 2, 3, 4, 5, 6, 7, 8 }, g[VIS_FAVS] = { 0 }; char t[24];
    vis_favs_read("vortex, wormhole ,prism,lizard,nosuch,99,0,hive", f);
    CHECK(f[0] == VIS_VORTEX && f[1] == VIS_WORMHOLE && f[2] == VIS_PRISM && f[3] == VIS_LIZARD && f[4] == 5 && f[5] == 6 && f[6] == 7 && f[7] == VIS_HIVE, "F1 names, spaces, and what is no picture leaves the pad as it was");
    vis_favs_text(f, t); vis_favs_read(t, g); CHECK(!memcmp(f, g, sizeof f), "F2 written and read again: %s", t);
    memset(f, VIS_LIZARD, sizeof f); vis_favs_text(f, t); CHECK(strlen(t) <= 23, "F3 the longest fits into a setting (%u letters)", (unsigned)strlen(t));
    vis_favs_read(",,,,,,,,,,,,", f); vis_favs_read("", f); vis_favs_read("1,2,3,4,5,6,7,8,9,10,11", f); CHECK(f[7] == 8, "F4 too many, empty, only commas");
    srand(9); for (int i = 0; i < 100000; i++) { char s[40]; int k = 0, m = rand() % 39; for (; k < m; k++) s[k] = "0123456789, vortexhiva"[rand() % 22]; s[k] = 0; vis_favs_read(s, f); for (int j = 0; j < VIS_FAVS; j++) if (f[j] <= VIS_AUTO || f[j] >= VIS_SCENES) { CHECK(0, "F5 %s", s); i = 1000000; break; } }
    CHECK(1, "F5 100,000 lines of garbage: always eight pictures");
    printf(g_bad ? "RESULT %d FAILED\n" : "RESULT ALL_PASS\n", g_bad); return g_bad != 0;
}
