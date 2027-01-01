/* harness_groove.c -- ExtendRR bench: harness modes `groove`, `groove_refused`, `groovefader` and `groovecv` (src/mods/groove). Included by harness.c after deck
 * 3's and the lizard button's: the player with its decks, keys and headphones is harness_deckc.c's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The ARM library with the player's keys, and an audio thread that does what the player's does, block for block and in time: the
 * decks, the master with the talkover's function, the headphones. What arrives in the headphones and in the master is measured
 * against deck 1's beats. The sounds, rhythms and everything about bars are host tests (host_groove_test.c).
 */
#define GLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define GQ_CFG(more) GQ_VIEW("player", more)
#define GQ_VIEW(v, more) SETCFG("rrfx = on\nsplash = off\nbrowse = on\nbrowse_media = /dev/shm/extendrr/cmedia\nview = " v "\ndeckc_gap = 900000\ndeckc_left = 500\ngroove_limit = 100000\nmenu_fb = " FAKEFB1 "\n" more)
static struct { volatile int stop, channels, late, sum_us, worst_us, hits, over; volatile unsigned foreign[2]; volatile float chan_top[2]; volatile unsigned added; volatile float ear_top, room_top; } gq;
static void gqs_att(void *self, float *lr, int n) { (void)self; (void)lr; (void)n; }

