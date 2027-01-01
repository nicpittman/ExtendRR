/* host_decks_views.h -- ExtendRR, part of host_decks_test.c: how many pictures CDJ View draws beside an extra deck (xd_power.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int views_run(int is, const int *rest, int n, int secs, int *turns)      /* so many seconds, the numbers again and again; -> the last answer */
{
    int calm = 0; *turns = 0;
    for (int i = 0; i < secs; i++) { int w = is; is = xd_power_short(is, rest[i % n], &calm); *turns += w != is; }
    return is;
}
static void views(void)
{
    int t, calm = 0;
    CHECK(xrr_xd_short(), "D14 nothing measured yet: half of the pictures");
    CHECK(xd_power_short(1, 500, &calm) && xd_power_short(1, 500, &calm) && !xd_power_short(1, 500, &calm), "D14 enough for three seconds in a row: all of them");
    CHECK(!views_run(0, (const int[]){ 450, 580, 260 }, 3, 60, &t) && !t, "D14 what was measured with Deck 3 on the player, 450 to 580: all of them, all the time");
    CHECK(xd_power_short(0, 140, &calm) && !calm, "D14 the core is short: half, in the same second");
    CHECK(!views_run(0, (const int[]){ 160, 240 }, 2, 60, &t) && !t && views_run(1, (const int[]){ 160, 240 }, 2, 60, &t) && !t, "D14 between the two lines it stays as it is");
    CHECK(views_run(0, (const int[]){ 140, 260, 260, 140 }, 4, 60, &t) && t == 1, "D14 up and down about both lines: one change in a minute, no flicker");
    g_short = 0; g_short_at = xrr_now_ms(); int now = xrr_xd_short(); g_short_at -= 3100; CHECK(!now && xrr_xd_short(), "D14 nobody has measured for three seconds: half");
    g_short = 1;
}
