/* harness_mixes.c -- ExtendRR bench: harness modes `mixes` and `mixes_refused` (the MODS browser's
 * list BEST MATCHES, src/mods/browse/browser_mixes.c). Included by harness.c just before main().
 *
 * What fits, the order and the drawing are host tests (host_mixes_test.c, host_best_test.c, host_mixlist_test.c). Here the
 * ARM library itself: key, BPM, genre and a set out of an export.pdb, the deck's status record (BPM, range, Master
 * Tempo) at its place in the player and the words of code that vouch for it, the keys of the unit, a
 * load from the list, and a stick with 20,000 tracks.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif
#define MX_MEDIA "/dev/shm/extendrr/xmedia"
#define MX_DIR   MX_MEDIA "/usb1/sda1"
#define MX_PDB   MX_DIR "/PIONEER/rekordbox/export.pdb"

/* ---- the stick: these tracks, again and again up to n (with "2", "3" .. after the title) ---- */
static const char *const MX_KEYS[] = { "8A", "8B", "9A", "10A", "2A" };
static const struct { const char *title; int key; unsigned bpm; } MX_T[] = {     /* ids from 101; key: number in MX_KEYS + 1 */
    { "Alpha", 1, 12600 }, { "Bravo", 1, 12600 }, { "Charlie", 3, 12800 }, { "Delta", 2, 12400 }, { "Echo", 4, 12600 }, { "Foxtrot", 5, 12600 },
    { "Golf", 1, 6300 }, { "Hotel", 0, 12600 }, { "India", 1, 0 }, { "Juliett", 1, 15000 }, { "Kilo", 0, 0 } };
static const uint32_t MX_SET[] = { 106, 102, 101, 111, 110, 105, 109, 108 };        /* a playlist: Bravo stands beside Alpha */
#define MX_N (int)(sizeof MX_T / sizeof *MX_T)
#define MX_PER 18                                /* tracks on a page */
static int mx_pages;
static void mx_page(FILE *o, int kind, uint8_t rows[][600], const int *len, int n, int last, int index)
{
    dsql_page(1, kind, rows, len, n, last ? 0 : mx_pages + 1, index);
    p32(pdb_img + PG, 4, (uint32_t)mx_pages++); fwrite(pdb_img + PG, 1, PG, o);
}
static void mx_table(uint8_t *head, int k, int kind, int first) { p32(head, 28 + k * 16, kind); p32(head, 32 + k * 16, 0); p32(head, 36 + k * 16, first); p32(head, 40 + k * 16, mx_pages - 1); }
static void mx_pdb(int n)
{
    static uint8_t rows[MX_PER][600], head[PG]; int len[MX_PER], at;
    FILE *o = fopen(MX_PDB ".new", "wb"); if (!o) { puts("no export"); exit(2); }
    memset(head, 0, PG); fwrite(head, 1, PG, o); mx_pages = 1;
    at = mx_pages; mx_page(o, 0, NULL, NULL, 0, 0, 1);
    for (int i = 0; i < n; ) {
        int r = 0;
        for (; r < MX_PER && i < n; r++, i++) {
            char t[40], p[60]; int k = i % MX_N;
            snprintf(t, sizeof t, i < MX_N ? "%s" : "%s %d", MX_T[k].title, i / MX_N + 1); snprintf(p, sizeof p, "/Contents/%s.mp3", t);
            len[r] = dsql_track(rows[r], 101 + (uint32_t)i, 1, MX_T[k].key ? 29 + (uint32_t)MX_T[k].key : 0, MX_T[k].bpm, 300, t, p);
            p32(rows[r], 0x3c, 1 + (uint32_t)k % 3);
        }
        mx_page(o, 0, rows, len, r, i == n, 0);
    }
    mx_table(head, 0, 0, at);
    at = mx_pages; mx_page(o, 2, NULL, NULL, 0, 0, 1);
    memset(rows[0], 0, 10); p16(rows[0], 0, 0x60); p32(rows[0], 4, 1); rows[0][9] = 10; len[0] = 10 + dsql_str(rows[0] + 10, "Some Artist");
    mx_page(o, 2, rows, len, 1, 1, 0); mx_table(head, 1, 2, at);
    at = mx_pages; mx_page(o, 5, NULL, NULL, 0, 0, 1);
    for (int i = 0; i < 5; i++) { memset(rows[i], 0, 8); p32(rows[i], 0, 30 + i); p32(rows[i], 4, 30 + i); len[i] = 8 + dsql_str(rows[i] + 8, MX_KEYS[i]); }
    mx_page(o, 5, rows, len, 5, 1, 0); mx_table(head, 2, 5, at);
    at = mx_pages; mx_page(o, 1, NULL, NULL, 0, 0, 1);
    for (int i = 0; i < 3; i++) { p32(rows[i], 0, 1 + (uint32_t)i); len[i] = 4 + dsql_str(rows[i] + 4, i == 0 ? "Techno" : i == 1 ? "House" : "Ambient"); }
    mx_page(o, 1, rows, len, 3, 1, 0); mx_table(head, 3, 1, at);
    at = mx_pages; mx_page(o, 7, NULL, NULL, 0, 0, 1);
    memset(rows[0], 0, 20); p32(rows[0], 12, 2000); len[0] = 20 + dsql_str(rows[0] + 20, "Some Set");
    mx_page(o, 7, rows, len, 1, 1, 0); mx_table(head, 4, 7, at);
    at = mx_pages; mx_page(o, 8, NULL, NULL, 0, 0, 1);
    for (int i = 0; i < 8; i++) { p32(rows[i], 0, 1 + (uint32_t)i); p32(rows[i], 4, MX_SET[i]); p32(rows[i], 8, 2000); len[i] = 12; }
    mx_page(o, 8, rows, len, 8, 1, 0); mx_table(head, 5, 8, at);
    p32(head, 4, PG); p32(head, 8, 6); p32(head, 12, (uint32_t)mx_pages);
    rewind(o); fwrite(head, 1, PG, o); fclose(o);
    rename(MX_PDB ".new", MX_PDB);
}

