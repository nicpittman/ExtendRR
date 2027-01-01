/* harness_screenrest.c -- ExtendRR bench: the player's screen is not put together while ours covers it (src/platform/screenrest.c), modes
 * `screenrest`, `screenrest_waves` (the waveforms rest too, stockrest.c) and `screenrest_refused`; and the player's screen task for the
 * splash modes. Uses harness_rest.c's code words and harness_both.c's helpers, included before it.
 *
 * wu_gui is the player's screen task: 20 times a second it draws into its windows (48 rows stand for the 480 lines; a row holds the number
 * of the round that drew it) and then goes through the real call of the update. The stand-in for that copies the box round all that changed
 * into the picture memory, slowly, as the player's does. At the moment our plane goes dark wu_look() compares the two: that is what
 * somebody in front of the player sees. The windows are the picture that was never paused.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
enum { WU_ROWS = 48, WU_W0 = 20, WU_W1 = 36 };        /* the waveforms have rows 20 to 35 */
static volatile int wu_win[WU_ROWS], wu_fb[WU_ROWS], wu_n, wu_upds, wu_bad, wu_stop, wu_top = WU_ROWS, wu_bot;
static volatile int wu_gone, wu_ok = 1, wu_age;            /* how often the plane went dark; each time the picture under it was whole and of now; the oldest, in rounds */
static volatile int wu_c_rounds, wu_c_upds;            /* rounds, and those with an update, while the curtain had the plane */
static int (*wu_curtain)(void);
static pthread_mutex_t wu_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_t wu_th;
static void wu_put(int a, int b, int v) { for (int i = a; i < b; i++) wu_win[i] = v; if (a < wu_top) wu_top = a; if (b > wu_bot) wu_bot = b; }
static int wu_draw(void) { usleep(5000); wu_put(WU_W0, WU_W1, wu_n); W32(0x171ae70 + 0xb8) = 0x1234; return 0; }
static int wu_destroy(void *w) { wu_bad += w != (void *)0x1234; wu_put(WU_W0, WU_W1, 0); return 0; }
static volatile long wu_at;                            /* when the last update began (ms) */
static long wu_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }
static void wu_update(uint32_t r0)
{
    wu_bad += r0 != 0; wu_upds++; wu_at = wu_ms();
    for (int i = wu_top; i < wu_bot; i++) { wu_fb[i] = wu_win[i]; if (i % 8 == 0) usleep(1000); }
    wu_top = WU_ROWS; wu_bot = 0;
}
static void *wu_gui(void *a)
{
    (void)a;
    while (!wu_stop) {
        pthread_mutex_lock(&wu_mx);
        const int u = wu_upds, c = wu_curtain && wu_curtain();
        wu_n++; wu_put(0, 1, wu_n);                    /* the time */
        if (wu_n % 37 == 0) wu_put(1, 10, wu_n);       /* a title */
        if (wu_n % 90 == 0) wu_put(WU_W1, WU_ROWS, wu_n);
        ((void (*)(void))(uintptr_t)0x1f7050)(); ((void (*)(void))(uintptr_t)0x145b4c)();
        if (c && wu_curtain()) { wu_c_rounds++; wu_c_upds += wu_upds > u; }
        pthread_mutex_unlock(&wu_mx);
        usleep(30000);
    }
    return NULL;
}
static int wu_look(int *age)                           /* the picture memory: is every row there, and not older than two rounds? */
{
    int ok = 1; *age = wu_n - wu_fb[0];
    for (int i = 0; i < WU_ROWS; i++) if (i >= WU_W0 && i < WU_W1 ? !wu_fb[i] || wu_n - wu_fb[i] > 2 : wu_fb[i] != wu_win[i] && wu_n - wu_win[i] > 1) ok = 0;
    return ok && *age <= 2;
}
static void (*wu_next)(int lit);                       /* who else wants to know (harness_splash.c) */
static void wu_note(int lit) { int age; if (wu_next) wu_next(lit); if (lit) return; if (!wu_look(&age)) wu_ok = 0; if (age > wu_age) wu_age = age; wu_gone++; }
static void wu_code(int refused)                       /* after pf_setup() and rs_code() */
{
    stub(0x1f7f00, wu_draw); stub(0x1572c8, wu_destroy); stub(0x15736c, wu_update);
    if (refused) W32(0x15ad40) ^= 1;
}
static void wu_start(void) { pthread_create(&wu_th, NULL, wu_gui, NULL); }
static void wu_end(void) { wu_stop = 1; pthread_join(wu_th, NULL); }
static int wu_whole(void) { pthread_mutex_lock(&wu_mx); int ok = 1; for (int i = 0; i < WU_ROWS; i++) ok &= wu_fb[i] == wu_win[i]; ok &= wu_win[WU_W0] == wu_n; pthread_mutex_unlock(&wu_mx); return ok; }      /* as if it had never been paused */
static int wu_rests(void) { int n = wu_n, u = wu_upds; cv_play(3000); n = wu_n - n; u = wu_upds - u; if (u < 2 || u > 4 || n < 30) printf("     %d rounds, %d updates\n", n, u); return u >= 2 && u <= 4 && n >= 30; }      /* one a second goes on */
static int wu_draws(void) { int n = wu_n, u = wu_upds; cv_play(500); return wu_upds - u >= wu_n - n - 1 && wu_n - n > 4; }
static void wu_mark(void) { wu_gone = wu_age = 0; wu_ok = 1; }
static void wu_way(const char *what, int ms)           /* ours goes: what is there at that moment, and a little later */
{
    char say[160];
    for (int i = 0; i < ms && (!wu_gone || cv_up()); i++) usleep(1000);
    const int gone = wu_gone && !cv_up(), ok = wu_ok, age = wu_age; cv_play(300);
    snprintf(say, sizeof say, "%s: the player's screen under it is whole at that moment (%d round%s old), and after it as if never paused", what, age, age == 1 ? "" : "s");
    CV(gone && ok && wu_whole() && wu_draws(), say);
}
static void wu_again(const char *what) { char say[120]; cv_play(900); const int up = cv_up(); snprintf(say, sizeof say, "%s: ours is back, and it rests", what); CV(up && wu_rests(), say); }

