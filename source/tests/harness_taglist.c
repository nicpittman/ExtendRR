/* harness_taglist.c -- ExtendRR bench: harness modes `taglist` and `taglist_again` (TAG LIST of our song list). Included by harness.c
 * after harness_songlist.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What may go wrong with its file is a host test (host_taglist_test.c), and so is the page (host_tagpage_test.c). Here the ARM library
 * itself, with the keys as the player brings them, on a folder that stands for the stick. taglist_again: power on with a list on the
 * stick, one of its two files damaged.
 */
#define TL_FILE MX_DIR "/ExtendRR_LOG/taglist.txt"
#define TL_COPY MX_DIR "/ExtendRR_LOG/taglist-copy.txt"
#define TL(cmd) (system(cmd) == 0)
#define TRACK_ 0x420bu
#define LIST_ 0x0209u
/* the file as taglist_text.c writes it, with Charlie and Alpha */
static uint32_t tl_sum(const char *p, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ (uint8_t)*p++) * 16777619u; return h; }
static void tl_write(void)
{
    static const struct { int id; const char *title; } SONG[2] = { { 103, "Charlie" }, { 101, "Alpha" } }; char all[900]; size_t at;
    system("mkdir -p " MX_DIR "/ExtendRR_LOG");
    at = (size_t)sprintf(all, "ExtendRR TAG LIST 1 12345678 7\n# made by the bench\n");
    for (int i = 0; i < 2; i++) {
        char l[200], f[40]; snprintf(f, sizeof f, "%s.mp3", SONG[i].title);
        const int n = snprintf(l, sizeof l, "USB1\t%d\t%08x\t300\t1260\t8A\t%s\tSome Artist", SONG[i].id, (unsigned)tl_sum(f, strlen(f)), SONG[i].title);
        at += (size_t)sprintf(all + at, "%08x\t%s\n", (unsigned)tl_sum(l, (size_t)n), l);
    }
    at += (size_t)sprintf(all + at, "END 2 %08x\n", (unsigned)tl_sum(all, at));
    FILE *f = fopen(TL_COPY, "wb"); fwrite(all, 1, at, f); fclose(f); f = fopen(TL_FILE, "wb"); fwrite(all, 1, at / 2, f); fclose(f);
}
static int tl_power(int nr)
{
    int oc;
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 99; }
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)"), "TL1 the stick is read: 11 tracks"); usleep(700000);
    if (nr == 0) {
        MCHECK(TL("! [ -e " TL_FILE " ]"), "TL2 nothing tagged: no file");
        oc = g_onkey_calls; mx_press(0x0208, 0); mx_press(0x4206, 0); mx_press(0x4206, 0); mx_mark(); mx_press(TRACK_, 0);
        MCHECK(mx_log("TAGLIST added: 1 songs") && g_onkey_calls == oc, "TL3 BROWSE, a stick, TRACK, TAG TRACK: tagged, the player hears nothing");
        MCHECK(mx_log("TAGLIST saved: 1 songs") && (usleep(200000), 1) && TL("cmp -s " TL_FILE " " TL_COPY " && grep -q '^END 1 ' " TL_FILE), "TL4 a second later it is on the stick, twice");
        mk_turn(1); mk_turn(1); mx_mark(); mx_press(TRACK_, 0); MCHECK(mx_log("TAGLIST added: 2 songs"), "TL5 another one");
        mk_turn(1); mx_mark(); sl_hold(TRACK_, 700); MCHECK(mx_log("UPNEXT added") && mx_quiet("TAGLIST added"), "TL6 held: UP NEXT, not the tag list");
        mx_mark(); mx_press(LIST_, 0); MCHECK(mx_log("BRW_VIEW level=3 .*cat=17 n=2 ") && g_onkey_calls == oc, "TL7 TAG LIST: the list, two songs");
        mx_mark(); mx_press(LIST_, 0); MCHECK(mx_log("BRW_VIEW level=3 .*cat=0 n=11 cur=3"), "TL8 once more: back where it was");
        mx_mark(); sl_hold(LIST_, 900); MCHECK(mx_log("BRW_VIEW level=3 .*cat=16 n=1 "), "TL9 held: UP NEXT"); mx_press(LIST_, 0); usleep(200000);
        mx_mark(); mk_key(0x4103, 1, 0, 0); mk_turn(1); mk_key(0x4103, 1, 2, 0); usleep(200000); MCHECK(mx_log("BRW_VIEW level=3 .*cat=17 n=2 cur=1") && mx_log("TAGLIST saved: 2 songs"), "TL10 SHIFT + turn on the page: the first song goes down, and that is saved");
        MCHECK(TL("test \"$(grep -c 'USB1' " TL_FILE ")\" = 2 && grep -v '^#' " TL_FILE " | sed -n 2p | grep -q Charlie"), "TL11 Charlie is the first one now");
    } else if (nr == 1) {
        MCHECK(mx_log("TAGLIST read: 0 here before, 2 came from the stick, 2 songs now"), "TL12 power on: the list is there again, although one of its files is cut off");
        mx_press(0x0208, 0); mx_mark(); mx_press(LIST_, 0); MCHECK(mx_log("BRW_VIEW level=3 .*cat=17 n=2 cur=0 .Charlie."), "TL13 in its order");
        mx_mark(); mx_press(0x4310, 1); MCHECK(mx_log("BRW_LOAD deck=1 USB1 track id 103 .Charlie."), "TL14 LOAD 1 loads from it");
        mx_mark(); mx_press(TRACK_, 0); MCHECK(mx_log("TAGLIST taken off: 1 songs") && mx_log("TAGLIST saved: 1 songs"), "TL15 TAG TRACK takes it off"); mx_press(0x0208, 0); usleep(600000);
        mx_deck(0, 105, 1, 12600, 6, 1); usleep(500000); oc = g_onkey_calls; mx_mark(); mx_press(TRACK_, 0); MCHECK(mx_log("TAGLIST added: 2 songs") && g_onkey_calls == oc && mx_log("TAGLIST saved: 2 songs"), "TL16 no list open: TAG TRACK tags the song on the deck");
        mx_mark(); mx_press(TRACK_, 0); MCHECK(mx_log("TAGLIST taken off: 1 songs"), "TL17 and takes it off again");
        mx_deck(1, 104, 1, 12400, 10, 1); W32(ACTIVE_DECK) = 2; mx_mark(); mx_press(TRACK_, 0); MCHECK(mx_log("TAGLIST added: 2 songs") && mx_log("TAGLIST saved: 2 songs") && TL("grep -q Delta " TL_FILE " && ! grep -q Echo " TL_FILE), "TL21 DECK 1/2 on deck 2: its song");
        mk_key(0x4103, 1, 0, 0); oc = g_onkey_calls; mx_mark(); mx_press(TRACK_, 0); mk_key(0x4103, 1, 2, 0); usleep(400000); MCHECK(g_onkey_calls >= oc + 2 && mx_quiet("TAGLIST"), "TL18 with SHIFT the key is the player's");
        mx_mark(); SETKEY("tag_list", "stock"); usleep(900000); oc = g_onkey_calls; mx_press(TRACK_, 0); MCHECK(g_onkey_calls == oc + 2 && mx_quiet("TAGLIST added"), "TL19 tag_list = stock: on the decks it is the player's");
    }
    MCHECK(TL("! ls " MX_DIR "/PIONEER | grep -qv '^rekordbox$' && test \"$(ls " MX_DIR "/ExtendRR_LOG | tr '\\n' ' ')\" = 'taglist-copy.txt taglist.txt '"), "TL20 nothing else was written on the stick");
    system("grep -E 'TAGLIST' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}
static void tl_player(void)                      /* the player on its PLAY screen, two empty decks, one stick; pagelights uses it too */
{
    static const uintptr_t P[] = { 0x1e2a000, 0x1e2f000, 0x1e29000, 0x138000, 0xee000, 0xb8000, 0x12e000, 0xeb000, UI_BROWSE & ~0xfffu,
                                    UI_CTRL & ~0xfffu, UI_MENU_SHOWN & ~0xfffu, UI_WINDOW & ~0xfffu, A_ACTIVE_DECK & ~0xfffu, ACTIVE_DECK & ~0xfffu };
    static const uint32_t KEYS[][2] = SK_PRESS_CODE, MODE[] = UI_MODE_CODE;
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) up_page(P[i]);
    for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) W32(KEYS[i][0]) = KEYS[i][1];
    for (unsigned i = 0; i < 3; i++) W32(A_UI_MODE + 4 * i) = MODE[i];
    W32(FLG_UI_EVENT) = 5; W32(UI_BROWSE) = 1; W32(UI_BROWSE + UIB_MENU) = 0;
    for (int k = 0; k < 6; k++) W32(CV_ENTRY(k)) = (uint32_t)k;
    W32(UI_WINDOW + 16) = CV_ENTRY(0); cv_screen(0, 0);              /* the player shows its PLAY screen, DECK 1/2 is on deck 1 */
    W32(A_ACTIVE_DECK) = ACTIVE_DECK_W0; W32(A_ACTIVE_DECK + 4) = ACTIVE_DECK_W1; W32(A_ACTIVE_DECK + 8) = ACTIVE_DECK_W2; W32(ACTIVE_DECK) = 1;
    static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                                     0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };       /* load by id: deck, mode and music_id at 0x138f00 */
    memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code);
    volatile uint32_t *got = (volatile uint32_t *)0x138f00; got[0] = 0xffffffffu;
    (void)got;
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox; echo x > " MX_DIR "/ExtendRR.txt"); mx_pdb(MX_N);
    mx_deck(0, 0, 0, 0, 6, 1); mx_deck(1, 0, 0, 0, 10, 1);
}
static int taglist_mode(const char *mode)
{
    const int again = !strcmp(mode, "taglist_again");
    tl_player();
    if (again) tl_write();
    SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nscreen_keys = extendrr\ntag_list = ours\nshift_help = off\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    return tl_power(again);
}
