/* harness_playerset.c -- ExtendRR bench: harness modes `playerset`, `playerset_refused` and `playerset_refused2`
 * (src/mods/menu/playerset.c, the page Player settings of the MODS menu). Included by harness.c after harness_acue.c, whose table of settings it makes longer.
 *
 * Stand-ins: the player's settings table with the thirteen rows in it, their setters behind the words that lead to them, and the
 * function for the brightness. Everything is done with the rows themselves, by the menu's keys.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define PSM_N 17
static const int PSM_ID[PSM_N] = { 12, 96, 98, 99, 101, 105, 128, 132, 145, 100, 103, 129, 130, 146, 160, 0x10000001, 0x10000002 };      /* as the rows here; psm_table is in the order of the ids */
static int psm_at[PSM_N];                        /* where in the table */
static uint32_t psm_table[PSM_N * 35];
static volatile int psm_n[PSM_N], psm_light;     /* calls by entry; what the light was set to */
#define PSM_V(e) psm_table[psm_at[e] * 35 + 34]
static void psm_put(int e, uint32_t v) { psm_n[e]++; PSM_V(e) = v; }
static void psm_lock(uint32_t w, int n)   { (void)w; psm_put(1, n == 1 ? 17 : 16); }
static void psm_quant(uint32_t w, int n)  { (void)w; psm_put(2, n >= 0 && n <= 3 ? 51 - n : 51); }
static void psm_hot(uint32_t w, int n)    { (void)w; psm_put(3, n == 0 ? 64 : n == 1 ? 66 : 65); }
static void psm_level(uint32_t w, int n)  { (void)w; psm_put(4, n >= 0 && n <= 7 ? (uint32_t)(-78 + 6 * n) : 1); }
static void psm_auto(uint32_t w, int n)   { (void)w; psm_put(5, n == 1 ? 145 : 144); }
static void psm_eq(uint32_t w, int n)     { (void)w; psm_put(6, n == 1 ? 161 : 160); }
static void psm_phones(uint32_t w, int n) { (void)w; psm_put(7, n ? 193 : 192); }
static void psm_cuecolor(uint32_t w, int n)  { (void)w; psm_put(9, n == 1 ? 81 : 80); }
static void psm_onair(uint32_t w, int n)     { (void)w; psm_put(10, n ? 113 : 112); }
static void psm_fader(uint32_t w, int n)     { (void)w; psm_put(11, n >= 0 && n <= 2 ? 176 + n : 177); }
static void psm_att(uint32_t w, int n)       { (void)w; psm_put(12, n == 0 ? (uint32_t)-12 : n == 1 ? (uint32_t)-6 : 0); }
static void psm_saver(uint32_t w, int n)     { (void)w; psm_put(13, n ? 225 : 224); }
static void psm_standby(uint32_t w, int n)   { (void)w; psm_put(14, n ? 241 : 240); }
static void psm_bright(int n)             { psm_light = n; psm_put(8, (uint32_t)n); }
static void psm_standins(void)
{
    static const uint32_t W[][2] = { PS_CODE }, UI[][2] = { { 0xdfe04, 0x238e90 }, { 0xdfd6c, 0x238740 }, { 0xdfd20, 0x238394 }, { 0xdfc88, 0x237c5c }, { 0xdffcc, 0x23a488 }, { 0xe00fc, 0x23b32c }, { 0xe01e0, 0x23be50 } };
    static const uint32_t HEAD[] = { 0xe59f301c, 0xe1a01000, 0xe5933000, 0xe3530000, 0x012fff1e, 0xe5930038, 0xe3500000, 0x012fff1e };      /* as UiSetUtilAutoPlayMode begins */
    static void (*const F[])(uint32_t, int) = { psm_level, psm_hot, psm_quant, psm_lock, psm_eq, psm_phones };
    static const uint32_t W2[][2] = { PS_CODE2 }, UI2[][2] = { { 0xdfdb8, 0x238ae4 }, { 0xdfe9c, 0x2395e4 }, { 0xe0018, 0x23a828 }, { 0xe0064, 0x23abd4 }, { 0xe022c, 0x23c1f0 }, { 0xe0278, 0x23c5a8 } };
    static void (*const F2[])(uint32_t, int) = { psm_cuecolor, psm_onair, psm_fader, psm_att, psm_saver, psm_standby };
    ac_standins();
    for (unsigned i = 0; i < sizeof W2 / sizeof *W2; i++) up_page(W2[i][0]);
    for (unsigned i = 0; i < sizeof UI2 / sizeof *UI2; i++) memcpy((void *)(uintptr_t)UI2[i][0], HEAD, sizeof HEAD);
    for (unsigned i = 0; i < sizeof W2 / sizeof *W2; i++) W32(W2[i][0]) = W2[i][1];
    for (unsigned i = 0; i < sizeof F2 / sizeof *F2; i++) { W32(UI2[i][1]) = 0xe59ff040u; W32(UI2[i][1] + 0x48) = (uint32_t)(uintptr_t)F2[i]; }      /* ldr pc, 0x48 further on: the word behind it is one of the checked ones */
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!i || (W[i][0] ^ W[i - 1][0]) >> 12) up_page(W[i][0]);
    for (unsigned i = 0; i < sizeof UI / sizeof *UI; i++) memcpy((void *)(uintptr_t)UI[i][0], HEAD, sizeof HEAD);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) stub(UI[i][1], F[i]);
    stub(0x136eb4, psm_bright);
    W32(0x239d68) = (uint32_t)(uintptr_t)psm_auto;
    static const uint32_t NEW[PSM_N] = { 7, 16, 51, 65, 1, 144, 160, 193, 3, 80, 113, 177, 0, 225, 241, 0, 0 };
    for (int e = 0; e < PSM_N; e++) { psm_at[e] = 0; for (int o = 0; o < PSM_N; o++) psm_at[e] += PSM_ID[o] < PSM_ID[e]; psm_table[psm_at[e] * 35] = (uint32_t)PSM_ID[e]; PSM_V(e) = NEW[e]; }
    ap_settings[0x164 / 4] = (uint32_t)(uintptr_t)psm_table; ap_settings[0x16c / 4] = PSM_N;
    __builtin___clear_cache((char *)0xdf000, (char *)0xe1000); __builtin___clear_cache((char *)0x237000, (char *)0x23d000);
}
static int psm_calls(void) { int n = 0; for (int e = 0; e < PSM_N; e++) n += psm_n[e]; return n; }
#define PSM_PAGE "Player settings"

