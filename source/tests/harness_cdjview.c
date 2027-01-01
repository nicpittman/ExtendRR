/* harness_cdjview.c -- ExtendRR bench: harness modes `cdjview`, `cdjview_refused`, `cdjview_blind`, `cdjview_hands`, `cdjview_nomix` (CDJ View,
 * src/mods/cdjview, and who owns fb1, src/platform/display.c). Included by harness.c after
 * harness_jump.c and harness_keys.c: it reuses the fake PlayEngine (jf_setup: position, loop, a
 * 400-beat grid), the fake fb1 driver, the bench export.pdb and the key records.
 *
 * cv_play() lets time pass the way the PLAY screen does: the player's column function, through
 * wave.c's hook, about 20 times a second for both decks. Which screen is up and what the player has
 * to say are the words its own drawing code reads (platform/stockui.c): cv_screen(), CV_MSG_*.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/abi/rr108.h"                /* MIX_CODE: the words rrp_deck_mix asks for */
#define CV(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define CV_LOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define CV_N (800 * 480)
#define CV_REC(d) ((volatile uint8_t *)(uintptr_t)(0x1e291a4 + 0x1610 + (d) * 0x5c))

static void cv_play(int ms)
{
    typedef __attribute__((pcs("aapcs-vfp"))) void (*wf)(int, int, int, int, float);
    for (int t = 0; t < ms; t += 40) {
        for (int d = 0; d < 2; d++) ((wf)(uintptr_t)0x1f4dfc)(d, 268, 100, 101, 1.0f);
        usleep(40000);
    }
}
#define CV_MSG_STATUS 0x1e16ae8
#define CV_MSG_BROWSE 0x39e9acc
#define CV_MSG_DECK(d) (0x1e16af8 + 4 * (d))
#define CV_ENTRY(i) (0x4c437c + 20 * (i))
/* ui_Browser_WindowSet: entry i of the table is the one shown; menu = its menu window is up as well */
static void cv_screen(int i, int menu) { for (int k = 0; k < 6; k++) W32(CV_ENTRY(k) + 8) = k == i; W32(0x176a830) = (uint32_t)menu; }
static void cv_words(uint32_t a, int n, const uint32_t *w) { for (int i = 0; i < n; i++) W32(a + 4 * (uint32_t)i) = w[i]; }
static void cv_stock(void)
{
    static const uintptr_t PAGE[] = { 0xee000, 0x18b000, 0x236000, 0x237000, 0x4c4000, 0x176a000, 0x1e16000, 0x39e9000, 0x39f8000 };
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) map_page(PAGE[i]);
    cv_words(0xeeb2c, 5, (const uint32_t[]){ 0xe92d41f0, 0xeb013b84, 0xe3a02d55, 0xe59f30b4, 0xe301153c }); W32(0xeebf4) = 0x1e155ac;
    cv_words(0x18b71c, 2, (const uint32_t[]){ 0xe3093acc, 0xe340339e });
    cv_words(0x18b644, 3, (const uint32_t[]){ 0xe2800e55, 0xe30535ac, 0xe2800002 });
    cv_words(0x236ce8, 2, (const uint32_t[]){ 0xe5d30030, 0xe7e001d0 });
    cv_words(0x2370b8, 2, (const uint32_t[]){ 0xe0233290, 0xe5930070 });
    cv_words(0x236a50, 2, (const uint32_t[]){ 0x05d30021, 0x012fff1e });
    for (int k = 0; k < 6; k++) W32(CV_ENTRY(k)) = (uint32_t)k;
    cv_screen(0, 0);
}
static int cv_boot(void) { return ffb_var.xres == 240 && ffb_var.yres_virtual == 960 && ffb_blank == FB_BLANK_POWERDOWN && ffb_x == 0 && ffb_y == 0; }
static int cv_up(void) { return ffb_var.xres == 800 && ffb_var.yres == 480 && ffb_x == 0 && ffb_y == 0 && ffb_alpha == 255 && ffb_blank == FB_BLANK_UNBLANK; }
static void cv_snap(uint16_t *px)
{
    int fd = open(FAKEFB1, O_RDONLY);
    memset(px, 0, CV_N * 2);
    if (fd >= 0) { pread(fd, px, CV_N * 2, 0); close(fd); }
}
/* pixels that differ inside (in = 1) or outside (in = 0) a rectangle */
static int cv_differ(const uint16_t *a, const uint16_t *b, int x, int y, int w, int h, int in)
{
    int n = 0;
    for (int j = 0; j < 480; j++) for (int i = 0; i < 800; i++)
        if ((i >= x && i < x + w && j >= y && j < y + h) == in) n += a[j * 800 + i] != b[j * 800 + i];
    return n;
}
static void cv_load(int d, unsigned state, unsigned id) { CV_REC(d)[9] = 2; memcpy((void *)(CV_REC(d) + 12), &id, 4); *(volatile uint32_t *)CV_REC(d) = state; }
/* write_anlz makes every entry the same; give the bars a shape, so a moving waveform moves pixels */
static void cv_shape(const char *ex, int n)
{
    FILE *f = fopen(ex, "r+b"); if (!f) return;
    fseek(f, 52, SEEK_SET);
    for (int i = 0; i < n; i++) { fputc(10 + i * 7 % 50, f); fputc(10 + i / 9 % 30, f); fputc(5 + i / 40 % 20, f); }
    fclose(f);
}
static int cv_old;                         /* cdjview = double, as files before `view` had it; mode cdjview */
static void cv_cfg(const char *view, const char *more)      /* BROWSE is the player's, unless `more` says something about it */
{
    char t[1000], v[80];
    if (cv_old) snprintf(v, sizeof v, "cdjview = %s\n", view);
    else if (!strcmp(view, "off")) snprintf(v, sizeof v, "view = player\n");
    else if (!*view) snprintf(v, sizeof v, "view = cdj view\n");      /* no word on how it looks */
    else snprintf(v, sizeof v, "view = cdj view\ncdjview_layout = %s\n", view);
    snprintf(t, sizeof t, "rrfx = on\nwave = on\nwave_overview = off\nwave_media = /dev/shm/extendrr/cmedia\nbrowse = on\nbrowse_settle_ms = 200\n"
             "browse_media = /dev/shm/extendrr/cmedia\nmenu_fb = " FAKEFB1 "\n%s%s%s", v, strstr(more, "browser =") ? "" : "browser = stock\n", more);
    SETCFG(t);
}
static int cv_says(const char *key, const char *val)      /* the menu's value of a setting: the last one the log has */
{
    char c[200];
    snprintf(c, sizeof c, "grep 'SETTING %s = ' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q '= %s (MODS'", key, val);
    return system(c) == 0;
}
static const uint16_t cv_ok = 72 >> 3 << 11 | 240 >> 2 << 5 | 112 >> 3;                   /* cdjview_int.h T_OK */
static void cv_menu(void) { mk_key(0x4103, 1, 0, 0); mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); mk_key(0x4103, 1, 2, 0); }   /* SHIFT + MENU */
static void cv_back(void) { mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); }

/* two loaded, playing decks with waveforms and texts, the PLAY screen's own words, the fake plane */
static uint32_t cv_stat[2][0x260 / 4];
static void cv_code(const uint32_t (*c)[3], unsigned n);
static char cv_impl[3][256] = { "/dev/shm/extendrr/cmedia/usb1/sda/Contents/Alpha Night.mp3", "/dev/shm/extendrr/cmedia/usb1/sda/Contents/beta.wav",
                                "/dev/shm/extendrr/cmedia/usb1/sda/Contents/beta.wav" };
