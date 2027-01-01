/* harness_lizard.c -- ExtendRR bench: SHIFT + INFO plays a recording into the master (src/mods/lizard, src/core/xrr_master.c). Modes:
 * lizard            with a good file: the sound, the key in every view, the menu, the sheet
 * lizard_nofile     without one, lizard_badfile with one it cannot play: not one word of the player changed, the row grey, the rest runs
 * lizard_words      a player whose function is another one: the same
 * lizard_together   at the same time as the deck test (which has MasterOutChannel::update) and the noise riser
 * lizard_fx         on top of an effect of the FX page on MASTER; without the FX page in the tree there is nothing to do
 * An audio thread calls the player's function as MasterOutChannel::update does, every 1.45 ms, and compares each block with what the
 * player alone would have made of it. The recording is a tone made here (lizard_tone.h). Uses harness_cdjview.c's and harness_shift.c's
 * stand-ins, harness_decktest.c's and harness_riser.c's: included after them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "lizard_tone.h"
#define LZ_STICK "/dev/shm/extendrr/cmedia/usb1/sda"
static struct { volatile int stop, talk, loud; volatile unsigned calls, heard, wrong, over, gone; volatile float peak; } lz;      /* gone: blocks without the music, which is another one left and right */
static uint8_t lz_self[8] __attribute__((aligned(8)));
static unsigned lz_att_calls, lz_att_wrong;
static uint8_t lz_was[2][4096];                  /* the two pages of the player's code before the library came */

static void lzs_attenuate(void *self, float *lr, int n)      /* the player's: turns the music down while the talkover is on */
{
    lz_att_calls++; if (self != lz_self || n != 64) lz_att_wrong++;
    if (((uint8_t *)self)[3]) for (int i = 0; i < 2 * n; i++) lr[i] *= 0.25f;
}
static void lz_player(void)
{
    map_page(0x55000); map_page(0x76000); map_page(0xe000); map_page(0xf000);      /* the last two: the way to its MP3 decoder, empty here, so MP3 is refused */
    W32(0x55158) = 0xeb00844eu;
    uint32_t *w = (uint32_t *)0x76298; w[0] = 0xe5d03003u; w[1] = 0xe3530000u; w[2] = 0xe51ff004u; w[3] = (uint32_t)(uintptr_t)lzs_attenuate;
    __builtin___clear_cache((char *)w, (char *)(w + 4));
    memcpy(lz_was[0], (void *)0x55000, 4096); memcpy(lz_was[1], (void *)0x76000, 4096);
}
static int lz_untouched(void) { return !memcmp(lz_was[0], (void *)0x55000, 4096) && !memcmp(lz_was[1], (void *)0x76000, 4096); }
static void lz_file(int frames, int ch, int bits)
{
    static uint8_t f[4 * 44100 * 6 + 200]; int n = tone_wav(f, frames, ch, bits, 44100, 40);
    FILE *o = fopen(LZ_STICK "/sample.wav", "wb"); fwrite(f, 1, (size_t)n, o); fclose(o);
}
static void lz_block(void)
{
    static uint32_t seed = 5; static float b[128], was[128];
    int talk = lz.talk; float a = lz.loud ? 1.0f : 0.25f, top = 0; int same;
    for (int i = 0; i < 128; i++) { seed = seed * 1664525u + 1013904223u; b[i] = a * ((float)(seed >> 8 & 0xffff) / 32768.f - 1.f); was[i] = talk ? b[i] * 0.25f : b[i]; }
    lz_self[3] = (uint8_t)talk;
    ((void (*)(void *, float *, int))(uintptr_t)0x76298)(lz_self, b, 64);
    same = !memcmp(b, was, sizeof b);
    for (int i = 0; i < 128; i++) { float d = fabsf(b[i] - was[i]); if (d > top) top = d; if (fabsf(b[i]) > 1.f) lz.over++; }
    if (!same) { lz.heard++; if (top > lz.peak) lz.peak = top; }
    same = 1; for (int i = 0; i < 128; i += 2) same &= b[i] == b[i + 1];
    lz.gone += (unsigned)same;
    lz.calls++;
}
static void *lz_audio(void *a) { (void)a; while (!lz.stop) { lz_block(); usleep(1451); } return NULL; }
static int lz_heard(int ms) { lz.heard = 0; lz.peak = 0; usleep((unsigned)ms * 1000); return (int)lz.heard; }      /* blocks of these ms that are not the player's own */
static void lz_shift(int down) { mk_key(0x4103, 1, down ? 0 : 2, 0); }
static int lz_press(void)                        /* SHIFT + INFO. Returns how many ends of INFO the player got */
{
    lz_shift(1); int n = g_onkey_calls; mk_key(0x0205, 0, 0, 0); mk_key(0x0205, 0, 2, 0); n = g_onkey_calls - n; lz_shift(0);
    return n;
}
static int lz_once(void) { int p = lz_press(), n = lz_heard(450); usleep(400000); return !p && n > 60 && lz_heard(150) == 0; }      /* kept, heard, and over again */
static int lz_sheet(void)                        /* how many keys stand on the sheet of a held SHIFT */
{
    char t[16] = ""; int n = 0;
    lz_shift(1); cv_play(1100); lz_shift(0); cv_play(300);
    FILE *f = popen("grep -o -E 'SHIFT_SHEET [0-9]+' /dev/shm/extendrr/extendrr.log | tail -1 | tr -dc 0-9", "r"); if (f) { if (!fgets(t, sizeof t, f)) t[0] = 0; pclose(f); }
    for (char *p = t; *p >= '0' && *p <= '9'; p++) n = n * 10 + *p - '0';
    return n;
}
#define LZ_LOG(t) (system("grep -q -E -- '" t "' /dev/shm/extendrr/extendrr.log") == 0)
#define LZ_MORE "slip = off\nmenu_rows = on\ninstant_sample = on\n"