static int playerset_mode(const char *mode)
{
    static const struct { const char *row, *was; int e, turns; const char *now; uint32_t v; } T[] = {
        { "Load lock", "OFF", 1, 0, "ON", 17 }, { "Quantize", "1 BEAT", 2, -2, "1/4 BEAT", 49 }, { "Hot cue load", "REKORDBOX", 3, 1, "ON", 66 },
        { "Auto cue level", "MEMORY", 4, -8, "-36 DB", (uint32_t)-36 }, { "EQ curve", "EQUALIZER", 6, 1, "ISOLATOR", 161 }, { "Headphones", "STEREO", 7, 1, "MONO SPLIT", 192 }, { "Brightness", "3", 8, 2, "5", 5 },
        { "Hot cue colours", "OFF", 9, 0, "ON", 81 }, { "On air display", "ON", 10, 0, "OFF", 112 }, { "Fader curve", "CURVE 2", 11, 1, "CURVE 3", 178 }, { "Master level", "0 DB", 12, -2, "-12 DB", (uint32_t)-12 },
        { "Stock screen saver", "ON", 13, 0, "OFF", 224 }, { "Power off by itself", "20 MIN", 14, -1, "NEVER", 240 } };
    enum { N1 = 7, NT = sizeof T / sizeof *T };
    int refused = !strcmp(mode, "playerset_refused"), said = 1, one = 1, held = 1, left = 1, back = 1;
    psm_standins();
    { void (*q)(int) = (void (*)(int))(uintptr_t)0xdfd20, (*b)(int) = (void (*)(int))(uintptr_t)0x136eb4; q(3); int v = (int)PSM_V(2); q(0); b(4); int l = psm_light; b(3);
      MCHECK(v == 48 && PSM_V(2) == 51 && l == 4 && PSM_V(8) == 3, "Q- bench: the player's setters work from their own first words on"); memset((void *)psm_n, 0, sizeof psm_n); }
    int second = !strcmp(mode, "playerset_refused2");
    if (refused) W32(0x23a49c) = 0x13a050a1;                      /* the EQ curve's setter stores something else */
    if (second) W32(0x23abd8) = 0xe3510003u;                      /* MASTER ATTENUATOR has more choices than are known */
    SETCFG("rrfx = on\nautoplay = on\nbrowse = off\nsplash = off\nmenu_style = professional\nmenu_dump = /dev/shm/extendrr/menu.raw\nstock_power_off = allow\n");      /* with BLOCK the row Auto power off is held off: harness_sleep.c SP2a */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    mk_open();
    if (refused) {
        for (unsigned i = 0; i < N1; i++) {
            int ok = mk_row(PSM_PAGE, T[i].row) && !strcmp(mr.val, "");
            if (ok) { mk_press(0x4206); ok = !mr.edit && !strcmp(mr.row, T[i].row); }      /* a push does nothing, the chooser does not open */
            if (!ok) printf("     %s: at %s, value '%s', chooser %d\n", T[i].row, mr.row, mr.val, mr.edit);
            said &= ok;
        }
        MCHECK(said && !psm_calls() && ALOG("AUTOPLAY_REFUSED page Player settings: the word at 0x23a49c is 13a050a1, not 13a050a0"), "Q1 one word is not stock: none of the seven rows can be used, no setter is called, the log names the word");
        MCHECK(mk_row(PSM_PAGE, "Autoplay") && !strcmp(mr.val, "OFF") && (mk_press(0x4206), usleep(150000), PSM_V(5) == 145), "Q2 the row Autoplay has its own check and works");
        MCHECK(ALOG("MODULE rrfx ON") && ALOG("CORE_READY"), "Q3 everything else runs");
        MCHECK(mk_row(PSM_PAGE, "Hot cue colours") && !strcmp(mr.val, "OFF") && (mk_press(0x4206), usleep(150000), PSM_V(9) == 81), "Q4 the other six have a check of their own and work");
    } else if (second) {
        for (unsigned i = N1; i < NT; i++) {
            int ok = mk_row(PSM_PAGE, T[i].row) && !strcmp(mr.val, "");
            if (ok) { mk_press(0x4206); ok = !mr.edit && !strcmp(mr.row, T[i].row); }
            if (!ok) printf("     %s: at %s, value '%s', chooser %d\n", T[i].row, mr.row, mr.val, mr.edit);
            said &= ok;
        }
        MCHECK(said && !psm_calls() && ALOG("AUTOPLAY_REFUSED page Player settings, second part: the word at 0x23abd8 is e3510003, not e3510001"), "Q1 one word of the second part is not stock: none of its six rows can be used, no setter is called, the log names the word");
        MCHECK(mk_row(PSM_PAGE, "Load lock") && !strcmp(mr.val, "OFF") && (mk_press(0x4206), usleep(150000), PSM_V(1) == 17), "Q2 the first seven rows work as before");
    } else {
        for (unsigned i = 0; i < NT; i++) {
            int e = T[i].e; uint32_t was = PSM_V(e);
            said &= mk_row(PSM_PAGE, T[i].row) && !strcmp(mr.val, T[i].was);
            if (!T[i].turns) { mk_press(0x4206); usleep(150000); mr_read(300); one &= psm_n[e] == 1 && PSM_V(e) == T[i].v; mk_press(0x4206); usleep(150000); back &= psm_n[e] == 2 && PSM_V(e) == was; psm_n[e] = 0; continue; }
            mk_press(0x4206); held &= mr.edit;
            for (int k = 0; k < abs(T[i].turns); k++) mk_turn(T[i].turns < 0 ? -1 : 1);
            usleep(100000); held &= !psm_n[e] && PSM_V(e) == was;              /* offered only */
            mk_press(0x4207); usleep(100000); left &= !psm_n[e] && PSM_V(e) == was && !mr.edit;      /* BACK */
            mk_press(0x4206); for (int k = 0; k < abs(T[i].turns); k++) mk_turn(T[i].turns < 0 ? -1 : 1);
            mk_press(0x4206); usleep(150000); mr_read(300);
            int ok = psm_n[e] == 1 && PSM_V(e) == T[i].v && !strcmp(mr.val, T[i].now);
            if (!ok) printf("     %s: %d calls, value %d, the row says %s\n", T[i].row, psm_n[e], (int)PSM_V(e), mr.val);
            one &= ok;
        }
        MCHECK(said, "Q1 the page Player settings: each row says what the player has");
        MCHECK(held, "Q2 while the knob turns through the choices the player is not asked for anything");
        MCHECK(left, "Q3 BACK leaves it as it was, no call");
        MCHECK(one && back, "Q4 a choice that is taken: one call of the player's own function, and the row says it. Load lock flips there and back");
        MCHECK(psm_light == 5, "Q5 brightness went through the function that changes the light");
        PSM_V(7) = 193; usleep(700000); mk_row(PSM_PAGE, "EQ curve"); mk_row(PSM_PAGE, "Headphones");
        MCHECK(!strcmp(mr.val, "STEREO"), "Q6 changed by the player itself while the page is open: the row follows");
        int n = psm_calls(); SETKEY("menu_style", "original"); mk_shut(); mk_open();
        MCHECK(!mk_row(PSM_PAGE, "Headphones") && psm_calls() == n, "Q7 the Original look does not have the page");
        MCHECK(ALOG("PLAYERSET EQUALIZER CURVE -> ISOLATOR: the player has it") && !ALOG("NOT taken"), "Q8 the log says each change");
    }
    mk_shut();
    system("grep -E 'PLAYERSET|AUTOPLAY_REFUSED' /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