static void cv_mark(int shift) { if (shift) mk_key(0x4103, 1, 0, 0); mk_key(0x0409, 0, 0, 0); mk_key(0x0409, 0, 2, 0); if (shift) mk_key(0x4103, 1, 2, 0); usleep(60000); }
static uint16_t c_beat[CV_N];
static void cv_beat(int up) { unsigned k = up ? 0x4492 : 0x4491; mk_key(k, 0, 0, 0); mk_key(k, 0, 2, 0); cv_play(700); }      /* BEAT > or < */
static int cv_count(const uint16_t *p, uint16_t c) { int n = 0; for (int i = 0; i < CV_N; i++) n += p[i] == c; return n; }
static void cv_entries(uint16_t color)                          /* the player's own waveform, all of it in that colour (WV_ENTRIES) */
{
    static uint8_t e[2][36000 * 8]; static uint32_t own[2], *block[2];
    for (int d = 0; d < 2; d++) {
        for (int i = 0; i < 36000; i++) { uint8_t *p = e[d] + i * 8; p[0] = (uint8_t)(20 + i % 30); p[4] = (uint8_t)color; p[5] = (uint8_t)(color >> 8); }
        if (!block[d]) block[d] = calloc(1, WV_ENTRIES + 16);
        block[d][0] = 36000; static uint32_t marks[36000 * 4]; block[d][WV_FLAGS / 4] = (uint32_t)(uintptr_t)marks; block[d][WV_ENTRIES / 4] = (uint32_t)(uintptr_t)e[d]; own[d] = (uint32_t)(uintptr_t)block[d]; W32(WV_ST + d * 32 + 4) = (uint32_t)(uintptr_t)&own[d];
    }
    /* its whole song: outer part 40 high in that colour, inner 15 in 0x07ef (WV_WHOLE) */
    static const uint32_t C[][2] = WV_WHOLE_CODE; static int there;
    if (!there) { there = 1; map_page(0x224000); map_page(0x225000); map_page(0x1e74000); map_page(0x1e75000); for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i][0]) = C[i][1]; }
    for (int d = 0; d < 2; d++) for (int i = 0; i < WV_WHOLE_N; i++) { uint16_t *w = (uint16_t *)(uintptr_t)(WV_WHOLE + (uint32_t)d * WV_WHOLE_STRIDE + (uint32_t)i * 6); w[0] = color; w[1] = 0x07ef; w[2] = 40 | 15 << 6; }
}
/* which COLOR FX is lit: the player's call with the words we look for (CFXTYPE_CODE), then on to cv_getcolor */
static volatile int cv_color;
static int cv_getcolor(void *dj, int ch) { (void)dj; (void)ch; return cv_color; }
static void cv_colors(void)
{
    static uint32_t dj; const uint32_t W[][3] = { { 0x4b4e0, 0xe92d41f0, 0xe1a05001 }, { 0x4b4e8, 0xe59f6098, 0xe1a04002 }, { 0x4b598, 0xe92d40f8, 0xe1a05001 }, { 0x4b5a0, 0xe59f4090, 0xe5940000 },
        { 0x4b5a8, 0xe8bd40f8, 0xe51ff004 }, { 0x4b5b0, (uint32_t)(uintptr_t)cv_getcolor, 0 }, { 0x4b638, (uint32_t)(uintptr_t)&dj, 0 }, { 0x77c78, 0xe5903078, 0xe3530000 }, { 0x77c80, 0x13530005, 0x05801044 } };
    cv_code(W, sizeof W / sizeof *W); __builtin___clear_cache((char *)0x4b4e0, (char *)0x4b640);
}
static void cv_setup(void)
{
    static uint32_t rcp[64], watcher[8];
    uint32_t (*stat)[0x260 / 4] = cv_stat; char (*impl)[256] = cv_impl;
    for (uintptr_t p = 0x1e2a000; p <= 0x1e31000; p += 0x1000) map_page(p);      /* load records, uiBrowse, key records */
    /* the column function: its stock prologue, then s_wave (as the wave modes) */
    { static const uint32_t code[9] = { 0xe92d4ff0, 0xed2d8b02, 0xe24dd004, 0xe59fc00c, 0xe12fff3c, 0xe28dd004, 0xecbd8b02, 0xe8bd8ff0, 0 };
      uint32_t *w = (uint32_t *)0x1f4dfc; memcpy(w, code, sizeof code); w[8] = (uint32_t)(uintptr_t)s_wave; __builtin___clear_cache((char *)w, (char *)(w + 9)); }
    { static const uint32_t C[][2] = WV_ENTRY_CODE; map_page(0x1f5000); map_page(0x171a000); for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i][0]) = C[i][1]; }      /* cv_entries; our hook makes that page read only later */
    cv_stock(); cv_colors();
    jf_setup(0, 0);
    { static const uint32_t C[][2] = PL_LOOP_CODE; map_page(0xaa000); for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i][0]) = C[i][1]; }      /* the engine's own loop */
    for (int d = 0; d < 2; d++) {
        for (int i = 0; i < 8; i++) stat[d][(112 + 52 * i) / 4] = stat[d][(116 + 52 * i) / 4] = 0xffffffff;          /* no hot cues */
        jf_pl[d][1] = (uint32_t)(uintptr_t)impl[d];        /* the reader's path (jf_pl is its own reader owner) */
        jf_pl[d][0xa8 / 4] = 3; jf_pl[d][0xac / 4] = 44100 * 3;      /* the CUE point, buffered */
        jf_pos_set(d, 44100 * 10);
        stat[d][1] = 2; stat[d][2] = 240000; stat[d][3] = 10000;      /* playing, 4:00, 0:10 */
        watcher[3 + d] = (uint32_t)(uintptr_t)stat[d];
        kd_rec(KD_GUI(d), 15, d ? "11B" : "8A");
        cv_load(d, 18, d ? 303 : 101);
    }
    rcp[0] = 0x46afc0; rcp[56 / 4] = (uint32_t)(uintptr_t)watcher; W32(0x187266c) = (uint32_t)(uintptr_t)rcp;
    W32(0x1e2f67c) = 1;
    system("rm -rf /dev/shm/extendrr/cmedia; mkdir -p /dev/shm/extendrr/cmedia/usb1/sda/PIONEER/rekordbox");
    write_anlz("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000101", "/Contents/Alpha Night.mp3", 36000);
    write_anlz("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000303", "/Contents/beta.wav", 36000);
    cv_shape("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000101/ANLZ0000.2EX", 36000);
    cv_shape("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000303/ANLZ0000.2EX", 36000);
    pdb_anlz[0] = "/PIONEER/USBANLZ/P009/00000101/ANLZ0000.DAT"; pdb_anlz[1] = "/PIONEER/USBANLZ/P009/00000303/ANLZ0000.DAT";
    make_pdb("/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/rekordbox/export.pdb");
    ffb_init(); ffb_x = ffb_y = 0;
}

/* The mixer engine rrp_deck_mix reads: two channels with a fader and EQ knobs, and the cross fader. The channels are
 * copies of main()'s, with room for the fields behind them; deck 1 on side 1, deck 2 on side 2. */