static void gq_listen(unsigned block)            /* every hit in the headphones against deck 1's beats and the places between them: HOUSE has its hats there at ENERGY 2 */
{
    static unsigned last;
    for (int i = 0; i < 64; i++) {
        float v = fabsf(dq_ears[2 * i]); unsigned at = block * 64 + (unsigned)i;
        if (v > gq.ear_top) gq.ear_top = v;
        if (v < 0.01f) continue;
        if (at - last > 6000) {
            double tempo = dq.rate[0] - 1, pos = (double)dq.base[0] + ((double)at - (double)dq.from[0] * 64) * dq.rate[0] - (gq.late ? 1180 * tempo : 0), best = 1e9;
            for (int k = 0; k + 1 < 400; k++) { double a = (jf_beats[k][1] + jf_bp[1]) * 44.1, b = (jf_beats[k + 1][1] + jf_bp[1]) * 44.1, e = pos - a, f = pos - (a + b) / 2; if (fabs(e) < fabs(best)) best = e; if (fabs(f) < fabs(best)) best = f; }
            int us = (int)(fabs(best) / 44.1 * 1000);
            gq.hits++; gq.sum_us += (int)(best / 44.1 * 1000); if (us > gq.worst_us) gq.worst_us = us;
        }
        last = at;
    }
}
static void *gq_audio(void *arg)
{
    struct timespec t; double t0 = 0, now; unsigned n0 = 0; static float sum[128], was[128]; static uint8_t talk[64];
    (void)arg;
    while (!gq.stop) {
        clock_gettime(CLOCK_MONOTONIC, &t); now = (double)t.tv_sec + t.tv_nsec / 1e9;
        if (!t0 || now - t0 - (double)(dq.blocks - n0) * 64 / 44100 > 0.5) { t0 = now; n0 = dq.blocks; }
        while ((double)(dq.blocks - n0) * 64 / 44100 < now - t0) {
            for (int i = 0; i < 128; i++) was[i] = sum[i] = (jf_play || jf_play2 ? 0.2f : 0) * sinf((float)(dq.blocks * 64 + (unsigned)i / 2) * 0.01f);
            dq.blocks++;                          /* the place is the block that comes next */
            for (int d = 0; d < 2 && gq.channels; d++) {        /* the two channels, before the master, each with its own fader */
                int plays = d ? jf_play2 : jf_play; float f = dq_gain(d, 0x124);
                for (int i = 0; i < 128; i++) dq_own[d][i] = plays ? 0.2f * cosf((float)(dq.blocks * 64 + (unsigned)i / 2) * (d ? 0.013f : 0.011f)) : 0;
                memcpy((char *)cv_ic[d] + IC_FADE_NOW, &f, 4); memcpy((char *)cv_ic[d] + IC_FADE_TO, &f, 4); memcpy((char *)cv_ic[d] + IC_FADE_TO + 4, &f, 4);
                ((void (*)(void *, int))(uintptr_t)W32(MIXCH_SLOT_UPDATE))(cv_ic[d], 64);
                int other = 0; for (int i = 0; i < 128; i++) { float m = fabsf(dq_out[d][i] - dq_own[d][i] * f); if (m != 0) other = 1; if (m > gq.chan_top[d]) gq.chan_top[d] = m; }
                if (other) gq.foreign[d]++;
                if (((uint32_t *)(uintptr_t)W32(MIXCH_ROUTE + 4 * d))[1] != (uint32_t)(uintptr_t)dq_own[d]) gq.over++;          /* the table says again what it said */
            }
            ((void (*)(void *, float *, int))0x76298)(talk, sum, 64);
            memset(dq_ears, 0, sizeof dq_ears);
            ((void (*)(void *, int))(uintptr_t)W32(HPCH_SLOT_UPDATE))(dq_hp, 64);
            if (memcmp(was, sum, sizeof sum)) gq.added++;
            for (int i = 0; i < 128; i++) { float m = fabsf(sum[i] - was[i]); if (m > gq.room_top) gq.room_top = m; if (fabsf(sum[i]) > 0.56f || !(sum[i] == sum[i])) gq.over++; }
            gq_listen(dq.blocks - 1);
        }
        usleep(700);
    }
    return NULL;
}
static void gq_new(void) { gq.hits = gq.worst_us = gq.sum_us = 0; gq.added = gq.foreign[0] = gq.foreign[1] = 0; gq.chan_top[0] = gq.chan_top[1] = 0; gq.ear_top = gq.room_top = 0; }
static void gq_wait(int ms) { unsigned to = dq.blocks + (unsigned)(ms * 0.689); for (int i = 0; i < 4000 && dq.blocks < to; i++) usleep(5000); }
static int gq_hold(int ch, int ms) { int n = g_onkey_calls; mk_key(0x4115, (unsigned)ch, 0, 0); usleep((unsigned)ms * 1000); mk_key(0x4115, (unsigned)ch, 2, 0); return g_onkey_calls - n; }
static int gq_threads(void)
{
    int n = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; char p[64], b[32];
    while (d && (e = readdir(d))) { snprintf(p, sizeof p, "/proc/self/task/%.12s/comm", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue; if (fgets(b, sizeof b, f) && !strncmp(b, "xrr-groove", 10)) n++; fclose(f); }
    if (d) closedir(d);
    return n;
}
static int gq_box(int h) { printf("    plane %dx%d at %d,%d, %s\n", (int)ffb_var.xres, (int)ffb_var.yres, ffb_x, ffb_y, ffb_blank == FB_BLANK_UNBLANK ? "lit" : "dark"); return (int)ffb_var.xres == 792 && (int)ffb_var.yres == h && ffb_y == 480 - h && ffb_blank == FB_BLANK_UNBLANK; }
static int gq_turn(int by) { int n = g_onkey_calls; mk_key(0x4206, 0, 4, by); usleep(60000); return g_onkey_calls - n; }

/* `groovecv`: the same over CDJ View. The player is harness_cdjview.c's (cv_setup is in dq_player) with its PLAY screen up; the groove's
 * line is navy, so its rows are known by that. */
static uint16_t gc_px[CV_N];
static int gc_navy(int x0, int y, int h, int w)
{
    int n = 0;
    for (int r = y; r < y + h; r++) for (int x = x0; x < x0 + w; x++) n += gc_px[r * 800 + x] == 0x21d0;
    return n;
}
static int gc_panel(void)                 /* its first row, 0 = not there: under both decks (src/ui/dock.h), STACKED: over deck 1's or deck 2's waveforms. Its name stands on light, at the top left */
{
    static const int TOP[] = { 290, 237, 44 }; cv_snap(gc_px);
    for (int i = 0; i < 3; i++) { int n = 0; for (int y = TOP[i] + 5; y < TOP[i] + 8; y++) for (int x = 12; x < 130; x++) n += gc_px[y * 800 + x] == 0xdf3d; if (n > 240) return TOP[i]; }
    return 0;
}
static int gc_line(void) { return !gc_panel() && gc_navy(0, 459, 20, 110) > 1000; }
static void gc_again(void) { dq_tap(0x0409, 0, 1); cv_play(600); dq_tap(0x0409, 0, 1); cv_play(900); }        /* SHIFT + TRACK MARK, as the bench has the stock keys: away and back. The side stays as long as the panel is up (panel.h) */
static void gc_plays(int one, int two) { jf_play = one; jf_play2 = two; cv_stat[0][1] = one ? 2 : 3; cv_stat[1][1] = two ? 2 : 3; }      /* the sound, and what the player says of its decks */
static void gc_song(int beat) { dq_put(0, (long)((jf_beats[beat][1] + jf_bp[1]) * 44.1), 1); }
static int gc_says(const char *what, int ms) { char c[200]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", what); for (; ms >= 0; ms -= 200) { if (!system(c)) return 1; cv_play(200); } return 0; }
static void gc_open(void) { mk_key(0x4115, 1, 0, 0); cv_play(800); mk_key(0x4115, 1, 2, 0); cv_play(600); }
static int gc_end(int to_out) { int n = 0; while (to_out--) n += dq_tap(0x4206, 0, 0); mk_key(0x4206, 0, 4, -1); usleep(100000); n += dq_tap(0x4206, 0, 0); return n + !gc_says("GROOVE goes out: STOP", 1000) + !gc_says("GROOVE off .faded out", 8000); }      /* PUSH to the field OUT, one step left, PUSH */
static void gc_tell(int n) { printf("    the player got %d, CDJ View is %s, the log:\n", n, cv_up() ? "up" : "away"); fflush(stdout); system("tail -8 /dev/shm/extendrr/extendrr.log | cut -c1-170 | sed 's/^/    > /'"); }
static int groovecv_mode(void)
{
    static const uint16_t AT[] = { 1, 65, 97 }; static const uint8_t KIND[] = { 2, 3, 5 }; pthread_t th; int n;        /* rekordbox's UP, DOWN, CHORUS: FULL, BREAK, FULL to the groovebox */
    fails = 0; cv_old = 0; dq_player(); phr_files(SX_ALPHA, "/Contents/Alpha Night.mp3", 400, AT, KIND, 3); for (n = 0; n < 2; n++) dt_rd[n][1] = (uint32_t)(uintptr_t)cv_impl[n];       /* the readers have CDJ View's songs, with their files */ W32(UI_BROWSE) = 1; W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
    dq_page(0x76298); W32(0x55158) = 0xeb00844eu;
    { uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); }
#define GC_MORE "splash = off\ngroove_limit = 100000\ngroove = on\nsections = rekordbox\n"
    cv_cfg("", GC_MORE);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, gq_audio, NULL); for (n = 0; n < 12 && !cv_up(); n++) cv_play(1000);
    MCHECK(cv_up() && gc_says("GROOVE ready: hold SLIP LOOP", 6000) && !gc_panel() && !gc_line(), "GC1 CDJ View is up, the groovebox is ready and not to be seen"); cv_play(3500);
    if (!cv_up()) goto done;
    int as_ever = dq_tap(0x4207, 0, 1); cv_play(700); MCHECK(gc_says("CDJVIEW_KEY SHIFT . BACK", 0) && !cv_up(), "GC1b the groovebox was never opened: SHIFT + BACK leaves CDJ View"); printf("    the player gets %d of that BACK\n", as_ever);
    dq_fresh(); cv_shift_browse(); cv_play(3500); dq_fresh();

    gc_open(); MCHECK(cv_up() && gc_panel() && gc_says("GROOVE on, deck 1", 0), "GC2 SLIP LOOP held: the panel is there");
    MCHECK(gc_says("GROOVE goes along with deck 1: 3 parts", 8000), "GC20 the song's phrases are known");
    n = dq_tap(0x4117, 1, 0); cv_play(4000); gq_new(); cv_play(1500); MCHECK(!n && gq.ear_top > 0.01f, "GC3 PAD 1: hats in the headphones");
    cv_cfg("", GC_MORE "screen_keys = extendrr\n"); cv_play(1500);
    n = dq_tap(0x0409, 0, 0); cv_play(700); MCHECK(!n && cv_up() && gc_line(), "GC3b TRACK MARK: the thin line"); gq_new(); cv_play(1500); float still = gq.ear_top;
    n = dq_tap(0x0409, 0, 0); cv_play(700); MCHECK(!n && gc_panel() && still > 0.01f, "GC3c what played went on, and TRACK MARK brings the panel back"); cv_cfg("", GC_MORE); cv_play(1500);
    n = dq_tap(0x4207, 0, 0); cv_play(700); MCHECK(!n && cv_up() && gc_line() && !gc_says("CDJVIEW_KEY", 0), "GC4 BACK: the thin line, CDJ View is left alone");
    dq_fresh(); n = dq_tap(0x4207, 0, 1); cv_play(700); gq_new(); cv_play(1500); MCHECK(n == as_ever && gc_says("CDJVIEW_KEY SHIFT . BACK", 0) && !cv_up() && gq.ear_top > 0.01f, "GC5 only the line: SHIFT + BACK leaves CDJ View as without the groovebox, and the hats play on"); if (n != as_ever) gc_tell(n);
    cv_shift_browse(); cv_play(1500); dq_fresh(); gc_open(); MCHECK(cv_up() && gc_panel(), "GC9 CDJ View again, the panel again");
    n = dq_tap(0x4207, 0, 1); cv_play(700); gq_new(); cv_play(1500); MCHECK(!n && gc_line() && !gc_says("GROOVE goes out|CDJVIEW_KEY SHIFT . BACK", 0) && cv_up() && gq.ear_top > 0.01f, "GC10 SHIFT + BACK with the panel open: only the panel goes, the hats play on");
    n = dq_tap(0x4207, 0, 1); cv_play(700); MCHECK(n == as_ever && gc_says("CDJVIEW_KEY SHIFT . BACK", 0) && !cv_up(), "GC11 and at once again: CDJ View goes"); if (n != as_ever) gc_tell(n);
    cv_shift_browse(); cv_play(1500); gc_open(); n = gc_end(8); MCHECK(!n, "GC6 OUT at STOP, PUSH: it faded out"); cv_play(700); gq_new(); cv_play(1000); MCHECK(cv_up() && !gc_line() && !gc_panel() && gq.ear_top == 0, "GC7 its line is gone, silent, CDJ View is still there");
    dq_fresh(); n = dq_tap(0x4207, 0, 1); cv_play(700); MCHECK(n == as_ever && gc_says("CDJVIEW_KEY SHIFT . BACK", 0) && !cv_up(), "GC8 without it SHIFT + BACK leaves CDJ View, the player gets as much of it"); if (n != as_ever) gc_tell(n);
    cv_shift_browse(); cv_play(1500); dq_fresh();
    /* along with the song: only the KICK is on */
    gc_song(8); gc_open(); dq_tap(0x411a, 1, 0); cv_play(5500); gq_new(); cv_play(3000); float full = gq.ear_top;
    gc_song(62); cv_play(5500); gq_new(); cv_play(3000); float brk = gq.ear_top; gc_song(94); cv_play(5500); gq_new(); cv_play(3000); printf("    kick: %.3f, in the break %.3f, after it %.3f\n", full, brk, gq.ear_top);
    MCHECK(full > 0.01f && brk == 0 && gq.ear_top > 0.01f, "GC21 the KICK plays in UP, rests in DOWN, and is back in CHORUS"); for (n = 0; n < 6; n++) dq_tap(0x4206, 0, 0); dq_tap(0x4206, 0, 0); mk_key(0x4206, 0, 4, -1);
    gc_song(62); cv_play(5500); gq_new(); cv_play(3000); MCHECK(gq.ear_top > 0.01f, "GC22 FOLLOW turned to OFF: it plays in DOWN too");
    /* STACKED: over the deck that does not play; the other layouts and the player's own screen: under both decks */
    static const char *const LAY[] = { "double", "vertical", "single", "stacked" }; int all = 0, y;
    for (n = 0; n < 4; n++) { cv_cfg(LAY[n], GC_MORE); cv_play(2500); y = gc_panel(); printf("    %s: the panel begins at %d\n", LAY[n], y); all += y == (n < 3 ? 290 : 237); } MCHECK(all == 4, "GC23 under both decks in three layouts, STACKED: over deck 2, which stands");
    gc_plays(0, 1); cv_play(800); int stays = gc_panel(); cv_play(6000); y = gc_panel(); printf("    deck 2 plays alone: %d, later %d\n", stays, y); MCHECK(stays == 237 && y == 44, "GC24 deck 2 plays instead: not at once, then over deck 1"); MCHECK(gc_says("GROOVE deck 2: no phrases in this song", 3000), "GC24b deck 2's song has a waveform and no phrases: it says so, and does not wait for them"); gc_plays(1, 1); cv_play(4000); MCHECK(gc_panel() == 44, "GC25 both play: it stays there"); gc_again(); MCHECK(gc_panel() != 0, "GC25b away and back: it is there again");
    gc_plays(1, 0); cv_play(1000); cv_cfg("off", GC_MORE); cv_play(3000); printf("    stock screen: %dx%d at %d,%d\n", (int)ffb_var.xres, (int)ffb_var.yres, ffb_x, ffb_y);
    MCHECK(!cv_up() && (int)ffb_y == 290 && (int)ffb_var.yres == 190, "GC28 the stock screen: under its two waveforms"); cv_cfg("", GC_MORE); cv_play(3500);
    if (!gc_panel()) gc_open();
    MCHECK(!gc_end(1), "GC29 the panel after all these screens: STOP ends it"); cv_play(700); dq_fresh(); n = dq_tap(0x4207, 0, 0); cv_play(300); MCHECK(!n && cv_up() && !gc_says("GROOVE|CDJVIEW_KEY", 0), "GC12 without the groovebox BACK is as ever: nothing goes");
done:
    MCHECK(!GLOG("CRASH|SIGSEGV"), "GC13 nothing broke");
    system("grep -E 'GROOVE|CDJVIEW|PHRASES|SECTIONS|SIG|CRASH' /dev/shm/extendrr/extendrr.log | cut -c1-170 | tail -14 | sed 's/^/    | /'");
    gq.stop = 1; pthread_join(th, NULL);
    printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS");
    return fails ? 1 : 0;
}