/* as MasterOutChannel::update does it: the sum, the Beat FX if it is on MASTER, then the talkover */
static volatile int lz_rough;                    /* blocks in which the outputs were not what the player's function left */
static void lzs_update(void *self, int n)
{
    static float b[128]; (void)self; (void)n;
    rs_mgr[0] = 5; for (int i = 0; i < 128; i++) b[i] = 0.1f * (float)sin(i * 0.1);
    ((void (*)(void *, float *, int, int))(uintptr_t)0x6b59c)(rs_mgr, b, 64, 0);
    static float was[128]; memcpy(was, b, sizeof b); lz_self[3] = 0;
    ((void (*)(void *, float *, int))(uintptr_t)0x76298)(lz_self, b, 64);
    float top = 0; for (int i = 0; i < 128; i++) { top = fmaxf(top, fabsf(b[i] - was[i])); if (fabsf(b[i]) > 1.f) lz.over++; }
    float wash = 0; for (int i = 0; i < 128; i++) wash = fmaxf(wash, fabsf(was[i] - 0.1f * (float)sin(i * 0.1)));
    if (top > 0) { lz.heard++; if (top > lz.peak) lz.peak = top; }
    if (wash > 0.02f) lz_rough++;                  /* the riser's noise is in it */
    lz.calls++;
    memcpy(dt_out, b, sizeof b); dt.want = dt_sum();
}
static int lizard_together(void)
{
    typedef int (*micf)(void *, uint32_t);
    #define LZ_CFG(d) SETCFG("rrfx = on\nsplash = off\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = on\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/cmedia\nriser = on\ninstant_sample = on\ndecktest_scale = 60\ndecktest = " d "\n")
    #define LZ_KNOB(v) do { float f_ = (v); uint32_t u_; memcpy(&u_, &f_, 4); ((micf)(uintptr_t)W32(0x477964))(0, u_); } while (0)
    pthread_t th;
    dt_player(); riser_stubs(); rs_mic = 0; rs_sel = 5; lz_player();
    dt_fn(0x55050, 0xe92d41f0u, 0xe3a07000u, 0xe8bd41f0u, 0, lzs_update);
    system("rm -rf /dev/shm/extendrr/cmedia; mkdir -p " LZ_STICK "; echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt"); lz_file(22050, 1, 16);
    LZ_CFG("off");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    MCHECK(LZ_LOG("MODULE instant_sample ON") && LZ_LOG("MODULE riser ON") && LZ_LOG("MODULE decktest READY") && W32(0x76298) != 0xe5d03003u, "LT1 all of them are in");
    dt.on = 1; pthread_create(&th, NULL, dt_audio, NULL); usleep(200000);
    MCHECK(!lz_press() && lz_heard(300) > 60 && lz.peak > 0.16f, "LT2 a press: the word is in the master"); usleep(500000);
    { float all = 1.0f; uint32_t u; memcpy(&u, &all, 4); ((micf)(uintptr_t)W32(0x477968))(0, u); }      /* MIC EQ LOW, the riser's volume: all of it */
    ((micf)(uintptr_t)W32(0x47795cu))(0, 0); LZ_KNOB(0.5f); usleep(400000); LZ_KNOB(1.0f); usleep(600000); lz_rough = 0; usleep(200000);
    MCHECK(lz_rough > 40 && lz_heard(200) == 0, "LT3 the riser's noise is in the master, and the button is silent");
    MCHECK(!lz_press() && lz_heard(300) > 60 && lz_rough > 60, "LT4 both together: the noise goes on, the word comes on top of it"); LZ_KNOB(0.5f); usleep(900000);
    dt_decks(0, 1, 800000, 2000); dt_decks(1, 1, 800000, 2000); LZ_CFG("3 decks"); dt_go();
    MCHECK(dt_wait("DECKTEST_PART 2 DECKS, ", 9000) && W32(0x3c0600) != 0x55050, "LT5 the deck test runs: the output's function is its own");
    { int heard = 0, kept = 1; for (int i = 0; i < 6; i++) { kept &= !lz_press(); heard += lz_heard(300) > 60; } MCHECK(heard == 6 && kept, "LT6 six presses while it measures: six words"); }
    MCHECK(dt_over("DECKTEST_RESULT 3 DECKS: ", 60000), "LT7 and it comes to its result; its hook is out again");
    usleep(700000); MCHECK(!lz_press() && lz_heard(300) > 60, "LT8 the button works on after it");
    usleep(500000); LZ_CFG("off"); usleep(700000);
    MCHECK(lz_heard(300) == 0 && dt.wrong == 0 && lz.over == 0 && lz_att_wrong == 0 && dt.calls > 2000, "LT9 nothing was left behind, and nothing in the master was above full scale");
    printf("    %u blocks, %u wrong, %u above full scale\n", dt.calls, dt.wrong, lz.over);
    dt.on = 0; usleep(50000);
    system("rm -rf " DT_STICK);
    return -1;
}

