/* harness_tempo.c -- ExtendRR bench: harness modes for custom tempo ranges (src/mods/tempo).
 * Included by harness.c just before main().
 *   tempo          tempo_ranges = 4,8,16,50: waits for the decks, goes live, what the player then sees
 *   tempo_live     the setting changes while the player runs: other ranges, a wait, a wait that is
 *                  called off, a bad value, back to the player's own
 *   tempo_off      no setting: every byte of the pages the module could touch stays stock
 *   tempo_bad      a setting that is not four rising numbers: the same, with one clear log line
 *   tempo_table    the step table is not stock: refused at the start, before anything is changed
 *   tempo_refused  compareBpm is not stock: the same
 *   tempo_late     a table word is changed by someone else while the module waits: refused, words kept
 *
 * The fake player here follows rr108.h's description: its Tempo code finds the table through the same
 * four literal words, so what it works out proves what the patch does.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef MCHECK
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#endif
#define TMLOG(pat) (system("grep -q -E -- \"" pat "\" /dev/shm/extendrr/extendrr.log") == 0)
#define TMRO "/dev/shm/extendrr/tm.raw"

typedef struct { int range, step; double inv; } tm_trow;
static const uint32_t TM_LIT[4] = { 0x8f340, 0x8f448, 0x8f5b0, 0x8f860 };
static const uint32_t TM_PAGES[] = { 0x8f000, 0x3c9000, 0x3c3000, 0x60000, 0x236000, 0x43000, 0x44000, 0x471000 };
#define TM_NP ((int)(sizeof TM_PAGES / sizeof *TM_PAGES))
static uint8_t tm_snap[8][4096];
static volatile int tm_playing[2], tm_synced[2], tm_row_[2] = { 0, 3 }, tm_tempo[2], tm_sets, tm_asked;
static volatile float tm_slider[2] = { 1.f, -0.5f };

/* the sum in Tempo::setSliderPosition / setRange, through the literal at `lit` */
static int tm_sum(uint32_t lit, int row, float slider)
{
    const tm_trow *t = (const tm_trow *)(uintptr_t)W32(lit) + row;
    int v = (int)((double)((float)t->range * slider) * t->inv * 100.0) * t->step;
    return v > 10000 ? 10000 : v < -10000 ? -10000 : v;
}
static int  tm_isplaying(void *dj, int ch) { tm_asked++; return ch == 0 || ch == 1 ? tm_playing[ch] : 0; }
static int  tm_isfree(void *dj, int ch) { return ch == 0 || ch == 1 ? !tm_synced[ch] : 0; }
static int  tm_getrange(void *dj, int ch) { return ch == 0 || ch == 1 ? tm_row_[ch] : -1; }
static void tm_setrange(void *dj, int ch, int row)
{ if (ch != 0 && ch != 1) return; tm_row_[ch] = row; tm_tempo[ch] = tm_sum(0x8f448, row, tm_slider[ch]); tm_sets++; }

/* StatWatcher: +12, +16 = the decks' records, range number at record +0x21 */
static uint8_t tm_rec[2][64]; static uint32_t tm_watch[8];
static int tm_uirange(void *w, int deck) { return ((uint8_t *)(uintptr_t)((uint32_t *)w)[deck ? 4 : 3])[0x21]; }
/* BpmSync: +0x34 -> QuantizedBpm {+0x18 count, +0x20 uint16 pairs} */
static uint16_t tm_bpm[4][2]; static uint32_t tm_qb[16], tm_bs[16]; static volatile int tm_cmp_calls;
static int tm_compare(const void *s, const int *i, const uint8_t *which, const double *m)
{
    tm_cmp_calls++;
    if (*m < 0 || *i < 0 || *i >= (int)tm_qb[6] || !tm_bpm[*i][*which]) return -1;
    double t = tm_bpm[*i][*which];
    return !(0.94 * t > *m) && 1.06 * t >= *m ? 4 : !(0.9 * t > *m) && 1.1 * t >= *m ? 3 : !(0.84 * t > *m) && 1.16 * t >= *m ? 2 : t + t >= *m ? 1 : 0;
}
static int tm_ask(int i, int which, double m)
{ uint8_t w = (uint8_t)which; return ((int (*)(const void *, const int *, const uint8_t *, const double *))(uintptr_t)0x6077c)(tm_bs, &i, &w, &m); }
static int tm_ui(int deck) { return ((int (*)(void *, int))(uintptr_t)0x236a30)(tm_watch, deck); }

