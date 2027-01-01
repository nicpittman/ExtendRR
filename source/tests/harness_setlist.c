/* harness_setlist.c -- ExtendRR bench: harness modes `setlist` and `setlist_refused` (the set list and the set clock,
 * src/mods/setlist). Included by harness.c after harness_cdjview.c, whose player, decks and mixer it uses. Which tracks
 * count is tests/host_setlist_test.c's job; here the real reader, the real file and the real library take part.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SLX_DIR "/dev/shm/extendrr/cmedia/usb1/sda/PIONEER REC"
static uint32_t slx_w[64], slx_name[2][128];      /* the WavWriter, and its file's name with 4 bytes a letter */
static void slx_file(int n)
{
    char s[128]; int l = snprintf(s, sizeof s, SLX_DIR "/REC%03d.WAV", n);
    for (int i = 0; i <= l; i++) slx_name[n & 1][i] = (uint8_t)s[i];
    slx_w[0xa4 / 4] = (uint32_t)(uintptr_t)slx_name[n & 1];
}
static void slx_done(int n) { char s[128]; snprintf(s, sizeof s, "touch '" SLX_DIR "/REC%03d.WAV'", n); system(s); }      /* the player has closed and renamed it */
static void slx_on(int on) { ((volatile uint8_t *)slx_w)[0xb4] = (uint8_t)on; }
static int setlist_mode(const char *mode)
{
    static const uint32_t C[][3] = { REC_CODE };
    int refused = !strcmp(mode, "setlist_refused");
    fails = 0;
    cv_setup(); cv_mixer(1); cv_fader(1, 0);
    system("mkdir -p '" SLX_DIR "'");
    cv_code(C, sizeof C / sizeof *C);
    if (refused) W32(0x5327c) = 0x15d300b5u;
    slx_w[0] = 0x3c2e88; cv_mo[0x6c / 4] = (uint32_t)(uintptr_t)slx_w; slx_file(1); slx_on(0);
    cv_cfg("off", "set_list = on\nset_timer = 60\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (refused) {
        CV(CV_LOG("SETLIST_REFUSED the recorder.s code at 0x53278 is not") && CV_LOG("MODULE set_list REFUSED"), "SR1 one word of the recorder is not stock: refused, and named");
        slx_on(1); cv_play(1500); slx_done(1); slx_on(0); cv_play(1500);
        CV(!CV_LOG("SETLIST recording") && system("ls '" SLX_DIR "' | grep -q txt"), "SR2 and it never looks at a recording");
        goto done;
    }
    CV(CV_LOG("MODULE set_list ON") && !CV_LOG("SETLIST"), "SB1 on, and nothing recorded: no word");
    slx_on(1); cv_play(21500);
    CV(CV_LOG("SETLIST recording " SLX_DIR "/REC001.WAV"), "SB2 the player records: its file's name is read");
    slx_done(1); slx_file(2); cv_fader(0, 0); cv_fader(1, 1); cv_play(21500); slx_done(2); slx_on(0); cv_play(1500);
    system("for f in '" SLX_DIR "'/*.txt; do echo \"-- $f\"; cat \"$f\"; done");
    CV(system("grep -q '^REC001.WAV, 0:2[0-9], 1 track$' '" SLX_DIR "/REC001.txt' && grep -q -E '^0:00 .*Alpha Night' '" SLX_DIR "/REC001.txt'") == 0, "SB3 a track mark: REC001.txt with the title from the stick's library");
    CV(system("grep -q '^REC002.WAV, 0:2[0-9], 1 track$' '" SLX_DIR "/REC002.txt' && grep -q -E '^0:00 .*[Bb]eta' '" SLX_DIR "/REC002.txt'") == 0, "SB4 stopped: REC002.txt with the deck whose fader was up, not the other one that also played");
    CV(CV_LOG("SETLIST wrote .*REC002.txt") && CV_LOG("SET_CLOCK runs$"), "SB5 the log has the lists; the set clock runs since the first track");
    CV(system("ls '" SLX_DIR "' | wc -l | grep -q -x ' *4'") == 0, "SB6 two recordings, two text files, nothing else on the stick");
    slx_w[0xa4 / 4] = 0x10; slx_on(1); cv_play(1500); cv_mo[0x6c / 4] = 0; cv_play(700); slx_on(0); cv_play(700);
    CV(CV_LOG("SETLIST recording .name not known.") && CV_LOG("MODULE rrfx ON"), "SB7 a name or a recorder that cannot be read: nothing written, nothing breaks");
done:
    system("grep -E 'SETLIST|SET_CLOCK' /dev/shm/extendrr/extendrr.log | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