/* ---- the decks: load record, file, status record ---- */
static uint8_t mx_stat[2][600] __attribute__((aligned(8))); static char mx_path[2][256];
static void mx_deck(int d, uint32_t id, int plays, uint32_t bpm, int range, int mt)       /* id 0: empty; bpm as shown */
{
    uint8_t *rec = (uint8_t *)(uintptr_t)(0x1e291a4 + 0x1610 + d * 0x5c), *s = mx_stat[d];
    int k = id ? (int)(id - 101) % MX_N : 0;
    p32(rec, 0, id ? 18 : 1); rec[8] = 0; rec[9] = id ? 2 : 0; rec[10] = 1; rec[11] = 0; p32(rec, 12, id);
    if (id) snprintf(mx_path[d], sizeof mx_path[d], MX_DIR "/Contents/%s.mp3", MX_T[k].title); else mx_path[d][0] = 0;
    p32(s, 4, id ? plays ? 2 : 3 : 0); p32(s, 8, 300000); p32(s, 12, 1000);
    p32(s, 20, bpm ? bpm + 5 : 0xffffffffu); p32(s, 24, id && MX_T[k].bpm ? MX_T[k].bpm + 5 : 0xffffffffu);
    s[33] = (uint8_t)range; s[46] = mt ? 0x10 : 0;
}