#if __has_include("../src/mods/beatx/fx_play.c")
/* A block as the player's output makes it: the song, the Beat FX on MASTER (fm_blk leaves it in fm_out), then the talkover, where the word
 * goes in. The player of the FX page's own test (harness_fx.c). Returns how many of the blocks the second step changed */
static int lz_fx_blocks(int blocks, double *open, double *shut)
{
    double e[2] = { 0, 0 }, s[2] = { 0, 0 }; int heard = 0; lz.peak = 0; lz_self[3] = 0;
    while (blocks--) {
        double p = fmod((double)fm_pos - 37 * 2 * 44.1, 18900 / 4.) / (18900 / 4.); int k = p > 0.1 && p < 0.38 ? 0 : p > 0.62 && p < 0.88 ? 1 : -1; float b[128], top = 0;
        fm_blk(); memcpy(b, fm_out, sizeof b);
        ((void (*)(void *, float *, int))(uintptr_t)0x76298)(lz_self, b, 64);
        for (int i = 0; i < 128; i++) { top = fmaxf(top, fabsf(b[i] - fm_out[i])); if (fabsf(b[i]) > 1.f) lz.over++; if (k >= 0) { e[k] += fm_out[i] * fm_out[i]; s[k] += fm_in[i] * fm_in[i]; } }
        heard += memcmp(b, fm_out, sizeof b) != 0; if (top > lz.peak) lz.peak = top;
    }
    *open = sqrt(e[0] / (s[0] + 1e-9)); *shut = sqrt(e[1] / (s[1] + 1e-9));
    return heard;
}
static int lizard_fx(void)
{
    static const uint32_t W[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
        { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } };
    double open, shut; int n;
    pr_sites(); cv_setup(); pr_calls(); riser_stubs(); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)fm_getpos); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    map_page(0x4e000); map_page(0x50000); map_page(0x6a000); for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000; g_fx_nowrite = 0; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100; fm_obj[0] = 0x3ca8f8 + 8; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3;
    ((uint8_t *)fm_mgr)[156] = 1; fm_mi()[60] = 1; fm_level(1.f); fm_on(0);
    lz_player(); system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt"); lz_file(22050, 1, 16);
    cv_cfg("off", "splash = off\nfx_page_size = small\ninstant_sample = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1500000);
    MCHECK(LZ_LOG("MODULE fx_page (ON|READY)") && LZ_LOG("MODULE instant_sample ON"), "LF1 the FX page and the button are both in");
    fm_open(); fm_level(0.5f); fm_take(6); fm_obj[0] = 0x3c53b8 + 8; fm_on(1); fm_all(100, 2);
    n = lz_fx_blocks(1400, &open, &shut); MCHECK(LZ_LOG("FX_PAGE chosen: TRANS GATE") && !n && open > 0.9 && shut < 0.1, "LF2 TRANS GATE chops the master, and the button leaves every block as it is");
    int kept = !lz_press(); n = lz_fx_blocks(340, &open, &shut); printf("    word in %d of 340 blocks, peak %.3f; the gate under it: open %.3f, shut %.3f\n", n, lz.peak, open, shut);
    MCHECK(kept && n > 330 && lz.peak > 0.16f && lz.peak < 0.22f, "LF3 a press on top of it, the page open: the whole word, the gate does not chop it");
    MCHECK(open > 0.9 && shut < 0.1 && fm_page(), "LF4 the gate goes on under it as before, and the page stays"); lz_fx_blocks(60, &open, &shut);
    n = lz_fx_blocks(1400, &open, &shut); MCHECK(!n && open > 0.9 && shut < 0.1, "LF5 over: the effect alone again, bit for bit");
    fm_on(0); fm_all(8000, 2); MCHECK(fm_all(200, 0) && lz_fx_blocks(200, &open, &shut) == 0, "LF6 FX OFF: the song bit for bit");
    kept = !lz_press(); n = lz_fx_blocks(340, &open, &shut); MCHECK(kept && n > 330 && !lz.over, "LF7 and the button on the song alone; nothing was above full scale");
    return -1;
}
#else
static int lizard_fx(void) { printf("PASS LF0 no FX page in this tree\n"); return -1; }
#endif

