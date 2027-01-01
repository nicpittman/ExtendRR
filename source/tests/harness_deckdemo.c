/* harness_deckdemo.c -- ExtendRR bench: harness mode `deckdemo` (src/mods/deckdemo), in the real library. Included by harness.c
 * after harness_demo.c and harness_decktest.c: the player's screens, decks and fake plane are the first one's, the audio thread
 * with its four outputs is the second one's. The demo has to come up, play songs on decks 3 and 4 on the real engine, go through
 * its layouts, take the knob and BACK and nothing else, and change not one sample of anything that can be heard.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define DD_USB "/dev/shm/extendrr/cmedia/usb1/sda"
static void dd_be(FILE *f, uint32_t v, int n) { while (n--) fputc((int)(v >> 8 * n & 255), f); }
/* rekordbox's two files of a song: its path (UTF-16), its beats, its coloured waveform with a kick on every beat */
static void dd_anlz(const char *dir, const char *path, int bpm_x100, int columns)
{
    char p[300]; uint16_t u[128]; int n = 0, beats = columns * bpm_x100 / 900000;          /* 150 columns a second */
    for (const uint8_t *c = (const uint8_t *)path; ; ) { uint32_t w = *c++; if (w >= 0xe0) { w = (w & 15) << 12 | (uint32_t)(c[0] & 63) << 6 | (c[1] & 63); c += 2; } else if (w >= 0xc0) w = (w & 31) << 6 | (*c++ & 63); u[n++] = (uint16_t)w; if (!w) break; }
    snprintf(p, sizeof p, "mkdir -p '%s'", dir); system(p);
    for (int ex = 0; ex < 2; ex++) {
        uint32_t body = ex ? 24 + 3 * (uint32_t)columns : 24 + 8 * (uint32_t)beats, pp = 16 + 2 * (uint32_t)n;
        snprintf(p, sizeof p, "%s/ANLZ0000.%s", dir, ex ? "2EX" : "DAT"); FILE *f = fopen(p, "wb");
        fwrite("PMAI", 1, 4, f); dd_be(f, 28, 4); dd_be(f, 28 + pp + body, 4); for (int k = 0; k < 4; k++) dd_be(f, 0, 4);
        fwrite("PPTH", 1, 4, f); dd_be(f, 16, 4); dd_be(f, pp, 4); dd_be(f, 2 * (uint32_t)n, 4); for (int k = 0; k < n; k++) dd_be(f, u[k], 2);
        fwrite(ex ? "PWV7" : "PQTZ", 1, 4, f); dd_be(f, 24, 4); dd_be(f, body, 4);
        if (ex) { dd_be(f, 3, 4); dd_be(f, (uint32_t)columns, 4); dd_be(f, 0, 4); } else { dd_be(f, 0, 4); dd_be(f, 0x80000, 4); dd_be(f, (uint32_t)beats, 4); }
        if (ex) for (int k = 0; k < columns; k++) { int in = (int)((int64_t)k * bpm_x100 * 4 / 9000 % 400) / 4; fputc(in < 60 ? 110 - in * 3 / 2 : 12, f); fputc(20 + (k / 90 % 3) * 14 + in % 25, f); fputc(6 + in % 50 / 3, f); }
        else for (int k = 0; k < beats; k++) { dd_be(f, (uint32_t)(k % 4 + 1), 2); dd_be(f, (uint32_t)bpm_x100, 2); dd_be(f, (uint32_t)(100 + (int64_t)k * 6000000 / bpm_x100), 4); }
        fclose(f);
    }
}
static int dd_gone(void)                         /* the hook is out, no thread of the engine or of the demo is left */
{
    for (int i = 0; i < 80 && (dt_ours() || W32(0x3c0600) != 0x55050); i++) usleep(50000);
    if (W32(0x3c0600) != 0x55050 || dt_ours()) printf("    slot %x, threads %d\n", W32(0x3c0600), dt_ours());
    return W32(0x3c0600) == 0x55050 && !dt_ours();
}
static int cv_log(const char *pat) { char c[300]; snprintf(c, sizeof c, "grep -q -E -- '%s' /dev/shm/extendrr/extendrr.log", pat); return system(c) == 0; }
static int dd_wait(const char *pat, int ms) { for (int t = 0; t < ms; t += 200) { if (cv_log(pat)) return 1; cv_play(200); } return cv_log(pat); }
static void dd_shot(const char *name)            /* what is on the screen, for a look */
{
    static uint16_t p[CV_N]; char f[96]; snprintf(f, sizeof f, "/dev/shm/extendrr/deckdemo-%s.raw", name);
    cv_snap(p); FILE *o = fopen(f, "wb"); if (o) { fwrite(p, 2, CV_N, o); fclose(o); }
}
static unsigned dd_qbpm(void *pe, int ch, int tempo) { (void)pe; (void)tempo; return ch == 0 || ch == 1 ? 12500u : 0xffffffffu; }
static int deckdemo_mode(void)
{
    static uint16_t a[CV_N], b[CV_N]; pthread_t th; int n;
    fails = 0;
    cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    dt_code();
    /* decks 1 and 2 have a reader with 18 s decoded: then the stick is free for decks 3 and 4 */
    static uint32_t rd[2][256];
    for (int d = 0; d < 2; d++) { memcpy(rd[d], jf_pl[d], sizeof rd[d]); rd[d][0] = 0x3a7cc0; rd[d][0x80 / 4] = 800000; jf_pl[d][0xc8 / 4] = (uint32_t)(uintptr_t)rd[d]; }
    /* both decks at 125 BPM, their beats too: a tempo that the two songs below can be brought to */
    for (int i = 0; i < 400; i++) { jf_beats[i][0] = 12500u << 16 | (i % 4 + 1); jf_beats[i][1] = (uint32_t)(i * 480 + 37); }
    stub(0x5b51c, (void *)dd_qbpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
    {   /* the headphones' code, which the look at the decks asks for as well */
        static const uint32_t PC[][2] = { PHONES_CODE };
        dt_page(PC[0][0]);
        for (unsigned i = 0; i < sizeof PC / sizeof *PC; i++) W32(PC[i][0]) = PC[i][1];
    }
    {   /* two songs of the library that are on no deck: a FLAC and an MP3 by name, WAV inside. Tones of our own, with rekordbox's files beside them */
        static const char *const P[2] = { "/Contents/\xc3\x89t\xc3\xa9 \xe6\x9d\xb1\xe4\xba\xac.flac", "/Contents/Deep/Cuts/strasse.mp3" }; char f[200];
        system("mkdir -p " DD_USB "/Contents/Deep/Cuts");
        for (int i = 0; i < 2; i++) {
            snprintf(f, sizeof f, DD_USB "%s", P[i]); dt_wav(f, 60);
            snprintf(f, sizeof f, DD_USB "/PIONEER/USBANLZ/P009/00000%d", i ? 404 : 202); dd_anlz(f, P[i], i ? 12800 : 12345, 9000);
        }
        pdb_anlz[2] = "/PIONEER/USBANLZ/P009/00000202/ANLZ0000.DAT"; pdb_anlz[3] = "/PIONEER/USBANLZ/P009/00000404/ANLZ0000.DAT";
        make_pdb(DD_USB "/PIONEER/rekordbox/export.pdb");
    }
    cv_cfg("off", "deckdemo = off\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    dt.on = 1; pthread_create(&th, NULL, dt_audio, NULL);
    cv_play(5500);
    CV(cv_boot() && CV_LOG("MODULE deckdemo ") && !CV_LOG("DECKDEMO starts") && W32(0x3c0600) == 0x55050 && !dt_ours(), "DD1 off: it is there and does nothing, no hook, no thread");
    CV(ar_kept(0, 0x4206) == 0 && ar_kept(0, 0x4207) == 0, "DD2 off: the knob and BACK are the player's");
    cv_cfg("off", "deckdemo = start\n"); cv_play(1500);
    CV(cv_up() && CV_LOG("DECKDEMO starts: STACKED, 4 DECKS. Decks 3 and 4 are not heard"), "DD3 START: it is on the screen");
    CV(dd_wait("DECKDEMO deck 3 plays", 15000) && dd_wait("DECKDEMO deck 4 plays", 15000) && CV_LOG("DECKDEMO deck [34]: song 202 of USB1") && CV_LOG("DECKDEMO deck [34]: song 404 of USB1") && CV_LOG("DECKDEMO deck 3: 1[0-9]+ beats, 9000 waveform columns"), "DD4 songs of the stick are on decks 3 and 4, with their beats and waveforms, and play");
    CV(CV_LOG("DECKDEMO deck 3 plays, on the bar, tempo [+-][1-9]") && CV_LOG("DECKDEMO deck 4 plays, on the bar, tempo [+-][1-9]"), "DD4b on the bar of the deck that plays, with a tempo of their own");
    CV(!CV_LOG("song (101|303) of USB1 comes"), "DD4c never a song that is on deck 1 or 2");
    cv_play(1500); dd_shot("rows4"); cv_snap(a); cv_play(600); cv_snap(b);
    CV(cv_differ(a, b, 52, 0, 748, 456, 1) > 2000, "DD5 the waveforms move");
    n = g_onkey_calls; dm_turn(1); cv_play(900); dd_shot("rows3"); int three = CV_LOG("DECKDEMO STACKED, 3 DECKS"); dm_turn(1); cv_play(900); dd_shot("up4"); dm_turn(1); cv_play(900); dd_shot("up3");
    CV(cv_up() && three && CV_LOG("DECKDEMO VERTICAL, 4 DECKS") && CV_LOG("DECKDEMO VERTICAL, 3 DECKS") && g_onkey_calls == n, "DD6 the knob goes through the layouts, and the player gets none of it");
    for (int i = 0; i < 9; i++) dm_turn(i % 3 ? 1 : -1);
    CV(ar_kept(0, 0x4206) == 2 && cv_up(), "DD7 PUSH: nearer or farther, kept from the player");
    n = g_onkey_calls; mk_key(0x6016, 0, 5, 300); mk_key(0x4101, 1, 0, 0); mk_key(0x4101, 1, 2, 0); mk_key(0x501d, 1, 5, 500); cv_play(300);
    CV(cv_up() && g_onkey_calls == n + 4, "DD8 crossfader, PLAY and a fader are the player's, and it goes on");
    cv_screen(1, 0); cv_play(700); CV(!cv_up(), "DD9 the player's list is up: the list is seen"); cv_screen(0, 0); cv_play(900); CV(cv_up(), "DD10 the list is gone: the demo is back");
    W32(CV_MSG_STATUS) = 201; cv_play(700); CV(!cv_up(), "DD11 a USB error: the player's own screen"); W32(CV_MSG_STATUS) = 0; cv_play(900); CV(cv_up(), "DD11b gone: the demo is back");
    CV(ar_kept(0, 0x4207) == 2, "DD12 BACK is the demo's"); cv_play(1500);
    CV(cv_boot() && CV_LOG("DECKDEMO ends: BACK") && cv_says("deckdemo", "off") && dd_gone(), "DD13 ... and ends it: the row is OFF, the hook is out, no thread is left");
    CV(ar_kept(0, 0x4207) == 0 && ar_kept(0, 0x4206) == 0, "DD14 both keys are the player's again");
    CV(!CV_LOG("SETTING (view|cdjview_layout|vj_picture|decktest) = "), "DD15 no other setting was touched");
    cv_cfg("off", "decktest = quick\n"); cv_play(900); cv_cfg("off", "decktest = quick\ndeckdemo = start\n"); cv_play(1500);
    CV(CV_LOG("TEST_END 3 and 4 deck demo: ended: BACK"), "DD13b one line says why it ended");
    CV(CV_LOG("DECKDEMO does not start: the deck test is on") && !cv_up(), "DD16 not while the deck test is on"); cv_cfg("off", ""); cv_play(1500); dd_gone();
    cv_cfg("off", "deckdemo = start\n"); cv_play(2500); n = cv_up(); cv_cfg("off", "deckdemo = start\nmods = off\n"); cv_play(1500);
    CV(n && !cv_up() && CV_LOG("DECKDEMO ends: All mods are off") && dd_gone(), "DD17 All mods off: over, and all given back");
    cv_cfg("off", ""); cv_play(900); cv_cfg("off", "deckdemo = start\n"); cv_play(300); cv_cfg("off", ""); cv_play(1500);
    CV(!cv_up() && dd_gone(), "DD18 START and OFF again at once: nothing is left behind");
    for (int i = 0, right = 0; i < 2; i++) {
        cv_cfg("off", i ? "cdjview_layout = stacked\ndeckdemo = start\n" : "cdjview_layout = vertical\ndeckdemo = start\n"); cv_play(2500);
        right += cv_up() && !system(i ? "grep 'DECKDEMO starts' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'STACKED, 4 DECKS'" : "grep 'DECKDEMO starts' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q 'VERTICAL, 4 DECKS'");
        cv_cfg("off", ""); cv_play(1500); dd_gone();
        if (i) CV(right == 2, "DD18b it starts in the way CDJ View stands: VERTICAL side by side, STACKED in rows");
    }
    CV(dt.wrong == 0 && dt.calls > 5000 && dt.made > 500, "DD19 nothing was heard: the engine worked, and in every block master, booth, headphones and recording stayed as they were");
    printf("    %u blocks, %u wrong; %u blocks made for decks 3 and 4\n", dt.calls, dt.wrong, dt.made);
    CV(!CV_LOG("EXCEPTION|DECKDEMO_REFUSED|xd_ways|DECKC"), "DD20 no surprise in the log");
    system("grep -E 'DECKDEMO|CDJVIEW' /dev/shm/extendrr/extendrr.log | tail -50 | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
