/* harness_clip.c -- ExtendRR bench: films from the stick and Rickroll (src/mods/clip). Modes:
 * clip              two films: the picture CLIP in VJ View, its rows, its sound, the stick pulled, all of it off again
 * clip_nofile       no folder CLIPS: no word of them, Rickroll's row grey, not one word of the player changed
 * clip_words        a player whose master is another one: the picture without its sound
 * rickroll          armed in the menu, the line, PLAY, the music gone, the film, the song; every way out, over each screen; SHIFT + MASTER
 * rickroll_refused  a player whose PLAY is another one: it cannot be armed, PLAY is the player's, the films still show
 * The films are clip_plain.h's: one grey for each picture. Uses the stand-ins of harness_cdjview.c, harness_launch.c (a deck's start)
 * and harness_lizard.c (the master and its audio thread): included after them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "clip_plain.h"
static void cq_film(const char *name, int pictures, int ch)
{
    static uint8_t f[2200000]; char p[120];
    uint32_t n = plain_film(f, pictures, 2000, ch); snprintf(p, sizeof p, LZ_STICK "/CLIPS/%s", name);
    FILE *o = fopen(p, "wb"); if (o) { fwrite(f, 1, n, o); fclose(o); }
}
static int cq_grey(void)                         /* the grey of the upper half, 0..255 (the song's name may come up below it); -1 = no such picture */
{
    static uint16_t a[CV_N]; int least = 255, most = 0;
    if (!cv_up()) return -1;
    cv_snap(a);
    for (int y = 60; y < 240; y += 20) for (int x = 50; x < 800; x += 70) {
        int r = a[y * 800 + x] >> 11 << 3, g = (a[y * 800 + x] >> 5 & 63) << 2, b = (a[y * 800 + x] & 31) << 3;
        if (abs(r - g) > 9 || abs(b - g) > 9) return -1;
        if (g < least) least = g;
        if (g > most) most = g;
    }
    return most - least < 14 ? (most + least) / 2 : -1;
}
static int cq_moves(void) { int n = 0, was = cq_grey(); for (int i = 0; i < 16; i++) { cv_play(120); int g = cq_grey(); n += g >= 0 && was >= 0 && g != was; was = g; } if (n <= 8) printf("    INFO moved %d of 16, grey %d\n", n, was); return n > 8; }
static int cq_wait(int up, int ms)
{
    for (; ms > 0; ms -= 40) { if ((cq_grey() >= 0) == up) return 1; cv_play(40); }
    static uint16_t a[CV_N]; cv_snap(a); printf("    INFO up %d, plane %u x %u, middle", cv_up(), ffb_var.xres, ffb_var.yres);
    for (int y = 100; y < 400; y += 90) for (int x = 50; x < 800; x += 250) printf(" %04x", a[y * 800 + x]);
    printf("\n"); return 0;
}
static int cq_line(int w) { for (int i = 0; i < 20; i++) { if ((int)ffb_var.xres == w && ffb_blank == FB_BLANK_UNBLANK) return 1; cv_play(50); } return 0; }      /* Rickroll's line is the only thing so wide */
/* The film is in at least 3 of 4 blocks of these ms. A share, not a number: how many blocks there are depends on how busy this computer is. */
static int cq_sounds(int ms) { unsigned was = (unsigned)lz.calls; int n = lz_heard(ms), all = (int)((unsigned)lz.calls - was); if (all < 10 || n * 4 < all * 3) { printf("    INFO heard in %d of %d blocks\n", n, all); return 0; } return 1; }
static int cq_quiet(int ms)                      /* of the blocks of these ms: 1 = the music is in none, 0 = in all of them, -1 = in some. The film for Rickroll has one channel */
{
    unsigned was = lz.calls; lz.gone = 0; usleep((unsigned)ms * 1000); unsigned gone = lz.gone, all = lz.calls - was;
    if (all > 10 && gone + 1 >= all) return 1;
    if (all > 10 && !gone) return 0;
    printf("    INFO without music: %u of %u blocks\n", gone, all); return -1;
}
static int cq_push(unsigned id, unsigned ch) { int n = g_onkey_calls; mk_key(id, ch, 0, 0); usleep(50000); mk_key(id, ch, 2, 0); return g_onkey_calls - n; }
static int cq_shift(void) { mk_key(0x4103, 1, 0, 0); int n = cq_push(0x4111, 2); mk_key(0x4103, 1, 2, 0); return n; }      /* SHIFT + MASTER, on two sides */
static void cq_plays(int d, int on) { *(d ? &jf_play2 : &jf_play) = on; cv_stat[d][1] = on ? 2 : 4; }
static int cq_starts(int was, int ms) { for (; ms > 0 && ln_calls == was; ms -= 10) usleep(10000); return ln_calls == was + 1; }
static int cq_ready(int ms) { for (; ms > 0; ms -= 100) { if (!system("grep -E 'ROLL (armed|not armed|deck)|MENU_SET More > Rickroll|SETTING mods' /dev/shm/extendrr/extendrr.log | tail -1 | grep -qE 'ROLL armed|still armed'")) return 1; cv_play(100); } return 0; }
static int cq_arm(void) { mk_choose("More", "Rickroll", 0); return cq_ready(5000); }
#define CQ_MORE "slip = off\nmenu_rows = on\n"

