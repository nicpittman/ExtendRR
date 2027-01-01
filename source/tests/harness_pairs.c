/* harness_pairs.c -- ExtendRR bench: everything together with everything else, on one screen. Modes:
 * pairs          Deck 3 off: each view with each thing that can lie over it, and from each view to each other one
 * pairs_deck3    the same with Deck 3 on
 * pairs_random   any of it in any order, the same order each time (PAIRS_SEED=<number> takes another one)
 * Included by harness.c last: the player is harness_deckc.c's, with the keys of harness_home.c, the pads and lights of harness_samples.c and
 * the effects of harness_onepress.c.
 *
 * 25 December, on a unit: Deck 3 in VJ View, and the whole screen flashed until the power was off. Each part had been tested alone. So
 * after each step here, whatever it was:
 *   the plane lies inside the screen, and is as wide as the display unit can take (harness.c's driver looks at that)
 *   nobody lights it more than twice within 300 ms, and nobody at all once it has settled: that is two owners in turn. In any order, where the
 *   next key comes 60 ms after the last, three things may well follow each other: there it is the same two places in turn, twice within a second
 *   what should be there is there, and the picture moves; where nobody wants the plane it is dark
 *   the player's own screen under ours was whole each time it could be seen, though it rests while it is covered (harness_savings.c)
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define PP_MORE "splash = off\nshift_help = off\ntips = off\nfxeq = on\nbrowser = mods\nscreen_keys = extendrr\nslip = off\nstems = off\ndeckc_gap = 900000\ndeckc_left = 500\ndeckc = off\n" \
                "groove = on\ngroove_limit = 100000\nsample_pad = on\nfx_page = on\nview_exit = off\n" SV_MORE
enum { PP_STOCK, PP_SINGLE, PP_DOUBLE, PP_STACKED, PP_VERTICAL, PP_VJ, PP_VIEWS };
static const char *const PP_VIEW[PP_VIEWS] = { "stock", "SINGLE", "DOUBLE", "STACKED", "VERTICAL", "VJ View" }, *const PP_LAYOUT[PP_VIEWS] = { "", "single", "double", "stacked", "vertical", "" };
enum { PP_LIST, PP_MENU, PP_FX, PP_INFO, PP_GROOVE, PP_PADS, PP_THINGS };
static const char *const PP_THING[PP_THINGS] = { "the song list", "the menu", "the FX page", "INFO", "the Groovebox", "the sample pads" };

/* ---- who lights the plane, and when ---- */
static struct { long at; int lit, w, h, x, y; } pp_ev[4096];
static volatile int pp_n, pp_out;
static void pp_note(int lit)
{
    int i = __atomic_fetch_add(&pp_n, 1, __ATOMIC_ACQ_REL) & 4095;
    pp_ev[i].at = hms(); pp_ev[i].lit = lit; pp_ev[i].w = (int)ffb_var.xres; pp_ev[i].h = (int)ffb_var.yres; pp_ev[i].x = ffb_x; pp_ev[i].y = ffb_y;
    if (lit && (ffb_x < 0 || ffb_y < 0 || ffb_x + (int)ffb_var.xres > 800 || ffb_y + (int)ffb_var.yres > 480)) pp_out++;
}
static int pp_bad, pp_steps, pp_any;
static void pp_tell(const char *step, const char *what)
{
    printf("     %s: %s; the plane is %ux%u at %d,%d, %s\n", step, what, ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_blank == FB_BLANK_UNBLANK ? "lit" : "dark");
    for (int i = pp_n - 8 < 0 ? 0 : pp_n - 8; i < pp_n; i++) printf("       %ld %s %dx%d at %d,%d\n", pp_ev[i & 4095].at, pp_ev[i & 4095].lit ? "lit " : "dark", pp_ev[i & 4095].w, pp_ev[i & 4095].h, pp_ev[i & 4095].x, pp_ev[i & 4095].y);
    if (!pp_bad) {
        /* Keep the transition that caused the first failure, even if later
         * checks see the same stale screen. The log tail alone loses it. */
        system("wc -c /dev/shm/extendrr/extendrr.log; "
               "grep -aE 'BOTH_SHIFT|DECKC (on|off|STOPPED|refused)|MODULE (menu|browse|deckc|cdjview)|"
               "STOCK_SCREEN|CDJVIEW_SET|CDJVIEW_HIDDEN|BRW_FALLBACK|MENU_RELEASED|POLL_|LOG_|"
               "STALLED|FELL|VISIT |SLEEP |SETTINGS_CHANGED|MENU_KEY|GROOVEBOX OFF' "
               "/dev/shm/extendrr/extendrr.log | tail -45 | cut -c1-170");
    }
    fflush(stdout);
    pp_bad++;
}
/* after a step: ms for what it does, then a while in which nobody has a reason to light the plane */
static int pp_quiet(const char *step, int ms)
{
    static int from; int ok = 1, out = pp_out, last[3] = { 0 }; char t[120];
    pp_steps++; cv_play(ms); const int n = pp_n; cv_play(500);
    if (pp_any) {
        int k = 0; struct { long at; int w, h, x, y; } l[4];
        for (int i = from; i < pp_n; i++) if (pp_ev[i & 4095].lit) {
            memmove(l, l + 1, 3 * sizeof *l); l[3].at = pp_ev[i & 4095].at; l[3].w = pp_ev[i & 4095].w; l[3].h = pp_ev[i & 4095].h; l[3].x = pp_ev[i & 4095].x; l[3].y = pp_ev[i & 4095].y;
            if (++k >= 4 && l[3].at - l[0].at < 1000 && !memcmp(&l[0].w, &l[2].w, 4 * sizeof(int)) && !memcmp(&l[1].w, &l[3].w, 4 * sizeof(int))) { snprintf(t, sizeof t, "two in turn, twice within %ld ms", l[3].at - l[0].at); pp_tell(step, t); ok = 0; break; }
        }
    } else
    for (int i = from; i < pp_n; i++) if (pp_ev[i & 4095].lit) {
        if (last[2] && pp_ev[i & 4095].at - last[1] < 300) { snprintf(t, sizeof t, "lit three times within %ld ms", pp_ev[i & 4095].at - last[1]); pp_tell(step, t); ok = 0; break; }
        last[0]++; last[2] = last[1]; last[1] = (int)pp_ev[i & 4095].at; if (last[0] < 2) last[2] = 0;
    }
    int late = 0; for (int i = n; i < pp_n; i++) late += pp_ev[i & 4095].lit;
    if (ok && late > 1) { snprintf(t, sizeof t, "it had settled, and is lit %d times more", late); pp_tell(step, t); ok = 0; }
    static int told_out; if (pp_out != out || pp_out > told_out) { told_out = pp_out; pp_tell(step, "outside the screen"); ok = 0; }
    if (!sv_step()) { snprintf(t, sizeof t, "the player's screen came back old or half drawn, %d rounds", wu_age); pp_tell(step, t); ok = 0; }
    from = pp_n; return ok;
}