static uint32_t cv_me[8], cv_vec[2], cv_ic[2][96], cv_eqo[2][8], cv_mo[32];
static uint16_t cv_xf[1024];
static void cv_float(uint32_t *w, float f) { memcpy(w, &f, 4); }
static void cv_fader(int d, float f) { cv_float(&cv_ic[d][0x124 / 4], f); }
static void cv_cross(float f) { cv_float(&cv_mo[0x64 / 4], f); }
static void cv_knobs(int d, float high, float mid, float low) { cv_float(&cv_eqo[d][4], high); cv_float(&cv_eqo[d][5], mid); cv_float(&cv_eqo[d][6], low); }
static void cv_code(const uint32_t (*c)[3], unsigned n)      /* the player's words; a page that is there already keeps what it has */
{
    for (unsigned i = 0; i < n; i++) {
        uintptr_t page = c[i][0] & ~0xfffu; int p[2];
        if (pipe(p)) exit(2);
        if (write(p[1], (const void *)page, 4) != 4) map_page(page);
        close(p[0]); close(p[1]);
        W32(c[i][0]) = c[i][1]; W32(c[i][0] + 4) = c[i][2];
    }
}
static void cv_mixer(int known)
{
    static const uint32_t C[][3] = { MIX_CODE };
    const uint32_t *me = (const uint32_t *)(uintptr_t)W32(0x10d6500);
    memcpy(cv_me, me, sizeof cv_me);
    for (int d = 0; d < 2; d++) {
        memcpy(cv_ic[d], (const void *)(uintptr_t)((const uint32_t *)(uintptr_t)me[0])[d], 64 * 4);
        cv_vec[d] = (uint32_t)(uintptr_t)cv_ic[d];
        cv_ic[d][0xa8 / 4] = (uint32_t)(uintptr_t)cv_eqo[d]; cv_ic[d][0x150 / 4] = 1 + (uint32_t)d; cv_ic[d][0x15c / 4] = (uint32_t)(uintptr_t)cv_xf;
        cv_fader(d, 1); cv_knobs(d, 0.5f, 0.5f, 0.5f);
    }
    for (int i = 0; i < 1024; i++) cv_xf[i] = (uint16_t)(i < 512 ? 32767 : 32767 - (i - 511) * 63);        /* side 1: full to the middle, then down to 511 of 32767 */
    cv_xf[1023] = 0; cv_cross(0.5f);
    cv_me[0] = (uint32_t)(uintptr_t)&cv_vec[0]; cv_me[1] = (uint32_t)(uintptr_t)&cv_vec[2]; cv_me[6] = (uint32_t)(uintptr_t)cv_mo;
    cv_code(C, sizeof C / sizeof *C);
    if (!known) W32(C[2][0]) = 0xe5930014u;
    W32(0x10d6500) = (uint32_t)(uintptr_t)cv_me;
}
static int cv_air(int d)                   /* ON AIR, red, beside a deck's artist */
{
    static uint16_t px[CV_N]; int n = 0;
    cv_play(300); cv_snap(px);
    for (int y = 24; y < 41; y++) for (int x = 320; x < 388; x++) n += px[y * 800 + 4 + d * 404 + x] == (uint16_t)((255 >> 3) << 11 | (40 >> 2) << 5 | 32 >> 3);
    return n > 400 ? 1 : n ? -1 : 0;
}
static void cv_shift_browse(void) { mk_key(0x4103, 1, 0, 0); mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); mk_key(0x4103, 1, 2, 0); cv_play(700); }

static volatile int cv_stall;             /* the view's thread hangs in the engine */
static long cv_getpos(void *pe, int ch) { while (cv_stall) usleep(5000); return f_getpos(pe, ch); }
static int cdjview_hands(const char *mode)
{
    static uint16_t a[CV_N], b[CV_N];
    int nomix = !strcmp(mode, "cdjview_nomix"), n0;
    fails = 0;
    cv_setup(); cv_mixer(!nomix); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)cv_getpos);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    cv_cfg("double", "cdjview_air = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    CV(cv_up(), "CH0 CDJ View is up");
    if (nomix) {
        CV(cv_air(0) == 0 && cv_air(1) == 0 && CV_LOG("DECK_MIX the code at 0x775a0 is not stock"), "CH1 the mixer's code is not the known one: ON AIR on neither deck, the log names it, CDJ View goes on");
        goto done;
    }
    CV(cv_air(0) == 1 && cv_air(1) == 1, "CH2 both faders up, cross fader in the middle: both decks on air");
    cv_fader(1, 0); CV(cv_air(0) == 1 && cv_air(1) == 0, "CH3 deck 2's fader down: only deck 1");
    cv_fader(1, 0.015f); CV(cv_air(1) == 0, "CH4 just off its stop: still not"); cv_fader(1, 0.1f); CV(cv_air(1) == 1, "CH5 a little up: on air");
    cv_cross(1); CV(cv_air(0) == 0 && cv_air(1) == 1, "CH6 cross fader on deck 2's side: deck 1 is off");
    cv_cross(0); CV(cv_air(0) == 1 && cv_air(1) == 0, "CH7 on deck 1's side: deck 2 is off");
    cv_ic[1][0x150 / 4] = 0; CV(cv_air(1) == 1, "CH8 deck 2 not on the cross fader: only its own fader counts"); cv_ic[1][0x150 / 4] = 2; cv_cross(0.5f);
    cv_fader(0, 1e30f); CV(cv_air(0) == 0 && cv_air(1) == 1, "CH9 a fader that makes no sense: unknown, not on air"); cv_fader(0, 1);
    { uint32_t was = cv_me[6]; cv_me[6] = 0x10; CV(cv_air(0) == 0, "CH10 no cross fader to read: unknown, nothing breaks"); cv_me[6] = was; }
    /* SHIFT + BACK leaves, and it is off; SHIFT + BROWSE leaves too, and brings the last view back */
    cv_play(3000); jf_play = jf_play2 = 0; jf_pos_set(0, 44100 * 20); jf_pos_set(1, 44100 * 20); cv_stat[0][1] = cv_stat[1][1] = 4; cv_play(1500); cv_snap(a);
    mk_key(0x4103, 1, 0, 0); n0 = g_onkey_calls; mk_key(0x0208, 0, 0, 0); mk_key(0x4103, 1, 2, 0); { int n1 = g_onkey_calls; mk_key(0x0208, 0, 2, 0); cv_play(700);
      CV(cv_boot() && n1 == n0 + 1 && g_onkey_calls == n1, "CH11 SHIFT + BROWSE: the player's own screen; the player never hears of BROWSE, not even when SHIFT was let go first"); }
    cv_shift_browse(); cv_play(6500); cv_snap(b); CV(cv_up() && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH12 again: the same picture is back");
    n0 = g_onkey_calls; mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); cv_play(300); CV(g_onkey_calls == n0 && cv_up(), "CH12b BACK alone does not open the player's list behind it, and changes nothing");
    n0 = g_onkey_calls; mk_key(0x4103, 1, 0, 0); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); mk_key(0x4103, 1, 2, 0); cv_play(700);
    CV(cv_boot() && g_onkey_calls == n0 + 4 && cv_says("view", "player"), "CH12c SHIFT + BACK: the player's own screen, and the menu says so too");
    cv_shift_browse(); CV(cv_up() && cv_says("view", "cdj view"), "CH12d SHIFT + BROWSE: the last view again");