static int clip_mode(const char *mode)
{
    static const uint32_t W[][2] = LAUNCH_WORDS; static uint32_t objs[2];
    pthread_t th; int n, c, roll = !strcmp(mode, "rickroll"), norow = !strcmp(mode, "rickroll_refused"), none = !strcmp(mode, "clip_nofile"), words = !strcmp(mode, "clip_words");
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); lz_player();
    map_page(0x43000); map_page(0x277000);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x43608) = 0xe1a00000u;
    { uint32_t t[4] = { 0xe28dd004u, 0xe8bd4ff0u, 0xe51ff004u, (uint32_t)(uintptr_t)ln_play }; memcpy((void *)0x43618, t, sizeof t); __builtin___clear_cache((char *)0x43600, (char *)0x43628); }
    { uint32_t *ui = (uint32_t *)(uintptr_t)W32(0x187266c); sc_objects(); for (int d = 0; d < 2; d++) { objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; ((uint8_t *)sc_inn[d])[0x99] = 1; }
      ui[0x3c / 4] = (uint32_t)(uintptr_t)objs; ui[0x44 / 4] = 5; }
    if (norow) W32(0x277930) = 0xebf72f33u;
    if (words) { W32(0x7629c) = 0xe3530001u; memcpy(lz_was[1], (void *)0x76000, 4096); }
    system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt; mkdir " LZ_STICK "/CLIPS");
    if (none) system("rmdir " LZ_STICK "/CLIPS");
    else { cq_film("first.rrclip", 60, 2); cq_film("other.rrclip", 40, 0); if (roll) { cq_film("rickroll.rrclip", 60, 1); cq_film("zz long.rrclip", 220, 0); } }
    cv_cfg("off", roll || norow ? CQ_MORE : CQ_MORE "view = vj view\nvj_picture = clip\nrickroll = on\n" "rickroll_key = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, lz_audio, NULL);
    cv_play(4000);
    if (none) {
        MCHECK(cv_up() && cq_grey() < 0 && cv_says("vj_picture", "aurora"), "CN1 vj_picture = clip without a film: AURORA, and the menu says so");
        MCHECK(lz_untouched() && !thread_named("xrr-clip") && !thread_named("xrr-roll") && !LZ_LOG("CLIP |ROLL"), "CN2 not one word of the player is changed, no thread, no line in the log");
        mk_open(); int row = mk_row("VJ View", "Picture"); mk_press(0x4206); for (int i = 0; i < 30; i++) mk_turn(1); mr_read(300); char last[32]; snprintf(last, sizeof last, "%s", mr.val); mk_press(0x4207);
        MCHECK(row && !strcmp(last, "CRYSTAL"), "CN3 the last picture in the menu is CRYSTAL, no CLIP");
        row = mk_row("More", "Rickroll"); mk_press(0x4206); MCHECK(row && !mr.val[0] && !mr.edit && !thread_named("xrr-roll"), "CN4 Rickroll is there without a value, and PUSH does nothing"); mk_shut();
        MCHECK(cq_shift() == 2 && !thread_named("xrr-roll") && lz_untouched(), "CN6 rickroll_key = on: SHIFT + MASTER stays the player's");
        MCHECK(LZ_LOG("CORE_READY") && LZ_LOG("MODULE clips (ON|READY)") && LZ_LOG("MODULE visualiser (ON|READY)"), "CN5 the others start as always");
        goto done;
    }
    if (norow || words) {
        cv_cfg("off", CQ_MORE "view = vj view\nvj_picture = clip\nvj_clip_sound = on\nrickroll_key = on\n"); MCHECK(cq_wait(1, 8000) && cq_moves(), "CW1 the film shows and moves");
        n = lz_heard(500);
        if (words) MCHECK(!n && lz_untouched() && LZ_LOG("CLIP_SILENT") && LZ_LOG("HOOK_REFUSED 0x76298"), "CW2 the master is another one: without its sound, and nothing is changed");
        else {
            MCHECK(n > 60, "CR1 and it is heard"); cq_plays(0, 0); cv_play(300);
            mk_open(); int row = mk_row("More", "Rickroll"); mk_press(0x4206); MCHECK(row && !mr.edit && LZ_LOG("ROLL_REFUSED 0x277930 holds ebf72f33"), "CR2 PLAY is another one: Rickroll cannot be armed, the log says why"); mk_shut();
            MCHECK(cq_push(0x4101, 1) == 2 && !ln_calls && !thread_named("xrr-roll"), "CR3 PLAY is the player's");
            MCHECK(cq_shift() == 2 && !thread_named("xrr-roll"), "CR4 rickroll_key = on: SHIFT + MASTER is too");
        }
        MCHECK(LZ_LOG("CORE_READY") && LZ_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
        goto done;
    }
    if (roll) goto rickroll;

    MCHECK(LZ_LOG("CLIP 2 in .*/CLIPS, the first is first.rrclip") && LZ_LOG("MODULE clips (ON|READY)"), "C1 two films are found");
    MCHECK(cq_wait(1, 8000) && LZ_LOG("CLIP first.rrclip: 60 pictures, 20 a second, with sound"), "C2 view = vj view, vj_picture = clip: the first film fills the screen");
    MCHECK(cq_moves(), "C3 and it moves");
    MCHECK(!lz_heard(1000) && lz_untouched() && lz.calls > 1000, "C4 nobody asked for its sound: every block is the player's own, no word of the master is changed");
    n = mk_choose("VJ View", "Clip sound", 0); cv_play(1500); MCHECK(n && LZ_LOG("SETTING vj_clip_sound = on") && cq_sounds(600) && lz.peak > 0.1f && lz.peak < 0.35f, "C5 Clip sound ON: it is heard, no louder than it should be"); printf("    peak %.3f\n", lz.peak);
    lz.over = 0; lz.loud = 1; cv_play(1500); MCHECK(!lz.over, "C6 music at full scale: together they stay at or below it"); lz.loud = 0;
    system("rm -r " LZ_STICK "/CLIPS/first.rrclip"); cv_play(500); MCHECK(cq_moves() && cq_sounds(300), "C7 the file is gone from the stick: it plays on");
    n = mk_choose("VJ View", "Clip", 1); MCHECK(n && cv_says("vj_clip", "other"), "C8 the other film, chosen in the menu"); cv_play(1500); cq_wait(1, 5000); MCHECK(cq_moves() && !lz_heard(300) && LZ_LOG("CLIP other.rrclip: 40 pictures, 20 a second, silent"), "C9 it shows, and has no sound");
    mk_key(0x4206, 1, 4, 1); cv_play(900); MCHECK(cv_says("vj_picture", "auto") && cq_grey() < 0, "C10 the knob: after CLIP comes AUTO"); mk_key(0x4206, 1, 4, -1); cv_play(1500); MCHECK(cv_says("vj_picture", "clip") && cq_grey() >= 0, "C11 and back: the film, at once"); mk_key(0x4206, 1, 4, -1); cv_play(900); MCHECK(cv_says("vj_picture", "crystal"), "C12 before it: CRYSTAL"); mk_key(0x4206, 1, 4, 1); cv_play(900);
    n = mk_choose("VJ View", "Clip to the beat", 0); cv_play(500); MCHECK(n && cq_moves() && !lz_heard(300), "C13 to the beat: it moves, silent");
    MCHECK(LZ_LOG("SETTING vj_clip_beat = on") && !thread_named("xrr-roll") && !LZ_LOG("ROLL"), "C14 rickroll = on in ExtendRR.txt armed nothing");
    cv_shift_back(0); cv_play(1500); MCHECK(cv_boot() && !thread_named("xrr-clip") && !lz_heard(300), "C15 SHIFT + BACK: the player's own screen, no thread, no sound");
    cv_shift_browse(); MCHECK(cq_wait(1, 6000), "C16 SHIFT + BROWSE: it is read again and shows"); mk_choose("MODS", "All mods", 0); cv_play(1500); MCHECK(!thread_named("xrr-clip") && !lz_heard(300), "C17 All mods off: gone");
    MCHECK(!LZ_LOG("CRASH|SIGSEGV"), "C18 nothing broke");
    goto done;

rickroll:
    cq_plays(0, 0); cv_play(400); c = ln_calls;
    MCHECK(cq_push(0x4101, 1) == 2 && !thread_named("xrr-roll") && lz_untouched() && ln_calls == c, "R1 not armed: PLAY is the player's, no thread, nothing changed");
    MCHECK(cq_arm() && !cq_line(536), "R2 armed in the menu, which closes: no line gives it away");
    MCHECK(cq_push(0x4102, 1) == 2 && ln_calls == c && cq_ready(500), "R3 CUE is the player's, and it stays armed");
    n = cq_push(0x4101, 1); int up = cq_wait(1, 2500); int heard = cq_sounds(300), quiet = cq_quiet(300);
    MCHECK(!n && up && ln_calls == c, "R4 PLAY on deck 1: kept, the film fills the screen, the song waits"); MCHECK(heard && quiet == 1 && jf_play2, "R5 it is heard, not one sample of the music is, and deck 2 runs on");
    MCHECK(cq_starts(c, 6000) && ln_args == (1 << 20 | 0 << 16 | 0 << 12 | 1 << 8), "R6 it is over: the song starts, once, by the call PLAY makes"); usleep(30000); MCHECK(!cq_quiet(300), "R6b and the music is back with it");
    MCHECK(cq_wait(0, 1500) && cv_boot() && LZ_LOG("ROLL deck 1: it was over after 3[0-9][0-9][0-9] ms; the song starts"), "R7 and the player's own screen is back"); cv_play(1500);
    cq_plays(0, 0); cv_play(300); MCHECK(cq_push(0x4101, 1) == 2 && !lz_heard(300) && !thread_named("xrr-roll") && ln_calls == c + 1, "R8 the next PLAY is the player's: once is once");
    cq_plays(0, 0); cv_cfg("double", CQ_MORE); cv_play(2500); MCHECK(cv_up() && cq_arm() && !cq_line(260), "R9 over CDJ View: armed"); cv_play(500);
    c = ln_calls; n = cq_push(0x4101, 1); up = cq_wait(1, 2500); n += cq_push(0x4101, 1); MCHECK(!n && up && cq_starts(c, 400), "R10 a second PLAY: the song at once"); cv_play(1500); MCHECK(cv_up() && cq_grey() < 0, "R11 and CDJ View is back");
    cq_plays(0, 0); cv_cfg("off", CQ_MORE "view = vj view\nvj_picture = ring\n"); cv_play(2500); MCHECK(cq_arm(), "R12 over VJ View: armed"); cv_play(300);
    c = ln_calls; n = cq_push(0x4101, 1); up = cq_wait(1, 2500); cv_shift_back(0); MCHECK(!n && up && cq_starts(c, 400), "R13 SHIFT + BACK: the song at once"); cv_play(1500); MCHECK(cv_up() && cq_grey() < 0 && cv_says("view", "vj view") + !LZ_LOG("SETTING view = player"), "R14 and VJ View is back, it was not left");
    cq_plays(0, 0); cv_cfg("off", CQ_MORE); cv_play(1500); cq_arm(); c = ln_calls; cq_push(0x4101, 1); up = cq_wait(1, 2500); n = cq_push(0x4102, 1); cv_play(1200); MCHECK(up && n == 2 && ln_calls == c && !lz_heard(300) && cv_boot(), "R15 CUE: the film ends, CUE is the player's, nothing starts");
    cq_arm(); cq_push(0x4101, 1); up = cq_wait(1, 2500); cv_load(0, 18, 303); cv_play(1200); MCHECK(up && ln_calls == c && cv_boot(), "R16 another song: the film ends, nothing starts"); cv_load(0, 18, 101);
    cq_arm(); cq_push(0x4101, 1); up = cq_wait(1, 2500); W32(CV_MSG_STATUS) = 201; MCHECK(up && cq_starts(c, 4500), "R17 a warning over the screen: the song"); W32(CV_MSG_STATUS) = 0; cv_play(1500);
    cq_plays(0, 0); cv_play(300); cq_arm(); cv_screen(1, 0); cv_play(300); n = cq_push(0x4101, 1); cv_screen(0, 0); cv_play(300); MCHECK(n == 2 && cq_ready(500), "R18 PLAY in the player's list: the player's, and it stays armed");
    n = mk_choose("More", "Rickroll", 0); cv_play(1000); up = cv_boot(); c = cq_push(0x4101, 1); printf("    INFO row %d, boot %d, keys %d, now %s, plane %u x %u at %d,%d blank %d\n", n, up, c, mr.val, ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_blank);
    MCHECK(up && c == 2, "R19 OFF in the menu: PLAY is the player's");
    MCHECK(cq_shift() == 2 && !thread_named("xrr-roll"), "R22 Rickroll key is OFF: SHIFT + MASTER is the player's"); int less = lz_sheet();
    n = mk_choose("More", "Rickroll key", 0); cv_play(600); MCHECK(n && LZ_LOG("SETTING rickroll_key = on") && lz_sheet() == less + 1 && less > 0, "R23 ON: the SHIFT sheet has it"); cv_play(300);
    MCHECK(cq_push(0x4111, 1) == 2 && !thread_named("xrr-roll"), "R24 MASTER by itself is the player's");
    c = ln_calls; MCHECK(!cq_shift() && cq_ready(5000) && !cq_line(536), "R25 SHIFT + MASTER: kept, armed, and no line says so");
    MCHECK(!cq_shift() && !cq_ready(700) && cq_push(0x4101, 1) == 2 && ln_calls == c && !thread_named("xrr-roll"), "R26 again: taken back, PLAY is the player's"); cq_plays(0, 0); cv_play(300);
    n = cq_shift(); n += !cq_ready(5000); n += cq_push(0x4101, 1); up = cq_wait(1, 2500); usleep(80000); quiet = cq_quiet(200); n += cq_shift(); int began = cq_starts(c, 600); if (n || !up || quiet != 1 || !began) printf("     R27: %d of the keys went to the player, picture %d, quiet %d, the song %d\n", n, up, quiet, began); MCHECK(!n && up && quiet == 1 && began, "R27 armed again, PLAY, and SHIFT + MASTER in the middle: the song at once"); usleep(100000);
    MCHECK(!cq_quiet(300), "R28 with the music"); cv_play(1200); cq_plays(0, 0); cv_play(300);
    sh_computer(1); MCHECK(cq_shift() == 2 && !thread_named("xrr-roll"), "R29 a computer has the keys: SHIFT + MASTER goes there"); sh_computer(0); cv_play(1500);
    cq_film("rickroll.rrclip", 660, 1); c = ln_calls; n = cq_shift(); n += !cq_ready(30000); n += cq_push(0x4101, 1); up = cq_wait(1, 2500); usleep(80000); quiet = cq_quiet(26000);
    MCHECK(!n && up && quiet == 1 && ln_calls == c && cq_starts(c, 9000) && LZ_LOG("ROLL deck 1: it was over after 30[0-9][0-9][0-9] ms; the song starts"), "R30 a film of 33 s: 30 of it, no music, then the song"); cv_play(1500); cq_plays(0, 0);
    mk_choose("MODS", "All mods", 0); cv_play(900); MCHECK(cq_push(0x4101, 1) == 2 && cq_shift() == 2 && !thread_named("xrr-roll"), "R20 All mods off: the player's, SHIFT + MASTER too");
    lz.talk = 0; MCHECK(!lz_heard(1000) && !lz.over && !LZ_LOG("CRASH|SIGSEGV"), "R21 after all that every block is the player's own again");
done:
    lz.stop = 1; pthread_join(th, NULL);
    system("grep -E 'CLIP|ROLL|Rickroll|MODULE clips|CDJVIEW_(SHOWN|SET|REF)' /dev/shm/extendrr/extendrr.log | tail -60 | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
