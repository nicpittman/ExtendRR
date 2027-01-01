/* harness_sleep.c -- ExtendRR bench: Auto screen off (src/mods/sleep, src/platform/awake.c, rrp_fb1_black). Modes:
 * sleep            the black picture over nothing, the menu, CDJ View, both, and the song list, and each of them back as it was; the player's light and
 *                  timer; a trembling knob; a deck that starts, one that stands in the jog mode CDJ; a message; both SHIFT keys; STOCK and OFF
 * sleep_refused    the player's dimming is another one: black all the same, its light is left alone
 * sleep_power      POWER MANAGEMENT set to 20 MIN from our menu: the time begins, and begins anew before the player switches itself off
 *
 * The player's side: harness_pmwatch.c's two managers, and here what their timers do, by the numbers in rr108.h: a clock that the test can move on, a
 * thread that looks whether the screen saver's time is over, and the light (3 = as set, 6 = dimmed). Included after harness_playerset.c and harness_both.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile uint32_t sl_clock = 5000000; static volatile int sl_light = 3, sl_saver = 1, sl_sets, sl_notes, sl_stop, sl_stops;
static uint32_t sl_rec[64];
static void sl_recording(int on)
{
    static const uint32_t C[][3] = { REC_CODE };
    cv_code(C, sizeof C / sizeof *C);
    sl_rec[0] = WAVW_VPTR; cv_mo[MO_WAVWRITER / 4] = (uint32_t)(uintptr_t)sl_rec;
    ((volatile uint8_t *)sl_rec)[0xb4] = (uint8_t)on;
}
static int64_t sl_now(void) { return ((int64_t)99 << 32) + sl_clock; }
#define SL_START(o)  (*(volatile uint32_t *)((char *)(o) + 0x38))
#define SL_PERIOD(o) (*(volatile int32_t *)((char *)(o) + 0x40))
static volatile int sl_own = 4, sl_step = 4, sl_steps; static void sl_shine(int n) { sl_step = n; sl_steps++; } static int sl_setting(void) { return sl_own; }
static void sl_set(void *o, int on) { (void)o; sl_sets++; sl_light = on ? 6 : 3; }
static void sl_stoptimer(void *t) { sl_stops++; *(volatile int32_t *)((char *)t + 16) = 0; }
static void sl_begin(void *o) { SL_START(o) = sl_clock; SL_PERIOD(o) = 300000; }
static void sl_off(void *o) { if (SL_PERIOD(o) > 0) return; sl_set(o, 0); if (sl_saver && ((uint8_t *)o)[0x5c]) sl_begin(o); }
static void sl_notify(void *pm) { sl_notes++; if (pw_usb_as && *(volatile int32_t *)((char *)pm + 0x58) <= 0) { *(volatile uint32_t *)((char *)pm + 0x50) = sl_clock; *(volatile int32_t *)((char *)pm + 0x58) = 1200000; } }
static int sl_pmkey(void *pm, const uint8_t *k)      /* the power manager hands each key on to the screen saver */
{
    const unsigned op = k[11] & 15; void *o = pw_ssm; (void)pm; g_pm_calls++;
    if (op != 0 && op != 4 && op != 5) return 0;
    if (SL_PERIOD(o) > 0) SL_START(o) = sl_clock; else sl_off(o);
    return 0;
}
static void *sl_player(void *a)
{
    (void)a;
    for (; !sl_stop; usleep(20000)) {
        __atomic_fetch_add(&sl_clock, 20, __ATOMIC_SEQ_CST);
        if (SL_PERIOD(pw_ssm) > 0 && (int32_t)(SL_START(pw_ssm) + (uint32_t)SL_PERIOD(pw_ssm) - sl_clock) <= 0) { SL_PERIOD(pw_ssm) = 0; if (sl_saver) sl_set(pw_ssm, 1); }
    }
    return NULL;
}
static void sl_fn(uint32_t at, const uint32_t *w, int n, uint32_t back, void *to)      /* the function's own first words, what they did taken back, and on to ours */
{
    for (int i = 0; i < n; i++) W32(at + 4 * (uint32_t)i) = w[i];
    W32(at + 4 * (uint32_t)n) = back; W32(at + 4 * (uint32_t)n + 4) = 0xe51ff004u; W32(at + 4 * (uint32_t)n + 8) = (uint32_t)(uintptr_t)to;
    __builtin___clear_cache((char *)(uintptr_t)at, (char *)(uintptr_t)at + 64);
}
/* maps it only where nothing is yet: a page mapped again is empty. The kernel is asked, by a write from there (msync says yes to all of them in the emulator) */
static void sl_page(uintptr_t at) { int p[2]; if (pipe(p)) exit(2); if (write(p[1], (const void *)at, 4) != 4) map_page(at); close(p[0]); close(p[1]); }
static void sl_code(void)                        /* after pw_setup(). Page 0x247000 is there already, with the Mixer's answer in it: a page mapped again is empty */
{
    uint32_t now[6] = { 0xe92d4070, 0xe24dd010, 0xe28dd010, 0xe8bd4070, 0xe51ff004, (uint32_t)(uintptr_t)sl_now };
    sl_page(0x328000); sl_page(0x2da000); sl_page(0x242000); sl_page(0x241000); memcpy((void *)0x3280ec, now, sizeof now); __builtin___clear_cache((char *)0x3280ec, (char *)0x3280ec + sizeof now);
    sl_fn(0x2da7cc, (const uint32_t[]){ 0xe92d40f8, 0xe1a05001, 0xe59f4090 }, 3, 0xe8bd40f8, (void *)sl_set);
    sl_fn(0x242ad4, (const uint32_t[]){ 0xe5903040, 0xe92d4010, 0xe3530000 }, 3, 0xe8bd4010, (void *)sl_off);
    sl_fn(0x24757c, (const uint32_t[]){ 0xe59f3030, 0xe92d4010, 0xe1a04000 }, 3, 0xe8bd4010, (void *)sl_stoptimer);
    sl_fn(0x241df8, (const uint32_t[]){ 0xe92d4038, 0xe1a05000 }, 2, 0xe8bd4038, (void *)sl_notify);
    sl_page(0xfb000); sl_page(0xe0000);      /* the light alone: a function and the table in it, and the setting's. The second page is there already where harness_playerset.c has filled it */
    static const uint32_t SHINE[] = { 0xe92d40f8, 0xe1a04000, 0xe3500007, 0x979ff100, 0xe8bd80f8 }; for (int i = 0; i < 5; i++) W32(0xfb2d4 + 4 * i) = SHINE[i];
    for (int i = 0; i < 8; i++) W32(0xfb2e8 + 4 * i) = 0xfb368;      /* its table: each step goes on at the same place */
    sl_fn(0xfb368, (const uint32_t[]){ 0xe1a05000, 0xe2406001 }, 2, 0xe8bd40f8, (void *)sl_shine); __builtin___clear_cache((char *)0xfb2d4, (char *)0xfb2d4 + 64);
    sl_fn(0xe01bc, (const uint32_t[]){ 0xe59f3018, 0xe5930000 }, 2, 0xe1a00000, (void *)sl_setting); W32(0xe01dc) = 0x187266c;
    W32(0x478e88) = 0x2da7cc; W32(0x24318c + 16) = (uint32_t)(uintptr_t)sl_pmkey; __builtin___clear_cache((char *)0x24318c, (char *)0x24318c + 20);
    sl_begin(pw_ssm);
}
/* a key as the player sees it: one that gets through to it reaches its power manager too */
static int sl_key(unsigned id, unsigned ch, unsigned op, int v)
{
    uint8_t k[24] = { 0 }; const int n = g_onkey_calls;
    mk_key(id, ch, op, v);
    k[11] = (uint8_t)op; if (g_onkey_calls != n) sl_pmkey(NULL, k);
    return g_onkey_calls - n;
}
static int sl_black(void)
{
    static uint16_t px[CV_N]; if (!cv_up()) return 0;
    cv_snap(px); for (int i = 0; i < CV_N; i++) if (px[i]) return 0;
    return 1;
}
static int sl_wait(int black, int ms) { for (int t = 0; t < ms; t += 40) { if (sl_black() == black) return t ? t : 1; cv_play(40); } return 0; }
static int sl_knob = 100;
static int sl_touch(void) { sl_knob = sl_knob == 100 ? 900 : 100; return sl_key(0x4408, 0, 5, sl_knob); }      /* a knob that nothing of ours listens to while a view is up */
static void sl_mode(int d, int mode) { *(uint32_t *)(pw_pl[d] + 0x1cc + 4) = (uint32_t)mode; ((uint8_t *)pw_ssm)[0x5c] = mode == 2; if (mode != 2) SL_PERIOD(pw_ssm) = 0; }
#define SL_CFG "browser = mods\nmenu_rows = on\nscreen_off_minute_ms = 2500\nsaver_time = off\nscreen_off = "
#define SL_PIC "browser = mods\nmenu_rows = on\nscreen_off_minute_ms = 2500\nsaver_time = 2 min\nsaver_picture = "
static int sl_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int)(t.tv_sec % 100000 * 1000 + t.tv_nsec / 1000000); }
static struct { int w, h, x, y, alpha, lit; } sl_was; static uint16_t sl_px[CV_N], sl_px2[CV_N];
static void sl_note(void) { sl_was.w = (int)ffb_var.xres; sl_was.h = (int)ffb_var.yres; sl_was.x = ffb_x; sl_was.y = ffb_y; sl_was.alpha = ffb_alpha; sl_was.lit = !ffb_blank; cv_snap(sl_px); }
static int sl_same(void) { return sl_was.lit == !ffb_blank && (!sl_was.lit || (sl_was.w == (int)ffb_var.xres && sl_was.h == (int)ffb_var.yres && sl_was.x == ffb_x && sl_was.y == ffb_y && sl_was.alpha == ffb_alpha)); }
/* what is up now goes black by itself, and one touch brings it back in its own place. most: so many pixels may have changed by then; -1 = it moves, any */
static void sl_round(const char *what, int most)
{
    char say[200]; int came, back, n = 0; sl_note();
    came = sl_wait(1, 6000); const int light = sl_light, off = SL_PERIOD(pw_ssm) <= 0; cv_play(900); const int stays = sl_black();
    const int got = sl_touch(), t0 = sl_ms(); while (sl_black() && sl_ms() - t0 < 1500) usleep(2000); back = sl_ms() - t0; cv_play(160);
    if (sl_was.lit && most >= 0) { cv_snap(sl_px2); const int all = sl_was.w * sl_was.h; for (int i = 0; i < all; i++) n += sl_px[i] != sl_px2[i]; }
    snprintf(say, sizeof say, "%s: black, and the light goes down", what); CV(came && stays && light == 6 && off, say);
    char px[40] = "nothing of ours was up"; if (sl_was.lit) snprintf(px, sizeof px, most < 0 ? "it moves: pixels not compared" : "%d pixels are others", n);
    snprintf(say, sizeof say, "%s: a touch, and it is back in its place, the light too (%d ms; %s)", what, back, px); CV(got && back < 400 && sl_same() && sl_light == 3 && (most < 0 || n <= most), say);
    if (!came || !stays || light != 6 || !off || !got || back >= 400 || !sl_same() || sl_light != 3) printf("     came %d stays %d light %d/%d off %d got %d back %d; %dx%d at %d,%d alpha %d lit %d, was %dx%d at %d,%d alpha %d lit %d\n", came, stays, light, sl_light, off, got, back,
        (int)ffb_var.xres, (int)ffb_var.yres, ffb_x, ffb_y, ffb_alpha, !ffb_blank, sl_was.w, sl_was.h, sl_was.x, sl_was.y, sl_was.alpha, sl_was.lit);
}
static int sleep_mode(const char *how)
{
    pthread_t th; const int refused = !strcmp(how, "_refused"); fails = 0;
    if (!strcmp(how, "_power")) {
        psm_standins(); pw_setup(); sl_code(); pw_pm[0x58 / 4] = 0;
        SETCFG("rrfx = on\nautoplay = on\nbrowse = off\nsplash = off\nmenu_style = professional\nmenu_rows = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nstock_power_off = allow\n");      /* with BLOCK the row is held off: SP2a */
        if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
        usleep(900000); mk_open();
        const char *const ROW = "Power off by itself";
        int ok = mk_row(PSM_PAGE, ROW); mk_press(0x4206); mk_turn(-1); mk_press(0x4206); usleep(200000);
        CV(ok && PSM_V(14) == 240 && !sl_notes, "SP1 NEVER: the player's own setter, and nothing more");
        ok = mk_row(PSM_PAGE, ROW); mk_press(0x4206); mk_turn(1); mk_press(0x4206); usleep(200000);
        CV(ok && PSM_V(14) == 241 && sl_notes == 1 && pw_pm[0x58 / 4] == 1200000 && ALOG("PLAYERSET POWER MANAGEMENT: the 20 minutes run"), "SP2 20 MIN: the player is asked once more, and the time runs");
        SETKEY("stock_power_off", "block"); usleep(900000); mk_turn(1); mk_turn(-1); ok = mk_row(PSM_PAGE, ROW) && !strcmp(mr.val, "HELD OFF"); mk_press(0x4206);
        CV(ok && !mr.edit && PSM_V(14) == 241 && sl_notes == 1, "SP2a Stock power off BLOCK: the row says HELD OFF, PUSH does nothing, and the player keeps its own 20 MIN");
        { sl_clock += 1100000; const uint32_t now = sl_clock; int i = 0; while (i < 260 && *(volatile uint32_t *)&pw_pm[0x50 / 4] != now) { usleep(100000); i++; }
          CV(i < 260 && ALOG("SLEEP no stick is in: the player would switch itself off after 20 min, ExtendRR keeps it on"), "SP2b 18 minutes later, no stick, no touch: they begin anew, the player stays on"); }
        SETKEY("stock_power_off", "allow"); usleep(900000); mk_turn(1); mk_turn(-1);
        pw_usb_as = 0; pw_pm[0x58 / 4] = 0; mk_row(PSM_PAGE, ROW); mk_press(0x4206); mk_turn(-1); mk_press(0x4206); usleep(200000); mk_row(PSM_PAGE, ROW); mk_press(0x4206); mk_turn(1); mk_press(0x4206); usleep(200000);
        CV(sl_notes == 2 && pw_pm[0x58 / 4] == 0 && ALOG("PLAYERSET POWER MANAGEMENT: the 20 minutes do not run now"), "SP3 a stick is in: the player does not permit it, and the log says so");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
    }
    pf_setup(); cv_setup(); cv_mixer(1); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)cv_getpos); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); pw_setup(); sl_code(); sl_recording(0);
    if (refused) { W32(0x2da7d0) = 0xe1a05002; __builtin___clear_cache((char *)0x2da7cc, (char *)0x2da7dc); }
    cv_cfg("off", SL_CFG "1 min\n"); pthread_create(&th, NULL, sl_player, NULL);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(1000); sl_touch();                   /* the first time it only learns where the knob stands */
    if (refused) {
        CV(sl_wait(1, 7000) && sl_light == 3 && !sl_sets && CV_LOG("AWAKE_REFUSED 0x2da7d0 holds e1a05002, expected e1a05001"), "SO1 the player's dimming is another one: black all the same, its light is not touched, the log names the word");
        sl_touch(); CV(sl_wait(0, 500) && !sl_sets && ffb_blank, "SO2 and a touch brings the screen back"); goto end;
    }
    sl_wait(1, 7000); sl_touch(); cv_play(500);
    sl_round("SO1 nothing of ours on the screen", 0);
    CV(SL_PERIOD(pw_ssm) == 300000, "SO2 and the player's own time runs again");
    {   int got = sl_wait(1, 6000), n = g_onkey_calls; sl_key(0x4101, 1, 0, 0); sl_key(0x4101, 1, 2, 0); CV(got && g_onkey_calls == n + 2 && sl_wait(0, 500), "SO3 PLAY while it is black: the player gets it, and the screen is back");
        got = sl_wait(1, 6000); n = g_onkey_calls; sl_key(0x0401, 1, 0, 0); sl_key(0x0401, 1, 2, 0); CV(got && g_onkey_calls == n + 2 && sl_wait(0, 500), "SO3 REC, the player's WAKE UP button: the same, as without ExtendRR"); }
    mk_open(); cv_play(600); CV(mr.open && !ffb_blank && ffb_var.xres < 800, "SO4 the menu, a box over the player's screen"); sl_round("SO5 the menu", 2000);
    {   char was[32]; mr_read(0); mk_key(0x4206, 1, 4, 1); snprintf(was, sizeof was, "%s", mr.row); CV(mr_read(700) && mr.open && strcmp(was, mr.row), "SO6 and it goes on where it was"); mk_shut(); cv_play(300); CV(ffb_blank, "SO7 and closes"); }
    cv_cfg("double", SL_CFG "1 min\n"); for (int i = 0; i < 5; i++) { cv_play(400); sl_touch(); } CV(cv_up() && !sl_black(), "SO8 CDJ View"); sl_round("SO9 CDJ View", -1); CV(!sl_black(), "SO10 its picture is there");
    mk_open(); cv_play(400); sl_round("SO11 the menu over CDJ View", -1); { static uint16_t a[CV_N], b[CV_N]; cv_snap(a); mk_shut(); cv_play(300); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) > 20000 && cv_up() && !sl_black(), "SO12 it was in the picture, and it closes"); }
    hm_tap(0x0208); cv_play(500); CV(!ffb_blank && ffb_var.xres == 800 && ffb_var.yres < 480, "SO13 our song list, which leaves the player's decks free"); sl_round("SO14 the song list", 4000); hm_tap(0x0208); cv_play(800); CV(cv_up() && !sl_black(), "SO15 closed: CDJ View");
    /* a passive note must not end black; a new interactive view still does */
    CV(sl_wait(1, 6000), "SO16a black before the passive refresh");
    { const struct { int w, h, x, y, alpha; const uint16_t *px; void (*render)(void); const char *name; int quiet; } v = { 792, 24, 4, 456, 255, NULL, NULL, "performance", 1 };
      int (*show)(const void *) = (int (*)(const void *))ar_find("rrp_fb1_show");
      CV(show && show(&v) == 0 && sl_black(), "SO16b a quiet Performance refresh does not wake the black screen"); }
    sl_touch(); cv_play(400); { void (*hide)(void) = (void (*)(void))ar_find("rrp_fb1_hide"); if (hide) hide(); }          /* it was nobody's but this test's */
    /* a view that comes and goes under it */
    cv_cfg("off", SL_CFG "1 min\n"); cv_play(1500); CV(sl_wait(1, 6000), "SO16 black over the player's screen"); cv_cfg("double", SL_CFG "1 min\n"); cv_play(1500); CV(sl_black(), "SO17 CDJ View opens under it, unseen");
    sl_touch(); cv_play(400); CV(cv_up() && !sl_black(), "SO18 a touch: it is there");
    CV(sl_wait(1, 6000), "SO19 black over CDJ View"); cv_cfg("off", SL_CFG "1 min\n"); cv_play(1200); CV(sl_black(), "SO20 CDJ View closes under it, unseen"); sl_touch(); cv_play(400); CV(ffb_blank && ffb_x == 0 && ffb_y == 0, "SO21 a touch: the player's own screen");
    /* what keeps it black, what does not */
    CV(sl_wait(1, 6000), "SO22 black"); int n = sl_sets, dark = 1;
    for (int i = 0; i < 4; i++) { sl_key(0x4408, 0, 5, sl_knob + (i & 1)); if (sl_light != 3) dark = 0; cv_play(1400); if (sl_light != 6 || !sl_black()) dark = 0; }
    CV(dark && sl_sets > n, "SO23 a knob that trembles by one step: the player brings its light back, and it goes down again; the screen stays black");
    sl_mode(0, 1); cv_play(1400); CV(!sl_black() && CV_LOG("SLEEP the screen is back after [0-9]+ s: a deck plays, loads or is held"), "SO24 a deck plays: back"); cv_play(5000); CV(!sl_black(), "SO25 and it stays on while it plays");
    sl_mode(0, 6); CV(sl_wait(1, 7000), "SO26 a deck that stands in the jog mode CDJ does not hold it up"); sl_touch(); cv_play(300); sl_mode(0, 2);
    pw_mx[0x138] = 0; ((uint8_t *)pw_ssm)[0x5c] = 0; cv_play(6000); CV(!sl_black() && CV_LOG("SLEEP stays on: the level lights are on"), "SO27 something is heard at MIC or AUX: it stays on"); pw_mx[0x138] = 1; ((uint8_t *)pw_ssm)[0x5c] = 1;
    CV(sl_wait(1, 7000), "SO28 silent: black"); W32(CV_MSG_STATUS) = 201; cv_play(600); CV(!sl_black(), "SO29 a message of the player's: back"); W32(CV_MSG_STATUS) = 0; cv_play(300);
    CV(sl_wait(1, 7000), "SO30 black"); bs_hold(640); cv_play(1200); CV(!sl_black() && bs_off() == 0, "SO31 both SHIFT keys on the dark screen: back, and the mods stay on"); bs_hold(640); cv_play(1200); CV(!sl_black() && bs_off() == 1, "SO31b held again: all mods are off"); cv_play(6000); CV(!sl_black(), "SO32 and no more of it"); bs_hold(640); cv_play(4000);
    /* the player's own */
    cv_cfg("off", SL_CFG "stock\n"); cv_play(1500); sl_touch(); cv_play(5000); mk_open(); cv_play(400); sl_note(); n = sl_light; sl_clock += 295000; cv_play(400); int before = sl_light; sl_clock += 10000; cv_play(400);
    CV(n == 3 && before == 3 && sl_light == 6 && sl_same() && !sl_black(), "SO33 STOCK: the player's own comes after its 5 minutes and only dims, nothing of ours is changed"); sl_touch(); CV(sl_light == 3, "SO34 and goes with a touch"); mk_shut();
    cv_cfg("off", SL_CFG "off\n"); cv_play(1500); dark = 0; for (int i = 0; i < 8; i++) { sl_clock += 200000; cv_play(1300); dark |= sl_light != 3 || sl_black(); } CV(!dark, "SO35 OFF: 26 minutes, and it never comes");
    cv_cfg("off", SL_CFG "30 min\n"); cv_play(1500); for (int i = 0; i < 4; i++) { sl_clock += 200000; cv_play(1300); dark |= sl_light != 3 || sl_black(); } CV(!dark, "SO36 a time of ours that is longer than the player's: its own does not come before");
    /* a picture first, in its own light */
    cv_cfg("off", SL_PIC "nebula\nsaver_light = 2\nscreen_off = 1 min\n"); cv_play(600); sl_touch(); cv_play(4500); CV(!ffb_blank && ffb_var.xres == 800 && !sl_black() && sl_step == 2 && CV_LOG("SLEEP the screen saver after [0-9]+ s without a touch: nebula, light 2$"), "SO37 the screen saver: a picture of VJ View over everything, and the light at 2");
    { static uint16_t a[CV_N], b[CV_N]; cv_snap(a); cv_play(700); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) > 2000, "SO37 it moves"); }
    CV(sl_wait(1, 8000) && sl_light == 6 && sl_step == 2, "SO38 then black"); sl_touch(); cv_play(700); CV(!sl_black() && ffb_blank && sl_light == 3 && sl_step == 4, "SO38 a touch: the player's own screen, in its own light");
    cv_play(4500); CV(!ffb_blank && sl_step == 2, "SO39 again"); int t0 = sl_ms(); sl_touch(); while ((!ffb_blank || sl_step != 4) && sl_ms() - t0 < 2000) cv_play(20); CV(ffb_blank && sl_step == 4 && sl_ms() - t0 < 900, "SO39 a touch while it is seen: gone, and the light is back");
    /* over our menu and over a list of the player's: ours makes way and is back with the touch */
    mk_open(); { char was[32]; mr_read(0); mk_key(0x4206, 1, 4, 1); mr_read(700); snprintf(was, sizeof was, "%s", mr.row); cv_play(5500);
      CV(!ffb_blank && ffb_var.xres == 800 && ffb_var.yres == 480 && sl_step == 2 && CV_LOG("MENU_CLOSED \\(the screen saver\\)"), "SO41 the menu is open: it makes way, and the picture is there"); cv_snap(sl_px); cv_play(700); cv_snap(sl_px2); CV(cv_differ(sl_px, sl_px2, 0, 0, 800, 480, 1) > 2000, "SO41 it moves");
      sl_touch(); cv_play(1500); mr_read(0); CV(mr.open && !strcmp(was, mr.row) && sl_step == 4, "SO42 a touch: the menu is back on its row, in its own light");
      sl_touch(); cv_play(5500); CV(sl_wait(1, 8000), "SO43 and from there to black"); cv_play(900); CV(sl_black(), "SO43 the menu does not come back under it"); sl_touch(); cv_play(1500); mr_read(0); CV(mr.open && !sl_black(), "SO44 with the touch it does"); mk_shut(); }
    hm_go(2, 0); sl_touch(); cv_play(5500); CV(hm_at() == 2 && !ffb_blank && ffb_var.xres == 800 && sl_step == 2, "SO45 a list of the player's: the picture lies over it"); sl_touch(); cv_play(700); CV(ffb_blank && hm_at() == 2 && sl_step == 4, "SO46 a touch: the list, where it was"); hm_go(1, 0);
    /* the lamps, with the black screen */
    sl_page(0x2b6000); W32(LEDSTAT_UPDATE_SITE) = 0xeb000083; __builtin___clear_cache((char *)LEDSTAT_UPDATE_SITE, (char *)LEDSTAT_UPDATE_SITE + 4);
    cv_cfg("off", SL_CFG "1 min\ncustom_sleep = at once\n"); cv_play(1500); sl_touch(); CV(sl_wait(1, 7000), "SO47 black"); cv_play(1500);
    CV(W32(LEDSTAT_UPDATE_SITE) != 0xeb000083 && CV_LOG("SLEEP ExtendRR sleep: picture work and lights dark, REC lit"), "SO47 AT ONCE: the lamps go with it"); sl_touch(); cv_play(600); CV(!sl_black() && CV_LOG("SLEEP ExtendRR sleep ends"), "SO48 a touch: both are back");
end:
    sl_stop = 1; pthread_join(th, NULL); CV(sh_n("CRASH|SIGSEGV") == 0, "SO40 nothing crashed");
    system("grep -E 'SLEEP|AWAKE' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