/* ---- keys and log ---- */
static int mx_from = 1;                          /* the log's first line that counts */
static void mx_mark(void) { FILE *f = popen("wc -l < /dev/shm/extendrr/extendrr.log", "r"); if (fscanf(f, "%d", &mx_from) != 1) mx_from = 0; mx_from++; pclose(f); }
static int mx_log(const char *pat)               /* there since the mark, or within 5 s (60 s for the big stick)? */
{
    char c[600]; snprintf(c, sizeof c, "tail -n +%d /dev/shm/extendrr/extendrr.log | grep -q -E -- \"%s\"", mx_from, pat);
    for (int i = 0; i < (strstr(pat, "20000 \\(") ? 600 : 50); i++) { if (!system(c)) return 1; usleep(100000); }
    printf("     not in the log: %s\n", pat); return 0;
}
static int mx_quiet(const char *pat)             /* not there since the mark, now */
{ char c[600]; snprintf(c, sizeof c, "tail -n +%d /dev/shm/extendrr/extendrr.log | grep -q -E -- \"%s\"", mx_from, pat); return system(c) != 0; }
static void mx_press(unsigned id, unsigned ch) { mk_key(id, ch, 0, 0); mk_key(id, ch, 2, 0); usleep(150000); }
static void mx_other(void) { mx_mark(); mx_press(0x020a, 0); for (int i = 0; i < 28; i++) mk_turn(i < 20 ? 1 : -1); mx_press(0x4206, 0); }      /* the LIST MENU; under "Matches for deck N" stand Galaxy, Cover, Whole list, Stock list, Add to playlist, Make a playlist, Search in this list and Main menu */
static void mx_again(void) { mx_press(0x0208, 0); mx_mark(); mx_press(0x0208, 0); }      /* BROWSE: closed; BROWSE: open where it was */