#if __has_include("../src/mods/browse/browser_info.c")
    /* INFO: both songs over the picture, and away again */
    cv_play(6500); cv_snap(a); n0 = g_onkey_calls; mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700); cv_snap(b);
    CV(cv_up() && g_onkey_calls == n0 && CV_LOG("CDJVIEW_INFO on") && cv_differ(a, b, 4, 44, 792, 187, 1) > 3000 && cv_differ(a, b, 4, 44, 792, 187, 0) == 0, "CH12f INFO tapped: both songs in a box over the view, all around it as before, the player hears nothing");
    CV(!CV_LOG("CDJVIEW_INFO off"), "CH12g0 it stays until it is closed"); mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700);
    cv_snap(b); CV(cv_up() && g_onkey_calls == n0 && CV_LOG("CDJVIEW_INFO off") && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH12g tapped again: gone, the same picture as before");
#endif
#if __has_include("../src/ask/settings.h")
    /* PUSH: the settings, on Layout; TURN takes the next one at once. The picture stands still, so what changes is ours */
    cv_play(6500); cv_snap(a); n0 = g_onkey_calls; mk_push(); cv_play(900); cv_snap(b); { int only = cv_differ(a, b, 0, 0, 800, 456, 1) == 0 && cv_differ(a, b, 0, 458, 800, 22, 1) > 3000; mk_turn(1); cv_play(900); cv_snap(b); int one = cv_differ(a, b, 0, 0, 800, 456, 1);
      mk_turn(1); cv_play(300); for (int i = 0; i < 3; i++) { mk_turn(-1); cv_play(300); } mk_turn(1); cv_play(300); for (int i = 0; i < 3; i++) mk_push(); cv_play(300); cv_back(); cv_play(3000); cv_snap(b); printf("INFO push: only the line %d, one turn %d\n", only, one);
      CV(g_onkey_calls == n0 && only && one > 20000 && CV_LOG("CDJVIEW_SET single") && CV_LOG("CDJVIEW_SET vertical") && CV_LOG("CDJVIEW_SET stacked") && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH18 PUSH opens the settings on Layout and changes nothing else; TURN goes through the four, back at the first it is the same picture, and the player hears nothing"); }
    /* the quick settings in the last line: TRACK MARK (alone it is ours, as screen_keys ships), turn, push, TRACK MARK or BACK */
    cv_cfg("double", "cdjview_air = on\nscreen_keys = extendrr\n"); cv_play(6500); cv_snap(a);
    n0 = g_onkey_calls; cv_mark(0); cv_play(500); cv_snap(b);
    CV(g_onkey_calls == n0 && cv_differ(a, b, 0, 458, 800, 22, 1) > 3000 && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH19 TRACK MARK: the last line changes and nothing else, the player hears nothing");
    memcpy(c_beat, b, sizeof c_beat); mk_turn(-1); cv_play(900); cv_snap(b); { int step = cv_says("cdjview_meter", "step"), line = cv_differ(c_beat, b, 0, 458, 800, 22, 1); mk_turn(1); cv_play(900); cv_snap(b);
      CV(step && line && cv_says("cdjview_meter", "slide") && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH19b with the line there TURN changes its value, one click on and one back, and nothing zooms: the same picture"); }
    { mk_key(0x4206, 1, 4, -1); mk_key(0x4206, 1, 4, 1); mk_key(0x4206, 1, 4, -1); cv_back(); cv_play(900); int step = cv_says("cdjview_meter", "step"); cv_mark(0); cv_play(500); mk_turn(1); cv_play(900);
      CV(step && cv_says("cdjview_meter", "slide"), "CH19c turned and BACK at once: every click still counts"); }
    cv_beat(1); cv_snap(b); { int off = cv_differ(a, b, 4, 46, 792, 30, 1); cv_beat(1); cv_beat(1); cv_snap(b);
      CV(off > 1000 && CV_LOG("CDJVIEW_QUICK Phase meter: OFF") && CV_LOG("CDJVIEW_QUICK Phase meter: STEP") && CV_LOG("CDJVIEW_QUICK Phase meter: SLIDE") && cv_says("cdjview_meter", "slide") && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH20 BEAT >: the phase meter OFF, STEP, SLIDE, each seen at once, and the same picture as before"); }
    cv_entries(0xa81f); mk_push(); cv_beat(0); cv_play(1100); cv_snap(b); { int own = cv_count(b, 0xa81f), was = cv_count(a, 0xa81f), inner = cv_count(b, 0x07ef) - cv_count(a, 0x07ef); cv_entries(0x1234); cv_play(1500); cv_snap(b); int other = cv_count(b, 0x1234), old = cv_count(b, 0xa81f); cv_beat(1); cv_snap(b);
      CV(inner > 1000, "CH20c and the whole song has the two tones of the stock screen");
      CV(!was && own > 5000 && other > 5000 && !old && CV_LOG("CDJVIEW_QUICK Waveform: ") && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH20b Waveform STOCK: the player's own heights and colours, and the new ones when they change there; 3-BAND: the picture from before");
      if (!own || !other || old) printf("     own %d, other %d, old %d\n", own, other, old); }
    mk_push(); mk_push(); cv_beat(1); cv_beat(1); cv_snap(b); { int far = cv_differ(a, b, 0, 0, 800, 456, 1); cv_beat(1); cv_beat(1); cv_snap(b);
      CV(CV_LOG("CDJVIEW_QUICK Layout: VERTICAL") && far > 20000 && CV_LOG("CDJVIEW_QUICK Layout: STACKED") && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH21b two pushes on: LAYOUT; BEAT > twice to VERTICAL, twice more back to DOUBLE with the same picture"); }
    mk_push(); cv_beat(1); cv_play(900); cv_snap(b); { int far = cv_differ(a, b, 0, 0, 800, 456, 1), white = 0; for (int i = 0; i < CV_N; i++) white += b[i] > 0xe000 && (b[i] & 31) > 24; cv_beat(1); cv_play(900); cv_snap(b); for (int i = 0; i < 5; i++) mk_push();
      CV(far > 20000 && white > 3000 && CV_LOG("CDJVIEW_QUICK Deck look: CLASSIC") && cv_says("cdjview_look", "waveforms") && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH21d one push on: DECK LOOK; BEAT > is CLASSIC, large light digits, and WAVEFORMS the picture from before"); if (far <= 20000 || white <= 3000) printf("     changed %d, light %d\n", far, white); }
    n0 = g_onkey_calls; for (int i = 0; i < 2; i++) { mk_key(i ? 0x4491 : 0x4492, 0, 0, 0); mk_key(i ? 0x4491 : 0x4492, 0, 2, 0); cv_play(900); cv_snap(b); if (!i) memcpy(c_beat, b, sizeof c_beat); }
    CV(g_onkey_calls == n0 && cv_differ(a, c_beat, 0, 0, 800, 456, 1) > 20000 && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "CH21c BEAT > the next layout, BEAT < back to the one before, and the player's Beat FX beat stays");
    n0 = g_onkey_calls; mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); cv_play(500); cv_snap(b);
    { int kept = g_onkey_calls == n0; n0 = g_onkey_calls; mk_key(0x4492, 0, 0, 0); mk_key(0x4492, 0, 2, 0); CV(kept && g_onkey_calls == n0 + 2, "CH22a the player did not hear BACK, and BEAT > is its own again"); }
    CV(cv_up() && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH22 BACK closes the line only: kept from the player, the picture as before");
    n0 = g_onkey_calls; cv_mark(1); cv_play(500); cv_snap(b); CV(g_onkey_calls == n0 + 4 && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH22b SHIFT + TRACK MARK is the player's: it splits a recording");
    cv_mark(0); cv_play(7000); cv_snap(b); { int there = cv_differ(a, b, 0, 458, 800, 22, 1) > 3000; cv_mark(0); cv_play(400); cv_snap(b);
      CV(there && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CH23 left alone it stays, and TRACK MARK again closes it"); }
    cv_cfg("double", "cdjview_air = on\n"); cv_play(1500);      /* the player's keys again: SHIFT + BROWSE is ours */
    mk_key(0x4103, 1, 0, 0); mk_push(); cv_play(300); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); mk_key(0x4103, 1, 2, 0); cv_play(700);
    { int stays = cv_up() && !cv_boot(); mk_key(0x4103, 1, 0, 0); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); mk_key(0x4103, 1, 2, 0); cv_play(700); int away = cv_boot(); cv_shift_browse(); cv_play(6500);
      CV(stays && away && cv_up(), "CH24 SHIFT + PUSH opens it too; SHIFT + BACK closes it and the view stays; once more: the player's own screen"); }
    /* a key that fits: 8A and 9A. The cell beside the overview */
    kd_rec(KD_GUI(1), 15, "9A"); cv_cfg("double", "cdjview_key = on\n"); cv_play(1500); cv_snap(b); { int green = 0; for (int y = 390; y < 454; y++) for (int x = 330; x < 392; x++) green += b[y * 800 + x] == cv_ok;
      kd_rec(KD_GUI(1), 15, "11B"); cv_play(1500); cv_snap(b); int left = 0; for (int y = 390; y < 454; y++) for (int x = 330; x < 392; x++) left += b[y * 800 + x] == cv_ok;
      CV(green > 100 && !left, "CH25 cdjview_key = on: 8A is green beside 9A, and white beside 11B"); }
#endif
    /* it gets no time for a while, as with much to do on its core: as long as our picture is what the DJ sees, the knob is not the player's */
    { struct timespec t0, t1; int lost = 0, late = 0, ms = 0; cv_stall = 1; clock_gettime(CLOCK_MONOTONIC, &t0);
      for (int i = 0; ms < 1600; i++) { int up = cv_up(); n0 = g_onkey_calls; mk_key(0x4206, 1, 4, i & 1 ? 1 : -1); clock_gettime(CLOCK_MONOTONIC, &t1); ms = (int)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000);
          if (up && cv_up()) { late += ms > 600; lost += g_onkey_calls != n0; } cv_play(40); }
      cv_stall = 0; cv_play(900); CV(late && !lost && cv_up(), "CH12e0 the view gets no time: until its picture is taken away the knob stays its own"); if (!late || lost) printf("     %d turns under our picture after 600 ms, %d of all went to the player\n", late, lost); }
    /* the view's thread gets no time: the poll thread uncovers the player's screen */
    cv_stall = 1; cv_play(1500); n0 = g_onkey_calls; mk_key(0x4206, 1, 4, 1); { int down = cv_boot(), knob = g_onkey_calls == n0 + 1; cv_stall = 0; cv_play(900);
      CV(down && knob && CV_LOG("CDJVIEW_STALLED") && cv_up(), "CH12e the view hangs: the plane is given back and the knob is the player's; later it is there again"); }
    n0 = g_onkey_calls; mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); cv_play(300); CV(g_onkey_calls == n0 + 2 && cv_up(), "CH13 BROWSE alone is the player's");
    cv_screen(1, 0); cv_play(400); n0 = g_onkey_calls; cv_shift_browse(); CV(g_onkey_calls == n0 + 4, "CH14 on another screen of the player SHIFT + BROWSE is the player's too");
    cv_screen(0, 0); cv_play(700); CV(cv_up(), "CH15 and CDJ View comes back there as before");
    cv_shift_browse(); { int down = cv_boot(); cv_cfg("off", ""); cv_play(300); cv_cfg("single", ""); cv_play(1000); CV(down && cv_up(), "CH16 flipped away, then a view switched on: it shows at once"); }
    cv_cfg("off", ""); cv_play(900); { int down = cv_boot(); n0 = g_onkey_calls; cv_shift_browse(); CV(down && cv_up() && g_onkey_calls == n0 + 2, "CH17 PLAYER chosen in the menu: SHIFT + BROWSE brings the last view back, as always"); }
done:
    system("grep -E 'CDJVIEW|DECK_MIX' /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int cdjview_mode(const char *mode)
{
    if (!strcmp(mode, "cdjview_hands") || !strcmp(mode, "cdjview_nomix")) return cdjview_hands(mode);
    static uint16_t a[CV_N], b[CV_N];
    uint32_t (*stat)[0x260 / 4] = cv_stat; char (*impl)[256] = cv_impl;
    static uint16_t c[CV_N];
    int blind = !strcmp(mode, "cdjview_blind"), refused = blind || !strcmp(mode, "cdjview_refused");
    fails = 0; cv_old = !refused;                                     /* an older ExtendRR.txt: all of it still works */
    cv_setup();

    if (blind) W32(0xeebf4) = 0x1e155b0;                              /* the player's message check reads another word than the one we know */
    else if (refused) W32(0x59a7c) = 0xe5902014;                      /* getPlayingPosition: one word not stock */
    cv_cfg(refused ? "double" : "off", "");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (refused) {
        if (blind) CV(CV_LOG("CDJVIEW_REFUSED the code that says a warning is up is not the player.s known code"), "CVR0 a warning could not be seen: refused, the log says so");
        else CV(CV_LOG("CDJVIEW_REFUSED PlayEngine::getPlayingPosition is not the player.s known code"), "CVR1 the position call is not stock: refused, and named");
        CV(CV_LOG("MODULE cdjview REFUSED") && !thread_named("xrr-cdjview") && cv_boot(), "CVR2 refused: no thread, the plane untouched");
        cv_menu(); cv_play(400);
        CV(ffb_var.xres == 400 && ffb_x == 200, "CVR3 the MODS menu has the plane to itself as before");
        cv_back(); cv_play(400);
        CV(cv_boot(), "CVR4 and gives it back");
        goto done;
    }
    CV(CV_LOG("MODULE cdjview READY") && !CV_LOG("CDJVIEW") && !thread_named("xrr-cdjview") && cv_boot() && ffb_fix.smem_len == 460800,
       "CV1 cdjview = off: no log line, no thread, the plane never touched");
    { int n0 = g_onkey_calls; cv_shift_browse(); CV(g_onkey_calls == n0 + 4 && cv_boot(), "CV1b no view was on yet: SHIFT + BROWSE is the player's"); }
    cv_cfg("double", ""); cv_play(1200);
    CV(thread_named("xrr-cdjview") && cv_boot() && !CV_LOG("CDJVIEW_SHOWN") && cv_says("view", "cdj view"), "CV2 cdjview = double, the older way to say view = cdj view: it runs, but the player has not set up its screen table yet: nothing shown");
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(1, 0); cv_play(300);
    CV(cv_boot() && !CV_LOG("CDJVIEW_SHOWN"), "CV3 the table says a list is up: nothing shown, though uiBrowse says PLAY and the columns go on");
    cv_screen(0, 0); cv_play(1500);
    CV(cv_up() && CV_LOG("CDJVIEW_SHOWN double"), "CV4 the PLAY screen: 800x480 at 0,0, opaque");
    { int n0 = w_calls; cv_play(200); CV(w_calls > n0, "CV5 the player's own columns are still drawn underneath"); }
    cv_snap(a); cv_play(6000); cv_snap(b);
    CV(a[46 * 800 + 4] == 0x2988 && a[46 * 800 + 408] == 0x2988 && b[46 * 800 + 4] != 0x2988 && b[46 * 800 + 408] != 0x2988, "CV5b the keys are named in both phase meters' place for the first seconds, then no more");
    cv_snap(a); cv_play(600); cv_snap(b);
    CV(cv_differ(a, b, 0, 72, 800, 228, 1) > 2000, "CV6 both decks play: the waveforms move");
    jf_play = jf_play2 = 0; jf_pos_set(0, 44100 * 20); jf_pos_set(1, 44100 * 20); stat[0][1] = stat[1][1] = 4;
    cv_play(2500); cv_snap(a); cv_play(1000); cv_snap(b);
    CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CV7 both paused: not one pixel changes");
    /* the MODS menu over it */
    cv_menu(); cv_play(500); cv_snap(b);
    CV(cv_up() && cv_differ(a, b, 200, 82, 400, 316, 1) > 20000 && cv_differ(a, b, 200, 82, 400, 316, 0) == 0, "CV8 the MODS menu is painted over it, only in its own 400x316");
    jf_pos_set(0, 44100 * 30); cv_play(500); cv_snap(a);
    CV(cv_differ(a, b, 4, 46, 196, 245, 1) > 500, "CV9 a jump shows beside the open menu");
    cv_back(); cv_play(500); cv_snap(b);
    CV(cv_up() && cv_differ(a, b, 200, 82, 400, 316, 1) > 20000 && cv_differ(a, b, 200, 82, 400, 316, 0) == 0, "CV10 menu closed: its rectangle is CDJ View again, nothing else changed");
    /* stock screens */
    W32(0x1e2f67c) = 2; cv_play(400);
    CV(cv_boot() && CV_LOG("CDJVIEW_HIDDEN a browse list is up"), "CV11 stock BROWSE: the plane is blanked and back in its old mode, though the columns go on");
    W32(0x1e2f67c) = 1; cv_play(500); cv_snap(a);
    CV(cv_up() && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CV12 back on the PLAY screen: the same picture");
    W32(0x1e2f67c + 0x24) = 1; cv_play(400); { int down = cv_boot(); W32(0x1e2f67c + 0x24) = 0; cv_play(500); CV(down && cv_up(), "CV13 track details: hidden, then back"); }
    usleep(700000);
    CV(cv_up(), "CV14 the player draws nothing for a while (both decks paused): it stays");
    cv_screen(3, 0); cv_play(300);
    CV(cv_boot() && CV_LOG("CDJVIEW_HIDDEN another screen or the menu is up"), "CV14b another stock screen: hidden");
    cv_menu(); usleep(500000); CV(ffb_var.xres == 400 && ffb_x == 200 && ffb_y == 82, "CV15 the MODS menu over the stock screen has its own small plane");
    cv_screen(0, 0); cv_play(600); CV(cv_up(), "CV16 CDJ View comes back under the open menu");
    cv_screen(0, 1); cv_play(300); for (int i = 0; i < 20 && !cv_boot(); i++) cv_play(100); CV(cv_boot() && CV_LOG("MENU_CLOSED .the player went to a page of its own"), "CV17 the player's own menu over PLAY: it goes again, and the MODS menu too: nothing of ours lies over it");
    cv_screen(0, 0); cv_play(600); CV(cv_up(), "CV18 the player's menu is closed: shown");
    cv_play(900); CV(cv_up() && CV_LOG("MENU_OPEN .back from a stock page."), "CV18b and the MODS menu is back where it was (menu/aside.c)"); cv_back(); cv_play(500);
    /* what the player has to say */
    W32(CV_MSG_STATUS) = 201; cv_play(160);
    CV(cv_boot() && CV_LOG("CDJVIEW_HIDDEN the player shows a message"), "CV30 a USB error over the whole screen: the stock screen is free within 160 ms");
    W32(CV_MSG_STATUS) = 0; cv_play(500); W32(CV_MSG_BROWSE) = 0x10000 | 300; cv_play(160);
    { int down = cv_boot(); W32(CV_MSG_BROWSE) = 0x10000; cv_play(500); CV(down && cv_up(), "CV31 a message of the browser's: the same; only the low half-word counts"); }
    cv_snap(b); W32(CV_MSG_DECK(1)) = 102; cv_play(200); cv_snap(c);
    CV(cv_up() && cv_differ(b, c, 408, 46, 388, 22, 1) > 4000 && cv_differ(b, c, 408, 46, 388, 22, 0) == 0, "CV32 deck 2: E-8302: said in deck 2's own row, nothing else changes");
    W32(CV_MSG_DECK(1)) = 199; cv_play(200);
    CV(cv_boot(), "CV33 a number we have no words for: the stock screen is free");
    W32(CV_MSG_DECK(1)) = 0; cv_play(500); cv_snap(c);
    CV(cv_up() && cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV34 all gone: the same picture as before");
    /* the player's own status of a deck */
    { uint8_t *p = (uint8_t *)stat[0];
      p[33] = 16; p[46] = 0x10; p[48] = 0x19; cv_play(600); cv_snap(c);
      CV(cv_differ(b, c, 156, 304, 108, 58, 1) > 300 && cv_differ(b, c, 270, 304, 122, 58, 1) > 300 && cv_differ(b, c, 330, 366, 62, 88, 1) > 100,
         "CV35 deck 1: range 16 and SYNC, MASTER, quantize and master tempo each show in their place");
      CV(cv_differ(b, c, 404, 0, 396, 46, 1) == 0 && cv_differ(b, c, 404, 68, 396, 412, 1) == 0, "CV36 and deck 2's pane is as it was, but for deck 1's beat in its phase meter: amber now");
      memcpy(b, c, sizeof b);
      p[PS_SLIP_BYTE] = PS_SLIP_BIT; stat[0][PS_SLIP_TIME / 4] = 61000; cv_play(600); cv_snap(c);
      CV(cv_differ(b, c, 200, 2, 192, 40, 1) > 200 && cv_differ(b, c, 404, 0, 396, 456, 1) == 0, "CV36b deck 1 slips: SLIP, filled, beside its title, nothing in deck 2's pane");
      p[PS_SLIP_BYTE] = 0; stat[0][PS_SLIP_TIME / 4] = 0; cv_play(600); cv_snap(c); memcpy(b, c, sizeof b);
      stat[0][112 / 4] = 60000; p[156] = 255; p[157] = 0; p[158] = 255;                     /* hot cue A at 1:00, magenta */
      cv_play(600); cv_snap(c);
      int magenta = 0;
      for (int y = 366; y < 382; y++) for (int x = 4; x < 330; x++) magenta += c[y * 800 + x] == 0xf81f;
      CV(magenta > 80, "CV37 a hot cue at 1:00: its letter over the overview, in its own colour");
      p[47] = 1; p[36] = 4; p[38] = 1; stat[0][60 / 4] = 29000; stat[0][64 / 4] = 31000; jf_loop = 1; cv_play(600); cv_snap(b);
      CV(cv_differ(b, c, 200, 2, 192, 40, 1) > 200 && cv_differ(b, c, 4, 46, 388, 245, 1) > 1000, "CV38 a loop of 4 beats: LOOP 4 in the header, the loop in the waveform");
      /* 1/2X, then 2X twice: the engine has the new end, the player's record of a hot loop still the old one (getStat copies it in its full pass only) */
      static struct { int32_t in, out; uint16_t num, den; } eng = { 29000 * 441 / 10, 30000 * 441 / 10, 2, 1 }; static uint32_t item[7]; uint32_t had = jf_qc[0][2];
      item[0] = (uint32_t)(uintptr_t)&eng; jf_qc[0][0] = (uint32_t)(uintptr_t)item; jf_qc[0][1] = 1; jf_qc[0][2] = 1; jf_qc[0][3] = 0; cv_play(600); cv_snap(c);
      { int half = cv_differ(b, c, 4, 46, 388, 245, 1), name = cv_differ(b, c, 200, 2, 192, 20, 1), song = cv_differ(b, c, 4, 366, 320, 90, 1); memcpy(b, c, sizeof b); eng.out = 37000 * 441 / 10; eng.num = 16; cv_play(600); cv_snap(c);
        CV(half > 500 && name > 10 && cv_differ(b, c, 4, 46, 388, 245, 1) > 500 && cv_differ(b, c, 200, 2, 192, 20, 1) > 10 && cv_differ(b, c, 4, 366, 320, 90, 1) + song > 40, "CV38b 1/2X and 2X: the engine's loop, its ends, its name and on the whole song, though the player's record still has the old one"); }
      jf_qc[0][2] = had; jf_qc[0][0] = jf_qc[0][1] = 0; jf_loop = 0; cv_play(600); cv_snap(c);
      /* the last line: which COLOR FX is lit, on its own ground, and nothing else moves */
      cv_color = 3; cv_play(600); cv_snap(b);
      CV(cv_differ(b, c, 2, 458, 214, 22, 1) > 2500 && cv_differ(b, c, 2, 458, 214, 22, 0) == 0, "CV39 COLOR FX pressed: its name in the last line, lit, and the BEAT FX beside it stays as it was");
      cv_color = 1; cv_play(600); cv_snap(a); CV(cv_differ(a, b, 90, 458, 126, 22, 1) > 100 && cv_differ(a, b, 2, 458, 214, 22, 0) == 0, "CV39b another one: another name");
      cv_color = 0; cv_play(600); cv_snap(b); CV(cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV39c pressed again, off: as before");
      /* a load takes a while (state 7): the deck says so, and it is not what an empty deck says */
      cv_load(1, 7, 303); cv_play(700); cv_snap(b); { static char none[4] = ""; uint32_t path = jf_pl[1][1]; jf_pl[1][1] = (uint32_t)(uintptr_t)none; cv_load(1, 0, 0); cv_play(700); cv_snap(a); jf_pl[1][1] = path; }
      CV(cv_differ(b, c, 404, 46, 396, 245, 1) > 5000 && cv_differ(b, a, 404, 46, 396, 245, 1) > 100 && cv_differ(b, c, 0, 0, 400, 44, 1) == 0, "CV40 deck 2 loads: LOADING in the place of its waveform, not NO TRACK; deck 1 goes on");
      cv_load(1, 18, 303); cv_play(1500); cv_snap(b); CV(cv_differ(b, c, 404, 72, 396, 384, 1) == 0, "CV40b loaded: its waveform and numbers are back"); jf_loop = 1;
      memset(p + 33, 0, 16); jf_loop = 0; stat[0][112 / 4] = 0xffffffff; stat[0][60 / 4] = stat[0][64 / 4] = 0; cv_play(500); }
    /* the MODS browser */
    cv_cfg("double", "browser = mods\n"); cv_play(900); cv_snap(a);
    mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); cv_play(600);
    CV(ffb_var.xres == 800 && ffb_var.yres == 310, "CV19 the MODS browser takes the plane: 800x310, the stock deck strip stays visible");
    cv_back(); cv_play(600);                          /* one stick: it opened on that stick, so BACK goes to the list of sticks first */
    CV(CV_LOG("BRW_OPEN level 1,") && !CV_LOG("BRW_CLOSED") && ffb_var.yres == 310, "CV19b BACK inside the browser: it stays, and CDJ View keeps waiting");
    cv_back(); cv_play(600); cv_snap(b);
    CV(CV_LOG("BRW_CLOSED \\(BACK\\)") && cv_up() && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CV20 browser closed: the same picture is back");
    /* tracks */
    cv_load(0, 7, 303); cv_play(300); jf_pl[0][1] = (uint32_t)(uintptr_t)impl[2]; cv_load(0, 18, 303); kd_rec(KD_GUI(0), 15, "11B"); cv_play(1500); cv_snap(a);
    CV(cv_differ(a, b, 46, 2, 350, 40, 1) > 100 && cv_up(), "CV21 a load while it shows: the title changes");
    /* no waveform: there is none, or it is still on its way. The same track name on both sticks, so only those words differ */
    { static char gone[2][256] = { "/dev/shm/extendrr/cmedia/usb1/sda/Contents/gone.wav", "/dev/shm/extendrr/cmedia/usb2/sda/Contents/gone.wav" };
      cv_load(0, 7, 505); cv_play(300); jf_pl[0][1] = (uint32_t)(uintptr_t)gone[0]; cv_load(0, 18, 505); cv_play(4000); cv_snap(b);
      int none = CV_LOG("WAVE deck=1 no 3-band analysis for .*usb1/sda/Contents/gone.wav");
      cv_play(8500); cv_snap(c); CV(none && cv_differ(b, c, 0, 46, 800, 245, 1) == 0, "CV21b a track without an analysis: it says so, also when wave.c looks once more after 10 s");
      /* a second stick whose export.pdb keeps growing for 9 s: seen, and not settled, so not read yet */
      system("mkdir -p /dev/shm/extendrr/cmedia/usb2/sda/PIONEER/rekordbox"); make_pdb("/dev/shm/extendrr/cmedia/usb2/sda/PIONEER/rekordbox/export.pdb");
      system("(i=0; while [ $i -lt 90 ]; do printf x >> /dev/shm/extendrr/cmedia/usb2/sda/PIONEER/rekordbox/export.pdb; sleep 0.1; i=$((i+1)); done) > /dev/null 2>&1 &"); cv_play(1300);
      cv_load(0, 7, 505); cv_play(300); jf_pl[0][1] = (uint32_t)(uintptr_t)gone[1]; cv_load(0, 18, 505); cv_play(3000); cv_snap(c);
      CV(CV_LOG("WAVE deck=1 waiting for the library of that stick") && cv_differ(b, c, 0, 46, 800, 245, 1) > 100 && cv_differ(b, c, 0, 46, 800, 245, 0) == 0, "CV21c a stick whose library is still being read: other words there (LOADING WAVEFORM), nothing else differs");
      cv_load(0, 7, 303); cv_play(300); jf_pl[0][1] = (uint32_t)(uintptr_t)impl[2]; cv_load(0, 18, 303); cv_play(1500); cv_snap(a); }
    cv_load(0, 1, 0); cv_load(1, 1, 0); cv_play(600); cv_snap(b);
    CV(cv_up() && cv_differ(a, b, 4, 46, 792, 245, 1) > 5000, "CV22 both decks empty, the PLAY screen drawn: two empty screens");
    cv_load(0, 18, 101); cv_load(1, 18, 303); cv_play(600); cv_snap(a);
    /* the setting, live */
    cv_cfg("single", ""); cv_play(900); cv_snap(b);
    CV(cv_up() && CV_LOG("CDJVIEW_SET single") && cv_differ(a, b, 4, 46, 792, 245, 1) > 5000, "CV23 cdjview = single, live: another layout");
    { static const uint32_t C[][3] = { { 0xfae68, 0xe3033b80, 0xe34031e1 }, { 0xfae70, 0xe5930000, 0xe12fff1e } };        /* Ui_getActiveDeck */
      cv_code(C, 2); map_page(0x1e13000); W32(0x1e13b80) = 1; cv_play(500); cv_snap(a);
      CV(cv_differ(a, b, 0, 0, 44, 46, 0) == 0 && cv_differ(a, b, 0, 0, 44, 46, 1) > 200, "CV23b single: deck 1, before the player says which deck it works on and when it says 1: then a black line inside its number, nothing else");
      W32(0x1e13b80) = 2; cv_play(500); cv_snap(b);
      CV(cv_differ(a, b, 4, 4, 38, 36, 1) > 200 && cv_differ(a, b, 4, 46, 792, 245, 1) > 10000, "CV23c DECK 1/2: deck 2 has the screen");
      W32(0x1e13b80) = 7; cv_play(500); cv_snap(c);
      CV(cv_differ(b, c, 0, 0, 44, 46, 0) == 0, "CV23d a number that is no deck: it stays where it was, without the line");
      W32(0x1e13b80) = 1; cv_play(500); cv_snap(b);
      CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "CV23e DECK 1/2 again: deck 1, the same picture");
      cv_cfg("single", "cdjview_other = on\n"); cv_play(900); cv_snap(c);
      CV(cv_differ(b, c, 4, 72, 792, 62, 1) > 5000 && cv_differ(b, c, 216, 304, 284, 62, 1) > 5000 && cv_differ(b, c, 0, 370, 800, 110, 1) == 0, "CV23f cdjview_other = on, live: the other deck's waveform along the top, and its box");
      cv_cfg("single", "cdjview_phrase = on\n"); cv_play(900); cv_snap(c);
      CV(cv_differ(b, c, 4, 272, 792, 28, 1) > 2000 && cv_differ(b, c, 0, 0, 800, 72, 1) == 0 && cv_differ(b, c, 0, 304, 800, 62, 1) == 0, "CV23g cdjview_phrase = on: the next 64 bars below the waveform");
      cv_cfg("single", "cdjview_bars = on\n"); cv_play(900); cv_snap(c);
      CV(cv_differ(b, c, 4, 72, 792, 17, 1) > 50 && cv_differ(b, c, 4, 72, 792, 17, 0) == 0, "CV23h cdjview_bars = on: numbers above the waveform, nothing else changes");
      cv_cfg("single", "cdjview_zoom = near\n"); cv_play(900); cv_snap(c);
      CV(cv_differ(b, c, 4, 72, 792, 228, 1) > 5000 && cv_differ(b, c, 4, 72, 792, 228, 0) == 0, "CV23k cdjview_zoom = near: only the waveform changes");
      cv_cfg("both", ""); cv_play(900);
      CV(CV_LOG("CDJVIEW_SET double"), "CV23i both, the first name of double, still works");
      CV(CV_LOG("SETTING cdjview_zoom = 4 bars"), "CV23k2 near is written as the step it is: 4 bars in single");
      cv_snap(b); W32(0x1e13b80) = 2; cv_play(500); cv_snap(c);
      CV(cv_differ(b, c, 4, 2, 34, 40, 1) > 100 && cv_differ(b, c, 408, 2, 34, 40, 1) > 100 && cv_differ(b, c, 4, 46, 796, 434, 1) == 0, "CV23j DECK 1/2 in double: the white frame goes to deck 2's number, nothing else changes");
      cv_cfg("stacked", ""); cv_play(900); cv_snap(b);
      CV(cv_up() && CV_LOG("CDJVIEW_SET stacked") && cv_differ(b, c, 0, 0, 800, 456, 1) > 20000 && cv_differ(b, c, 0, 458, 800, 22, 1) == 0, "CV23l cdjview = stacked, live: another layout, the same last line");
      W32(0x1e13b80) = 1; cv_play(500); cv_snap(c);
      CV(cv_differ(b, c, 0, 0, 40, 225, 1) > 100 && cv_differ(b, c, 0, 231, 40, 225, 1) > 100 && cv_differ(b, c, 40, 0, 760, 480, 1) == 0, "CV23m DECK 1/2 in stacked: the white frame goes back to deck 1's number, nothing else changes");
      cv_cfg("stacked", "cdjview_other = on\n"); cv_play(900); cv_snap(b);
      CV(cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV23n cdjview_other = on in stacked: both waveforms are there anyway");
      cv_cfg("vertical", ""); cv_play(900); cv_snap(b);
      CV(cv_up() && CV_LOG("CDJVIEW_SET vertical") && cv_differ(b, c, 0, 0, 800, 456, 1) > 20000 && cv_differ(b, c, 0, 458, 800, 22, 1) == 0, "CV23p cdjview = vertical, live: the waveforms upright, the same last line");
      W32(0x1e13b80) = 2; cv_play(500); cv_snap(c);
      CV(cv_differ(b, c, 4, 2, 34, 38, 1) > 100 && cv_differ(b, c, 408, 2, 34, 38, 1) > 100 && cv_differ(b, c, 0, 40, 800, 440, 1) == 0, "CV23q DECK 1/2 in vertical: the white frame goes to deck 2's number, nothing below changes");
      cv_cfg("vertical", "cdjview_other = on\n"); cv_play(900); cv_snap(b);
      CV(cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV23r cdjview_other = on in vertical: nothing to add either");
      cv_cfg("vertical", "cdjview_bars = on\n"); cv_play(900); cv_snap(b);
      CV(cv_differ(b, c, 102, 46, 36, 340, 1) + cv_differ(b, c, 662, 46, 36, 340, 1) > 50 && cv_differ(b, c, 138, 0, 524, 480, 1) == 0, "CV23s cdjview_bars = on in vertical: numbers in the strips on the outer side, the waveforms stay as they are");
      cv_cfg("stacked", "smooth_wave = off\n"); cv_play(900); cv_snap(c);
      /* a deck that stands is the same with it; played for a while, stopped, and back at the same place: the same again */
      { int stands, moves; const long at0 = jf_now_pos(0), at1 = jf_now_pos(1); cv_cfg("stacked", "smooth_wave = on\n"); cv_play(900); cv_snap(b); stands = cv_differ(b, c, 0, 0, 800, 480, 1) == 0;
        jf_pos_set(0, at0); jf_pos_set(1, at1); jf_play = jf_play2 = 1; cv_stat[0][1] = cv_stat[1][1] = 2; cv_play(1500); cv_snap(a); cv_play(400); cv_snap(b); moves = cv_differ(a, b, 52, 116, 740, 105, 1);
        jf_play = jf_play2 = 0; jf_pos_set(0, at0); jf_pos_set(1, at1); cv_stat[0][1] = cv_stat[1][1] = 4; cv_play(1500); cv_snap(b); printf("INFO smooth: stands %d, moves %d px, back %d px\n", stands, moves, cv_differ(b, c, 0, 0, 800, 480, 1));
        CV(cv_up() && stands && moves > 1000 && cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV23t smooth_wave = on, live: the waveforms run, and decks that stand are the same to the pixel"); }
      cv_old = 0; cv_cfg("double", ""); cv_play(900); cv_cfg("", ""); cv_play(900); cv_snap(b); CV(cv_up() && cv_differ(b, c, 0, 0, 800, 480, 1) == 0, "CV23o no line for the layout: stacked"); cv_old = 1; }
    cv_cfg("off", ""); cv_play(900);
    CV(cv_boot() && CV_LOG("CDJVIEW_OFF$"), "CV24 cdjview = off, live: plane back, memory freed");
    cv_cfg("double", ""); cv_play(900);
    CV(cv_up(), "CV25 and on again");
    cv_cfg("off", ""); cv_play(900);
    ffb_noalloc = 1; ffb_fix.smem_len = 460800; truncate(FAKEFB1, 460800);
    cv_cfg("double", ""); cv_play(3500);
    CV(cv_boot() && CV_LOG("CDJVIEW_OFF no 800 x 480 plane") && cv_says("view", "player"), "CV27 a driver that gives no 800x480 plane: off, in the menu too, and the plane as it was once NO VIEW is gone");
    cv_menu(); cv_play(400); CV(ffb_var.xres == 400, "CV28 the MODS menu still opens"); cv_back(); cv_play(300);
done:
    system("grep -E 'CDJVIEW|BRW_OPEN |BRW_CLOSED' /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
