/* harness_galaxy.c -- ExtendRR bench: harness modes `galaxy`, `galaxy_rows` and `galaxy_off` (the song map, src/mods/galaxy). Included by
 * harness.c after harness_songlist.c; the stick is harness_mixes.c's.
 *
 * The maps, the reasons and the names on the screen are host tests (host_galaxy_test.c), the picture and all keys are in Studio
 * (sim-galaxy.test.js). Here the ARM library itself: the keys as the player's key thread brings them, a load, a stick with 5,000 songs, what
 * memory it takes, and that everything is given back when nobody looks at it. galaxy: the look from before (galaxy = stars); galaxy_rows: the rows
 * and the four buttons above the screen; galaxy_off: as it ships, there is nothing of it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define GX_CFG "rrfx = on\nbrowse = on\nbrowser = mods\nmenu_style = professional\nlist_foot = extendrr\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n"
static long gx_big(void) { struct stat st; return stat("/dev/shm/extendrr/menu.raw", &st) ? 0 : (long)st.st_size; }
static unsigned gx_sum(void)                     /* of the map, without its foot */
{
    static uint16_t px[800 * 326]; unsigned h = 0; FILE *f = fopen("/dev/shm/extendrr/menu.raw", "rb");
    if (!f) return 0;
    fseek(f, 800 * 30 * 2, SEEK_SET); const size_t n = fread(px, 2, 800 * 326, f); fclose(f);
    for (size_t i = 0; i < n; i++) h = h * 16777619u ^ px[i];
    return h;
}
static int gx_rss(void) { char l[128]; int kb = 0; FILE *f = fopen("/proc/self/status", "r"); if (!f) return 0; while (fgets(l, sizeof l, f)) if (sscanf(l, "VmRSS: %d", &kb) == 1) break; fclose(f); return kb; }
/* BROWSE, up to the first page (one stick: the list opens on what it has), and the row above the stick */
static void gx_enter(void) { mx_press(0x0208, 0); sl_hold(0x4207, 800); mx_press(0x4207, 0); usleep(1000000); mk_turn(-1); usleep(200000); mx_mark(); mx_press(0x4206, 0); }