/* ---- what should be there ---- */
static int pp_view, pp_deck3, pp_groove = 1, pp_plays;      /* plays: the Groovebox was opened, and goes on after BACK: one line at the foot of the stock screen */
static int pp_said(const char *line)      /* the layout set last is this one */
{ char c[240]; snprintf(c, sizeof c, "grep -a -E 'CDJVIEW_SET ' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q -- ' %s'", line); return !system(c); }
/* A busy computer: SINGLE stood for 480 ms here when Deck 3 came, on the player the longest picture of that moment took 52 ms (log of test14). So up to
 * this long is told and passes; longer is a picture that hangs. */
enum { PP_STILL_MOST = 1000 };
static int pp_still, pp_still_most; static char pp_still_at[160];      /* how long the picture stood before it moved, ms of the song: this time, and the longest of the run */
static int pp_moves(void)      /* pixels that changed within 360 ms, as before; when none did, how long it takes until some do is measured and told */
{
    static uint16_t a[CV_N], b[CV_N]; cv_snap(a); cv_play(360); cv_snap(b); int px = cv_differ(a, b, 0, 0, 800, 480, 1); pp_still = 360;
    if (px < 200) for (int n; pp_still < 6000; ) { cv_play(120); pp_still += 120; cv_snap(b); if ((n = cv_differ(a, b, 0, 0, 800, 480, 1)) >= 200) break; }
    return px;
}
static int pp_strip(void) { return ffb_blank == FB_BLANK_UNBLANK && (ffb_var.yres < 190 || (ffb_var.xres == 800 && ffb_var.yres == 480 && ffb_key)); }      /* deck 3 in the place of deck 1, see-through where the player is; or its line, or a message there */
static int pp_base(const char *step)       /* nothing of ours lies over it: the view alone. Waits for what goes by itself */
{
    const char *want = pp_view == PP_STOCK ? pp_deck3 ? "deck 3 on the stock screen" : "the stock screen and nothing else" : PP_VIEW[pp_view]; char t[160]; int ok = 0;
    for (int ms = 0; ms < 7000 && !ok; ms += 250) {
        ok = pp_view != PP_STOCK ? cv_up() : pp_deck3 ? pp_strip() : ffb_blank != FB_BLANK_UNBLANK || (pp_plays && ffb_var.yres == 22);
        if (!ok) cv_play(250);
    }
    if (ok && pp_view != PP_STOCK) { int px = pp_moves(); if (px < 200) { snprintf(t, sizeof t, "%s stands still, %d pixels, for %s%d ms", want, px, pp_still >= 6000 ? "more than " : "", pp_still); if (pp_still > pp_still_most) { pp_still_most = pp_still; snprintf(pp_still_at, sizeof pp_still_at, "%s", step); } if (pp_still <= PP_STILL_MOST) printf("INFO %s: %s\n", step, t); else { pp_tell(step, t); return 0; } } }
    /* in any order TRACK MARK and PUSH may have chosen another layout by hand: then any of the four is right, only VJ View is not */
    int is = pp_said(pp_view == PP_VJ ? "visualiser" : PP_LAYOUT[pp_view]);
    for (int v = PP_STOCK + 1; !is && pp_any && pp_view != PP_VJ && v < PP_VJ; v++) is = pp_said(PP_LAYOUT[v]);
    if (ok && pp_view != PP_STOCK && !is) { snprintf(t, sizeof t, "it is not %s", want); pp_tell(step, t); return 0; }
    if (!ok) { snprintf(t, sizeof t, "not there: %s", want); pp_tell(step, t); }
    return ok;
}

