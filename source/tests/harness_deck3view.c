/* harness_deck3view.c -- ExtendRR bench: harness mode `deckc_view`: deck 3 in CDJ View's four layouts, the mixer, "Show me how".
 * Included by harness.c after harness_deckc.c, whose song, sound and buttons it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real picture on the fake screen. Then the stock screen: the strip, the mixer, a list. The deck in hand has the lighter title bar: with deck 3 in hand that is where deck 3 is, and
 * nowhere else. Meanwhile deck 3 has to stay on the beat. DECK3_PICS=<folder> writes what is on the screen to files there, to look at.
 */
#define DV_LIFT 0x32b6                   /* F_LIFT, dc_face.h */
#define DV_CFG(layout, how) SETCFG("rrfx = on\nfxeq = on\nsplash = off\nwave = on\nwave_overview = off\nwave_media = /dev/shm/extendrr/cmedia\nmenu_fb = " FAKEFB1 "\nbrowser = stock\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nview = cdj view\ncdjview_layout = " layout "\ndeckc_gap = 900000\ndeckc_left = 500\ndeckc_fader = left\ndeckc = " how "\n")
static uint16_t dv_a[CV_N], dv_b[CV_N];
static int dv_lift(const uint16_t *p, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += p[y * 800 + x] == DV_LIFT; return n; }
#include "../src/mods/deckc/dc_face.h"
#include "../src/mods/deckc/dc_mixer.h"
#define DV_MY (CDJV_H - mixer_h(3) - 2)           /* the mixer lies at the bottom, a panel and no page */
static int dv_ink(const uint16_t *p, int wide, uint16_t c, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += p[y * wide + x] == c; return n; }
static void dv_save(const char *name, const uint16_t *p)
{
    char f[80]; const char *to = getenv("DECK3_PICS"); if (!to) return;
    snprintf(f, sizeof f, "%s/deck3_%s.ppm", to, name); FILE *o = fopen(f, "wb"); if (!o) return;
    fprintf(o, "P6 800 480 255\n"); for (int i = 0; i < CV_N; i++) { fputc((p[i] >> 11) << 3, o); fputc((p[i] >> 5 & 63) << 2, o); fputc((p[i] & 31) << 3, o); }
    fclose(o);
}
static void *dv_screen(void *arg) { (void)arg; for (;;) cv_play(400); return NULL; }      /* the player's own drawing goes on, CDJ View's clock */
static int dv_at(const char *name, int x0, int y0, int x1, int y1)         /* the lighter bar is in there and nowhere else */
{
    cv_snap(dv_a); dv_save(name, dv_a); int in = dv_lift(dv_a, x0, y0, x1, y1), all = dv_lift(dv_a, 0, 0, 800, 480);
    printf("    %s: %d in its place, %d elsewhere\n", name, in, all - in); return in > 1000 && in == all;
}
#define DV_VIEW "xrr-cdjview"
/* Processor time of the threads whose name begins like that, in ms (their stat: ticks of 10 ms) */
static long dv_ms(const char *part)
{
    long all = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; char p[64], b[400];
    while (d && (e = readdir(d))) {
        snprintf(p, sizeof p, "/proc/self/task/%.12s/stat", e->d_name); FILE *f = e->d_name[0] != '.' ? fopen(p, "r") : NULL; if (!f) continue;
        size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
        char *o = strchr(b, '('), *c = strrchr(b, ')'); unsigned long u = 0, s = 0;
        if (o && c && !strncmp(o + 1, part, strlen(part)) && sscanf(c + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &u, &s) == 2) all += (long)(u + s) * 10;
    }
    if (d) closedir(d);
    return all;
}
static int dv_rate(void)                         /* new pictures a second: how often the middle of deck 3's waveform is another one */
{
    static uint16_t was[184]; int n = 0; memset(was, 0, sizeof was);
    for (long end = hms() + 5000; hms() < end; usleep(4000)) { cv_snap(dv_b); const uint16_t *p = dv_b + 150 * 800 + 615; if (memcmp(p, was, sizeof was)) { memcpy(was, p, sizeof was); n++; } }
    return n / 5;
}
static void dv_draws(const char *name)           /* what CDJ View's own thread and deck 3's take, a second */
{
    long v = dv_ms(DV_VIEW), k = dv_ms("xrr-deckc"); usleep(8000000);
    printf("    drawing, %s: CDJ View %ld ms a second, deck 3's own thread %ld\n", name, (dv_ms(DV_VIEW) - v) / 8, (dv_ms("xrr-deckc") - k) / 8);
}
/* The stock effects FX EQ and the riser ask for, as harness_riser.c has them: without them FX EQ is refused and nobody has the MIC EQ knobs */
static void dv_effects(void)
{
    static const uint32_t SL[12][2] = { {0x3c3e98,0x6d2d0},{0x3c3fe8,0x6ec84},{0x3c5110,0x70360},{0x3c51f0,0x712c8},{0x3c53b8,0x7197c},
        {0x3ca830,0x98474},{0x3ca8f8,0x98f80},{0x3ca9a0,0x99c00},{0x3d29c0,0x9d05c},{0x3d2ad0,0x9ea10},{0x3d2b70,0x9f5b4},{0x3d3058,0xa0c04} };
    for (int i = 0; i < 12; i++) { dq_page(SL[i][1]); dq_page(SL[i][0]); stub(SL[i][1], s_fx_exec); W32(SL[i][0] + 16) = SL[i][1]; W32(SL[i][0] + 24) = 0x6bf18; }
    uint32_t *o = (uint32_t *)0x6b59c; dq_page(0x6b59c); o[0] = 0xe92d45f8; o[1] = 0xe1a06001; o[2] = 0xe8bd45f8; o[3] = 0xe51ff004; o[4] = (uint32_t)(uintptr_t)s_operate; __builtin___clear_cache((char *)o, (char *)(o + 5));
}
static void dv_mic(uint32_t slot, uint32_t v) { ((int (*)(void *, uint32_t))(uintptr_t)W32(slot))(0, v); }       /* MicInnards: MIC switch, EQ HI, EQ LOW */
static void dv_low(float v) { uint32_t u; memcpy(&u, &v, 4); dv_mic(0x477968, u); usleep(250000); }
static int dv_hold(void) { int n = g_onkey_calls; mk_key(0x420e, 0, 0, 0); usleep(800000); mk_key(0x420e, 0, 2, 0); return g_onkey_calls - n; }          /* DECK 1/2 held: the mixer */
static void dv_xf(float to) { for (int i = 1; i <= 20; i++) { cv_cross(to * (float)i / 20); usleep(30000); } }              /* from its silent end, as a hand does it */
/* What deck 3 and the pictures take with this picture on the screen: the line the deck writes every 10 s */
static void dv_cost(const char *name)
{
    char c[200]; dq_fresh(); if (!dt_wait("DECKC cost", 14000)) return;
    snprintf(c, sizeof c, "grep -a 'DECKC cost' /dev/shm/extendrr/extendrr.log | tail -1 | sed 's/.*core: /    cost, %s: /'", name); fflush(stdout); if (system(c)) return;
}
/* Beside the stock screen: its plane as wide and high as the strip, between the two stock waveforms (dc_strip.h) */
#define DV_STOCK(how) SETCFG("deckc_stock = " how "\nrrfx = on\nfxeq = on\nsplash = off\nmenu_fb = " FAKEFB1 "\nbrowser = stock\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nview = player\ndeckc_gap = 900000\ndeckc_left = 500\ndeckc_fader = left\ndeckc = mix\n")
static int dv_strip(const char *name)
{
    int n = 0, is = ffb_var.xres == 536 && ffb_var.yres == 58 && ffb_x == 132 && ffb_y == 124 && ffb_blank == FB_BLANK_UNBLANK;
    cv_snap(dv_a); for (int i = 0; i < 536 * 58; i++) n += dv_a[i] == DV_LIFT;
    printf("    %s: plane %u x %u at %d,%d, blank %d, %d lighter\n", name, ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_blank, n); return is && n > 200;
}
static void dv_stock(void)
{
    dq_tap(0x4102, 1, 0); usleep(500000); dq_tap(0x4101, 1, 0); DV_STOCK("strip"); usleep(6000000);
    MCHECK(dv_strip("stock"), "DS1 the stock screen: deck 3 is a strip between the two waveforms, and lighter, for its buttons are in hand");
    dv_cost("stock screen"); MCHECK(dq_intime(9000, 5000), "DS2 and on the beats");
    MCHECK(dv_hold() == 0 && !usleep(900000) && (int)ffb_var.xres == MIXER_W && (int)ffb_var.yres == mixer_h(3) && ffb_blank == FB_BLANK_UNBLANK, "DS3 the same key opens the mixer over the stock screen, a panel at the bottom"); cv_snap(dv_a); dv_save("mixer_stock", dv_a);
    MCHECK(dv_ink(dv_a, MIXER_W, F_NAVY, 0, 0, MIXER_W, MIXER_HEAD) > 10000, "DS4 with its head");
    MCHECK(dq_tap(0x4207, 0, 0) == 0 && !usleep(900000) && dv_strip("after BACK"), "DS5 BACK closes it, and the player does not get that BACK");
    MCHECK(dq_tap(0x4207, 0, 0) == 2, "DS6 the next BACK is the player's");
    MCHECK(dq_tap(0x420e, 0, 0) == 0 && !usleep(600000) && ffb_var.yres == 58 && ffb_blank == FB_BLANK_UNBLANK, "DS6b DECK 1/2 tapped: the strip stays, with the boxes"); cv_snap(dv_a); dv_save("boxes_stock", dv_a); usleep(2800000); dq_tap(0x420e, 0, 0); usleep(2800000);
    W32(UI_BROWSE) = UIB_MODE_LIST; usleep(6000000); MCHECK(ffb_blank != FB_BLANK_UNBLANK, "DS7 the stock list is up: nothing lies over it"); W32(UI_BROWSE) = UIB_MODE_PLAY; usleep(900000);
    MCHECK(dv_strip("back from the list"), "DS8 on the decks again: the strip again");
    /* the other way, as delivered: Deck 3 in the place of deck 1, the rest of the plane see-through. Below, all of its side is ours */
    DV_STOCK("swap"); usleep(5000000); cv_snap(dv_a); int box = 0, holes = 0, open_ = 0;
    for (int y = 40; y < 130; y++) for (int x = 140; x < 660; x++) box += dv_a[y * 800 + x] != 0;
    for (int y = 0; y < 480; y++) for (int x = 0; x < 800; x++) { const int ours = (x < 688 && y >= 14 && y < 154) || (x < 400 && y >= 310); if (!ours) holes += dv_a[y * 800 + x] == 0; else open_ += dv_a[y * 800 + x] == 0; }
    printf("    swap: plane %u x %u at %d,%d, see-through %d, box %d, holes %d\n", ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_key, box, holes); dv_save("swap_stock", dv_a);
    MCHECK(ffb_var.xres == 800 && ffb_var.yres == 480 && !ffb_x && !ffb_y && ffb_key == 1 && ffb_blank == FB_BLANK_UNBLANK, "DS9 swap: one plane over all of it, with its see-through colour");
    MCHECK(box == 90 * 520 && !open_ && holes >= 800 * 480 - 688 * 140 - 400 * 170 - 536 * 20, "DS10 Deck 3's two panels are solid; Beat FX, deck 2 and its panel are the player's own, but for one line between the waveforms");
    dv_cost("stock screen, swapped"); MCHECK(dq_intime(9000, 5000), "DS11 and on the beats");
    W32(UI_BROWSE) = UIB_MODE_LIST; usleep(6000000); MCHECK(ffb_blank != FB_BLANK_UNBLANK && !ffb_key, "DS12 the stock list is up: the plane is gone, its colour is off"); W32(UI_BROWSE) = UIB_MODE_PLAY; usleep(900000);
    MCHECK(ffb_key == 1 && ffb_blank == FB_BLANK_UNBLANK, "DS13 and back");
}
static void deckc_view(void)
{
    pthread_t th; pthread_create(&th, NULL, dv_screen, NULL);
    for (int d = 0; d < 2; d++) strcpy(dt_file[d].path, cv_impl[d]);          /* CDJ View's own songs, which have a waveform: three to draw */
    dv_mic(0x47795c, 0);                     /* the MIC switch is on OFF */
    cv_cross(0.5f); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 1); W32(UI_BROWSE) = UIB_MODE_PLAY; cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; dq_fresh(); DV_CFG("vertical", "mix");
    MCHECK(dt_wait("DECKC on", 6000) && dt_wait("CDJVIEW_SHOWN", 6000), "DV1 CDJ View VERTICAL is up, deck 3 is on without a song"); usleep(1500000); cv_snap(dv_a); { int two = 0; for (int y = 0; y < 90; y++) for (int x = 537; x < 800; x++) two += dv_a[y * 800 + x] != 0; printf("    ready in the background: %d in the third column\n", two); }
    { int (*reveal)(int) = (int (*)(int))ar_find("xrr_deckc_show"); MCHECK(reveal && !reveal(3), "DV1b the menu's 3 decks: chosen, without a song"); } usleep(3500000); cv_snap(dv_a); dv_save("none", dv_a);
    if (!cv_up()) system("grep -a 'cdjview\\|CDJVIEW\\|SETTING' /dev/shm/extendrr/extendrr.log | cut -c1-200 | tail -12");
    int lit = 0; for (int y = 0; y < 430; y++) for (int x = 537; x < 800; x++) lit += dv_a[y * 800 + x] != 0;
    MCHECK(cv_up() && lit > 8000 && dv_lift(dv_a, 536, 0, 800, 480) == 0 && dv_lift(dv_a, 0, 0, 264, 90) > 1000 && dv_lift(dv_a, 264, 0, 536, 480) == 0, "DV2 the third column is there, empty, in nobody's hand: the left side is deck 1, which has the mark");
    MCHECK(DLOG("FXEQ deck 3 is on: mic OFF .knobs = deck 3"), "DV2b FX EQ is on, as delivered: with deck 3 on the MIC EQ knobs are deck 3's");
    W32(UI_BROWSE) = UIB_MODE_LIST; usleep(400000); int kept = dq_tap(0x4310, 2, 1) == 0, came = dt_wait("DECKC song: [0-9]+ beats, [0-9]+ hot cues, 36000 waveform columns", 8000);
    if (!kept || !came) { printf("    kept %d, came %d\n", kept, came); fflush(stdout); DQ_SHOW(); }
    MCHECK(kept && came, "DV3 SHIFT + LOAD 2 in the list: a song on deck 3, with its beats and its waveform"); W32(UI_BROWSE) = UIB_MODE_PLAY; usleep(2000000); dq_tap(0x4101, 1, 0); usleep(8000000);
    MCHECK(dv_at("vertical", 536, 0, 800, 432) && cv_up(), "DV4 VERTICAL: the right column is deck 3's and lighter"); usleep(500000); cv_snap(dv_b);
    MCHECK(cv_differ(dv_a, dv_b, 615, 46, 184, 300, 1) > 200, "DV5 its waveform moves");
    int all = dt_wait("CDJ View draws all of its pictures", 12000), rate = dv_rate(); printf("    %d pictures a second with deck 3 on, cpu1 %s\n", rate, all ? "has enough left" : "is short here: DV5b has nothing to look at");
    MCHECK(!all || rate > 11, "DV5b with deck 3 on CDJ View draws all its pictures, 20 a second, as long as cpu1 has enough left");
    dv_cost("vertical"); dv_draws("vertical, three decks"); MCHECK(dq_intime(9000, 5000) && dq.master == 0, "DV6 meanwhile it lies on deck 1's beats, and the master is decks 1 and 2 bit for bit");
    cv_cross(0); usleep(600000); dv_xf(0.5f); usleep(1200000); cv_snap(dv_a); dv_save("room", dv_a);
    MCHECK(dq.master > 0 && cv_differ(dv_a, dv_b, 536, 347, 264, 86, 1) > 50, "DV7 the crossfader opens it, and the column says how far"); cv_cross(0); usleep(600000);
    MCHECK(dq_tap(0x420b, 0, 0) == 2, "DV7b TAG TRACK is not deck 3's");
    dv_hold(); usleep(900000); cv_snap(dv_a); dv_save("mixer", dv_a); usleep(700000); cv_snap(dv_b); MCHECK(dv_ink(dv_a, 800, F_NAVY, MIXER_X, DV_MY, MIXER_X + MIXER_W, DV_MY + MIXER_HEAD) > 10000 && cv_differ(dv_a, dv_b, 0, 0, 800, DV_MY, 1) > 500, "DV8 DECK 1/2 held: the mixer at the bottom, and CDJ View goes on above it");
    { const int lines = LIVECOUNT("CDJVIEW_(SET|QUICK|INFO)|SETTING "), got = dq_tap(0x4206, 0, 0); usleep(700000); cv_snap(dv_b);
      MCHECK(!got && LIVECOUNT("CDJVIEW_(SET|QUICK|INFO)|SETTING ") == lines && dv_ink(dv_b, 800, F_NAVY, MIXER_X, DV_MY, MIXER_X + MIXER_W, DV_MY + MIXER_HEAD) > 10000, "DV8a PUSH on the mixer: nothing happens, not in the player, not in CDJ View behind it (its layout stays), and no setting changes"); }
    dv_low(0.4f); usleep(500000); cv_snap(dv_a); dv_low(0); dv_low(0.25f); dv_low(0.5f); usleep(700000); cv_snap(dv_b); dv_save("mixer_low", dv_b);
    MCHECK(cv_differ(dv_a, dv_b, 560, DV_MY + MIXER_HEAD + 2 * MIXER_ROW, 230, MIXER_ROW, 1) > 60 && !cv_differ(dv_a, dv_b, 560, DV_MY + MIXER_HEAD, 230, 2 * MIXER_ROW, 1), "DV8b MIC EQ LOW all the way left, then to the middle: the row of deck 3 says so, decks 1 and 2 stay");
    dv_cost("mixer"); MCHECK(dq_intime(9000, 5000), "DV9 with the mixer on the screen it lies on the beats too"); dv_hold(); usleep(900000); int again = dv_at("again", 536, 0, 800, 432); if (!again) { usleep(500000); again = dv_at("again", 536, 0, 800, 432); }          /* on a slow machine the song is in its last 30 s by now: its title flashes red, half a second each */
    MCHECK(again && cv_up(), "DV10 and once more: CDJ View again");
    dq_tap(0x4102, 1, 0); usleep(500000); dq_tap(0x4101, 1, 0); usleep(5000000);              /* from its beginning again: the song has 90 s */
    dq_fresh(); DV_CFG("stacked", "mix"); usleep(3000000); MCHECK(dv_at("stacked", 0, 290, 800, 432), "DV11 STACKED: the third row"); dv_cost("stacked"); dv_draws("stacked, three decks");
    DV_CFG("double", "mix"); usleep(3000000); dv_at("double", 536, 227, 800, 432); int row = 0, panel = dv_lift(dv_a, 536, 227, 800, 432); for (int y = 152; y < 227; y++) for (int x = 0; x < 38; x++) row += !dv_a[y * 800 + x];
    printf("    %d black dots in its number\n", row); MCHECK(row > 400 && panel > 1000 && panel == dv_lift(dv_a, 0, 0, 800, 480), "DV12 DOUBLE: the third panel, and its number beside the third waveform, with the black line inside: it is in hand"); dv_cost("double"); dv_draws("double, three decks");
    dq_tap(0x4102, 1, 0); usleep(500000); dq_tap(0x4101, 1, 0); usleep(3000000);
    DV_CFG("single", "mix"); usleep(3000000); MCHECK(dv_at("single", 0, 0, 800, 264), "DV13 SINGLE: the large one, for its buttons are in hand"); dv_cost("single"); dv_draws("single, three decks"); MCHECK(dq_intime(9000, 5000), "DV14 and on the beats");
    /* 25 December, on the unit: from VJ View to CDJ View with deck 3 on, and the whole screen flashed */
    { DV_CFG("stacked", "mix\nvj_picture = terrain"); usleep(2500000); int n = ffb_darks, puts = ffb_puts; SETKEY("view", "vj view"); usleep(2500000); int vj = cv_up() && DLOG("CDJVIEW_SHOWN visualiser");
      SETKEY("view", "cdj view"); usleep(2500000); int row = dv_at("from VJ View", 0, 290, 800, 432);
      printf("    dark %d times, %d new sizes\n", ffb_darks - n, ffb_puts - puts); MCHECK(vj && row && ffb_darks == n && ffb_puts == puts, "DV13b VJ View and back with deck 3 on: the screen is not given back in between, and deck 3's row is there"); }
    dv_stock();
    DV_CFG("single", "off"); usleep(5000000); cv_snap(dv_a); dv_save("off", dv_a);
    MCHECK(cv_up() && dv_lift(dv_a, 0, 0, 800, 480) == 0 && dq_gone(6000) && !DLOG("FELL"), "DV15 switched off: CDJ View as always, nothing left, nothing fell");
    dv_draws("single, two decks"); DV_CFG("vertical", "off"); usleep(3000000); dv_draws("vertical, two decks"); DV_CFG("stacked", "off"); usleep(3000000); dv_draws("stacked, two decks");
    DV_CFG("double", "off"); usleep(3000000); dv_draws("double, two decks");
    dq_fresh(); DV_CFG("vertical", "off\ndeckc_teach = on"); MCHECK(dt_wait("DECKC show me how: begins", 6000) && dt_wait("DECKC on", 6000), "DV16 Show me how: deck 3 comes on by itself, in the headphones"); usleep(3000000); cv_snap(dv_a); dv_save("teach", dv_a);
    MCHECK(cv_differ(dv_a, dv_b, 0, 0, 800, 440, 1) > 60000 && dv_a[10 * 800 + 400] == 0x21d0, "DV17 its page is on the screen"); int got = dq_tap(0x4207, 0, 0); MCHECK(got == 0 && dt_wait("DECKC show me how: left at step 1", 3000) && dq_gone(6000), "DV18 BACK leaves it, and deck 3 is off as before");
}