/* a hand on both jogs while the map is open: 40 turns and a touch each. How many of these 84 the player did not get */
static int gx_jogs(void)
{
    typedef int (*okf)(void *, void *); static uint16_t count[2]; const int before = g_onkey_calls; int sent = 0;
    for (int d = 0; d < 2; d++) for (int i = 0; i < 42; i++, sent++) {
        const int touch = i == 0 || i == 41; const int32_t v = touch ? 0 : i % 3 ? 12 : -7; const float speed = touch ? 0.f : 1.f; uint8_t k[40] = { 0 }; count[d] = (uint16_t)(count[d] + v); const int32_t n = count[d];
        k[8] = touch ? 0x06 : 0x05; k[9] = 0x43; k[10] = (uint8_t)(d + 1); k[11] = touch ? i ? 2 : 0 : 4; memcpy(k + 12, &v, 4); memcpy(k + 16, &speed, 4); memcpy(k + 20, &n, 4);
        ((okf)(uintptr_t)W32(0x4771d4))((void *)0x1234, k); usleep(8000);
    }
    usleep(300000); return sent - (g_onkey_calls - before);
}
#define GX_ONCE MX_DIR "/ExtendRR_LOG/songmap.txt"
static int gx_rows(volatile uint32_t *got)       /* galaxy = on */
{
    static const struct { unsigned key; const char *by; } K[] = { { 0x0209, "HARMONIC" }, { 0x0205, "SETS" }, { 0x020a, "GENRE" }, { 0x0208, "FOLDERS" } };
    char say[96]; int ok = 1, oc;
    MCHECK(mx_log("GALAXY FOLDERS, colour FIT: 11 songs in [0-9]+ groups of USB1") && mx_log("BRW_VIEW level=3 src=2 cat=19"), "GR1 the song map is above the stick; by folder");
    usleep(300000); MCHECK(gx_big() == 800 * 480 * 2 && thread_named("xrr-gal"), "GR1 the whole screen, and a thread of its own");
    oc = g_onkey_calls; for (unsigned k = 0; k < 4; k++) { mx_mark(); mx_press(K[k].key, 0); snprintf(say, sizeof say, "GALAXY %s, colour FIT: 11 songs", K[k].by); ok &= mx_log(say); usleep(300000); }
    MCHECK(ok && g_onkey_calls == oc && gx_big() == 800 * 480 * 2, "GR2 TAG LIST, INFO, MENU, BROWSE: each arranges the songs, the player hears nothing and the list stays open");
    unsigned was = gx_sum(); mk_turn(1); usleep(300000); if (gx_sum() == was) { mk_turn(-1); usleep(300000); }      /* it stood on the last one */
    MCHECK(gx_sum() != was && mx_quiet("BRW_LOAD") && g_onkey_calls == oc, "GR3 TURN: another song is chosen, nothing is loaded");
    was = gx_sum(); { const int kept = gx_jogs(); printf("     84 turns and touches of the jogs, %d did not reach the player\n", kept); MCHECK(!kept && gx_sum() == was, "GR3 the jogs of both decks: the player gets every turn and touch, and the map stands"); }
    mx_mark(); mx_press(0x4206, 0); usleep(500000); mx_press(0x4207, 0); usleep(500000); MCHECK(mx_quiet("BRW_LOAD|level=0") && gx_big() == 800 * 480 * 2, "GR4 PUSH and BACK: one step, or the question and back; nothing is loaded, the map stays");
    mx_mark(); mx_press(0x4310, 2); MCHECK(mx_log("BRW_LOAD deck=2 USB1 track id 1[0-9]+ .*asked the player") && got[0] == 1, "GR5 LOAD 2: the chosen song, at once");
    MCHECK(!access(GX_ONCE, F_OK), "GR6 the three things to know were said: it is written down on the stick");
    mx_mark(); mx_press(0x0208, 0); MCHECK(mx_log("GALAXY left: its memory is free again"), "GR7 BROWSE on its own field closes the list; its memory is free"); usleep(300000); MCHECK(!thread_named("xrr-gal"), "GR7 and its thread has ended");

    mx_mark(); mx_pdb(5000); for (int i = 0; i < 6 && !mx_log("open rc=0, tracks 5000 \\(rc=0\\)"); i++) { }
    MCHECK(mx_log("open rc=0, tracks 5000 \\(rc=0\\)"), "GR8 5,000 songs"); usleep(1500000);
    const int before = gx_rss(); mx_mark(); mx_press(0x0208, 0);      /* it opens where it was: on the map */
    for (int i = 0; i < 3 && !mx_log("GALAXY [A-Z]+, colour [^:]+: 5000 songs"); i++) { }
    MCHECK(mx_log("GALAXY [A-Z]+, colour [^:]+: 5000 songs"), "GR8 all of them on the map");
    for (int i = 0; i < 8; i++) { mx_press(K[i % 4].key, 0); usleep(700000); } mk_turn(20); usleep(500000);
    const int in = gx_rss(); printf("     memory with 5,000 songs, by folder, key, playlist and genre: %d KB more than before\n", in - before);
    MCHECK(in - before < 8 * 1024, "GR9 it takes less than 8 MB");
    mx_mark(); for (int i = 0; i < 4; i++) { mx_press(0x4206, 0); usleep(700000); } for (int i = 0; i < 3; i++) { mx_press(0x4207, 0); usleep(700000); }
    MCHECK(mx_log("GALAXY [A-Z]+, colour") && mx_quiet("fell|BRW_LOAD") && gx_big() == 800 * 480 * 2, "GR10 four times closer and three times wider: the map stands");
    for (int i = 0; i < 40; i++) { mx_pdb(4990 + i % 7); mk_turn(i % 5 - 2); if (i % 8 == 3) mx_press(K[i / 8 % 4].key, 0); if (i % 9 == 5) mx_press(i % 2 ? 0x4206 : 0x4207, 0); usleep(40000); }      /* the library changes under it, again and again */
    usleep(3000000); MCHECK(mx_quiet("fell") && gx_big() == 800 * 480 * 2, "GR11 the library changes while it is open, with all keys in between: it stands");
    system("grep -E 'GALAXY' /dev/shm/extendrr/extendrr.log | tail -40 | sed 's/^/    | /'");
    if (fails) system("grep -E 'SAFETY_NET|SIG|fell' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}

static int galaxy_mode(const char *mode)
{
    const int off = !strcmp(mode, "galaxy_off"), rows = !strcmp(mode, "galaxy_rows");
    static const uintptr_t P[] = { 0x1e2a000, 0x1e2f000, 0x138000 };
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) map_page(P[i]);
    static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                                     0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };       /* load by id: deck, mode and music_id at 0x138f00 */
    memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code);
    volatile uint32_t *got = (volatile uint32_t *)0x138f00; got[0] = 0xffffffffu;
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox"); mx_pdb(MX_N);
    mx_deck(0, 101, 1, 12600, 6, 1); mx_deck(1, 0, 0, 0, 10, 1);
    if (off) SETCFG(GX_CFG); else if (rows) { SETCFG(GX_CFG "galaxy = on\nscreen_keys = extendrr\n"); system("echo > " MX_DIR "/ExtendRR.txt"); } else SETCFG(GX_CFG "galaxy = stars\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)"), "GX1 the stick is read: 11 tracks");
    usleep(500000); gx_enter();
    if (off) {
        MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=3") && mx_quiet("cat=19|GALAXY") && !thread_named("xrr-gal"), "GX2 as it ships: BEST MATCHES is above the stick, no map, no thread");
        return mx_result();
    }
    if (rows) return gx_rows(got);
    MCHECK(mx_log("GALAXY GENRE, colour FIT: 11 songs in [0-9]+ groups of USB1") && mx_log("BRW_VIEW level=3 src=2 cat=19"), "GX2 GALAXY is above the stick; its map");
    usleep(300000); MCHECK(gx_big() == 800 * 480 * 2 && thread_named("xrr-gal"), "GX3 the whole screen, and a thread of its own");
    int oc = g_onkey_calls; const unsigned first = gx_sum(); mk_turn(1); usleep(300000);
    MCHECK(gx_sum() != first && g_onkey_calls == oc && mx_quiet("BRW_LOAD"), "GX4 TURN: another song is chosen, nothing is loaded, the player hears nothing");
    mk_turn(-1); usleep(300000); MCHECK(gx_sum() == first, "GX5 and back");
    { const int kept = gx_jogs(); printf("     84 turns and touches of the jogs, %d did not reach the player\n", kept); MCHECK(!kept && gx_sum() == first, "GX5 the jogs of both decks: the player gets every turn and touch, and the map stands"); oc = g_onkey_calls; }
    mx_mark(); sl_hold(0x0409, 800); MCHECK(mx_log("GALAXY HARMONIC, colour FIT") && g_onkey_calls == oc, "GX6 TRACK MARK held: the next grouping, not the player's");
    mx_mark(); mx_press(0x4206, 0); mx_press(0x4207, 0); MCHECK(gx_big() == 800 * 480 * 2 && mx_quiet("BRW_LOAD|BRW_VIEW") && g_onkey_calls == oc, "GX7 PUSH asks for the deck, BACK closes the question: nothing is loaded, the map stays");
    mx_mark(); sl_hold(0x0409, 800); MCHECK(mx_log("GALAXY SOUND, colour FIT"), "GX8 SOUND, on a stick without waveforms"); usleep(500000); MCHECK(mx_quiet("fell"), "GX8 and it stands");
    mx_mark(); mx_press(0x4310, 2); MCHECK(mx_log("BRW_LOAD deck=2 USB1 track id 1[0-9]+ .*asked the player") && got[0] == 1, "GX9 LOAD 2: the chosen song");
    mx_mark(); mx_press(0x4207, 0); MCHECK(mx_log("BRW_VIEW level=0"), "GX10 BACK: the first page");
    MCHECK(mx_log("GALAXY left: its memory is free again"), "GX11 five seconds later everything of it is free"); usleep(300000); MCHECK(!thread_named("xrr-gal"), "GX11 and its thread has ended");

    /* 5,000 songs, and the memory it takes */
    mx_mark(); mx_pdb(5000); for (int i = 0; i < 6 && !mx_log("open rc=0, tracks 5000 \\(rc=0\\)"); i++) { }
    MCHECK(mx_log("open rc=0, tracks 5000 \\(rc=0\\)"), "GX12 5,000 songs"); usleep(1500000);
    const int before = gx_rss(); mx_mark(); mx_press(0x4206, 0); for (int i = 0; i < 3 && !mx_log("GALAXY [A-Z]+, colour [A-Z]+: 5000 songs"); i++) { }
    MCHECK(mx_log("GALAXY [A-Z]+, colour [A-Z]+: 5000 songs"), "GX13 all of them on the map");
    for (int i = 0; i < 4; i++) { sl_hold(0x0409, 800); usleep(1500000); } mk_turn(40); usleep(500000);
    const int in = gx_rss(); printf("     memory with 5,000 songs, both maps made: %d KB more than before\n", in - before);
    MCHECK(in - before < 8 * 1024, "GX14 it takes less than 8 MB");
    oc = 0; for (int i = 0; i < 40; i++) { mx_pdb(4990 + i % 7); mk_turn(i % 5 - 2); if (i % 8 == 3) sl_hold(0x0409, 800); usleep(40000); }      /* the library changes under it, again and again */
    usleep(3000000); mx_mark(); sl_hold(0x0409, 800); MCHECK(mx_log("GALAXY [A-Z]+, colour FIT[^:]*: [0-9]+ songs") && mx_quiet("fell"), "GX15 the library changes while it is open: the next map is of the new one");
    mx_mark(); mx_press(0x0208, 0); MCHECK(mx_log("GALAXY left"), "GX16 the list is closed: its memory is free again");
    system("grep -E 'GALAXY' /dev/shm/extendrr/extendrr.log | tail -12 | sed 's/^/    | /'");
    if (fails) system("grep -E 'SAFETY_NET|SIG|fell' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}