/* ---- the steps ---- */
static void pp_set(const char *key, const char *val) { SETKEY(key, val); }
static void pp_to(int view)
{
    if (view && view != PP_VJ) pp_set("cdjview_layout", PP_LAYOUT[view]);
    pp_set("view", view == PP_STOCK ? "player" : view == PP_VJ ? "vj view" : "cdj view"); pp_view = view;
}
static void pp_song3(void)                 /* a song on deck 3, from the player's own list, and PLAY */
{
    W32(UI_BROWSE) = UIB_MODE_LIST; cv_screen(1, 0); cv_play(400); dq_tap(0x4310, 2, 1); W32(UI_BROWSE) = UIB_MODE_PLAY; cv_screen(0, 0);
    dt_wait("DECKC song: [0-9]+ beats", 8000); cv_play(600); dq_tap(0x4101, 1, 0);
}
static void pp_d3(int on) { pp_set("deckc", on ? "mix" : "off"); pp_deck3 = on; if (on) pp_groove = 0; }
static void pp_long(unsigned id, unsigned ch, int ms) { mk_key(id, ch, 0, 0); cv_play(ms); mk_key(id, ch, 2, 0); }
static void pp_key(int thing)              /* the button that opens it, and closes it */
{
    if (thing == PP_LIST) hm_tap(0x0208);
    if (thing == PP_MENU) hm_tap(0x020a);
    if (thing == PP_FX) { mk_key(0x4491, 0, 0, 0); mk_key(0x4492, 0, 0, 0); cv_play(700); mk_key(0x4491, 0, 2, 0); mk_key(0x4492, 0, 2, 0); }
    if (thing == PP_INFO) hm_tap(0x0205);
    if (thing == PP_GROOVE) { pp_long(0x4115, 1, 800); pp_plays = 1; }
    if (thing == PP_PADS) pp_long(0x4112, 1, 700);
}
static void pp_leave(int thing)            /* the same button; for these two it only hides it, or is the pads' own again */
{
    if (thing == PP_GROOVE) { dq_tap(0x4207, 0, 1); return; }
    if (thing == PP_PADS) { mk_key(0x4112, 1, 0, 0); mk_key(0x4112, 1, 2, 0); return; }
    pp_key(thing);
}
static uint16_t pp_a[CV_N], pp_b[CV_N];
static int pp_there(const char *step)      /* something is over the view: the picture is another one than before */
{
    cv_snap(pp_b); int n = cv_differ(pp_a, pp_b, 0, 0, 800, 480, 1), lit = ffb_blank == FB_BLANK_UNBLANK;
    if (!lit || n < 2500) { char t[80]; snprintf(t, sizeof t, "it is not there, %d pixels are others", n); pp_tell(step, t); return 0; }
    return 1;
}
static int pp_over(int thing)              /* open, look, close, look */
{
    char s[160]; int ok = 1;
    if (thing == PP_GROOVE && pp_deck3) return 1;                /* one of the two (groove.c); pairs_random goes from one to the other */
    if (thing == PP_INFO && pp_view == PP_STOCK) return 1;       /* the player's own there: nothing of ours to show */
    cv_snap(pp_a); if (ffb_blank != FB_BLANK_UNBLANK) memset(pp_a, 0, sizeof pp_a);
    snprintf(s, sizeof s, "%s%s: %s opens", PP_VIEW[pp_view], pp_deck3 ? ", Deck 3" : "", PP_THING[thing]); pp_key(thing); ok &= pp_quiet(s, 700); ok &= pp_there(s);
    snprintf(s, sizeof s, "%s%s: %s closes", PP_VIEW[pp_view], pp_deck3 ? ", Deck 3" : "", PP_THING[thing]); pp_leave(thing); ok &= pp_quiet(s, 700); ok &= pp_base(s);
    return ok;
}
static int pp_mods(const char *from)       /* both SHIFT: all mods off, the plane is dark once the box is gone; again: as before */
{
    char s[160]; int ok = 1;
    const int off = bs_off(), on = bs_on();
    snprintf(s, sizeof s, "%s: all mods off", from); bs_hold(640); ok &= pp_quiet(s, 600); cv_play(4000);
    if (ffb_blank == FB_BLANK_UNBLANK) { pp_tell(s, "the plane is lit"); ok = 0; }
    if (bs_off() != off + 1) { pp_tell(s, "missing All mods OFF transition"); ok = 0; }
    if (!sv_stock()) { pp_tell(s, "a saving goes on"); ok = 0; }
    snprintf(s, sizeof s, "%s: all mods on again", from); bs_hold(640); ok &= pp_quiet(s, 1500);
    if (bs_on() != on + 1) { pp_tell(s, "missing All mods ON transition"); ok = 0; }
    ok &= pp_base(s);
    return ok;
}