static int screenrest_mode(const char *how)
{
    const int refused = !strcmp(how, "_refused"), waves = !strcmp(how, "_waves");
    char on[120], off[120]; snprintf(on, sizeof on, "browser = mods\nstock_covered = %s\nscreen_rest = on\n", waves ? "rest" : "keep drawing"); snprintf(off, sizeof off, "browser = mods\nstock_covered = %s\nscreen_rest = off\n", waves ? "rest" : "keep drawing");
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)cv_getpos); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); rs_code(0); wu_code(refused);
    cv_cfg("double", off); const uint32_t site = W32(0x145b54);
    wu_start();
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    ffb_note = wu_note; cv_play(6500);
    CV(cv_up() && wu_draws() && W32(0x145b54) == site && !CV_LOG("SCREEN_REST on"), "SC1 OFF: covered, and the player goes on as ever; its code is as it was");
    cv_cfg("double", on); cv_play(1500);
    if (refused) {
        CV(wu_draws() && W32(0x145b54) == site && CV_LOG("SCREEN_REST_REFUSED 0x15ad40 holds e5853035, expected e5853034"), "SC2 the player's code is another: refused with the address, it goes on as ever");
        goto end;
    }
    CV(W32(0x145b54) != site && wu_rests(), "SC2 ON, live: covered, and one update a second is left of twenty");
    cv_menu(); cv_play(500); CV(wu_rests(), "SC3 the MODS menu over CDJ View: it rests on"); cv_back(); cv_play(400);
    wu_mark(); sh_down(); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); wu_way("SC4 SHIFT + BACK", 1500); sh_up();
    cv_shift_browse(); wu_again("SC5 the view again");
    wu_mark(); W32(MSG_STATUS) = 201; wu_way("SC6 a warning of the player's", 1500); W32(MSG_STATUS) = 0; cv_play(500); wu_again("SC7 it is over");
    wu_mark(); hm_tap(0x0208); wu_way("SC8 our song list, which leaves a part free", 1500); hm_tap(0x0208); wu_again("SC9 the list closed");
    wu_mark(); bs_hold(640); wu_way("SC10 both SHIFT keys", 1500); CV(bs_off() == 1, "SC11 all mods are off"); cv_play(4000); bs_hold(640); cv_play(3600); wu_again("SC12 and on again");
    wu_mark(); cv_stall = 1; cv_play(200); wu_way("SC13 the view's thread hangs, and ours is taken away", 4000); cv_stall = 0; cv_play(700); wu_again("SC14 it goes on");
    wu_mark(); cv_cfg("off", on); wu_way("SC15 the setting Main screen: STOCK", 4000);
    {   char full[200]; snprintf(full, sizeof full, "%smenu_size = full screen\nmenu_style = professional\n", on); cv_cfg("off", full); cv_play(1500);
        cv_menu(); cv_play(800); printf("     the menu: %u x %u at %d,%d, alpha %d\n", ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_alpha); CV(cv_up() && wu_rests(), "SC16 the full-screen menu over the player's screen: it rests"); wu_mark(); cv_back(); wu_way("SC17 BACK out of it", 1500); }
    cv_cfg("double", on); cv_play(1500); wu_again("SC18 CDJ View");
    /* the way out that waits for nobody: a second old at most, and whole in no time */
    {   void (*dark)(void) = (void (*)(void))ar_find("rrp_fb1_dark"); long worst = 0; int late = 0; char say[160];
        for (int i = 0; dark && i < 6; i++) {
            cv_play(1100 + i * 170); if (!cv_up()) late = 99; cv_stall = 1; cv_play(60); dark(); const long age = wu_ms() - wu_at; if (age > worst) worst = age;
            int ms = 0; for (int a; ms < 400 && !wu_look(&a); ms++) usleep(1000);
            if (ms > late) late = ms;
            cv_stall = 0; cv_play(700);
        }
        snprintf(say, sizeof say, "SC19 the plane goes dark without waiting: the screen is %ld ms old at most, and whole after %d ms at most", worst, late); CV(dark && worst > 300 && worst <= 1150 && late < 160, say); }
    wu_again("SC20 lit again");
    cv_cfg("double", off); cv_play(1500); CV(cv_up() && wu_draws(), "SC21 OFF, live and covered: it goes on as ever");
    CV(CV_LOG("SCREEN_REST it rests[.] So far [0-9]+ updates left out, [0-9]+ made under the cover, one takes [0-9.]+ ms: [0-9]+ s of processor 1 saved") && CV_LOG("SCREEN_REST off"), "SC22 the log has how often and how much");
    CV(wu_bad == 0, "SC23 the player's own words went through as they were");
end:
    wu_end(); CV(sh_n("CRASH|SIGSEGV") == 0, "SC30 nothing crashed");
    system("grep -E 'SCREEN_REST|BOTH_SHIFT|CDJVIEW_STALLED' /dev/shm/extendrr/extendrr.log | tail -24 | cut -c1-200");
    return fails != 0;
}
