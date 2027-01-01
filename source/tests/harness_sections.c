/* harness_sections.c -- ExtendRR bench: the key sections in the running player (included by harness.c after
 * harness_telemetry.c; the rule's own test is host_keysec_test.c, the pictures are cdjview_test.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <malloc.h>
#define SX_ALPHA "/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000101"
#define SX_BETA  "/dev/shm/extendrr/cmedia/usb1/sda/PIONEER/USBANLZ/P009/00000303"
/* The waveform of a song at 120 BPM as rekordbox writes it: 75 entries a beat, a kick (peak, then 0.92 an entry), and a bass
 * line between the kicks. parts: "k8 f32 b8": what plays and for how many bars: k kick only, f both, b pads only, u pads that grow */
static void sx_song(const char *ex, const char *parts, int entries)
{
    FILE *f = fopen(ex, "r+b"); char w = 'b'; int from = 0, to = 0; if (!f) return;
    fseek(f, 52, SEEK_SET);
    for (int i = 0; i < entries; i++) {
        int bar = i / 300, in = i % 75, len = 0, used = 0;
        while (bar >= to && sscanf(parts, " %c%d%n", &w, &len, &used) == 2) { parts += used; from = to; to += len; }
        double kick = 105 * pow(.92, in), bass = in > 20 && in < 70 ? 62 : 62 * pow(.92, in > 20 ? in - 69 : in + 6), low = 0, mid = 30, high = in > 36 && in < 42 ? 40 : 6;
        if (w == 'k' || w == 'f') low = kick;
        if (w == 'f') { low = low > bass ? low : bass; mid = 50; }
        if (w == 'b') { mid = 44; high = 9; }
        if (w == 'u') { double way = (i - from * 300) / 2400.; mid = 44 + 40 * way; high = 9 + 60 * way; }
        fputc((int)low, f); fputc((int)mid, f); fputc((int)high, f);
    }
    fclose(f);
}
static int sx_count(const char *pat) { char c[300]; snprintf(c, sizeof c, "exit $(grep -c '%s' /dev/shm/extendrr/extendrr.log)", pat); return system(c) >> 8 & 255; }
static int sx_threads(void) { return tx_num("ls /proc/self/task | wc -l"); }
static int sections_mode(const char *mode)
{
    static uint16_t key[CV_N], rek[CV_N], off[CV_N], again[CV_N];
    static const uint16_t AT[] = { 1, 33, 65, 97, 161, 197, 225, 289, 353 }; static const uint8_t KIND[] = { 1, 2, 5, 5, 3, 2, 5, 5, 6 };        /* one a bar late, as rekordbox does: 197 is bar 50 */
    (void)mode; fails = 0;
    cv_setup();
    phr_files(SX_ALPHA, "/Contents/Alpha Night.mp3", 400, AT, KIND, 9); sx_song(SX_ALPHA "/ANLZ0000.2EX", "k8 f32 b8 u8 f32 k99", 30000);
    phr_files(SX_BETA, "/Contents/beta.wav", 400, AT, KIND, 9); sx_song(SX_BETA "/ANLZ0000.2EX", "b999", 30000);
    cv_cfg("single", "cdjview_phrase = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    for (int i = 0; i < 100 && !(CV_LOG("SECTIONS deck=1") && CV_LOG("SECTIONS deck=2")); i++) cv_play(100);
    jf_play = jf_play2 = 0;                                    /* the songs stand where they are: what changes is the names */
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); for (int i = 0; i < 60 && !cv_up(); i++) cv_play(100);
    CV(cv_up(), "SX0 CDJ View is on the screen");
    int still = 0; cv_snap(key);                               /* the songs come in, then nothing moves any more: only such a picture can be compared */
    for (int i = 0; i < 16 && still < 2; i++) { cv_play(500); cv_snap(again); still = cv_differ(key, again, 0, 72, 800, 408, 1) ? 0 : still + 1; memcpy(key, again, sizeof key); }
    for (int i = 0; i < 40 && !CV_LOG("SECTIONS deck=2"); i++) cv_play(250);      /* a busy machine works out the second song a little later */
    CV(still == 2, "SX0b the picture stands still, so it can be compared");
    system("grep -E 'PHRASES|SECTIONS' /dev/shm/extendrr/extendrr.log | sed 's/^/     | /'");
    CV(CV_LOG("SECTIONS deck=1 6 from 9 edges, bars: INTRO 8 FULL 32 BREAK 8 BUILD 8 FULL 32 OUTRO 12 . "), "SX1 a song with a known shape: each part has its name and its length (one edge came a bar late in the file)");
    CV(CV_LOG("SECTIONS deck=1 .*120.0 BPM, [0-9]* us") && !CV_LOG("SECTIONS.*Alpha") && !CV_LOG("SECTIONS.*beta"), "SX2 the line has its tempo and the time it took, and no name of a song");
    CV(CV_LOG("SECTIONS deck=2 9 from 9 edges, bars: - .*no b"), "SX3 a song without bass and beat gets no names, and keeps rekordbox's edges");
    int loads = sx_count("3-band loaded"), threads = sx_threads();
    cv_cfg("single", "cdjview_phrase = on\nsections = rekordbox\n"); cv_play(1500); cv_snap(rek);
    CV(cv_differ(key, rek, 4, 272, 792, 28, 1) > 500, "SX4 sections = rekordbox, live: its own names");
    cv_cfg("single", "cdjview_phrase = on\nsections = off\n"); cv_play(1500); cv_snap(off);
    CV(cv_differ(rek, off, 4, 272, 792, 28, 1) > 500 && cv_differ(key, off, 4, 272, 792, 28, 1) > 500, "SX5 sections = off, live: neither");
    cv_cfg("single", "cdjview_phrase = on\nsections = key\n"); cv_play(1500); cv_snap(again);
    CV(cv_differ(key, again, 0, 72, 800, 408, 1) == 0, "SX6 and back: the same picture as before");
    CV(sx_count("3-band loaded") == loads && sx_threads() == threads, "SX7 none of that read a file again or made a thread");
    /* songs come and go: nothing stays behind */
    struct mallinfo m0, m1; static char a1[256], b1[256]; snprintf(a1, sizeof a1, "%s", cv_impl[0]); snprintf(b1, sizeof b1, "%s", cv_impl[1]);
    for (int r = 0; r < 24; r++) {
        if (r == 8) { cv_play(2500); m0 = mallinfo(); }
        jf_pl[0][1] = (uint32_t)(uintptr_t)(r & 1 ? a1 : b1); cv_play(700);
    }
    jf_pl[0][1] = (uint32_t)(uintptr_t)cv_impl[0]; cv_play(3000); m1 = mallinfo();
    printf("     SECTIONS lines %d, memory in use %d KB after 8 songs, %d KB after 24\n", sx_count("SECTIONS deck=1"), m0.uordblks / 1024, m1.uordblks / 1024);
    CV(sx_count("SECTIONS deck=1") >= 12 && m1.uordblks < m0.uordblks + 40 * 1024, "SX8 two dozen songs: no memory is left behind");
    /* the grid check (phrases/gridcheck.c) with the same song: its kicks stand on the lines, then the player's grid is moved */
    { int none = sx_count("GRIDCHECK"); jf_bp[1] = 0; for (int i = 0; i < 400; i++) jf_beats[i][1] = (uint32_t)i * 500;      /* 120 BPM, as the song */
      cv_cfg("single", "cdjview_phrase = on\nwarnings = on\nwarn_grid = on\n"); for (int i = 0; i < 60 && !CV_LOG("GRIDCHECK deck=1"); i++) cv_play(100); cv_snap(key);
      CV(!none && CV_LOG("GRIDCHECK deck=1 fits") && !CV_LOG("GRIDCHECK deck=2 [^cn]"), "SX9 grid check, switched on: the lines are on the kicks, nothing is said; the song without a kick: it cannot tell");
      jf_bp[1] = 60; for (int i = 0; i < 60 && !CV_LOG("GRIDCHECK deck=1 is shifted"); i++) cv_play(100); cv_play(500); cv_snap(again);
      CV(CV_LOG("GRIDCHECK deck=1 is shifted: [56][0-9] ms") && cv_differ(key, again, 0, 457, 800, 20, 1) > 8000, "SX10 the grid is moved by 60 ms: it says by how much, in the strip");
      jf_bp[1] = 0; int n = sx_count("GRIDCHECK deck=1 fits"); for (int i = 0; i < 60 && sx_count("GRIDCHECK deck=1 fits") == n; i++) cv_play(100); cv_play(500); cv_snap(off); printf("INFO fits %d after %d, strip %d %d %d\n", sx_count("GRIDCHECK deck=1 fits"), n, cv_differ(key, again, 0, 457, 800, 20, 1), cv_differ(again, off, 0, 457, 800, 20, 1), cv_differ(key, off, 0, 457, 800, 20, 1)); CV(sx_count("GRIDCHECK deck=1 fits") == n + 1 && cv_differ(again, off, 0, 457, 800, 20, 1) > 2000, "SX11 moved back: it says that it fits now");
      system("grep -E 'GRIDCHECK|WARN ' /dev/shm/extendrr/extendrr.log | sed 's/^/     | /'"); }
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