/* SHIFT + CUE/LOOP CALL < is the FX page and SHIFT + > the Groovebox, the same again takes it off the screen; without SHIFT both are the
 * player's. In a loop as out of one. From CDJ View, with nothing over it */
static void pp_call(void)
{
    static const struct { unsigned id; int thing; } K[] = { { 0x4323, PP_FX }, { 0x4322, PP_GROOVE } }; char s[160]; uint8_t *f = (uint8_t *)cv_stat[0] + PS_FLAGS + 1; const uint8_t was = *f;
    for (int loop = 0; loop < 2; loop++) {
        *f = (uint8_t)(loop ? was | PS_LOOP_BIT : was & ~PS_LOOP_BIT); cv_play(300);
        for (int k = 0; k < 2; k++) {
            const char *name = k ? "CALL >" : "CALL <", *in = loop ? "in a loop" : "no loop";
            snprintf(s, sizeof s, "PP5 %s, %s, without SHIFT: the player's, and nothing of ours opens", name, in);
            int n = dq_tap(K[k].id, 1, 0), ok = n == 2; cv_play(700); ok &= pp_base(s); CV(ok, s);
            cv_snap(pp_a); snprintf(s, sizeof s, "PP5 SHIFT + %s, %s: %s, and the player gets nothing", name, in, PP_THING[K[k].thing]);
            n = dq_tap(K[k].id, 1, 1); ok = !n; ok &= pp_quiet(s, 700); ok &= pp_there(s); if (K[k].thing == PP_GROOVE) pp_plays = 1; CV(ok, s);
            snprintf(s, sizeof s, "PP5 SHIFT + %s again, %s: %s is gone", name, in, PP_THING[K[k].thing]);
            n = dq_tap(K[k].id, 1, 1); ok = !n; ok &= pp_quiet(s, 700); ok &= pp_base(s); CV(ok, s);
        }
    }
    *f = was; pp_set("call_keys", "stock"); cv_play(900);
    int n = dq_tap(0x4323, 1, 1) + dq_tap(0x4322, 1, 1); cv_play(700); CV(n == 4 && pp_base("call_keys = stock"), "PP6 call_keys = stock: with SHIFT too both are the player's");
    pp_set("call_keys", "extendrr"); cv_play(900); pp_quiet("call_keys", 300);
}