static int lizard_without(const char *mode)      /* lizard_nofile, lizard_badfile, lizard_words */
{
    int words = !strcmp(mode, "lizard_words");
    if (words) { lz_file(22050, 1, 16); W32(0x7629c) = 0xe3530001u; memcpy(lz_was[1], (void *)0x76000, 4096); }
    if (!strcmp(mode, "lizard_badfile")) { FILE *o = fopen(LZ_STICK "/sample1.mp3", "wb"); for (int i = 0; i < 9000; i++) fputc(i * 7 & 127, o); fclose(o); }
    cv_cfg("off", LZ_MORE);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(3000);
    MCHECK(lz_untouched(), "LN1 not one word of the player's two pages is changed");
    if (words) MCHECK(LZ_LOG("HOOK_REFUSED 0x76298") && LZ_LOG("INSTANT_SAMPLE_REFUSED") && LZ_LOG("MODULE instant_sample REFUSED"), "LN2 the function is another one: refused, the log says so");
    else MCHECK((!strcmp(mode, "lizard_nofile") ? LZ_LOG("INSTANT_SAMPLE no sample1.wav or sample1.mp3 in ") : LZ_LOG("INSTANT_SAMPLE sample1.mp3 is not used: it is no WAV, MP3, FLAC or AIFF")) && !LZ_LOG("INSTANT_SAMPLE_REFUSED|HOOK_REFUSED 0x76298"), "LN2 the log says what is missing, and nothing is called refused");
    MCHECK(LZ_LOG("CORE_READY") && LZ_LOG("MODULE rrfx ON") && LZ_LOG("MODULE wave ON") && LZ_LOG("MODULE browse ON"), "LN3 the others start as always");
    int n = lz_press(); MCHECK(n == 2, "LN4 SHIFT + INFO is the player's, as before");
    mk_open(); int row = mk_row("More", "Instant Sample"); char was[32]; snprintf(was, sizeof was, "%s", mr.val); mk_press(0x4206);
    MCHECK(row && !was[0] && !mr.val[0] && !mr.edit && !LZ_LOG("SETTING instant_sample = "), "LN5 its row is there, without a value, and PUSH changes nothing"); mk_shut();
    int s0 = lz_sheet(); MCHECK(s0 > 0 && lz_untouched(), "LN6 the sheet comes, and still nothing is changed");
    if (!words) { lz_file(22050, 1, 16); cv_play(1500); n = lz_press(); MCHECK(n == 2 && lz_untouched(), "LN7 a file that comes later counts at the next power-on"); }
    return -1;
}