/* `groovefader`: on the free deck's fader. OUT is the last field */
static void gq_fader(void)
{
    int n; for (int i = 0; i < 12 && !GLOG("GROOVE on, deck"); i++) { usleep(700000); gq_hold(1, 800); }          /* its first kit is still being made */
    usleep(400000); cv_float(&cv_ic[0][0x124 / 4], 1); cv_float(&cv_ic[1][0x124 / 4], 0); gq.channels = 1; dq_tap(0x4117, 1, 0); gq_wait(4000); uint32_t slot = W32(MIXCH_SLOT_UPDATE);
    MCHECK(!GLOG("GROOVE can be on a deck") && !gq.foreign[0] && !gq.foreign[1], "GR40 nobody asked for a fader: the groovebox has no hook in the channels");
    { static const uint32_t MC[][2] = { MIXCH_CODE }; for (int i = 0; i < 8; i++) dq_tap(0x4206, 0, 0); W32(MC[8][0]) = MC[8][1] ^ 4;          /* the table's place: no code that runs here */ gq_turn(1); gq_turn(1); dq_tap(0x4206, 0, 0);
      MCHECK(dt_wait("GROOVE_REFUSED 0x[0-9a-f]+ is not the known code: no deck.s fader", 3000) && dt_wait("GROOVE says: NO FREE FADER", 1000) && W32(MIXCH_SLOT_UPDATE) == slot, "GR41 a channel of unknown code: no hook, it says so"); W32(MC[8][0]) = MC[8][1]; }
    gq_wait(500); gq_new(); gq_wait(2500); MCHECK(gq.ear_top > 0.01f && !gq.foreign[0] && !gq.foreign[1] && !gq.added, "GR42 it plays on in the headphones only");
    n = gq_turn(1) + gq_turn(1); gq_new(); gq_wait(1500); int before = gq.foreign[1]; n += dq_tap(0x4206, 0, 0); MCHECK(!n && !before && dt_wait("GROOVE out: deck 2.s fader", 1000) && dt_wait("GROOVE can be on a deck.s fader", 1000), "GR43 OUT at FADER 2, PUSH: it is on the free deck's channel");
    gq_wait(700); gq_new(); gq_wait(3000); printf("    fader closed: channel 2 %.4f, headphones %.3f\n", gq.chan_top[1], gq.ear_top); MCHECK(gq.chan_top[1] == 0 && gq.ear_top > 0.01f && !gq.foreign[0] && !gq.added, "GR44 that fader is closed: the room hears nothing, the headphones do");
    ((uint8_t *)cv_ic[1])[IC_CUE_ON] = 1; gq_wait(500); gq_new(); gq_wait(2000); MCHECK(gq.ear_top == 0, "GR45 the deck's CUE is on: the headphones have it from the channel, not twice"); ((uint8_t *)cv_ic[1])[IC_CUE_ON] = 0;
    cv_float(&cv_ic[1][0x124 / 4], 0.5f); gq_wait(500); gq_new(); gq_wait(4000); printf("    fader half open: channel 2 %.3f, headphones %.3f, deck 1 %u foreign blocks\n", gq.chan_top[1], gq.ear_top, gq.foreign[0]);
    float half = gq.chan_top[1]; MCHECK(half > 0.02f && gq.ear_top == 0 && !gq.foreign[0] && !gq.added && !gq.over, "GR46 fader half open: it is in that channel and nowhere else, deck 1 is the player's bit for bit");
    cv_float(&cv_ic[1][0x124 / 4], 1); gq_wait(500); gq_new(); gq_wait(4000); printf("    fader open: channel 2 %.3f\n", gq.chan_top[1]); MCHECK(gq.chan_top[1] > half * 1.6f && gq.chan_top[1] < half * 2.4f, "GR47 the fader is its volume");
    dq_put(1, 0, 1); jf_play2 = 1; gq_wait(150); gq_new(); gq_wait(150); MCHECK(!gq.foreign[1], "GR48 deck 2 plays a song: within 0.15 s the channel is the song's, bit for bit"); MCHECK(dt_wait("GROOVE says: DECK 2 PLAYS A SONG: GROOVEBOX IN THE HEADPHONES", 3000), "GR49 and the screen says where it is now");
    gq_wait(700); gq_new(); gq_wait(3000); MCHECK(gq.ear_top > 0.01f && !gq.foreign[0] && !gq.foreign[1] && !gq.added, "GR50 it plays on in the headphones"); jf_play2 = 0; gq_wait(700);
    n = gq_turn(1) + gq_turn(1) + dq_tap(0x4206, 0, 0); gq_wait(1200); gq_new(); gq_wait(2500); int again = gq.chan_top[1] > 0.02f; n += gq_turn(-1) + gq_turn(-1) + gq_turn(-1) + dq_tap(0x4206, 0, 0); MCHECK(!n && again && dt_wait("GROOVE off .faded out", 9000), "GR51 the fader again, then OUT at STOP: it fades out there too");
    uint32_t ours = W32(MIXCH_SLOT_UPDATE); GQ_CFG("groove = off\n"); usleep(1500000); gq_new(); gq_wait(500); MCHECK(ours != slot && W32(MIXCH_SLOT_UPDATE) != ours && !gq.foreign[0] && !gq.foreign[1] && !gq.over, "GR52 off: its hook is out of the channels");
}
static int groove_mode(const char *mode)
{
    pthread_t th; int n, refused = !strcmp(mode, "groove_refused");
    if (!strcmp(mode, "groovecv")) return groovecv_mode();
    fails = 0; ffb_init(); ffb_x = ffb_y = 0; dq_player();
    dq_page(0x76298); W32(0x55158) = 0xeb00844eu;
    { uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)gqs_att; __builtin___clear_cache((char *)w, (char *)(w + 4)); }
    sc_objects(); dq_page(0x26e618); up_page(0x470f00); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;       /* the lights are harness_stemsctl.c's */
    if (refused) W32(0x54d18) = 0xe5966024u;
    GQ_CFG("groove = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, gq_audio, NULL); usleep(2500000);
    MCHECK(GLOG("CORE_READY") && GLOG("MODULE rrfx ON") && GLOG("MODULE groove READY"), "GR1 core ready, the others on, the groovebox ready");
    MCHECK(W32(HPCH_SLOT_UPDATE) == A_HPCH_UPDATE && !gq_threads() && gq_hold(1, 700) == 2 && !gq.added, "GR2 off, as delivered: nothing patched, no thread, SLIP LOOP held is the player's, not one sample changed");
    GQ_CFG("groove = on\n");
    if (refused) {
        MCHECK(dt_wait("GROOVE_REFUSED the ways into the sound", 6000) && W32(HPCH_SLOT_UPDATE) == A_HPCH_UPDATE && !gq_threads(), "GRR1 the headphones' function is another one: refused, no hook, no thread");
        MCHECK(gq_hold(1, 700) == 2 && dq_tap(0x4117, 1, 0) == 2, "GRR2 SLIP LOOP held and the pads are the player's");
        goto done;
    }
    if (!strcmp(mode, "groovefader")) { if (dt_wait("GROOVE ready: hold SLIP LOOP", 6000)) gq_fader(); else MCHECK(0, "GR40 the groovebox is there"); goto done; }
    MCHECK(dt_wait("GROOVE ready: hold SLIP LOOP", 6000) && W32(HPCH_SLOT_UPDATE) != A_HPCH_UPDATE && gq_threads() == 1, "GR3 on: the headphones' way is in, one thread"); MCHECK(dt_wait("GROOVE says: GROOVEBOX ON: HOLD SLIP LOOP TO OPEN", 1000), "GR3b a line says which button it is"); usleep(3000000);
    gq_new(); n = dq_tap(0x4115, 1, 0); MCHECK(n == 2 && dq_tap(0x4117, 1, 0) == 2 && dq_tap(0x4207, 1, 0) == 2, "GR4 SLIP LOOP tapped: the player gets press and release; pads and BACK are its own"); gq_wait(1000);
    MCHECK(!gq.added && gq.ear_top == 0, "GR5 not opened: nothing in the master, nothing in the headphones");

    n = gq_hold(1, 800); usleep(600000); MCHECK(!n && gq_box(190), "GR6 held: the player gets nothing of it, the panel is there");
    gq_wait(2500); MCHECK(gq.ear_top == 0 && !gq.added, "GR7 open, no pad pressed: still nothing to hear");
    n = dq_tap(0x4117, 1, 0); gq_wait(4000); gq_new(); gq_wait(7000); printf("    %d hats, worst %d us, peak %.3f\n", gq.hits, gq.worst_us, gq.ear_top);
    MCHECK(!n && gq.hits >= 30 && gq.hits <= 34 && gq.worst_us < 4000, "GR8 HATS: the pad is ours, and in the headphones they lie on deck 1's beats and between them");
    { char was[64]; sc_refresh(0); snprintf(was, sizeof was, "%s", sc_pads_x(0)); sc_refresh(1); printf("    lights: deck 1 %s, deck 2 %s\n", was, sc_pads(1)); MCHECK(!strncmp(was, "1 99 99 99 | 0 x", 16), "GR8b deck 1's pads: HATS is lit, the others are dark"); }
    MCHECK(!gq.added, "GR9 the master is the player's bit for bit: the room hears nothing");
    int mean = gq.hits ? gq.sum_us / gq.hits : 9999;            /* how long a hat takes to become loud: the same at every tempo */
    for (int mt = 1; mt >= 0; mt--) {                            /* with Master Tempo the deck's sound comes 47 samples (1.1 ms) later at + 4 %, and the hats with it */
        dq_put(0, dq_pos(0), 1.04); cv_stat[0][5] = 14565; ((uint8_t *)cv_stat[0])[46] = mt ? 0x10 : 0; gq.late = mt;
        gq_wait(3500); gq_new(); gq_wait(7000); int off = gq.hits ? gq.sum_us / gq.hits - mean : 9999; printf("    4 %% faster, Master Tempo %s: %d hats, worst %d us, mean %d us off\n", mt ? "on" : "off", gq.hits, gq.worst_us, off);
        MCHECK(gq.hits >= 31 && gq.hits <= 36 && gq.worst_us < 5000 && abs(off) < 500, mt ? "GR10 the tempo moved: they moved along, with Master Tempo's own delay" : "GR10b Master Tempo off: without that delay");
    }
    dq_put(0, dq_pos(0), 1); cv_stat[0][5] = 14005; ((uint8_t *)cv_stat[0])[46] = 0x10; gq_wait(1500);

    n = gq_turn(-4); for (int i = 0; i < 8; i++) n += dq_tap(0x4206, 0, 0); n += gq_turn(1); usleep(300000); gq_new(); gq_wait(2500);
    MCHECK(!n && !gq.added, "GR11 VOLUME, then to OUT, TURN to ROOM: before the PUSH the room hears nothing"); n = dq_tap(0x4206, 0, 0); gq_wait(6000); gq_new(); gq_wait(3000); printf("    room: %u blocks, peak %.3f; headphones %.4f\n", gq.added, gq.room_top, gq.ear_top);
    MCHECK(!n && gq.added > 100 && gq.room_top > 0.01f && gq.room_top <= 0.125f && !gq.over && gq.ear_top < 0.002f, "GR12 pushed: it is in the mix and no longer beside it, at 30 % well below the song");
    gq_turn(-1); dq_tap(0x4206, 0, 0); gq_wait(500); gq_new(); gq_wait(2500); MCHECK(!gq.added && gq.ear_top > 0.01f, "GR13 back to HEADPHONES: at once out of the room");
    n = dq_tap(0x4207, 0, 0); usleep(500000); MCHECK(!n && gq_box(22) && gq_turn(1) == 1, "GR14 BACK: one thin line, and the knob is the player's");
    MCHECK(dq_tap(0x0409, 0, 0) == 2 && gq_box(22), "GR14a with the stock keys for screens TRACK MARK is the player's"); GQ_CFG("groove = on\nscreen_keys = extendrr\n"); usleep(1500000);
    n = dq_tap(0x0409, 0, 0); usleep(500000); int back = gq_box(190); mk_key(0x4117, 2, 0, 0); usleep(100000); n += gq_turn(1); gq_new(); gq_wait(1500); mk_key(0x4117, 2, 2, 0); MCHECK(!n && back && gq.ear_top > 0.01f, "GR14b TRACK MARK: the panel is back; a chord pad held and TURN: another chord, it plays on");
    n = dq_tap(0x0409, 0, 0); usleep(500000); MCHECK(!n && gq_box(22) && dq_tap(0x0409, 0, 1) == 2, "GR14c TRACK MARK again: the thin line. SHIFT + TRACK MARK is the player's"); GQ_CFG("groove = on\n"); usleep(1500000);
    n = dq_tap(0x4118, 2, 0); gq_new(); gq_wait(1500); printf("    chord: peak %.3f\n", gq.ear_top); MCHECK(!n && GLOG("GROOVE on"), "GR15 deck 2's pad is ours");
    n = dq_tap(0x4112, 2, 0); MCHECK(GLOG("GROOVE deck 2: the pads are the player.s again") && dq_tap(0x4118, 2, 0) == 2 && !dq_tap(0x4119, 1, 0), "GR16 HOT CUE on deck 2: its pads are hot cues again, deck 1's are not");
    dq_tap(0x4119, 1, 0); gq_wait(2500);
    jf_play = 0; gq_wait(700); gq_new(); gq_wait(1500); MCHECK(gq.ear_top == 0, "GR17 deck 1 stops: silent"); dq_put(0, dq_pos(0), 1); jf_play = 1; gq_wait(4500); gq_new(); gq_wait(2500); MCHECK(gq.hits > 3, "GR18 it plays again: so do the hats");
    n = dq_tap(0x4207, 1, 1); gq_wait(3000); gq_new(); gq_wait(2500); MCHECK(n == 2 && gq.hits > 3 && gq_box(22), "GR18b SHIFT + BACK with only the line: the player's, and the drums play on");
    gq_hold(1, 800); usleep(400000); int there = gq_box(190); n = dq_tap(0x4207, 1, 1); usleep(500000); there += gq_box(22); gq_new(); gq_wait(2500); MCHECK(there == 2 && !n && gq.hits > 3, "GR18c SHIFT + BACK with the panel: it hides, no music stops");
    gq_hold(1, 800); usleep(400000); there = gq_box(190); n = gq_hold(1, 800); usleep(500000); MCHECK(there && !n && gq_box(22), "GR18d SLIP LOOP held shows it, and held again hides it"); gq_hold(1, 800); usleep(400000);
    n = gq_turn(-1); gq_new(); gq_wait(2500); int on = gq.hits; n += dq_tap(0x4206, 0, 0); gq_wait(6000); gq_new(); gq_wait(1500);
    MCHECK(!n && on > 3 && dt_wait("GROOVE goes out: STOP", 1000) && dt_wait("GROOVE off .faded out", 6000) && gq.ear_top == 0 && !gq.added && dq_tap(0x4117, 1, 0) == 2 && GLOG("GROOVE_COST blocks="), "GR19 OUT at STOP plays on until the PUSH: then it goes out by itself, every pad is the player's, the cost is in the log");
    gq_hold(2, 800); usleep(300000); n = dq_tap(0x4207, 1, 1); MCHECK(!n && dt_wait("GROOVE goes out: SHIFT . BACK", 1000) && dt_wait("GROOVE off", 6000) && dq_tap(0x4117, 1, 0) == 2, "GR19b nothing is in: SHIFT + BACK puts it away, the pads are the player's");
    usleep(500000); gq_hold(2, 800); usleep(300000); dq_tap(0x4117, 1, 0); gq_wait(4000); dq_tap(0x0409, 0, 1); usleep(500000); dq_fresh(); there = gq_box(22); n = dq_tap(0x4115, 1, 1);      /* the screen keys are the player's since GR14c: the line comes with SHIFT + TRACK MARK */
    MCHECK(there && !n && dt_wait("GROOVE goes out: SHIFT . its button", 1000) && dt_wait("GROOVE off", 6000) && dq_tap(0x4117, 1, 0) == 2 && dq_tap(0x4115, 1, 1) == 2, "GR19c SHIFT + SLIP LOOP, only the line is there: it goes out; and once it is out that press is the player's");
    usleep(500000); gq_hold(2, 800); usleep(300000); dq_tap(0x4117, 1, 0); gq_wait(4000); gq_new(); GQ_CFG("groove = on\nmods = off\n"); usleep(700000); gq_new(); gq_wait(1000);
    MCHECK(gq.ear_top == 0 && dq_tap(0x4117, 1, 0) == 2 && dt_wait("GROOVE off .all mods off", 1000), "GR20 all mods off: silent at once, the keys are the player's"); GQ_CFG("groove = on\n"); usleep(1500000);

    /* deck 3 or this */
    dq_fresh(); gq_hold(1, 800); GQ_CFG("groove = on\ndeckc = mix\n");
    MCHECK(dt_wait("GROOVEBOX OFF, EXTRA DECKS ON", 4000) && dt_wait("DECKC on: in the headphones, and on", 5000) && GLOG("SETTING groove = off"), "GR21 deck 3 is switched on: the groovebox goes and says so, deck 3 has its way into the headphones"); usleep(900000); gq_box(22);
    dq_fresh(); GQ_CFG("groove = off\ndeckc = mix\n"); usleep(1500000); GQ_CFG("groove = on\ndeckc = mix\n");
    MCHECK(dt_wait("EXTRA DECKS OFF, GROOVEBOX ON: HOLD SLIP LOOP", 4000) && dt_wait("GROOVE ready: hold SLIP LOOP", 12000) && !GLOG("GROOVE_REFUSED|DECKC refused"), "GR22 the groovebox is switched on: deck 3 goes, and it is there");
    GQ_CFG("groove = off\ndeckc = off\n"); usleep(1500000); int left = 60; while (left-- && (gq_threads() || W32(HPCH_SLOT_UPDATE) != A_HPCH_UPDATE)) usleep(200000);
    MCHECK(W32(HPCH_SLOT_UPDATE) == A_HPCH_UPDATE && !gq_threads(), "GR23 off again: the headphones' function is the player's, no thread");

    /* the demo */
    dq_fresh(); gq_new(); GQ_CFG("groove = demo\n"); MCHECK(dt_wait("GROOVE_DEMO begins: headphones only", 9000), "GR30 DEMO: it opens by itself"); usleep(300000); MCHECK(gq_box(190), "GR31 with the panel, which says what is heard");
    gq_wait(11500); gq_new(); gq_wait(3500); printf("    demo: %d hits in the headphones, peak %.3f\n", gq.hits, gq.ear_top); MCHECK(gq.hits > 6 && gq.ear_top > 0.01f && !gq.added, "GR32 its hats are in the headphones, the master is the player's bit for bit");
    n = dq_tap(0x4119, 1, 0); MCHECK(!n && dt_wait("GROOVE_DEMO ends after [0-9]+ bars: a key", 2000) && dt_wait("SETTING groove = on", 3000), "GR33 PAD 3 ends it; the setting is ON");
    gq_wait(4000); gq_new(); gq_wait(2000); MCHECK(gq.hits > 3 && !gq.added && LIVECOUNT("GROOVE_DEMO begins") == 1, "GR34 what played plays on for the DJ, the demo does not begin again");
    GQ_CFG("groove = off\n"); left = 60; while (left-- && (gq_threads() || W32(HPCH_SLOT_UPDATE) != A_HPCH_UPDATE)) usleep(200000); MCHECK(left > 0 && !gq_threads(), "GR35 off: the player is itself again");
done:
    MCHECK(!GLOG("CRASH|SIGSEGV"), "GR24 nothing broke");
    system("grep -E 'GROOVE|SIG|CRASH' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -40 | sed 's/^/    | /'");
    gq.stop = 1; pthread_join(th, NULL);
    printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS");
    return fails ? 1 : 0;
}
