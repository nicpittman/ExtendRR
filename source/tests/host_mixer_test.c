/* host_mixer_test.c -- ExtendRR: host test of the channel EQ switch in src/mods/mixer/mixer.c (what it says it did).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The EQ's two table words, its tables and two deck isolators are stand-ins; each path is made to refuse in turn, and
 * what xrr_mixer_info says is compared with what the words hold. See tests/host.h.
 */
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif
#include "../src/mods/mixer/eqprof.c"            /* before host.h: they look into floats with the real uint32_t */
#undef WHY
#define PI PI_600
#include "../src/mods/mixer/eq600.c"
#undef PI
#undef WHY
#include "host.h"
static int t_mp_fail;
static int t_mprotect(void *a, size_t n, int prot) { (void)a; (void)n; (void)prot; return t_mp_fail ? -1 : 0; }
static uintptr_t t_lit[2] __attribute__((aligned(16384))), t_code[8];
static float t_tab[3 * EQP_FLOATS];              /* HIGH, MID, LOW */
#undef EQ_LIT_HI
#undef EQ_LIT_MIDLOW
#undef EQ_TAB_HI
#undef EQ_TAB_MID
#undef EQ_TAB_LOW
#undef EQ_VT_EXEC
#undef EQ_LD_MID1
#undef EQ_LD_MID2
#undef EQ_LD_HI1
#undef EQ_LD_HI2
#undef EQ_ADD_LOW1
#undef EQ_ADD_LOW2
#define EQ_LIT_HI     ((uintptr_t)&t_lit[0])
#define EQ_LIT_MIDLOW ((uintptr_t)&t_lit[1])
#define EQ_TAB_HI     ((uintptr_t)t_tab)
#define EQ_TAB_MID    ((uintptr_t)(t_tab + EQP_FLOATS))
#define EQ_TAB_LOW    ((uintptr_t)(t_tab + 2 * EQP_FLOATS))
#define EQ_VT_EXEC    ((uintptr_t)&t_code[0])
#define EQ_LD_MID1    ((uintptr_t)&t_code[1])
#define EQ_LD_MID2    ((uintptr_t)&t_code[2])
#define EQ_LD_HI1     ((uintptr_t)&t_code[3])
#define EQ_LD_HI2     ((uintptr_t)&t_code[4])
#define EQ_ADD_LOW1   ((uintptr_t)&t_code[5])
#define EQ_ADD_LOW2   ((uintptr_t)&t_code[6])
#define mprotect t_mprotect
#include "../src/mods/mixer/eqset.c"
#include "eqtwin_stub.h"
#undef word_is
#define word_is mixer_word_is                    /* both files have one of their own */
#include "../src/mods/mixer/mixer.c"
#undef mprotect
#include "../src/mods/setups/setups_eq.c"        /* what a profile keeps of it */
int playerset_now(int r) { (void)r; return 0; }
const char *xrr_eq_word(int s) { static const char *const W[] = { "STOCK", "+12 DB", "WIDE", "PRECISE", "SUB", "OWN" }; return W[s]; }
static const char *t_cfg[8];                     /* key, value, key, value */
int xrr_cfg(const char *k, char *o, size_t n) { for (int i = 0; i < 8 && t_cfg[i]; i += 2) if (!strcmp(k, t_cfg[i])) { snprintf(o, n, "%s", t_cfg[i + 1]); return 1; } return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return -1; }
void xrr_code_lock(void) {}
void xrr_code_note(uint32_t at, const char *what) { (void)at; (void)what; }
void xrr_code_unlock(void) {}
int xrr_onkey_install(void) { return -1; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { (void)f; }
void *xrr_dj(void) { return NULL; }
void xrr_say(const char *t) { (void)t; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int rrp_peek(uintptr_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }

static char t_iso[2][200], t_ch[2][200];
static void settle(void)                         /* the change has ended and its thread is gone */
{
    for (int i = 0; i < 2000; i++) { pthread_mutex_lock(&g_mx); int w = g_worker; pthread_mutex_unlock(&g_mx); if (!w) return; usleep(5000); }
}
static int set(int p) { int rc = xrr_mixer_set_eq(p); settle(); return rc; }
static void start(void)
{
    static const uintptr_t W[7] = { EQ_FN_EXEC, EQ_LD_MID1_W, EQ_LD_MID2_W, EQ_LD_HI1_W, EQ_LD_HI2_W, EQ_ADD_LOW_W, EQ_ADD_LOW_W };
    settle();
    memcpy(t_code, W, sizeof W); t_lit[0] = EQ_TAB_HI; t_lit[1] = EQ_TAB_MID; t_mp_fail = 0;
    for (int b = 0; b < 3; b++) for (int r = 0; r < 256; r++) eqp_row(b, EQP_PLAYER.band[b].f, EQP_PLAYER.band[b].q, r < 126 ? -26.0 * (126 - r) / 126 : r > 129 ? 6.0 * (r - 129) / 126 : 0, t_tab + b * EQP_FLOATS + 5 * r);
    for (int i = 0; i < 2; i++) { U32(t_iso[i], 0) = ISO_VPTR; U32(t_iso[i], ISO_GAINTAB) = ISO_TAB_STOCK; g_iso[i] = t_iso[i]; g_iso_ch[i] = t_ch[i]; U32(t_ch[i], EQK_CHANNEL) = (uint32_t)i; }
    g_iso_n = 2; g_running = g_iso_ok = 1; g_iso_on = 0; g_fx_ok = 0; if (eqset_init()) printf("  eqset_init refused\n");
    custom_from_file();
}
static int says(void) { int e = -9; xrr_mixer_info(&e, NULL); return e; }
static int is(const char *t) { return !strcmp(xrr_mixer_eq_name(), t); }
static int stock_words(void) { return t_lit[0] == EQ_TAB_HI && t_lit[1] == EQ_TAB_MID; }
static int eq(void) { return t_lit[0] == (uintptr_t)g_djm && t_lit[1] == (uintptr_t)(g_djm + EQP_FLOATS); }
static int iso(void) { return U32(t_iso[0], ISO_GAINTAB) == ours_iso() && U32(t_iso[1], ISO_GAINTAB) == ours_iso(); }

/* what a profile brings back: every number the two decks' EQ works with, and every one the page draws */
static void sound(float o[2][EQP_ALL])
{
    memcpy(o[0], (const void *)t_lit[0], EQP_FLOATS * 4); memcpy(o[0] + EQP_FLOATS, (const void *)t_lit[1], 2 * EQP_FLOATS * 4);
    if (!t_on) { memcpy(o[1], o[0], sizeof o[1]); return; }
    memcpy(o[1], (const void *)(uintptr_t)t_twin[1], EQP_FLOATS * 4); memcpy(o[1] + EQP_FLOATS, (const void *)(uintptr_t)t_twin[0], 2 * EQP_FLOATS * 4);
}
static void curves(float o[2][3][256][5]) { for (int d = 0; d < 2; d++) for (int b = 0; b < 3; b++) for (int r = 0; r < 256; r++) eqset_row(xrr_mixer_eq(d), xrr_mixer_eq_custom(d), b, r, o[d][b][r], NULL); }
static void profile_keeps(void)
{
    static float was[2][EQP_ALL], off[2][EQP_ALL], back[2][EQP_ALL], drawn[2][3][256][5], again[2][3][256][5];
    int k[EQC_N], o[EQC_N]; char t[SU_EQ_TEXT] = "";
    start(); eqc_start(0, k); k[EQC_LOW] = eqc_nearest(EQC_LOW, 180); k[EQC_HIGH] = eqc_nearest(EQC_HIGH, 2500); eqc_middle(k);
    xrr_mixer_set_eq_deck(1, EQP_CUSTOM, k); xrr_mixer_set_eq_deck(2, EQP_PRECISE_, NULL); settle(); sound(was); curves(drawn);
    int have = su_eq_text(su_eq_now(-1), t, sizeof t); eqc_start(3, o); xrr_mixer_set_eq_deck(EQ_BOTH, EQP_CUSTOM, o); set(EQP_STOCK); sound(off);
    CHECK(have && !strcmp(t, "own 180 2500 / precise") && stock_words() && !t_on && memcmp(off[0], was[0], sizeof *off) && memcmp(off[1], was[1], sizeof *off), "Q16 OWN 180-2500 on deck 1, PRECISE on deck 2, as a profile has it; then STOCK: other numbers on both decks");
    int rc = su_eq_put(su_eq_read(t)) == 0; settle(); sound(back); curves(again);
    CHECK(rc && is("CUSTOM / PRECISE") && t_on && !memcmp(xrr_mixer_eq_custom(0), k, sizeof k) && !memcmp(back, was, sizeof was) && !memcmp(again, drawn, sizeof drawn), "Q17 set from the profile: the numbers of both decks and of both curves are the same as before, to the bit");
}

int main(void)
{
    start(); CHECK(says() == 0 && stock_words() && !iso() && is("STOCK"), "F15 both stock: STOCK");
    CHECK(set(1) == 0 && says() == 1 && eq() && iso() && is("DJM600"), "F15 both switch: DJM600");
    CHECK(set(0) == 0 && says() == 0 && stock_words() && !iso(), "F15 and both go back: STOCK");

    U32(t_iso[1], ISO_GAINTAB) = 0x600000;
    CHECK(set(1) == -1 && eq() && !iso() && says() == 2 && is("DJM600 EQ"), "F15 an isolator refuses: only the EQ is DJM600, and that is what it says");
    CHECK(set(0) == 0 && says() == 0 && stock_words(), "F15 the EQ goes back: STOCK");
    start(); t_mp_fail = 1;
    CHECK(set(1) == -1 && stock_words() && iso() && says() == 3 && is("DJM600 ISO"), "F15 the EQ's words cannot be written: only the ISOLATOR is DJM600, and that is what it says");
    CHECK(xrr_mixer_eq(0) == EQP_DJM600 && xrr_mixer_eq(1) == EQP_DJM600, "Q0 and whoever asks for the style hears DJM600, not STOCK");
    CHECK(set(0) == 0 && says() == 0 && !iso() && xrr_mixer_eq(0) == EQP_STOCK, "F15 the ISOLATOR goes back: STOCK");
    start(); set(1); t_mp_fail = 1;
    CHECK(set(0) == -1 && eq() && !iso() && says() == 2, "F15 the EQ cannot be put back: it says so");
    start(); g_iso_ok = 0; CHECK(set(1) == 0 && says() == 2, "F15 the isolator part refused at the start: only the EQ");
    start(); SET(g_ok, 0); CHECK(set(1) == 0 && says() == 3, "F15 the EQ part refused at the start: only the ISOLATOR");
    CHECK(set(EQP_WIDE_) == -1 && says() == 3 && iso(), "Q1 without the EQ part no other profile: refused, the ISOLATOR stays as it was");
    g_iso_ok = 0; CHECK(says() == -1, "F15 both refused: not available");

    start(); set(1);
    CHECK(set(EQP_WIDE_) == 0 && says() == 4 && is("WIDE") && !iso() && !eq() && !stock_words(), "Q2 DJM600 to WIDE: the ISOLATOR goes back to stock, the EQ has tables of its own");
    int k[EQC_N]; eqc_start(1, k); k[EQC_LOW] = 0;
    CHECK(xrr_mixer_set_eq_deck(EQ_BOTH, EQP_WIDE_, k) == 0 && is("WIDE") && xrr_mixer_eq_custom(0)[EQC_LOW] != 0, "Q3 places of CUSTOM given with another style: not kept, WIDE counts");
    set(EQP_CUSTOM); float was = ((const float *)t_lit[1])[EQP_FLOATS]; xrr_mixer_set_eq_deck(EQ_BOTH, EQP_CUSTOM, k); settle();
    CHECK(is("CUSTOM") && ((const float *)t_lit[1])[EQP_FLOATS] != was && !memcmp(xrr_mixer_eq_custom(0), k, sizeof k) && !memcmp(xrr_mixer_eq_custom(1), k, sizeof k), "Q4 with CUSTOM they are heard and kept, on both decks");
    CHECK(xrr_mixer_set_eq(99) == -1 && xrr_mixer_set_eq(-1) == -1 && xrr_mixer_set_eq_deck(0, 1, NULL) == -1 && xrr_mixer_set_eq_deck(4, 1, NULL) == -1 && is("CUSTOM"), "Q5 a style or a deck that is none: nothing happens");
    CHECK(set(0) == 0 && stock_words() && says() == 0, "Q6 STOCK: both words the player's own");
    t_cfg[0] = "eq_from"; t_cfg[1] = "Precise"; t_cfg[2] = "eq_low"; t_cfg[3] = "91"; custom_from_file(); const int *c = xrr_mixer_eq_custom(1); int from = c[EQC_FROM], low = eqc_value(EQC_LOW, c[EQC_LOW]), high = eqc_value(EQC_HIGH, c[EQC_HIGH]);
    t_cfg[1] = "huge"; t_cfg[3] = "9x"; custom_from_file();
    CHECK(from == 2 && low == 90 && high == 3200 && c[EQC_FROM] == 0 && eqc_value(EQC_LOW, c[EQC_LOW]) == 250 && eqset_profile("Precise") == EQP_PRECISE_ && eqset_profile("loud") == -1, "Q7 ExtendRR.txt: words in any case; CUSTOM has the corners of its style where none is given; words that are none: as the player");
    memset(t_cfg, 0, sizeof t_cfg);

    start(); xrr_mixer_set_eq_deck(2, EQP_DJM600, NULL); settle();
    CHECK(stock_words() && t_on && t_twin[1] == (uintptr_t)g_djm && U32(t_iso[0], ISO_GAINTAB) == ISO_TAB_STOCK && U32(t_iso[1], ISO_GAINTAB) == ours_iso() && says() == 4 && is("STOCK / DJM600"), "Q8 DJM600 for deck 2 alone: its EQ and its ISOLATOR, deck 1 has neither");
    xrr_mixer_set_eq_deck(1, EQP_WIDE_, NULL); xrr_mixer_set_eq_deck(2, EQP_SUB_, NULL); settle();
    CHECK(is("WIDE / SUB") && !iso() && U32(t_iso[1], ISO_GAINTAB) == ISO_TAB_STOCK && says() == 4 && xrr_mixer_eq(0) == EQP_WIDE_ && xrr_mixer_eq(1) == EQP_SUB_, "Q9 another style for each: the name says both, the ISOLATOR is stock again");
    CHECK(set(1) == 0 && iso() && eq() && !t_on && says() == 1 && is("DJM600"), "Q10 the menu's row is for both decks: together again");
    set(0); t_can = 0; start();
    CHECK(xrr_mixer_set_eq_deck(2, EQP_DJM600, NULL) == -1 && says() == 0 && !iso() && U32(t_iso[1], ISO_GAINTAB) == ISO_TAB_STOCK && set(EQP_WIDE_) == 0 && is("WIDE"), "Q11 no copy: one deck alone is refused as a whole, both together as before"); t_can = 1;

    start(); xrr_mixer_set_eq_deck(1, EQP_WIDE_, NULL); eqc_start(2, k); k[EQC_LOW] = 3; xrr_mixer_set_eq_deck(2, EQP_CUSTOM, k); settle(); mixer_live(0);
    int off = xrr_mixer_set_eq_deck(2, EQP_SUB_, NULL) == -1 && xrr_mixer_set_eq(1) == -1; settle();
    CHECK(off && stock_words() && !t_on && !iso() && xrr_mixer_eq(0) == EQP_STOCK && xrr_mixer_eq(1) == EQP_STOCK, "Q12 all mods off with two styles: both decks stock, the player's routine, nothing can be changed");
    mixer_live(1); settle(); CHECK(is("WIDE / CUSTOM") && t_on && !memcmp(xrr_mixer_eq_custom(1), k, sizeof k), "Q13 and on again: each deck has its own back, CUSTOM's places too");
    set(EQP_DJM600); mixer_live(0); settle(); int st = xrr_mixer_info(NULL, NULL) == -1 && stock_words() && !iso(); mixer_live(1); settle(); CHECK(st && is("DJM600") && iso() && eq() && !t_on, "Q14 the same with DJM600 on both: the ISOLATOR as well, and no copy needed");
    mixer_live(0); settle(); mixer_live(1); mixer_live(0); settle(); mixer_live(1); settle(); CHECK(is("DJM600") && iso(), "Q15 off and on again in the middle of the change");
    profile_keeps();
    RESULT();
}
