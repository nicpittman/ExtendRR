/* harness_splash.c -- ExtendRR bench: the start animation (src/mods/splash) and the curtain it has in platform/display.c, on the fake plane:
 *   splash_film    from the player's screen to CDJ View: one mode, never dark, its first picture is that screen, and CDJ View after it is whole
 *   splash_stock   to the player's own screen: softly over to it, the plane as it was
 *   splash_key     what ends it: a key (which the player gets), both SHIFT, a message of the player
 *   splash_switch  All mods in the menu, off and on: from the menu to the other screen, in one mode
 *   splash_blocks  the player's blocks of sound while it runs and without it: none comes late for it; ..._t: the same with TRANSFORM
 *   splash_plug...  a stick is plugged in: the player's own BROWSE screen, a box of the player's, a busy core
 *   splash_hands_...  MENU, BROWSE, LOAD, PLAY while it runs: at once
 *   splash_noplane, splash_nomem, splash_late, splash_hang   the small card in its place, or straight to CDJ View
 * Included by harness.c after harness_both.c, whose player it uses, and harness_safety.c, whose clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <malloc.h>
#define SPF_FB0 "/dev/shm/extendrr/sffb0"
static uint16_t spf_stock[CV_N], spf_first[CV_N];
static volatile int spf_lit, spf_dark, spf_alpha;  /* how often the plane was lit, and made dark; how much of it was seen when it was lit first */
static void spf_note(int lit) { if (!lit) spf_dark++; else if (!spf_lit++) { spf_alpha = ffb_alpha; cv_snap(spf_first); } }      /* what it shows at the moment it is lit for the first time */
static int spf_up(void) { return ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres == 800 && ffb_var.yres == 480; }
static int spf_wait(const char *pat, int n, int ms) { for (int t = 0; t < ms; t += 40) { cv_play(40); if (t % 200 == 0 && sh_n(pat) >= n) return 1; } return sh_n(pat) >= n; }
static long spf_ticks(const char *name)           /* processor time of a thread, in ms */
{
    char p[64], b[600]; long tid = thread_named(name), u = 0, s = 0; if (!tid) return -1;
    snprintf(p, sizeof p, "/proc/self/task/%ld/stat", tid); FILE *f = fopen(p, "r"); if (!f) return -1;
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *q = strrchr(b, ')'); if (!q || sscanf(q + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %ld %ld", &u, &s) != 2) return -1;
    return (u + s) * 1000 / sysconf(_SC_CLK_TCK);
}
static const struct { const char *end, *line, *said; } SPF[] = { { "", "splash = explode\n", "explode" }, { "_t", "splash = transform\n", "transform" }, { "_l", "splash = load\n", "load" }, { "_p", "splash = page turn\n", "page turn" } };
static int spf_is;                                 /* which of them: the end of the mode's name says so */
static void spf_cfg(const char *view, const char *more) { char t[400]; snprintf(t, sizeof t, "browse_fb0 = " SPF_FB0 "\nmenu_rows = on\nsplash_length = long\nsplash_playing = full\n%s%s", strstr(more, "splash =") ? "" : SPF[spf_is].line, more); cv_cfg(view, t); }
static int spf_heap(void) { struct mallinfo m = mallinfo(); return m.uordblks + m.hblkhd; }

#define SPF_AGAIN() do { mk_open(); mk_row("More", "Info"); mk_push(); mk_turn(1); mk_push(); } while (0)      /* Info, PUSH */
/* The sound while it runs: a block every 1451 us by the clock, as the player asks for them, through our library's hook, on core 1, where the player has
 * its sound and we our drawing. On core 2, which only the bench has, a thread with the same clock that never enters our library, for what this machine does to everybody.
 * Stretches with a splash and without one by turns, as the machine is not the same from one minute to the next. late: a block that begins a whole
 * block after its time; long: one that takes more than half of its time in our library */
enum { SD_PAIRS = 6 };
static struct { volatile int count, stop; volatile long n, late, slow, most, other, began; int16_t when[2][48]; int whens[2]; } sd;
static void *spf_blocks(void *a)
{
    const int ours = a != NULL; long due = sn_us(); unsigned long core = ours ? 2 : 4;
    if (syscall(SYS_sched_setaffinity, 0, sizeof core, &core) < 0) printf("SOUND the core is refused\n");
    while (!sd.stop) {
        const long at = sn_us(), over = at - due;
        if (ours) lz_block();
        const long took = sn_us() - at;
        if (sd.count) { if (ours) { sd.n++; if (over > 1451) { const int w = sd.count - 1; sd.late++; if (sd.whens[w] < 48) sd.when[w][sd.whens[w]++] = (int16_t)((at - sd.began) / 1000); } sd.slow += took > 725; if (took > sd.most) sd.most = took; } else sd.other += over > 1451; }
        due += 1451; if (over > 20000) due = sn_us();                /* it was away: from here on again, not all of them at once */
        const long rest = due - sn_us(); if (rest > 0) usleep((unsigned)rest);
    }
    return NULL;
}
static int spf_over(void) { return sf_lines(SF_LOG, "", "SPLASH hidden", "SPLASH hidden"); }      /* no other process: that would stop the sound here */
static void spf_sound_blocks(void)
{
    pthread_t a, b; double rate[2][SD_PAIRS], mean, var, err; int rounds = 0, seen = 1; long all[2][4] = { { 0 } }, most[2] = { 0, 0 }; int plain = 1;
    CV(spf_wait("SPLASH hidden", 1, 9000), "SF50 the one at power-on is over"); jf_play = jf_play2 = 1; cv_stat[0][1] = cv_stat[1][1] = 2;
    pthread_create(&a, NULL, spf_blocks, &sd); pthread_create(&b, NULL, spf_blocks, NULL); cv_play(1500);
    /* Six pairs differ by twice their error once in twenty runs with nothing wrong. So "more with it" counts only when six new pairs say it again */
    do {
    mean = var = 0; rounds++;
    for (int i = 0; i < 2 * SD_PAIRS; i++) {
        const int with = (i & 1) ^ (i >> 1 & 1);                     /* without, with, with, without ... */
        mk_open(); mk_row("More", "Info"); mk_push(); mk_turn(1); cv_play(300);
        sd.n = sd.late = sd.slow = sd.most = sd.other = 0; sd.began = sn_us(); sd.count = 1 + with;
        if (with) { mk_push(); for (int t = 0; t < 6000 && spf_over() <= seen; t += 200) cv_play(200); seen++; }      /* it closes the menu and begins */
        else { mk_key(0x4103, 1, 0, 0); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); mk_key(0x4103, 1, 2, 0); for (int t = 0; t < 5100; t += 200) { cv_play(200); (void)spf_over(); } plain &= cv_up(); }
        sd.count = 0; rate[with][i / 2] = sd.n ? 1000. * (double)sd.late / (double)sd.n : 0;
        all[with][0] += sd.n; all[with][1] += sd.late; all[with][2] += sd.other; all[with][3] += sd.slow; if (sd.most > most[with]) most[with] = sd.most; cv_play(400);
    }
    printf("SOUND late of 1000, without and with:");
    for (int i = 0; i < SD_PAIRS; i++) { const double d = rate[1][i] - rate[0][i]; printf(" %.1f %.1f |", rate[0][i], rate[1][i]); mean += d / SD_PAIRS; }
    for (int i = 0; i < SD_PAIRS; i++) { const double d = rate[1][i] - rate[0][i] - mean; var += d * d / (SD_PAIRS - 1); }
    err = sqrt(var / SD_PAIRS); printf(" more with it: %.2f, give or take %.2f\n", mean, err);
    } while (mean > 2 * err + 0.2 && rounds < 2);
    sd.stop = 1;
    for (int k = 0; k < 2; k++) printf("SOUND %-22s %5ld blocks: %ld late (%ld of a thread on the other core), %ld took over 0.7 ms, the longest %ld us\n", k ? "while a splash runs" : "without a splash", all[k][0], all[k][1], all[k][2], all[k][3], most[k]);
    for (int k = 0; k < 2; k++) { printf("SOUND %s, late at ms:", k ? "with" : "without"); for (int i = 0; i < sd.whens[k]; i++) printf(" %d", sd.when[k][i]); printf("\n"); }
    CV(sh_n("SPLASH hidden after (4[0-9][0-9][0-9]|50[0-9][0-9]) ms .it is over.") == 1 + rounds * SD_PAIRS, "SF52 all of them, each to its end");
    CV(plain, "SF55 and CDJ View with both songs in the stretches without one");
    if ((all[0][2] + all[1][2]) * 100 > all[0][0] + all[1][0]) { printf("SOUND no answer: the thread on the other core was late too, this machine is too busy. Run it again with nothing beside it\n"); return; }
    CV(mean <= 2 * err + 0.2, "SF53 not more blocks of sound are late while it runs");
    CV(all[1][3] <= all[0][3] + 3, "SF54 and none takes longer in our library");
}

static void st_stock(int ok);
/* The start as the player has it when a stick is plugged in: its own BROWSE screen, tips on. test14 lost the
 * start animation here. splash_plug: its box 319 (settings are on the stick) comes and goes while it runs.
 * ..._box: that box is up already, as the player raises it by itself when a stick is ready on that screen, for 5 s. ..._stay: and never goes.
 * ..._empty: test14 on the real player: nothing pressed, no song on either deck, which the player says of both (125). The curtain gave the warnings a place, and
 * their next look laid that line down and ended it after 114 ms. ..._stands: a deck's error stands already. ..._warn: one comes while it runs
 * ..._spoke: 18h on the real player, a stick plugged in: half a second into the film the player says E-8307 (209), for 2 s: the message is seen, then the whole film
 * ..._both: both SHIFT while it waits. ..._menu: the menu is asked for while the modules start. ..._busy: core 1 has other work at first */
#define SPF_LINES(what) sf_lines(SF_LOG, "", what, what)
static volatile int spf_work;
static void *spf_worker(void *a)
{
    unsigned long core = 2; if (syscall(SYS_sched_setaffinity, 0, sizeof core, &core) < 0) printf("PLUG the core is refused\n");
    while (spf_work) { const long at = sn_us(); while (spf_work && sn_us() - at < 400000) { } usleep(3000); } return a;
}
static int spf_plug(const char *how)
{
    const int box = !strcmp(how, "_box"), stay = !strcmp(how, "_stay"), both = !strcmp(how, "_both"), menu = !strcmp(how, "_menu"), busy = !strcmp(how, "_busy"), spoke = !strcmp(how, "_spoke"); int first = 0, lit = 0;
    const int empty = !strcmp(how, "_empty"), stands = !strcmp(how, "_stands"), warn = !strcmp(how, "_warn"), decks = empty || stands || warn; long cut = 0;
    pthread_t w[2]; long at = 0, came = -1; int t = 0, dark = 1, done = 0;
    system("mkdir -p /dev/shm/extendrr/cmedia/usb1/sda; echo 'rrfx = on' > /dev/shm/extendrr/cmedia/usb1/sda/ExtendRR.txt");
    st_stock(1); hm_go(2, 0); tipm_plays(0, 0); tipm_plays(1, 0); if (box || stay || both) W32(MSG_BROWSE) = 0x10000 | 319;
    if (decks) { hm_go(1, 0); W32(CV_MSG_DECK(0)) = stands ? 104 : 125; W32(CV_MSG_DECK(1)) = 125; }
    if (busy) { spf_work = 1; for (int i = 0; i < 2; i++) pthread_create(&w[i], NULL, spf_worker, NULL); }
    spf_cfg("stacked", decks ? "warnings = on\n" : "tips = on\nshift_help = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    if (menu) { for (; t < 9000 && !SPF_LINES("MENU ready"); t += 5) cv_play(5); cv_menu(); }
    for (; t < 9000 && !SPF_LINES("CORE_READY"); t += 10) cv_play(10);
    at = sn_us() / 1000;
    for (t = 0; t < 14000 && !done; t += 40) {
        cv_play(40); const long now = sn_us() / 1000 - at;
        if (came < 0 && SPF_LINES("SPLASH_FILM begins")) came = now;
        if (box && now > 2500) W32(MSG_BROWSE) = 0;
        if (box && now < 2400) dark &= ffb_blank != FB_BLANK_UNBLANK;
        if (both && now > 1200) { bs_hold(900); done = 1; }
        if (busy && now > 2200) spf_work = 0;
        if (warn && !cut && came >= 0 && now > came + 900) { W32(CV_MSG_DECK(0)) = 104; cut = now; }
        if (spoke && came >= 0) { W32(MSG_STATUS) = now > came + 500 && now < came + 2500 ? 209 : 0; if (now > came + 900 && now < came + 2400) { first++; lit += ffb_blank != FB_BLANK_UNBLANK; } }
        if (!*how && came >= 0) W32(MSG_BROWSE) = now > came + 900 && now < came + 2100 ? 0x10000 | 319 : 0;
        if (cut > 0 && SPF_LINES("SPLASH hidden")) cut = cut - now;
        done |= SPF_LINES("SPLASH hidden") || SPF_LINES("SPLASH left out") || SPF_LINES("SPLASH skipped");
    }
    spf_work = 0; if (busy) for (int i = 0; i < 2; i++) pthread_join(w[i], NULL);
    printf("PLUG%s: the film begins %ld ms after CORE_READY\n", how, came);
    if (stay || both) {
        CV(came < 0 && sh_n(stay ? "SPLASH waits: the player says something" : "SPLASH left out [0-9]* ms after the modules: both SHIFT keys") == 1, "SP8 it waits; both SHIFT end that at once");
        if (stay) CV(sh_n("SPLASH left out 9[0-9]* ms after the modules: the player says something") == 1, "SP9 a message that stays for 9 s: left out, and the log says why");
        W32(MSG_BROWSE) = 0; hm_go(1, 0); cv_play(1500); if (stay) CV(cv_up(), "SP10 CDJ View is not held back any longer"); goto out;
    }
    if (warn) {
        printf("PLUG_warn: over %ld ms after the message\n", -cut);
        CV(cut < 0 && cut > -400 && sh_n("SPLASH hidden after [0-9]* ms .a warning: .*E-8305") == 1, "SP11 an error that comes while it runs ends it at once, and the log says which");
        cv_play(500); CV(cv_up(), "SP12 and CDJ View is there for it"); goto out;
    }
    if (spoke) {
        printf("PLUG_spoke: %d of %d looks at the player's own screen\n", lit, first);
        CV(first > 20 && lit == first, "SP15 E-8307 half a second into it: the player's own screen is seen for as long as it says that");
        CV(sh_n("SPLASH shown 800x480") == 2 && sh_n("SPLASH hidden after [45][0-9][0-9][0-9] ms .it is over.") == 1 && sh_n("SPLASH hidden") == 1, "SP16 then the film comes once more, from its beginning to its end");
        cv_play(500); goto out;
    }
    CV(sh_n("SPLASH shown 800x480") == 1, "SP1 the start animation comes when a stick is plugged in");
    CV(sh_n("SPLASH hidden after [0-9]* ms .it is over.") == 1, "SP2 and runs to its end");
    CV(system("grep -E 'TIPS line|MENU_OPEN|SPLASH hidden' /dev/shm/extendrr/extendrr.log | head -1 | grep -q 'SPLASH hidden'") == 0, "SP3 no tip and no menu before its end");
    if (box) CV(dark && came >= 2500 && sh_n("SPLASH waits: the player says something") == 1, "SP6 the player's box is seen as long as it stands, then it comes");
    if (decks) {
        if (stands) CV(came >= 900 && sh_n("SPLASH waits: a warning is to be read") == 1, "SP13 the error is seen first");
        cv_play(500); CV(cv_up(), "SP14 CDJ View is there after it"); goto out;
    }
    cv_play(4000);
    if (menu) CV(sh_n("MENU_OPEN") == 1 && hm_open(), "SP7 the menu that was asked for comes after it");
    else { hm_go(1, 0); cv_play(2500); CV(sh_n("TIPS line") >= 1, "SP4 the first tip comes after it"); }
    if (busy) { SPF_AGAIN(); cv_play(1500); CV(sh_n("SPLASH shown 800x480") == 2, "SP5 and Info, PUSH shows it too"); }
out:
    system("grep -E 'CORE_READY|MENU_OPEN|MENU_FB1 (shown|before)|STOCK_SCREEN|WARN|SPLASH|TIPS' /dev/shm/extendrr/extendrr.log | cut -c1-210");
    return -1;
}

/* A key pressed while the one at power-on runs: it is over, and what the key asks for is there as soon as without it. splash_hands_menu, _browse, _load, _play */
static int spf_ms(unsigned id, unsigned ch, const char *line)      /* the press until it is done, in us: line = ours, a line of the log; NULL = the player's, which it is handed to within the call. -1 = never */
{
    const int n = line ? SPF_LINES(line) : g_onkey_calls; const long at = sn_us(); long done = -1; int up = 0;
    mk_key(id, ch, 0, 0); if (!line && g_onkey_calls > n) done = sn_us() - at;
    for (int t = 0; t < 1500 && (done < 0 || !up); t += 10) { if (!up && t >= 60) { mk_key(id, ch, 2, 0); up = 1; } if (line && done < 0 && SPF_LINES(line) > n) done = sn_us() - at; cv_play(10); }
    return (int)done;
}
static int spf_hands(const char *how)
{
    static const struct { const char *how; unsigned id, ch; const char *line; } K[] = { { "_menu", 0x020a, 0, "MENU_OPEN" }, { "_browse", 0x0208, 0, "BRW_OPEN_KEY" }, { "_load", 0x4310, 1, NULL }, { "_play", 0x4101, 1, NULL } };
    int k = 0; while (k < 3 && strcmp(K[k].how, how)) k++;
    char say[200]; int early = 1;
    st_stock(1); mk_alone = 1; spf_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    if (!K[k].line) { for (int t = 0; t < 9000 && !SPF_LINES("MENU ready"); t += 5) cv_play(5); early = !SPF_LINES("SPLASH shown"); const int us = spf_ms(K[k].id, K[k].ch, NULL); early &= us >= 0; printf("HANDS%s before the first picture: %d us\n", how, us); }
    for (int t = 0; t < 9000 && !SPF_LINES("SPLASH_FILM begins"); t += 10) cv_play(10);
    cv_play(900); const int up = spf_up() && !SPF_LINES("SPLASH hidden"), with = spf_ms(K[k].id, K[k].ch, K[k].line); cv_play(150);
    const int over = SPF_LINES("SPLASH hidden"); if (K[k].line) { cv_play(400); hm_tap(K[k].id); } cv_play(2500);
    const int without = spf_ms(K[k].id, K[k].ch, K[k].line);
    printf("HANDS%s: %d us while it runs, %d us without it\n", how, with, without);
    CV(early && up, "SH1 it runs, and a press before it was the player's at once");
    snprintf(say, sizeof say, "SH2 %s while it runs: done as soon as without it", how + 1); CV(with >= 0 && without >= 0 && with <= without + (K[k].line ? 60000 : 3000), say);
    CV(over == 1 && sh_n("SPLASH hidden after [0-9]* ms .(a key|menu or browser opened).") == 1 && sh_n("SPLASH shown") == 1, "SH3 it is over with it, and does not come back");
    return -1;
}

static int splash_mode(const char *mode)
{
    static uint16_t a[CV_N], b[CV_N];
    static char w[16]; snprintf(w, sizeof w, "%s", mode + 7);
    for (int i = 1; i < 4; i++) if (strlen(w) > 2 && !strcmp(w + strlen(w) - 2, SPF[i].end)) { w[strlen(w) - 2] = 0; spf_is = i; }      /* splash_film_t, splash_stock_l: the same with that one */
    const int load = spf_is == 2;
    const char *what = w; const int faulty = !strcmp(what, "nomem") || !strcmp(what, "late") || !strcmp(what, "hang");
    char more[120] = "", say[200]; fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1);
    for (int i = 0; i < CV_N; i++) { const int x = i % 800, y = i / 800; spf_stock[i] = y > 40 && y < 300 ? (uint16_t)(abs(y - 170) < 20 + x * 37 % 90 ? 0x3d9f : 0) : (uint16_t)((x >> 5) % 5 == 0 && y % 40 < 14 ? 0xc618 : 0); }
    { FILE *f = fopen(SPF_FB0, "wb"); if (f) { fwrite(spf_stock, 2, CV_N, f); fclose(f); } }
    ffb_note = spf_note; if (!strcmp(what, "noplane")) ffb_noalloc = 1;
    if (!strncmp(what, "plug", 4)) { const int rc = spf_plug(what + 4); if (rc >= 0) return rc; goto done; }
    if (!strncmp(what, "hands", 5)) { const int rc = spf_hands(what + 5); if (rc >= 0) return rc; goto done; }
    if (faulty) snprintf(more, sizeof more, "splash_bench = %s\n", what);
    if (!strcmp(what, "blocks")) lz_player();                        /* the player's sound function, which the blocks go through */
    const int task = !strcmp(what, "stock") || !strcmp(what, "film");      /* the player's screen task beside it, and it may rest (harness_screenrest.c) */
    if (task) { rs_code(0); wu_code(0); wu_start(); wu_next = ffb_note; ffb_note = wu_note; snprintf(more, sizeof more, "screen_rest = on\nstock_covered = rest\nreverb_rest = on\nwave_quick = on\n"); }
    spf_cfg(!strcmp(what, "stock") ? "off" : "stacked", more);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }

    if (!strcmp(what, "nomem") || !strcmp(what, "noplane")) {
        CV(spf_wait("SPLASH shown 400x208 at 200,78|SPLASH shown 384x172 at 208,96", 1, 9000), "SF1 no memory or no plane: the small card in its place");
        CV(sh_n("SPLASH_FILM not shown: no (memory|plane)") == 1 && !sh_n("SPLASH_FILM begins"), "SF2 and the log says why");
        CV(spf_wait("SPLASH hidden after 3[0-9]* ms .3 s.", 1, 5000), "SF3 it goes after 3 s");
        cv_play(1500); if (!ffb_noalloc) CV(cv_up(), "SF4 CDJ View is up");
        goto done;
    }
    CV(spf_wait("SPLASH_FILM begins", 1, 9000), "SF10 it begins"); if (task) wu_curtain = (int (*)(void))ar_find("rrp_fb1_curtain_up");
    if (!strcmp(what, "blocks")) { spf_sound_blocks(); goto done; }
    snprintf(say, sizeof say, "SPLASH_FILM begins: %s,", SPF[spf_is].said); CV(sh_n(say) == 1, "SF9 the one that is asked for");
    if (load) { int soft = 0, was = 0; for (int i = 0; i < 30; i++) { cv_play(10); if (ffb_alpha != was) soft++; was = ffb_alpha; } CV(!spf_alpha && soft > 2 && ffb_alpha == 255, "SF11 lit with nothing to be seen, then the player's screen goes dark softly"); }
    else CV(!cv_differ(spf_first, spf_stock, 0, 0, 800, 480, 1), "SF11 lit with what the screen showed, pixel by pixel");
    if (!strcmp(what, "late") || !strcmp(what, "hang")) {
        CV(spf_wait("SPLASH hidden after [0-9]* ms .*not on this player", 1, 4000), "SF12 it is late twice, or hangs: over");
        cv_play(1500); CV(spf_up() && cv_up() && spf_dark == 0 && ffb_puts == 1, "SF13 CDJ View is up, without another mode");
        system("grep SPLASH_FILM /dev/shm/extendrr/extendrr.log | cut -c1-200"); goto done;
    }
    if (!strcmp(what, "film")) {
        const long c0 = spf_ticks("xrr-splash"); long c1 = c0; int up = 1, t = 0;
        for (; t < 6000 && !sh_n("SPLASH hidden"); t += 200) { for (int i = 0; i < 5; i++) { cv_play(40); up &= spf_up(); } const long c = spf_ticks("xrr-splash"); if (c >= 0) c1 = c; }
        CV(up && spf_dark == 0 && ffb_puts == 1 && spf_lit == 1, "SF14 the plane is lit once and gets one mode, from the first picture to CDJ View");
        CV(sh_n("SPLASH hidden after (4[0-9][0-9][0-9]|50[0-9][0-9]) ms .it is over."), "SF15 it ends by itself, after 5 s at most");
        cv_play(900); jf_play = jf_play2 = 0; cv_stat[0][1] = cv_stat[1][1] = 4; cv_play(1500); cv_snap(a);
        spf_cfg("single", ""); cv_play(1500); spf_cfg("stacked", ""); cv_play(1500); cv_snap(b);
        CV(cv_up() && !cv_differ(a, b, 0, 0, 800, 480, 1), "SF16 CDJ View after it is whole: the same as drawn afresh, pixel by pixel");
        jf_play = jf_play2 = 1; cv_stat[0][1] = cv_stat[1][1] = 2; cv_play(1000);
        const long v0 = spf_ticks("xrr-cdjview"); cv_play(6000); const long v1 = spf_ticks("xrr-cdjview");
        printf("COST in this emulator, not on the player: the start animation %ld ms of processor time a second, CDJ View with two songs playing %ld ms\n", (c1 - c0) * 1000 / (t ? t : 1), (v1 - v0) / 6);
        CV(c0 >= 0 && v1 > v0 && (c1 - c0) * 1000 / (t ? t : 1) <= 90, "SF18 it stays below 90 ms a second here: when it took 170, that was 40 ms a picture on the player (tools/splash_cost.sh)");
        system("grep -E 'SPLASH_FILM|CDJVIEW_STAT' /dev/shm/extendrr/extendrr.log | cut -c1-200");
    } else if (!strcmp(what, "stock")) {
        int soft = 0; for (int t = 0; t < 7000 && !sh_n("SPLASH hidden"); t += 200) for (int i = 0; i < 10; i++) { cv_play(20); soft += ffb_alpha > 0 && ffb_alpha < 255; }
        CV(soft > 1, "SF20 the last part goes softly over to the player's own screen"); cv_play(600);
        CV(sh_n("SPLASH hidden after [0-9]* ms .it is over.") && ffb_blank == FB_BLANK_POWERDOWN && cv_boot(), "SF21 then the plane is as the player had it");
        CV(wu_gone && wu_ok && wu_whole(), "SF22 and the player's screen under it was whole and of now at that moment");
    } else if (!strcmp(what, "key")) {
        cv_play(600); int k = g_onkey_calls; mk_key(0x4101, 1, 0, 0); mk_key(0x4101, 1, 2, 0); CV(g_onkey_calls == k + 2, "SF30 PLAY goes to the player at once"); cv_play(80);
        CV(sh_n("SPLASH hidden after [0-9]* ms .a key.") == 1 && cv_up() && ffb_puts == 1, "SF31 it is over, CDJ View is there, in the same mode");
        cv_play(900); const int had = spf_heap();
        SPF_AGAIN(); CV(spf_wait("SPLASH_FILM begins", 2, 3000), "SF32 Info, PUSH: once more"); cv_play(300); const int with = spf_heap();
        if (load) CV(ffb_alpha == 255 && ffb_puts == 1, "SF39 over CDJ View: that goes dark on the plane, the player's screen is not seen, no other mode");
        W32(MSG_STATUS) = 201; cv_play(100); CV(sh_n("SPLASH hidden after [0-9]* ms .the player says something.") == 1, "SF33 a message of the player ends it"); W32(MSG_STATUS) = 0; cv_play(900);
        const int left = spf_heap(); printf("memory: %d KB before it, %d while it runs, %d after\n", had >> 10, with >> 10, left >> 10);
        CV(with - had > 700 << 10 && with - had < 1600 << 10 && left - had < 200 << 10, "SF38 it takes about 1 MB while it runs, and gives it back");
        SPF_AGAIN(); CV(spf_wait("SPLASH_FILM begins", 3, 3000), "SF34 and once more"); cv_play(300);
        mk_key(0x4103, 1, 0, 0); mk_key(0x4103, 2, 0, 0); cv_play(80); CV(sh_n("SPLASH hidden") == 3, "SF35 both SHIFT: it is over with the first of them");
        cv_play(700); mk_key(0x4103, 2, 2, 0); mk_key(0x4103, 1, 2, 0); cv_play(300); CV(bs_off() == 1 && sh_n("SPLASH_FILM begins") == 3, "SF36 all mods are off, without a picture for it");
        cv_play(4500); CV(bs_dark(), "SF37 and nothing of ours is left");
    } else if (!strcmp(what, "switch")) {
        cv_play(400); mk_key(0x4101, 1, 0, 0); mk_key(0x4101, 1, 2, 0); cv_play(1500);
        for (int on = 0; on < 2; on++) {
            mk_open(); CV(mk_row("MODS", "All mods"), "SF40 the menu, All mods"); cv_play(300); cv_snap(a); const int p = ffb_puts, l = spf_lit; static uint16_t now[CV_N]; const int same = spf_up();
            mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); cv_play(40); cv_snap(now);
            snprintf(say, sizeof say, "SF41 %s: a shorter picture begins, and the switch is made with it", on ? "ON" : "OFF");
            CV(spf_wait("SPLASH shown with All mods", on + 1, 400) && sh_n(on ? "MENU_SET All mods -> ON rc=0" : "MENU_SET All mods -> OFF rc=0") == 1, say);
            if (same) CV(cv_differ(a, now, 0, 0, 800, 480, 1) < CV_N / 5, "SF42 it goes on from the menu");
            CV(spf_wait("SPLASH hidden after [0-9]* ms .it is over.", on + 1, 5000), "SF43 it ends by itself"); cv_play(900);
            printf("modes %d, lit %d\n", ffb_puts - p, spf_lit - l);
            CV(on ? cv_up() : bs_dark(), on ? "SF45 CDJ View is back" : "SF44 the player's own screen");
        }
    }
done:
    if (task) {
        printf("the player's screen task: %d rounds under the curtain, %d of them with an update\n", wu_c_rounds, wu_c_upds);
        CV(wu_curtain && wu_c_rounds > 20 && wu_c_upds == wu_c_rounds, "SF23 the player's screen never rests while the curtain is up"); wu_end();
    }
    system("grep -E 'SPLASH' /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
