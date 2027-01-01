/* harness_rest.c -- ExtendRR bench: the player's PLAY screen rests while it is covered (src/platform/stockrest.c), modes `rest` and
 * `rest_refused`. Uses harness_home.c's and harness_both.c's helpers, included before it.
 *
 * rs_gui is the player's screen task: 20 times a second the real steps round the hook (question, compare, branch, the window taken
 * away), with a drawing of ours in the place of the waveforms.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int rs_box, rs_asked, rs_drawn, rs_gone, rs_row, rs_stop, rs_late;      /* rs_row: pictures drawn since the last one without */
static int rs_check(void) { rs_asked++; return rs_box; }
static int rs_draw(void) { usleep(20000); rs_drawn++; rs_row++; W32(0x171ae70 + 0xb8) = 0x1234; return 0; }
static int rs_destroy(void *w) { if (w != (void *)0x1234) return 5; rs_gone++; rs_row = 0; return 0; }
static void *rs_gui(void *a)
{
    (void)a;
    while (!rs_stop) { ((void (*)(void))(uintptr_t)0x1f7050)(); usleep(30000); }
    return NULL;
}
static void rs_code(int refused)
{
    static const uint32_t W[][2] = { { 0x1f7050, 0xe92d4010 }, { 0x1f7054, 0xe30a4e70 }, { 0x1f7058, 0xe3404171 },      /* push {r4, lr}; r4 = 0x171ae70 */
        { 0x1f7060, 0xe3500000 }, { 0x1f7064, 0x1afffe9a }, { 0x1f70ac, 0xebf85d84 }, { 0x1f79bc, 0xe28600b8 }, { 0x1f7438, 0x0171ae70 },
        { 0x1f6ad4, 0xe59400b8 }, { 0x1f6ad8, 0xe3500000 }, { 0x1f6adc, 0x0a000003 }, { 0x1f6ae0, 0xebfd81f8 }, { 0x1f6ae4, 0xe3500000 }, { 0x1f6ae8, 0x059f3948 },
        { 0x1f6aec, 0x058300b8 }, { 0x1f6af0, 0xe8bd8010 },                                                              /* pop {r4, pc} */
        { 0xeec04, 0xe92d4038 }, { 0xeec38, 0xe1a00004 }, { 0xeec3c, 0xe8bd8038 } };
    static const uint32_t PAGES[] = { 0x1f6000, 0x1f7000, 0xee000, 0x157000, 0x171a000 };
    for (unsigned i = 0; i < sizeof PAGES / sizeof *PAGES; i++) { unsigned char is; if (mincore((void *)(uintptr_t)PAGES[i], 4096, &is)) map_page(PAGES[i]); }      /* one that is there keeps what it has */
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x1f705c) = 0xeb000000u | (((0xeec04 - 0x1f705c - 8) >> 2) & 0xffffff);
    W32(0x1f7068) = 0xeb000000u | (((0x1f7f00 - 0x1f7068 - 8) >> 2) & 0xffffff); W32(0x1f706c) = 0xea000000u | (((0x1f6af0 - 0x1f706c - 8) >> 2) & 0xffffff);
    stub(0x1f7f00, rs_draw); stub(0x1572c8, rs_destroy);
    W32(0xeec08) = 0xe59fc004; W32(0xeec0c) = 0xe12fff3c; W32(0xeec10) = 0xe8bd8038; W32(0xeec14) = (uint32_t)(uintptr_t)rs_check;      /* behind its first word: ours */
    if (refused) W32(0x1f7064) ^= 1;
    __builtin___clear_cache((char *)0x1f6000, (char *)0x1f8000); __builtin___clear_cache((char *)0xee000, (char *)0xef000); __builtin___clear_cache((char *)0x157000, (char *)0x158000);
}
static int rs_rests(void) { int n = rs_drawn, a = rs_asked; cv_play(500); return rs_drawn == n && rs_asked > a + 4; }
static int rs_draws(void) { int n = rs_drawn; cv_play(500); return rs_drawn > n + 4; }
static int rs_leaves(int ms)          /* waits until our picture is gone; how many whole ones the player has drawn by then */
{
    for (int i = 0; i < ms && cv_up(); i++) usleep(1000);
    return cv_up() ? -1 : rs_row;
}