static int mx_result(void)
{
    fflush(stdout);
    if (fails) system("grep -E 'BRW|BROWSE_DB|DECK_TEMPO|MENU' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int mixes_mode(const char *mode)
{
    int refused = !strcmp(mode, "mixes_refused");
    static const uintptr_t P[] = { 0x1e2a000, 0x1e2f000, 0x138000, 0x236000, 0x276000 };
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) map_page(P[i]);
    /* the words of the player's getters that say where BPM, range and Master Tempo are */
    static const uint32_t G[4][3] = { { 0x236990, 0x05930014, 0x012fff1e }, { 0x2369d0, 0x05930018, 0x012fff1e }, { 0x236a50, 0x05d30021, 0x012fff1e }, { 0x276eb0, 0xe7c43210, 0xe5c4302e } };
    for (int i = 0; i < 4; i++) { W32(G[i][0]) = G[i][1]; W32(G[i][0] + 4) = G[i][2]; }
    if (refused) W32(0x236a50) = 0x05d30022;                                               /* another place */
    /* load by id: its stock words, then it notes deck, mode and music_id at 0x138f00 and returns 1 */
    static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                                     0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };
    memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code);
    volatile uint32_t *got = (volatile uint32_t *)0x138f00; got[0] = 0xffffffffu;
    /* PlayEngine -> each deck's file; the UI manager -> StatWatcher -> each deck's status record */
    static uint32_t pe[8], vec[2], player[2][64], ro[2][4], man[64], watch[8];
    W32(0x10d68b0) = (uint32_t)(uintptr_t)pe; pe[3] = (uint32_t)(uintptr_t)&vec[0]; pe[4] = (uint32_t)(uintptr_t)&vec[2];
    man[0] = 0x46afc0; man[56 / 4] = (uint32_t)(uintptr_t)watch; W32(0x187266c) = (uint32_t)(uintptr_t)man;
    for (int d = 0; d < 2; d++) {
        vec[d] = (uint32_t)(uintptr_t)player[d]; player[d][0xc8 / 4] = (uint32_t)(uintptr_t)ro[d]; ro[d][1] = (uint32_t)(uintptr_t)mx_path[d];
        watch[3 + d] = (uint32_t)(uintptr_t)mx_stat[d];
    }
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox"); mx_pdb(MX_N);
    mx_deck(0, 101, 1, 12600, 6, 1); mx_deck(1, 0, 0, 0, 10, 1);
    SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)"), "X1 the stick is read: 11 tracks");
    usleep(500000);

    mx_mark(); mx_press(0x0208, 0); mk_turn(3);    /* one stick: BROWSE opens its categories; the deck is asked from here on, for the filters and the first page */
    mx_press(0x4206, 0);
    if (refused) {
        MCHECK(!system("grep -q 'DECK_TEMPO the code at 0x236a50 is not stock' /dev/shm/extendrr/extendrr.log"), "X2 a getter of the player is not the known one: logged, once, by whoever asks first");
        MCHECK(mx_log("BRW_MIX for deck 1: key '8A' \\(14\\), BPM 126.00, change up to 6 %$") && mx_log("BRW_MIX 7 of 11 songs listed"),
               "X3 the record is not used: the BPM is the library's, changes up to 6 % (deck 2 says 10), Master Tempo taken as on; the list is there");
        mx_deck(0, 101, 1, 13230, 6, 0); mx_mark(); usleep(2500000);
        MCHECK(mx_quiet("BRW_MIX"), "X4 a tempo in the record changes nothing");
        mx_mark(); mk_turn(1); mx_press(0x4310, 2);
        MCHECK(mx_log("BRW_LOAD deck=2 USB1 track id 107 .Golf.: asked the player"), "X5 a load from the list works");
        MCHECK(mx_log("BRW_LOAD") && system("test $(grep -c 'DECK_TEMPO' /dev/shm/extendrr/extendrr.log) -eq 1") == 0, "X6 said once, not every time");
        return mx_result();
    }
    struct stat st;
    MCHECK(mx_log("BRW_MIX for deck 1: key '8A' \\(14\\), BPM 126.00, change up to 10 %$"), "X2 BEST MATCHES: for deck 1, key 8A from the library, BPM from the player, changes up to deck 2's range");
    MCHECK(mx_log("BRW_MIX 7 of 11 songs listed, genre 'TECHNO', the first for: CLOSE IN A SET, [0-9]+ ms") && mx_log("BRW_VIEW level=3 src=2 cat=3 n=7 cur=0 'Bravo'"),
           "X3 7 tracks, Bravo first, which stands beside Alpha in a set; not Alpha (it plays), Foxtrot (key), Juliett (tempo), Kilo (nothing known)");
    MCHECK(stat("/dev/shm/extendrr/menu.raw", &st) == 0 && st.st_size == 800 * 310 * 2, "X4 drawn, 800 x 310");
    system("cp /dev/shm/extendrr/menu.raw ./mixes.raw");

    mx_mark(); for (int i = 1; i <= 9; i++) { p32(mx_stat[0], 20, 12605 + 100 * (uint32_t)i); usleep(100000); }
    MCHECK(mx_quiet("BRW_MIX"), "X5 while the tempo slider moves the list holds still");
    MCHECK(mx_log("BRW_MIX 8 of 11 songs listed"), "X5 it rests at 135.00: the list is made again (Juliett, 150, is just within 10 %)");
    mx_stat[1][33] = 6; mx_mark(); MCHECK(mx_log("BRW_MIX 2 of 11 songs listed"), "X6 deck 2's range is 6 %: only what 6 % reaches from 135.00 (Charlie), and India, whose BPM is unknown");
    p32(mx_stat[0], 20, 12605); mx_mark(); MCHECK(mx_log("BRW_MIX 7 of 11 songs listed"), "X6 back at 126.00");

    mk_turn(-20); mx_mark(); mx_press(0x4310, 2);
    MCHECK(mx_log("BRW_LOAD deck=2 USB1 track id 102 .Bravo.: asked the player") && got[0] == 1 && got[3] == 0x00010200u && got[4] == 102, "X7 LOAD 2: deck 2 is asked to load Bravo");
    mx_deck(1, 102, 0, 12600, 10, 1); mx_mark(); usleep(2000000);
    MCHECK(mx_quiet("BRW_MIX for"), "X8 it is on deck 2 now: the list stays deck 1's");
    mx_mark(); mx_press(0x4206, 0); MCHECK(mx_log("BRW_LOAD deck=2 .*asked the player") && mx_quiet("BRW_MIX for") && mx_quiet("BRW_CLOSED"), "X9 PUSH loads on deck 2, which does not play; the list stays, and deck 1's");
    mx_other(); MCHECK(mx_log("BRW_MIX for deck 2 \\(PUSH\\): key '8A'") && mx_log("BRW_MIX 6 of 11 songs listed"), "X9 MENU (the LIST MENU), Matches for deck 2: for deck 2, without either deck's track");
    mx_other(); MCHECK(mx_log("BRW_MIX for deck 1 \\(PUSH\\): "), "X9 and the same row, now deck 1, back again");
    mx_press(0x0208, 0); mx_mark(); SETKEY("screen_keys", "extendrr"); MCHECK(mx_log("KEY_RULE .*alone ExtendRR"), "X9 closed, and the key rule on"); mx_press(0x0208, 0);
    MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=3 n=6 "), "X9 opened again, and the list is there");      /* the LIST MENU of an empty list has fewer rows */
    mx_other(); MCHECK(mx_log("BRW_MIX for deck 2 \\(PUSH\\): ") && mx_quiet("BRW_CLOSED"), "X9 MENU alone is the LIST MENU there too: for deck 2");
    mx_press(0x0208, 0); mx_mark(); SETKEY("screen_keys", "stock"); MCHECK(mx_log("KEY_RULE .*alone stock"), "X9 the rule off again"); mx_press(0x0208, 0);
    mx_deck(0, 101, 0, 12600, 6, 1); mx_deck(1, 102, 1, 12600, 10, 1); mx_again();
    MCHECK(mx_log("BRW_MIX for deck 2: .* change up to 6 %$"), "X10 deck 2 plays, deck 1 stopped, browser opened again: for deck 2, up to deck 1's 6 %");
    mx_deck(0, 101, 1, 12600, 6, 1); mx_again(); MCHECK(mx_log("BRW_MIX for deck 2: "), "X11 both play: the one loaded last");
    mx_deck(0, 103, 1, 12800, 6, 1); usleep(1500000); mx_again(); MCHECK(mx_log("BRW_MIX for deck 1: key '9A' \\(16\\), BPM 128.00"), "X11 a track was loaded to deck 1 since: that one");
    mx_stat[0][46] = mx_stat[1][46] = 0; mx_again(); MCHECK(mx_log("BRW_MIX for deck 1: .*, Master Tempo off$"), "X12 Master Tempo off is seen");
    mx_stat[0][46] = 0x20; mx_again(); MCHECK(mx_log("BRW_MIX for deck 2: "), "X12 deck 1 at the end of its track: deck 2 plays alone");
    mx_deck(0, 101, 1, 12600, 6, 1); mx_deck(1, 0, 0, 0, 6, 1); usleep(1500000);

    mx_mark(); mx_pdb(20000);
    MCHECK(mx_log("tracks 20000 \\(rc=0\\)"), "X13 the stick has 20,000 tracks now");
    MCHECK(mx_log("BRW_MIX 200 of 20000 songs listed"), "X13 the open list is made again from them: the best 200");
    MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=3 n=200 "), "X13 200 rows");
    for (int i = 0; i < 8; i++) mx_again();
    fflush(stdout); system("grep -E 'of 20000 songs listed' /dev/shm/extendrr/extendrr.log | sed 's/^/     (under qemu) /'");
    MCHECK(system("test $(grep -c PATCHED /dev/shm/extendrr/extendrr.log) -eq 8") == 0, "X14 nothing more is patched than without the list (rrfx's 7 slots and the menu's onKey)");
    return mx_result();
}