/* two stock instructions, then on to fn with r0-r3 as they came */
static void tm_code(uint32_t a, uint32_t w0, uint32_t w1, void *fn)
{ W32(a) = w0; W32(a + 4) = w1; stub(a + 8, fn); __builtin___clear_cache((char *)(uintptr_t)a, (char *)(uintptr_t)a + 16); }
static void tm_words(uint32_t a, const uint32_t *w, int n) { while (n--) { W32(a) = *w++; a += 4; } }
static void tm_engine(void)
{
    static const uint32_t TBL[16] = { 6, 2, 0, 0x3fe00000, 10, 5, 0x9999999a, 0x3fc99999, 16, 5, 0x9999999a, 0x3fc99999, 100, 50, 0x47ae147b, 0x3f947ae1 };
    static const uint32_t UI[4] = { 6, 10, 16, 100 }, LIM[4] = { 3, 3, 2, 1 };
    for (int i = 0; i < TM_NP; i++) if (TM_PAGES[i] != 0x3c3000) map_page(TM_PAGES[i]);
    tm_words(0x3c9f00, TBL, 16); tm_words(0x471470, UI, 4); tm_words(0x3c32b8, LIM, 4);
    for (int i = 0; i < 4; i++) W32(TM_LIT[i]) = 0x3c9f00;
    W32(0x8f240) = 0xe59f10f8; W32(0x8f364) = 0xe59f20dc; W32(0x8f494) = 0xe59f4114; W32(0x8f73c) = 0xe59f311c;
    tm_code(0x236a30, 0xe590300c, 0xe3530000, tm_uirange);
    tm_code(0x6077c, 0xedd30b00, 0xeef50bc0, tm_compare);
    W32(0x60790) = 0xe5902034; W32(0x607a8) = 0xe5921018; W32(0x607b4) = 0xe5922020;
    static const struct { uint32_t a; void *f; } G[4] = { { 0x44198, tm_getrange }, { 0x44248, tm_isfree }, { 0x439e0, tm_isplaying }, { 0x440e0, tm_setrange } };
    for (int i = 0; i < 4; i++) { stub(G[i].a, G[i].f); W32(G[i].a + 8) = i < 3 ? 0xe59f4090u : 0xe59f6098u; W32(G[i].a + 12) = i < 3 ? 0xe5940000u : 0xe1a04002u; }
    for (int d = 0; d < 2; d++) { tm_watch[3 + d] = (uint32_t)(uintptr_t)tm_rec[d]; tm_rec[d][0x21] = (uint8_t)UI[tm_row_[d]]; tm_setrange(0, d, tm_row_[d]); }
    tm_sets = 0;
    tm_bpm[0][0] = 125; tm_bpm[0][1] = 100; tm_bpm[1][0] = 0; tm_qb[6] = 2; tm_qb[8] = (uint32_t)(uintptr_t)tm_bpm; tm_bs[13] = (uint32_t)(uintptr_t)tm_qb;
    for (int i = 0; i < TM_NP; i++) memcpy(tm_snap[i], (void *)(uintptr_t)TM_PAGES[i], 4096);
}
/* pages that differ from the snapshot, as a bit mask */
static int tm_changed(void)
{ int m = 0; for (int i = 0; i < TM_NP; i++) if (memcmp(tm_snap[i], (void *)(uintptr_t)TM_PAGES[i], 4096)) { m |= 1 << i; printf("     page 0x%x differs\n", TM_PAGES[i]); } return m; }

