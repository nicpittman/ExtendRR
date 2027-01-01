/* harness_wave.c -- ExtendRR bench: the body of the modes `wave*`, included by main() in harness.c (GPL-3.0-or-later). */
            /* the stock prologue (push / vpush d8) followed by a call to s_wave */
            static const uint32_t code[9] = { 0xe92d4ff0, 0xed2d8b02, 0xe24dd004, 0xe59fc00c, 0xe12fff3c,
                                              0xe28dd004, 0xecbd8b02, 0xe8bd8ff0, 0 };
            uint32_t *w = (uint32_t *)0x1f4dfc;
            memcpy(w, code, sizeof code); w[8] = (uint32_t)(uintptr_t)s_wave;
            __builtin___clear_cache((char *)w, (char *)(w + 9));
            typedef __attribute__((pcs("aapcs-vfp"))) void (*wf)(int, int, int, int, float);
            ((wf)(uintptr_t)0x1f4dfc)(0, 1, 2, 3, 0.5f);
            MCHECK(w_calls == 1 && w_a[3] == 3 && w_zoom == 0.5f, "W0 bench: fake column drawer gets its arguments (before loading)");
            if (!strcmp(mode, "wave_refused")) w[1] = 0xed2d8b04;          /* different prologue (never called) */
            if (!strcmp(mode, "wave3") || !strcmp(mode, "wave3x") || !strcmp(mode, "wave3i")) {
                int x3 = mode[5] == 'x' || mode[5] == 'i';   /* d34: with the library (browse on): analysis paths from export.pdb */
                int i3 = mode[5] == 'i';            /* d39: deck 1 already loaded from that stick when the mods start */
                /* ---- 3-band: fake player chain, wave window globals, a rekordbox USB ---- */
                static uint32_t pe[8], vec[2], player[2][64], ro[2][4], own[2], base[2][0x2ee20 / 4], recs[2][4000 * 4];
                static char impl[2][256];
                static uint16_t px[536 * 268];
                W32(0x10d68b0) = (uint32_t)(uintptr_t)pe; pe[3] = (uint32_t)(uintptr_t)&vec[0]; pe[4] = (uint32_t)(uintptr_t)&vec[2];
                for (int d = 0; d < 2; d++) {
                    vec[d] = (uint32_t)(uintptr_t)player[d]; player[d][0xc8 / 4] = (uint32_t)(uintptr_t)ro[d];
                    ro[d][1] = (uint32_t)(uintptr_t)impl[d];
                    W32(0x171ae70 + d * 32 + 4) = (uint32_t)(uintptr_t)&own[d]; own[d] = (uint32_t)(uintptr_t)base[d];
                    base[d][0x2ee10 / 4] = (uint32_t)(uintptr_t)recs[d];
                    W32(0x1e32cf8 + d * 0x1e898 + 12) = 0;
                }
                W32(0x171ae70 + 0x44) = (uint32_t)(uintptr_t)px;
                strcpy(impl[0], "/dev/shm/extendrr/usb/Contents/Artist/track1.mp3");
                strcpy(impl[1], "/dev/shm/extendrr/usb/Contents/Artist/track2.mp3");      /* no analysis */
                system("rm -rf /dev/shm/extendrr/usb; mkdir -p /dev/shm/extendrr/usb/PIONEER/USBANLZ/P000/00000001 /dev/shm/extendrr/usb/Contents/Artist");
                { /* ANLZ0000.DAT: PMAI + PPTH (UTF-16BE "/Contents/Artist/track1.mp3"); .2EX: PMAI + PWV7 */
                  const char *tp = "/Contents/Artist/track1.mp3"; int L = (int)strlen(tp) + 1;
                  uint8_t f[512] = {0}; int n = 28 + 16 + 2 * L;
                  #define BE(p, v) do { (p)[0] = (uint8_t)((v) >> 24); (p)[1] = (uint8_t)((v) >> 16); (p)[2] = (uint8_t)((v) >> 8); (p)[3] = (uint8_t)(v); } while (0)
                  memcpy(f, "PMAI", 4); BE(f + 4, 28); BE(f + 8, n);
                  memcpy(f + 28, "PPTH", 4); BE(f + 32, 16); BE(f + 36, 16 + 2 * L); BE(f + 40, 2 * L);
                  for (int i = 0; i < L; i++) { f[44 + 2 * i] = 0; f[45 + 2 * i] = (uint8_t)tp[i]; }
                  FILE *o = fopen("/dev/shm/extendrr/usb/PIONEER/USBANLZ/P000/00000001/ANLZ0000.DAT", "wb"); fwrite(f, 1, n, o); fclose(o);
                  enum { C = 3000 }; static uint8_t g[28 + 24 + 3 * C];
                  memcpy(g, "PMAI", 4); BE(g + 4, 28); BE(g + 8, sizeof g);
                  memcpy(g + 28, "PWV7", 4); BE(g + 32, 24); BE(g + 36, 24 + 3 * C); BE(g + 40, 3); BE(g + 44, C);
                  for (int i = 0; i < C; i++) { g[52 + 3 * i] = 60; g[53 + 3 * i] = 40; g[54 + 3 * i] = 20; }   /* low mid high */
                  o = fopen("/dev/shm/extendrr/usb/PIONEER/USBANLZ/P000/00000001/ANLZ0000.2EX", "wb"); fwrite(g, 1, sizeof g, o); fclose(o); }
                /* d22: two sticks under a media root, indexed ahead */
                system("rm -rf /dev/shm/extendrr/wmedia");
                write_anlz("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/USBANLZ/P001/00000011", "/Contents/A/one.mp3", 1500);
                write_anlz("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/USBANLZ/P002/00000012", "/Contents/A/two.mp3", 1600);
                write_anlz("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/USBANLZ/P004/00000014", "/sources-another-life/four.wav", 1800);   /* d30 run 2: outside Contents/ */
                write_anlz("/dev/shm/extendrr/wmedia/usb2/sdb1/PIONEER/USBANLZ/P003/00000013", "/Contents/B/three.mp3", 1700);
                system("mkdir -p /dev/shm/extendrr/wmedia/usb3/sdc1/Contents");                 /* a stick without analysis */
                /* d27: a stand-in for ui_Counter_FillWaveBuff_New's end: frame, pixels at sp+24, pitch at sp+32,
                 * window in r0, then the stock BL to DS_GR_UnlockWindow at 0x22516c */
                static uint16_t ov[34 * 320]; static uint32_t win[2][16];
                map_page(0x224000); map_page(0x225000); map_page(0x156000); map_page(0x1871000);
                static volatile uint32_t ovwin;          /* the hook makes the code page read-only: the window comes from here */
                { static const uint32_t fc[11] = { 0xe92d4ff0, 0xe24dd02c, 0xe59f3024, 0xe58d3018, 0xe59f3020, 0xe58d3020, 0xe59f001c,
                                                   0xe5900000, 0xebfcc51d, 0xe28dd02c, 0xe8bd8ff0 };
                  memcpy((void *)0x22514c, fc, sizeof fc);
                  W32(0x224f30) = 0xe92d4ff0u; W32(0x224f34) = 0xe30112f8u;
                  W32(0x225180) = (uint32_t)(uintptr_t)ov; W32(0x225184) = 320; W32(0x225188) = (uint32_t)(uintptr_t)&ovwin;
                  __builtin___clear_cache((char *)0x224f30, (char *)0x225190);
                  stub(0x1565e8, s_unlock);
                  for (int d = 0; d < 2; d++) { win[d][0] = 300u | 34u << 16; W32(0x1871310 + d * 4) = (uint32_t)(uintptr_t)win[d]; } }
                fx_wave_files();
                if (x3) {                           /* the export's analysis path for Alpha Night; beta's names another track */
                    write_anlz("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/USBANLZ/P009/00000101", "/Contents/Alpha Night.mp3", 1900);
                    phr_wave3("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/USBANLZ/P009/00000101", "/Contents/Alpha Night.mp3");
                    pdb_anlz[0] = "/PIONEER/USBANLZ/P009/00000101/ANLZ0000.DAT"; pdb_anlz[1] = "/PIONEER/USBANLZ/P002/00000012/ANLZ0000.DAT";
                    system("mkdir -p /dev/shm/extendrr/wmedia/usb1/sda/PIONEER/rekordbox");
                    make_pdb("/dev/shm/extendrr/wmedia/usb1/sda/PIONEER/rekordbox/export.pdb");
                    SETCFG("rrfx = on\nwave = on\nwave_media = /dev/shm/extendrr/wmedia\nbrowse = on\nbrowse_media = /dev/shm/extendrr/wmedia\nbrowse_settle_ms = 3000\n");
                    if (i3) strcpy(impl[0], "/dev/shm/extendrr/wmedia/usb1/sda/Contents/Alpha Night.mp3");
                } else
                SETCFG("rrfx = on\nwave = on\nwave_media = /dev/shm/extendrr/wmedia\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                if (i3) {                           /* d39: a track loaded before the mods start (d38c run 1: 9.0 s index walk) */
                    for (int i = 0; i < 100 && system("grep -q 'WAVE deck=1 3-band loaded' /dev/shm/extendrr/extendrr.log"); i++) usleep(100000);
                    MCHECK(system("grep -q 'WAVE deck=1 waiting for the library of that stick' /dev/shm/extendrr/extendrr.log") == 0 &&
                           system("grep -q \"WAVE deck=1 3-band loaded: 1900 entries, .* from the export's analysis path (.*usb1/sda/Contents/Alpha Night.mp3)\" /dev/shm/extendrr/extendrr.log") == 0 &&
                           system("grep -q 'WAVE deck=1 3-band loaded: .*index search' /dev/shm/extendrr/extendrr.log") != 0,
                           "W1 d39: a deck loaded before the first stick scan waits for the library, then loads from the export (no index walk)");
                    MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "W2 core ready");
                    system("grep -E 'WAVE|BROWSE_DB /' /dev/shm/extendrr/extendrr.log | cut -c1-200");
                    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                    return fails ? 1 : 0;
                }
                usleep(900000);
                MCHECK(system("grep -q 'WAVE deck=1 3-band loaded: 3000 entries, norm 120' /dev/shm/extendrr/extendrr.log") == 0 &&
                       system("grep -q 'WAVE deck=2 no 3-band analysis for ' /dev/shm/extendrr/extendrr.log") == 0,
                       "T1 deck 1: PPTH matched, PWV7 loaded (3000 entries, norm 120); deck 2 without analysis reported");
                MCHECK(system("grep -q -E 'WAVE_CPU worker: (SCHED_IDLE, (on cpu1|core move refused)|SCHED_IDLE refused)' /dev/shm/extendrr/extendrr.log") == 0,
                       "T1b d33: the 3-band worker asks for cpu1 idle time (logged, or why not)");
                #define RGB(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
                #define PX(d, row, x) px[(65 + (d) * 136 - (row)) * 536 + (x)]
                for (int i = 0; i < 536 * 268; i++) px[i] = 0x1234;
                ((wf)(uintptr_t)0x1f4dfc)(0, 10, 5, 6, 1.0f);
                ((wf)(uintptr_t)0x1f4dfc)(1, 10, 5, 6, 1.0f);
                MCHECK(w_a[0] == 1 && w_a[1] == 10 && w_zoom == 1.0f, "T2 stock column drawer still called first with its arguments");
                MCHECK(PX(0, 0, 10) == 0xffff && PX(0, 7, 10) == 0xffff && PX(0, 8, 10) == RGB(242, 170, 60) && PX(0, 25, 10) == RGB(242, 170, 60) &&
                       PX(0, 26, 10) == RGB(32, 83, 217) && PX(0, 51, 10) == RGB(32, 83, 217) && PX(0, 52, 10) == 0x1234 && PX(0, 0, 11) == 0x1234,
                       "T3 deck 1 column 10: white highs rows 0-7, amber mids 8-25, blue lows 26-51 (20/40/60 of norm 120 over 52 rows); nothing else touched");
                MCHECK(PX(1, 0, 10) == 0x1234 && PX(1, 30, 10) == 0x1234, "T4 deck 2 (no analysis): stock column untouched");
                ((wf)(uintptr_t)0x1f4dfc)(0, 12, 5000, 5001, 1.0f);
                MCHECK(PX(0, 0, 12) == 0x1234, "T5 entry beyond the track's analysis: stock column");
                uint32_t impl_saved = ro[0][1]; static char other[256] = "/dev/shm/extendrr/usb/Contents/other.mp3";
                ro[0][1] = (uint32_t)(uintptr_t)other;              /* track change: new ReaderImpl */
                ((wf)(uintptr_t)0x1f4dfc)(0, 14, 5, 6, 1.0f);
                MCHECK(PX(0, 0, 14) == 0x1234, "T6 deck 1 track changed (new reader): stock at once, before the worker notices");
                ro[0][1] = impl_saved;
                /* d27: bottom overview */
                #define VLOG(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
                #define OVFILL(d) do { W32(0x18712f8) = (d); ovwin = (uint32_t)(uintptr_t)win[d]; \
                    for (int i = 0; i < 34 * 320; i++) ov[i] = 0x1234; \
                    for (int y = 0; y < 34; y++) { ov[y * 320 + 99] = 0; ov[y * 320 + 100] = 0xf800; ov[y * 320 + 101] = 0; } \
                    ((void (*)(void))(uintptr_t)0x22514c)(); } while (0)
                MCHECK(W32(0x22516c) != 0xebfcc51du && VLOG("WAVE_OVERVIEW 3-band: ui_Counter_FillWaveBuff_New unlock call hooked") &&
                       VLOG("HOOKED call site 0x22516c: ebfcc51d"), "V1 d27 overview: the unlock call in the fill now goes to our stub; logged");
                int u0 = g_unlocks;
                OVFILL(0);
                MCHECK(g_unlocks == u0 + 1 && g_unlock_win == win[0], "V2 the stock unlock still runs once, with the deck's window");
                MCHECK(ov[0 * 320 + 10] != 0x1234 && ov[0 * 320 + 10] != ov[33 * 320 + 10] && ov[33 * 320 + 10] != 0x1234 && ov[33 * 320 + 10] != 0 && ov[33 * 320 + 98] == ov[33 * 320 + 10] &&
                       ov[33 * 320 + 299] == ov[33 * 320 + 10] && ov[33 * 320 + 300] == 0x1234,
                       "V3 deck 1: columns redrawn bottom-up in 3-band (full height for 60+40+20 of norm 120: core at the bottom, lows on top), only the 300 columns, pitch 320 kept");
                MCHECK(ov[5 * 320 + 100] == 0xf800 && ov[5 * 320 + 99] == 0 && ov[5 * 320 + 101] == 0 && ov[33 * 320 + 99] == 0,
                       "V4 the cue line and its black borders stay as stock drew them");
                OVFILL(1);
                MCHECK(ov[33 * 320 + 10] == 0x1234 && g_unlocks == u0 + 2, "V5 deck 2 (no analysis): stock overview, unlock runs");
                win[0][0] = 200u | 34u << 16; OVFILL(0); win[0][0] = 300u | 34u << 16;
                MCHECK(ov[33 * 320 + 10] == 0x1234 && g_unlocks == u0 + 3, "V6 window not 300 x 34: untouched");
                ro[0][1] = (uint32_t)(uintptr_t)other; OVFILL(0);
                MCHECK(ov[33 * 320 + 10] == 0 && ov[33 * 320 + 299] == 0 && ov[5 * 320 + 100] == 0xf800 && ov[33 * 320 + 300] == 0x1234,
                       "V7 d28: another track on deck 1 (load pending, our data not in): empty overview, cue line kept, no stock flash");
                usleep(2600000); OVFILL(0);
                MCHECK(ov[33 * 320 + 10] == 0x1234, "V7 d28: still no data 2.5 s after the change: stock overview again");
                ro[0][1] = impl_saved; OVFILL(0);
                MCHECK(ov[33 * 320 + 10] == 0, "V7 back to the analysed track: empty while the worker reloads it");
                usleep(800000); OVFILL(0);
                MCHECK(ov[33 * 320 + 10] != 0x1234 && ov[33 * 320 + 10] != 0, "V7 ... then 3-band (no stock in between)");
                ro[1][1] = (uint32_t)(uintptr_t)other; OVFILL(1); ro[1][1] = (uint32_t)(uintptr_t)impl[1]; OVFILL(1);
                MCHECK(ov[33 * 320 + 10] == 0x1234, "V8 d28: deck 2 back to its track without analysis: stock at once (the worker found none)");
                if (!x3) fx_wave(&ro[0][1], ov, &ovwin, win[0]);                  /* (harness_fixes.c) */
                #define WLOG(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
                #define WCOUNT(pat) ((int)(system("exit $(grep -c '" pat "' /dev/shm/extendrr/extendrr.log)") >> 8))
                if (x3) {
                    for (int i = 0; i < 200 && !WLOG("BROWSE_DB .*wmedia/usb1/sda/PIONEER/rekordbox/export.pdb: .*tracks 4"); i++) usleep(100000);
                    static char a1[256] = "/dev/shm/extendrr/wmedia/usb1/sda/Contents/Alpha Night.mp3", a2[256] = "/dev/shm/extendrr/wmedia/usb1/sda/Contents/beta.wav";
                    ro[0][1] = (uint32_t)(uintptr_t)a1; usleep(1200000);
                    MCHECK(WLOG("WAVE deck=1 3-band loaded: 1900 entries, .* from the export.s analysis path (.*usb1/sda/Contents/Alpha Night.mp3)"),
                           "X1 d34: deck 1's analysis file straight from export.pdb (string 14), PPTH checked: 3-band");
                    MCHECK(WLOG("PHRASES deck=1 5 from rekordbox: intro 1, up 1, down 1, .*chorus 1, outro 1;"), "X1b its phrases from the .EXT");
                    MCHECK(WLOG("SECTIONS deck=1 none: too short"), "X1c six bars of waveform say nothing about a song: no key sections");
                    usleep(2600000);
                    MCHECK(!WLOG("WAVE_INDEX .*built ahead"), "X2 with the library on, no stick is walked ahead (no WAVE_INDEX build)");
                    ro[1][1] = (uint32_t)(uintptr_t)a2; usleep(1500000);
                    MCHECK(WLOG("WAVE_DIRECT .*P002/00000012/ANLZ0000.DAT: the export.s analysis file names another track -- index search") &&
                           WLOG("WAVE deck=2 no 3-band analysis for .*usb1/sda/Contents/beta.wav"),
                           "X3 an export path whose PPTH names another track is refused (identity check); the index search finds none: stock");
                    static char a3[256] = "/dev/shm/extendrr/wmedia/usb2/sdb1/Contents/B/three.mp3";
                    ro[1][1] = (uint32_t)(uintptr_t)a3; usleep(1500000);
                    MCHECK(WLOG("WAVE deck=2 3-band loaded: 1700 entries, .* index search (.*usb2/sdb1/Contents/B/three.mp3)"),
                           "X4 a stick without export.pdb: the old index search still finds its analysis (fallback)");
                    /* d35: an export appears on usb2 (settle 3 s); deck 1 loads from it at once: the 3-band waits */
                    write_anlz("/dev/shm/extendrr/wmedia/usb2/sdb1/PIONEER/USBANLZ/P009/00000101", "/Contents/Alpha Night.mp3", 1950);
                    system("mkdir -p /dev/shm/extendrr/wmedia/usb2/sdb1/PIONEER/rekordbox");
                    make_pdb("/dev/shm/extendrr/wmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb");
                    usleep(1200000);                    /* the scan sees the export (every 1 s), not read yet (3 s settle) */
                    static char a5[256] = "/dev/shm/extendrr/wmedia/usb2/sdb1/Contents/Alpha Night.mp3";
                    int early = !WLOG("BROWSE_DB .*usb2/sdb1/PIONEER/rekordbox/export.pdb: ");
                    ro[0][1] = (uint32_t)(uintptr_t)a5;
                    for (int i = 0; i < 80 && !WLOG("WAVE deck=1 3-band loaded: 1950 entries"); i++) usleep(100000);
                    MCHECK(early && WLOG("WAVE deck=1 waiting for the library of that stick") &&
                           WLOG("WAVE deck=1 3-band loaded: 1950 entries, .* from the export.s analysis path (.*usb2/sdb1/Contents/Alpha Night.mp3)"),
                           "X5 d35: a load before its stick's export is read waits for the library, then loads from the export (no index search)");
                    ro[0][1] = impl_saved; ro[1][1] = (uint32_t)(uintptr_t)impl[1];
                    MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
                    system("grep -E 'WAVE|BROWSE_DB /' /dev/shm/extendrr/extendrr.log | cut -c1-200");
                    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                    return fails ? 1 : 0;
                }
                for (int i = 0; i < 260 && WCOUNT("WAVE_INDEX .*built ahead") < 2; i++) usleep(100000);
                MCHECK(WLOG("WAVE_INDEX /dev/shm/extendrr/wmedia/usb1/sda: 3 analysis folders, [0-9]* ms (built ahead of the first load)") &&
                       WLOG("WAVE_INDEX /dev/shm/extendrr/wmedia/usb2/sdb1: 1 analysis folders, [0-9]* ms (built ahead of the first load)") && !WLOG("WAVE_INDEX .*usb3"),
                       "I1 d22: each stick's USBANLZ index built ahead, before any load from it; a stick without analysis is skipped");
                static char s1[256] = "/dev/shm/extendrr/wmedia/usb1/sda/Contents/A/two.mp3", s2[256] = "/dev/shm/extendrr/wmedia/usb2/sdb1/Contents/B/three.mp3";
                static char s3[256] = "/dev/shm/extendrr/wmedia/usb1/sda/Contents/A/one.mp3";
                ro[0][1] = (uint32_t)(uintptr_t)s1; ro[1][1] = (uint32_t)(uintptr_t)s2; usleep(800000);
                ro[1][1] = (uint32_t)(uintptr_t)s3; usleep(800000);
                MCHECK(WLOG("WAVE deck=1 3-band loaded: 1600 entries, .*usb1/sda/Contents/A/two.mp3") && WLOG("WAVE deck=2 3-band loaded: 1700 entries, .*usb2/sdb1/Contents/B/three.mp3") &&
                       WLOG("WAVE deck=2 3-band loaded: 1500 entries, .*usb1/sda/Contents/A/one.mp3") && WCOUNT("WAVE_INDEX") == 2,
                       "I2 loads from USB1, USB2, then USB1 again use the ready indexes (no rebuild when the stick changes)");
                static char s4[256] = "/dev/shm/extendrr/wmedia/usb1/sda/sources-another-life/four.wav";
                ro[0][1] = (uint32_t)(uintptr_t)s4; usleep(800000);
                MCHECK(WLOG("WAVE deck=1 3-band loaded: 1800 entries, .*usb1/sda/sources-another-life/four.wav") && WCOUNT("WAVE_INDEX") == 2,
                       "I4 d30 run 2: a track outside Contents/ (rekordbox kept it where it was on the stick) finds its analysis: 3-band");
                ro[0][1] = impl_saved; ro[1][1] = (uint32_t)(uintptr_t)impl[1];
                system("rm -rf /dev/shm/extendrr/wmedia/usb2");
                for (int i = 0; i < 40 && !WLOG("WAVE_INDEX .*usb2/sdb1: stick gone"); i++) usleep(100000);
                write_anlz("/dev/shm/extendrr/wmedia/usb2/sdb1/PIONEER/USBANLZ/P003/00000013", "/Contents/B/three.mp3", 1700);
                for (int i = 0; i < 260 && WCOUNT("WAVE_INDEX .*usb2/sdb1: 1 analysis folders") < 2; i++) usleep(100000);
                MCHECK(WLOG("WAVE_INDEX /dev/shm/extendrr/wmedia/usb2/sdb1: stick gone, index dropped") && WCOUNT("WAVE_INDEX .*usb2/sdb1: 1 analysis folders.*built ahead") == 2,
                       "I3 stick pulled: its index dropped; back in: built ahead again");
                MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
                system("grep -E 'HOOK|WAVE' /dev/shm/extendrr/extendrr.log");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            SETCFG("rrfx = on\nwave = observe\nwave_quick = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            if (!strcmp(mode, "wave_refused")) {
                MCHECK(w[0] == 0xe92d4ff0 && w[1] == 0xed2d8b04, "W9 prologue not as expected: left exactly as found");
                MCHECK(system("grep -q 'HOOK_REFUSED 0x1f4dfc' /dev/shm/extendrr/extendrr.log") == 0 &&
                       system("grep -q 'MODULE wave REFUSED' /dev/shm/extendrr/extendrr.log") == 0, "W9 log: HOOK_REFUSED, MODULE wave REFUSED");
                MCHECK(W32(0x4777f8 + 52) != 0x2bfa34 && W32(0x4771d4) != 0x2ef118, "W9 rrfx and menu still installed");
            } else {
                MCHECK((w[0] >> 24) == 0xea && w[1] == 0xed2d8b02, "W1 only the first instruction changed, to a branch");
                long tgt = 0x1f4dfc + 8 + ((((int32_t)(w[0] << 8)) >> 8) * 4);
                MCHECK(tgt > 0 && tgt < 0x1f4dfc + 32 * 1024 * 1024 && system("grep -q 'HOOKED 0x1f4dfc' /dev/shm/extendrr/extendrr.log") == 0,
                       "W2 branch lands on a stub within 32 MB; HOOKED logged");
                __builtin___clear_cache((char *)w, (char *)(w + 2));
                int ok = 1;
                for (int i = 0; i < 2000; i++) {
                    ((wf)(uintptr_t)0x1f4dfc)(i & 1, i % 536, 1000 + i, 2000 + i, 1.0f + i * 0.25f);
                    if (w_a[0] != (i & 1) || w_a[1] != i % 536 || w_a[2] != 1000 + i || w_a[3] != 2000 + i || w_zoom != 1.0f + i * 0.25f) ok = 0;
                }
                MCHECK(ok && w_calls == 2001, "W3 2000 calls through the hook: original runs every time with r0-r3 and s0 intact");
                MCHECK(WLOG("WAVE_QUICK_REFUSED the code round 0x1f4e1c") && W32(0x1f4e1c) != 0xe3a00001u, "W3b wave_quick: the code there is not the player's, nothing is changed");
                usleep(5600000);
                ((wf)(uintptr_t)0x1f4dfc)(1, 7, 8, 9, 2.0f);
                usleep(5300000);
                MCHECK(system("grep -q 'WAVE_STAT mode=observe calls/s deck1=1[0-9][0-9] deck2=1[0-9][0-9]' /dev/shm/extendrr/extendrr.log") == 0,
                       "W4 calls counted per deck and logged every 5 s");
            }
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("grep -E 'HOOK|WAVE' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