static int lizard_mode(const char *mode)
{
    pthread_t th; int rc = -1, n;
    fails = 0;
    if (!strcmp(mode, "lizard_together")) { rc = lizard_together(); if (rc >= 0) return rc; goto done; }
    if (!strcmp(mode, "lizard_fx")) { rc = lizard_fx(); if (rc >= 0) return rc; goto done; }
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); lz_player();
    system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt");
    if (strcmp(mode, "lizard")) { rc = lizard_without(mode); if (rc >= 0) return rc; goto done; }

    lz_file(22050, 1, 16);
    cv_cfg("off", LZ_MORE);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, lz_audio, NULL);
    cv_play(3000);
    MCHECK(LZ_LOG("INSTANT_SAMPLE sample.wav: 500 ms, mono, 43 KB") && LZ_LOG("MODULE instant_sample ON") && W32(0x76298) != 0xe5d03003u && W32(0x7629c) == 0xe3530000u && !memcmp(lz_was[0], (void *)0x55000, 4096), "L1 a good file: read once, one word of the player changed");
    lz.talk = 0; n = lz_heard(1500); lz.talk = 1; n += lz_heard(1500); lz.talk = 0; MCHECK(n == 0 && lz.calls > 1000 && !lz_att_wrong && lz_att_calls == lz.calls, "L2 not pressed: every block is the player's own bit for bit, talkover off and on, its function got what it always gets");
    MCHECK(lz_once(), "L3 SHIFT + INFO: kept from the player, half a second of sound, then its own again");
    lz_press(); lz_heard(200); MCHECK(lz.peak > 0.16f && lz.peak < 0.22f, "L4 as loud as it should be"); usleep(500000);
    lz.talk = 1; lz_press(); n = lz_heard(300); MCHECK(n > 60 && lz.peak > 0.16f, "L5 the talkover has the music down: the word is not turned down with it"); lz.talk = 0; usleep(500000);
    lz.over = 0; lz.loud = 1; lz_press(); n = lz_heard(300); MCHECK(n > 60 && lz.over == 0, "L6 music at full scale: together they stay at or below it"); lz.loud = 0; usleep(500000);
    lz.heard = 0; lz.peak = 0; for (int i = 0; i < 40; i++) { lz_press(); usleep(30000); } MCHECK(lz.heard > 500 && lz.peak < 0.22f, "L7 40 presses, as fast as a hand can: always one voice, never two"); usleep(700000); MCHECK(lz_heard(200) == 0, "L7b and then it is over");

    /* INFO alone stays what it was */
    n = g_onkey_calls; mk_key(0x0205, 0, 0, 0); usleep(100000); mk_key(0x0205, 0, 2, 0); usleep(100000); n = g_onkey_calls - n;
    MCHECK(n == 2 && lz_heard(200) == 0, "L8 INFO tapped: the player's, no sound");
    mr_read(0); n = g_onkey_calls; mk_key(0x0205, 0, 0, 0); usleep(800000); mk_key(0x0205, 0, 2, 0); mr_read(700); n = g_onkey_calls - n; MCHECK(mr.open && !n && lz_heard(200) == 0, "L9 INFO held: the MODS menu, no sound");
    MCHECK(lz_once(), "L10 in the menu too"); mr_read(0); MCHECK(mr.open, "L10b and the menu stays"); mk_press(0x0205); MCHECK(mr.open && !strcmp(mr.page, "Guide"), "L10c INFO alone is the guide about the row"); mk_press(0x0205); mk_shut();

    /* every screen */
    cv_cfg("double", LZ_MORE); cv_play(2500); MCHECK(cv_up() && lz_once() && cv_up(), "L11 over CDJ View");
    cv_cfg("off", LZ_MORE "view = vj view\n"); cv_play(2500); MCHECK(cv_up() && lz_once() && cv_up(), "L12 over VJ View");
    cv_cfg("off", LZ_MORE); cv_play(1500); cv_screen(1, 0); cv_play(300); MCHECK(lz_once(), "L13 in the player's list"); cv_screen(0, 0); cv_play(300);

    /* the menu and the sheet */
    n = mk_choose("More", "Instant Sample", 0); cv_play(500);
    MCHECK(n && LZ_LOG("SETTING instant_sample = off") && lz_press() == 2 && lz_heard(200) == 0, "L14 OFF in the menu: SHIFT + INFO is the player's again, no sound");
    int without = lz_sheet(); n = mk_choose("More", "Instant Sample", 0); cv_play(500); MCHECK(n && LZ_LOG("SETTING instant_sample = on") && lz_once(), "L15 ON again");
    int with = lz_sheet(); MCHECK(with == without + 1 && without > 0, "L16 the SHIFT sheet has it only while it is on"); printf("    sheet: %d keys with it, %d without\n", with, without);
    mk_choose("MODS", "All mods", 0); cv_play(700); MCHECK(lz_press() == 2 && lz_heard(200) == 0, "L17 All mods off: the player's");
    mk_open(); mk_row("MODS", "All mods"); mk_flip(); mk_shut(); cv_play(700); MCHECK(lz_once(), "L18 All mods on: it is back");
    sh_computer(1); MCHECK(lz_press() == 2 && lz_heard(200) == 0, "L19 a computer has the keys: SHIFT + INFO goes there"); sh_computer(0);
    lz.talk = 0; n = lz_heard(1000); lz.talk = 1; n += lz_heard(1000); lz.talk = 0; MCHECK(n == 0 && !lz_att_wrong, "L20 after all that: bit for bit the player's own again");
    MCHECK(!LZ_LOG("CRASH|SIGSEGV"), "L21 nothing broke");
    lz.stop = 1; pthread_join(th, NULL);
done:
    system("grep -E 'INSTANT_SAMPLE|MASTER|0x76298|MODULE instant_sample' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-220");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