/* a deck thread that keeps working out tempos while the table changes: old rows or new rows, never a mix */
static volatile int tm_run, tm_mix, tm_seen_new, tm_seen_old;
static void *tm_hammer(void *a)
{
    static const int OLD[4] = { 600, 1000, 1600, 10000 }, NEW[4] = { 400, 800, 1600, 5000 }, NEXT[4] = { 300, 600, 1000, 1600 };
    for (int i = 0; tm_run; i++) {
        int row = i & 3, v = tm_sum(TM_LIT[(i >> 2) & 3], row, 1.f);
        if (v != OLD[row] && v != NEW[row] && v != NEXT[row]) tm_mix++;
        if (row == 3) { if (v == 10000) tm_seen_old = 1; else tm_seen_new = 1; }
    }
    return NULL;
}
/* the four words name one table with these ranges; 6,10,16,100 must be the player's own table */
static int tm_rows(int a, int b, int c, int d)
{
    uint32_t t = W32(TM_LIT[0]); const tm_trow *r = (const tm_trow *)(uintptr_t)t;
    for (int i = 1; i < 4; i++) if (W32(TM_LIT[i]) != t) return 0;
    return (t == 0x3c9f00) == (a == 6) && r[0].range == a && r[1].range == b && r[2].range == c && r[3].range == d;
}
/* what the UI gets for the four rows it knows as 6, 10, 16, 100 */
static int tm_uis(int a, int b, int c, int d)
{
    static const int NAME[4] = { 6, 10, 16, 100 }; int w[4] = { a, b, c, d }, ok = 1; uint8_t was = tm_rec[1][0x21];
    for (int i = 0; i < 4; i++) { tm_rec[1][0x21] = (uint8_t)NAME[i]; if (tm_ui(1) != w[i]) ok = 0; }
    tm_rec[1][0x21] = was; return ok;
}
static int tm_lines(const char *what)
{ char c[200]; snprintf(c, sizeof c, "exit $(grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log)", what); return WEXITSTATUS(system(c)); }
static int tm_result(void)
{
    system("grep -E 'TEMPO|MODULE tempo' /dev/shm/extendrr/extendrr.log");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int tempo_mode(const char *mode)
{
    #define TMCFG "rrfx = on\nbrowse = off\nmenu_dump = " TMRO "\n"
    #define TMLOAD(s) do { SETCFG(TMCFG s); if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; } usleep(700000); } while (0)
    #define TMSET(s) do { SETCFG(TMCFG s); usleep(800000); } while (0)
    tm_engine();
    if (!strcmp(mode, "tempo_off")) {
        TMLOAD(""); usleep(500000);
        MCHECK(tm_changed() == 0, "O1 no tempo_ranges line: every byte of the pages the module could touch is stock");
        MCHECK(TMLOG("MODULE tempo_ranges READY") && !TMLOG("TEMPO_") && TMLOG("CORE_READY") && TMLOG("MODULE rrfx ON"), "O2 the module is ready and says nothing; the others run");
        MCHECK(tm_sets == 0 && tm_asked == 0 && tm_ui(0) == 6 && tm_ui(1) == 100, "O3 no engine call; the UI reads 6 and 100 as before");
        TMSET("tempo_ranges = off\n");
        MCHECK(tm_changed() == 0 && tm_asked == 0 && !TMLOG("TEMPO_"), "O4 tempo_ranges = off: the same");
        return tm_result();
    }
    if (!strcmp(mode, "tempo_bad")) {
        TMLOAD("tempo_ranges = 8,4,16,50\n"); usleep(700000);
        MCHECK(tm_changed() == 0 && tm_sets == 0 && tm_asked == 0, "B1 tempo_ranges = 8,4,16,50: every byte stays stock, no engine call");
        MCHECK(TMLOG("TEMPO_REFUSED tempo_ranges = 8,4,16,50: each must be larger than the one before.*In force stays 6,10,16,WIDE") && tm_lines("TEMPO_") == 1, "B2 one clear line says why, once");
        MCHECK(TMLOG("CORE_READY") && TMLOG("MODULE rrfx ON"), "B3 the other modules run");
        return tm_result();
    }
    if (!strcmp(mode, "tempo_table") || !strcmp(mode, "tempo_refused")) {
        int hook = !strcmp(mode, "tempo_refused");
        if (hook) W32(0x60780) = 0xeef50bc1u; else W32(0x3c9f24) = 10;      /* compareBpm's second word / the 16 % row's step */
        memcpy(tm_snap[hook ? 3 : 1], (void *)(uintptr_t)(hook ? 0x60000 : 0x3c9000), 4096);
        TMLOAD("tempo_ranges = 4,8,16,50\n");
        MCHECK(hook ? TMLOG("TEMPO_REFUSED not stock: 0x60780 holds eef50bc1, expected eef50bc0") : TMLOG("TEMPO_REFUSED not stock: 0x3c9f24 holds 0000000a, expected 00000005"), "R1 one word is not stock: the log names it");
        MCHECK(TMLOG("MODULE tempo_ranges REFUSED") && !TMLOG("HOOKED 0x236a30"), "R1 refused at the start, before any hook");
        MCHECK(tm_changed() == 0 && tm_sets == 0, "R2 every byte is as it was before the load, no engine call");
        MCHECK(tm_ui(0) == 6 && tm_ui(1) == 100 && TMLOG("CORE_READY") && TMLOG("MODULE rrfx ON"), "R3 the UI reads 6 and 100 as before; the other modules run");
        return tm_result();
    }
    if (!strcmp(mode, "tempo_late")) {
        tm_playing[1] = 1;
        TMLOAD("tempo_ranges = 4,8,16,50\n");
        W32(0x8f5b0) = 0x3c9f10;                 /* someone else's change while we wait */
        memcpy(tm_snap[0], (void *)0x8f000, 4096);
        tm_playing[1] = 0; usleep(700000);
        MCHECK(TMLOG("TEMPO_REFUSED Tempo::updateRange table: 0x8f5b0 holds 003c9f10") && TMLOG("TEMPO_REFUSED not set. In force stays 6,10,16,WIDE"), "L1 one of the four words changed while waiting: refused");
        MCHECK(tm_changed() == 0 && tm_sets == 0, "L2 no hook, none of the four words touched, no tempo worked out");
        MCHECK(tm_lines("TEMPO_REFUSED") == 2, "L3 it does not try again");
        return tm_result();
    }
    if (!strcmp(mode, "tempo_live")) {
        pthread_t h; uint32_t t1, t2;
        tm_run = 1; pthread_create(&h, NULL, tm_hammer, NULL);
        TMLOAD("");
        TMSET("tempo_ranges = 4,8,16,50\n"); t1 = W32(TM_LIT[0]);
        MCHECK(tm_rows(4, 8, 16, 50) && tm_sets == 2 && tm_tempo[0] == 400 && tm_tempo[1] == -2500 && tm_uis(4, 8, 16, 50) && !TMLOG("TEMPO_WAIT"), "V1 off to 4,8,16,50 with both decks stopped: at once, tempos worked out anew (+4.00, -25.00)");
        TMSET("tempo_ranges = 3,6,10,16\n"); t2 = W32(TM_LIT[0]);
        MCHECK(tm_rows(3, 6, 10, 16) && t2 != t1 && tm_sets == 4 && tm_tempo[0] == 300 && tm_tempo[1] == -800 && tm_uis(3, 6, 10, 16), "V2 to 3,6,10,16: the other table, +3.00 and -8.00");
        MCHECK(tm_ask(0, 0, 128) == 4 && tm_ask(0, 0, 132) == 3 && tm_ask(0, 0, 137) == 2 && tm_ask(0, 0, 144) == 1 && tm_ask(0, 0, 150) == 0, "V2 SYNC goes by 3,6,10,16");
        tm_playing[0] = 1; TMSET("tempo_ranges = 4,8,16,50\n"); usleep(400000);
        MCHECK(tm_rows(3, 6, 10, 16) && W32(TM_LIT[0]) == t2 && tm_sets == 4 && tm_uis(3, 6, 10, 16) && tm_lines("TEMPO_WAIT for 4,8,16,50: deck 1") == 1, "V3 a change while deck 1 plays: nothing changes, one TEMPO_WAIT line");
        TMSET("tempo_ranges = 3,6,10,16\n"); tm_playing[0] = 0; usleep(700000);
        MCHECK(W32(TM_LIT[0]) == t2 && tm_sets == 4 && TMLOG("TEMPO_KEPT 3,6,10,16"), "V4 chosen back while waiting: the wait is over, the decks stop and nothing changes");
        TMSET("tempo_ranges = 9,9,9,9\n");
        MCHECK(W32(TM_LIT[0]) == t2 && tm_sets == 4 && tm_lines("TEMPO_REFUSED") == 1 && TMLOG("TEMPO_REFUSED tempo_ranges = 9,9,9,9: .*In force stays 3,6,10,16"), "V5 a bad value while good ones are in force: one line, they stay");
        tm_synced[1] = 1; TMSET("tempo_ranges = off\n");
        MCHECK(tm_rows(3, 6, 10, 16) && tm_sets == 4 && TMLOG("TEMPO_WAIT for 6,10,16,WIDE .the player's own.: deck 2"), "V6 off while deck 2 has a SYNC tempo: waits too");
        tm_synced[1] = 0; usleep(700000); tm_run = 0; pthread_join(h, NULL);
        MCHECK(tm_rows(6, 10, 16, 100) && !memcmp(tm_snap[0], (void *)0x8f000, 4096) && !memcmp(tm_snap[1], (void *)0x3c9000, 4096), "V7 off: the four words and the player's table are stock, byte for byte");
        MCHECK(tm_sets == 6 && tm_tempo[0] == 600 && tm_tempo[1] == -5000, "V7 both tempos are what they were before the first change: +6.00, -50.00");
        int same = tm_uis(6, 10, 16, 100);
        for (int m = 0; m < 300; m++) for (int k = 0; k < 2; k++) { int i = 0; uint8_t w = (uint8_t)k; double d = m; if (tm_ask(0, k, m) != tm_compare(tm_bs, &i, &w, &d)) same = 0; }
        MCHECK(same && tm_ask(1, 0, 107) == -1, "V7 both hooks hand on the player's own answers");
        int h0 = tm_lines("HOOKED 0x(236a30|6077c)"); TMSET("tempo_ranges = 3,6,10,16\n");
        MCHECK(tm_rows(3, 6, 10, 16) && W32(TM_LIT[0]) == t1 && h0 == 2 && tm_lines("HOOKED 0x(236a30|6077c)") == 2, "V8 on again: the first table's turn, the hooks went in once");
        TMSET(""); MCHECK(tm_rows(6, 10, 16, 100) && tm_uis(6, 10, 16, 100), "V8 the line taken out: the player's own again");
        MCHECK(!tm_mix && tm_seen_old && tm_seen_new, "V9 a thread that worked out tempos all along never saw a mix");
        return tm_result();
    }

    /* tempo */
    struct stat st; pthread_t th;
    unlink(TMRO);
    tm_playing[0] = 1; tm_run = 1; pthread_create(&th, NULL, tm_hammer, NULL);
    TMLOAD("tempo_ranges = 4, 8,16,50\n");
    MCHECK(TMLOG("TEMPO_WAIT for 4,8,16,50: deck 1 ") && !TMLOG("TEMPO_SET") && tm_changed() == 0 && tm_sets == 0, "P2 4,8,16,50 read, deck 1 plays: no hook and no word yet, every byte is stock");
    MCHECK(stat(TMRO, &st) == 0 && st.st_size == 104 * 28 * 2, "P2 RNG WAIT on the menu plane (104 x 28)");
    tm_playing[0] = 0; tm_synced[1] = 1; usleep(700000);
    MCHECK(!TMLOG("TEMPO_SET") && tm_sets == 0, "P3 deck 1 stopped, deck 2 has a SYNC tempo: still waiting");
    MCHECK(tm_lines("TEMPO_WAIT for 4,8,16,50: deck 1 plays") == 1 && tm_lines("TEMPO_WAIT for 4,8,16,50: deck 2 still has a tempo from SYNC") == 1, "P3 each reason to wait is logged once");
    MCHECK(tm_tempo[0] == 600 && tm_tempo[1] == -5000, "P3 tempos so far: deck 1 +6.00 (slider at the end), deck 2 -50.00 (WIDE, slider half way)");
    tm_synced[1] = 0; usleep(700000);
    tm_run = 0; pthread_join(th, NULL);
    MCHECK(TMLOG("TEMPO_SET ranges 4,8,16,50"), "P4 both decks stopped and free: set");
    uint32_t t = W32(TM_LIT[0]); const tm_trow *r = (const tm_trow *)(uintptr_t)t;
    MCHECK(t != 0x3c9f00 && !(t & 7) && W32(TM_LIT[1]) == t && W32(TM_LIT[2]) == t && W32(TM_LIT[3]) == t, "P5 all four words hold the address of one new table");
    MCHECK(r[0].range == 4 && r[0].step == 2 && r[0].inv == 0.5 && r[1].range == 8 && r[1].step == 5 && r[1].inv == 0.2 &&
           r[2].range == 16 && r[2].step == 5 && r[2].inv == 0.2 && r[3].range == 50 && r[3].step == 20 && r[3].inv == 0.05, "P5 the new table reads back: 4/0.02, 8/0.05, 16/0.05, 50/0.20");
    int ch = tm_changed(), other = 0;
    for (int i = 0; i < 1024; i++) { uint32_t a = 0x8f000 + 4 * (uint32_t)i; if (W32(a) != ((uint32_t *)tm_snap[0])[i] && a != TM_LIT[0] && a != TM_LIT[1] && a != TM_LIT[2] && a != TM_LIT[3]) other++; }
    MCHECK(ch == (1 | 1 << 3 | 1 << 4) && !other, "P6 only the four words, and the first word of the two hooked functions, changed: the player's table, row names and engine calls are stock");
    other = 0;
    for (int i = 0; i < 1024; i++) {
        if (W32(0x60000 + 4 * i) != ((uint32_t *)tm_snap[3])[i] && 0x60000 + 4 * i != 0x6077c) other++;
        if (W32(0x236000 + 4 * i) != ((uint32_t *)tm_snap[4])[i] && 0x236000 + 4 * i != 0x236a30) other++;
    }
    MCHECK(!other, "P6 one word each in compareBpm and getPlayTempoRange");
    MCHECK(tm_sets == 2 && tm_row_[0] == 0 && tm_row_[1] == 3 && tm_tempo[0] == 400 && tm_tempo[1] == -2500, "P7 both decks keep their row and are worked out anew at once: +4.00 and -25.00, no jump later");
    MCHECK(!tm_mix && tm_seen_old && tm_seen_new, "P8 a thread that worked out tempos all along saw old rows, then new rows, never a mix");
    static const int WANT[4] = { 400, 800, 1600, 5000 }, NAME[4] = { 6, 10, 16, 100 }, NUM[4] = { 4, 8, 16, 50 };
    int ok = 1, ui = 1;
    for (int row = 0; row < 4; row++) {
        for (int l = 0; l < 4; l++) if (tm_sum(TM_LIT[l], row, 1.f) != WANT[row] || tm_sum(TM_LIT[l], row, -1.f) != -WANT[row] || tm_sum(TM_LIT[l], row, 0.f)) ok = 0;
        tm_rec[1][0x21] = (uint8_t)NAME[row]; if (tm_ui(1) != NUM[row]) ui = 0;
    }
    MCHECK(ok, "P9 every row through every one of the four functions: the slider's ends give the range, the centre 0");
    MCHECK(ui, "P10 the UI gets 4, 8, 16, 50 for the rows it knows as 6, 10, 16, 100");
    tm_rec[1][0x21] = 0; MCHECK(tm_ui(1) == 0, "P10 0 (no deck) stays 0");
    MCHECK(tm_ask(0, 0, 129) == 4 && tm_ask(0, 0, 131) == 3 && tm_ask(0, 0, 140) == 2 && tm_ask(0, 0, 180) == 1 && tm_ask(0, 0, 190) == 0, "P11 SYNC, track 125: master 129 needs 4 %, 131 8 %, 140 16 %, 180 50 %, 190 is out of range");
    MCHECK(tm_ask(0, 1, 107) == 3 && tm_ask(1, 0, 107) == -1 && tm_ask(5, 0, 107) == -1 && tm_ask(0, 0, -1) == -1, "P11 the other BPM of the pair is used when asked for; unknown stays unknown");
    /* the readout: only for a change, and only after the first look */
    MCHECK(tm_ui(0) == 4 && tm_ui(0) == 4, "P12 deck 1 looked at"); usleep(1900000); unlink(TMRO);
    for (int i = 0; i < 20; i++) tm_ui(0);
    usleep(400000); MCHECK(stat(TMRO, &st) != 0, "P12 no change: no readout");
    tm_rec[0][0x21] = 10; tm_ui(0); usleep(400000);
    MCHECK(stat(TMRO, &st) == 0 && st.st_size == 104 * 28 * 2, "P12 RANGE pressed: a readout (104 x 28) on the menu plane");
    system("cp " TMRO " ./tempo_readout.raw");
    MCHECK(TMLOG("CORE_READY") && TMLOG("MODULE rrfx ON"), "P13 the other modules run");
    return tm_result();
}