#include <signal.h>
static void pp_segv(int s, siginfo_t *i, void *u) { char t[80]; int n = snprintf(t, sizeof t, "FAIL the bench's player: signal %d at %lx\n", s, (unsigned long)(uintptr_t)i->si_addr); (void)u; if (write(1, t, (size_t)n)) {} _exit(2); }
static void pp_stock(void)                 /* hm_stock's, on pages that are in use already */
{
    static const uintptr_t PAGE[] = { 0xeb000, 0x196000, 0x12e000, 0x1e29000, UI_BROWSE, FLG_UI_EVENT };
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) dq_page(PAGE[i]);
    cv_words(0xeb0d4, 3, (const uint32_t[])UI_MODE_CODE); cv_words(0x1965cc, 9, (const uint32_t[])UI_TASK_HOME_CODE); cv_words(0x12ede0, 5, (const uint32_t[])SET_FLG_CODE);
    cv_words(0x12ede0 + 20, 4, (const uint32_t[]){ 0xe59fc004, 0xe12fff3c, 0xe8bd8008, (uint32_t)(uintptr_t)hm_set });
    __builtin___clear_cache((char *)0x12ede0, (char *)0x12ee10); W32(FLG_UI_EVENT) = 7; g_onkey_extra = hm_key; hm_go(1, 0);
}
static void pp_player(void)
{
    struct sigaction sa = { .sa_sigaction = pp_segv, .sa_flags = SA_SIGINFO }; sigaction(SIGSEGV, &sa, NULL);
    static const uint32_t FX[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
        { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } }, SW[][2] = SMP_WORDS;
    static uint32_t objs[2]; unsigned i;
    pr_sites(); dq_player(); pp_stock(); dv_effects();
    for (i = 0; i < sizeof FX / sizeof *FX; i++) { dq_page(FX[i][0]); W32(FX[i][0]) = FX[i][1]; }
    dq_page(0x4d144); stub(0x4d144, s_rs_getvalid); dq_page(0x4a698); stub(0x4a698, s_rs_getsel); W32(0x4a698 + 8) = 0xe5940000u; W32(0x4a698 + 12) = 0xe3500000u;
    dq_page(0x10d64c8); W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000; for (i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100;
    fm_obj[0] = 0x3ca8f8 + 8; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3; ((uint8_t *)fm_mgr)[156] = 1; fm_mi()[60] = 1; fm_level(1.f); fm_on(0); dq_page(0x4b4e0); dq_page(0x4a740); fm_players(); dq_page(0x2bfa34); stub(0x2bfa34, fm_switch);
    /* the pads */
    dq_page(0x76298); W32(0x55158) = 0xeb00844eu; { uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); }
    for (i = 0; i < sizeof SW / sizeof *SW; i++) { dq_page(SW[i][0]); W32(SW[i][0]) = SW[i][1]; }
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
    { uint32_t *rcp = (uint32_t *)(uintptr_t)W32(0x187266c); for (int d = 0; d < 2; d++) { objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; SC_MODE(d) = 0; } rcp[0x3c / 4] = (uint32_t)(uintptr_t)objs; rcp[0x44 / 4] = 5; }
    sm_files(); system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt");
    /* both decks play CDJ View's songs, the PLAY screen is up */
    for (int d = 0; d < 2; d++) { strcpy(dt_file[d].path, cv_impl[d]); dt_rd[d][1] = (uint32_t)(uintptr_t)&dt_file[d]; }
    cv_cross(0.5f); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 1); cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; W32(0x39f8820) = CV_ENTRY(0); hm_go(1, 0); mk_alone = 1;
    signal(SIGSEGV, SIG_DFL);
}
static int pairs_mode(const char *mode)
{
    pthread_t th; char s[160]; const int deck3 = !strcmp(mode, "pairs_deck3"), any = !strcmp(mode, "pairs_random");
    fails = 0; pp_player(); sv_lay(); cv_cfg("stacked", PP_MORE); pp_view = PP_STACKED; pp_any = any; sv_start(pp_note);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    dq.on = 1; pthread_create(&th, NULL, dq_audio, NULL); cv_play(8000);
    CV(cv_up() && CV_LOG("FX_PAGE ready") && CV_LOG("GROOVE ready") && CV_LOG("SAMPLES ready"), "PP1 CDJ View is up; the FX page, the Groovebox and the sample pads are ready");
    if (fails) system("grep -a -E 'REFUSED|refused|FX_PAGE|GROOVE|SAMPLES|MODULE' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-170 | sed 's/^/     | /'");
    if (deck3) { pp_d3(1); pp_song3(); cv_play(1500); CV(CV_LOG("DECKC plays from"), "PP2 Deck 3 is on and plays"); }
    if (!any && !deck3) pp_call();
    if (!any) {
        /* each view with each thing over it */
        for (int v = 0; v < PP_VIEWS; v++) {
            pp_to(v); snprintf(s, sizeof s, "to %s", PP_VIEW[v]); int ok = pp_quiet(s, 900); ok &= pp_base(s);
            for (int k = 0; k < PP_THINGS; k++) ok &= pp_over(k);
            ok &= pp_mods(PP_VIEW[v]);
            snprintf(s, sizeof s, "PP3 %s%s with each of the others: open and closed, all mods off and on", PP_VIEW[v], deck3 ? " and Deck 3" : ""); CV(ok, s);
        }
        /* from each view to each other one, and Deck 3 comes or goes in between */
        for (int a = 0; a < PP_VIEWS; a++) {
            int ok = 1;
            for (int b = 0; b < PP_VIEWS; b++) if (a != b) {
                pp_to(a); snprintf(s, sizeof s, "%s to %s", PP_VIEW[b], PP_VIEW[a]); ok &= pp_quiet(s, 400);
                pp_to(b); snprintf(s, sizeof s, "%s to %s", PP_VIEW[a], PP_VIEW[b]); ok &= pp_quiet(s, 400); if (b == (a + 1) % PP_VIEWS) ok &= pp_base(s);
            }
            pp_to(a); pp_quiet("back", 300); pp_d3(!deck3); snprintf(s, sizeof s, "%s: Deck 3 %s", PP_VIEW[a], deck3 ? "goes" : "comes"); ok &= pp_quiet(s, 1200); ok &= pp_base(s);
            pp_d3(deck3); snprintf(s, sizeof s, "%s: Deck 3 %s", PP_VIEW[a], deck3 ? "comes" : "goes"); ok &= pp_quiet(s, 1200); ok &= pp_base(s); if (!deck3) { pp_set("groove", "on"); pp_groove = 1; }
            snprintf(s, sizeof s, "PP4 %s from and to each other view, Deck 3 %s", PP_VIEW[a], deck3 ? "goes and comes" : "comes and goes"); CV(ok, s);
        }
    } else {
        unsigned seed = getenv("PAIRS_SEED") ? (unsigned)atoi(getenv("PAIRS_SEED")) : 25; const int gaps[] = { 60, 150, 300, 600, 1000 };
        printf("     seed %u\n", seed); srand(seed);
        for (int round = 0; round < 14; round++) {
            char way[600]; size_t w = 0; int ok = 1; way[0] = 0;
            for (int k = 0; k < 11; k++) {
                int r = rand() % 21; s[0] = 0;
                if (r < 5) { int v = rand() % PP_VIEWS; pp_to(v); snprintf(s, sizeof s, "%s", PP_VIEW[v]); }
                else if (r < 7) { pp_d3(!pp_deck3); snprintf(s, sizeof s, "Deck 3 %s", pp_deck3 ? "on" : "off"); if (pp_deck3 && rand() % 2) pp_song3(); }
                else if (r < 16) { int t = rand() % PP_THINGS; if (t == PP_GROOVE && !pp_groove) { pp_set("groove", "on"); pp_groove = 1; pp_deck3 = 0; } pp_key(t); snprintf(s, sizeof s, "%s", PP_THING[t]); }
                else if (r == 16) { dq_tap(0x4207, 0, 0); snprintf(s, sizeof s, "BACK"); }
                else if (r == 17) { pp_long(0x420e, 0, 800); snprintf(s, sizeof s, "DECK 1/2 held"); }
                else if (r == 18) { dq_tap(0x0409, 0, 0); snprintf(s, sizeof s, "TRACK MARK"); }
                else if (r == 19) { hm_tap(0x4206); snprintf(s, sizeof s, "PUSH"); }
                else { bs_hold(640); cv_play(300); bs_hold(640); snprintf(s, sizeof s, "all mods off and at once on"); }
                w += (size_t)snprintf(way + w, w < sizeof way ? sizeof way - w : 0, "%s%s", k ? ", " : "", s); if (w >= sizeof way) w = sizeof way - 1;
                int gap = gaps[rand() % 5]; if (rand() % 3) { if (!pp_quiet(s, gap)) ok = 0; } else cv_play(gap);
            }
            pp_quiet(s, 1500); if (hm_at() != 1) { hm_go(1, 0); cv_play(300); }          /* a song or a page of the player's own that PUSH opened */
            ok &= pp_mods("after all that"); if (!ok) printf("     round %d was: %s\n", round, way);
            snprintf(s, sizeof s, "PP5 round %d, 11 steps in any order: then all mods off and on, and %s%s is there", round, PP_VIEW[pp_view], pp_deck3 ? " with Deck 3" : ""); CV(ok, s);
        }
    }
    int n = g_onkey_calls; pp_set("deckc", "off"); cv_play(1500); bs_hold(640); cv_play(700); n = g_onkey_calls; dq_tap(0x4101, 1, 0); CV(g_onkey_calls == n + 2, "PP6 all mods off: PLAY is the player's"); bs_hold(640); cv_play(500);
    CV(sh_n("CRASH|SIGSEGV|FELL|STALLED|MENU_RELEASED|does not go by itself") == 0, "PP7 nothing fell, nothing hangs"); CV(!pp_out && !ffb_odd, "PP8 the plane was inside the screen each time, and its width one that the display unit takes");
    CV(sv_all(), "PP9 all three savings were at work, and nobody saw or heard it"); sv_end();
    printf("     %d steps, the plane was lit %d times\n", pp_steps, pp_n);
    system("grep -a -E 'CRASH|SIGSEGV|FELL|STALLED|RELEASED|by itself' /dev/shm/extendrr/extendrr.log | tail -5 | cut -c1-200 | sed 's/^/     | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); fflush(stdout);
    return fails ? 1 : 0;
}