static int rest_mode(int refused)
{
    pthread_t th; char say[120];
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)cv_getpos); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); rs_code(refused);
    cv_cfg("double", "browser = mods\nstock_covered = keep drawing\n");
    uint32_t site = W32(0x1f705c);
    pthread_create(&th, NULL, rs_gui, NULL);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500);
    CV(cv_up() && rs_draws() && W32(0x1f705c) == site, "RS1 KEEP DRAWING: covered, and the player draws on; its code is as it was");
    cv_cfg("double", "browser = mods\nstock_covered = rest\n"); cv_play(1500);
    if (refused) {
        CV(rs_draws() && W32(0x1f705c) == site && CV_LOG("STOCK_REST_REFUSED 0x1f7064 holds 1afffe9b, expected 1afffe9a"), "RS2 the player's code is another: refused with the address, it draws on");
        bs_hold(640); cv_play(1500); CV(!cv_up() && bs_off() == 1, "RS3 and the views come and go as ever");
        goto end;
    }
    CV(W32(0x1f705c) != site && rs_rests() && rs_gone == 1 && W32(0x171ae70 + 0xb8) == 0, "RS2 REST and covered: the waveforms are left out, their window is taken away once, the question is still asked");
    cv_menu(); cv_play(500); CV(rs_rests(), "RS3 the MODS menu over CDJ View: it rests on"); cv_back(); cv_play(400);
    sh_down(); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); int n = rs_leaves(1500); sh_up(); snprintf(say, sizeof say, "RS4 SHIFT + BACK: %d whole pictures before ours goes", n); CV(n >= 1, say); CV(rs_draws(), "RS5 and it draws on");
    cv_shift_browse(); cv_play(800); CV(cv_up() && rs_rests(), "RS6 the view again: it rests again");
    W32(MSG_STATUS) = 201; n = rs_leaves(1500); snprintf(say, sizeof say, "RS7 a warning: %d whole pictures before ours goes", n); CV(n >= 1, say); W32(MSG_STATUS) = 0; cv_play(1200); CV(cv_up() && rs_rests(), "RS8 it is over: ours is back, the player rests");
    hm_tap(0x0208); CV(!cv_up() && rs_draws(), "RS9 our song list, which leaves a part of its screen free: it draws"); hm_tap(0x0208); cv_play(800); CV(cv_up() && rs_rests(), "RS10 the list closed: it rests");
    bs_hold(640); n = rs_leaves(1500); snprintf(say, sizeof say, "RS11 both SHIFT keys: %d whole pictures before ours goes", n); CV(n >= 1 && bs_off() == 1, say); CV(rs_draws(), "RS12 all mods off: it draws");
    cv_play(4000); bs_hold(640); cv_play(4500); CV(cv_up() && rs_rests(), "RS13 and on again: it rests");
    cv_stall = 1; cv_play(200); n = rs_leaves(4000); snprintf(say, sizeof say, "RS14 the view's thread hangs: %d whole pictures before ours is taken away", n); CV(n >= 1, say); cv_stall = 0; cv_play(1500);
    CV(cv_up() && rs_rests(), "RS15 it goes on");
    cv_cfg("double", "browser = mods\nstock_covered = keep drawing\n"); cv_play(1200); CV(cv_up() && rs_draws(), "RS16 KEEP DRAWING: covered, and it draws");
    rs_box = 77; n = rs_gone; cv_play(300); int took = rs_gone; rs_box = 0; CV(took == n + 1 && rs_draws(), "RS17 a box of the player's own: its way is as it was");
end:
    rs_stop = 1; pthread_join(th, NULL);
    CV(sh_n("CRASH|SIGSEGV") == 0, "RS20 nothing crashed");
    system("grep -E 'STOCK_REST|BOTH_SHIFT|CDJVIEW_STALLED' /dev/shm/extendrr/extendrr.log | tail -24 | cut -c1-170");
    return fails != 0;
}
