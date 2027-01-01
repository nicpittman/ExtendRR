/* host_eq_test.c -- ExtendRR: host test of the EQ profiles (src/mods/mixer/eqprof.c, eqset.c) and of the picture made from them (eq_page.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's tables are synthetic: its law (eqprof.h) with a straight run of gains. A thread reads the two words and the
 * tables behind them as Equalizer::execute does, while profiles change. What the player's own EQ code makes of the tables
 * is not measured here. See tests/host.h.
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
#include "../src/platform/peek.h"

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define NO_TABLE_READS                           /* the sound may read a buffer three steps before it is written again: time keeps them apart, not a lock */
#endif
#endif
#ifdef __SANITIZE_THREAD__
#define NO_TABLE_READS
#endif
#ifdef NO_TABLE_READS
#define SOME(all, few) (few)                     /* the race checker is slow and looks at the threads: sums and pictures have their full number of rounds in the normal run */
#else
#define SOME(all, few) (all)
#endif
static uintptr_t t_lit[2] __attribute__((aligned(16384)));     /* MID + LOW, HIGH */
static float t_tab[3 * EQP_FLOATS];                            /* HIGH, MID, LOW */
static uintptr_t t_code[8];
#undef EQ_LIT_MIDLOW
#undef EQ_LIT_HI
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
#define EQ_LIT_MIDLOW ((uintptr_t)&t_lit[0])
#define EQ_LIT_HI     ((uintptr_t)&t_lit[1])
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
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_code_lock(void) {}
void xrr_code_note(uint32_t at, const char *what) { (void)at; (void)what; }
void xrr_code_unlock(void) {}
int rrp_peek(uintptr_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
static volatile int t_noprot;
static int t_mprotect(void *a, size_t n, int p) { (void)a; (void)n; (void)p; if (t_noprot) { errno = EACCES; return -1; } return 0; }
#define mprotect t_mprotect
#include "../src/mods/mixer/eqset.c"
#undef mprotect
#include "eqtwin_stub.h"

/* the picture asks the mixer module, here a few lines of it */
static int t_custom[EQC_N], t_cu[2][EQC_N], t_knob[2][3], t_know[2] = { 1, 1 }, t_iso, t_style[2], t_only;      /* t_only: the EQ part is refused */
int xrr_mixer_eq(int d) { return t_style[d]; }
const int *xrr_mixer_eq_custom(int d) { return t_cu[d]; }
int xrr_mixer_eq_styles(int p[EQP_N])           /* as mixer.c has it */
{
    int n = 0; p[n++] = EQP_STOCK; if (!t_only) { p[n++] = EQP_SUB_; p[n++] = EQP_WIDE_; p[n++] = EQP_PRECISE_; }
    p[n++] = EQP_DJM600; if (!t_only) p[n++] = EQP_CUSTOM; return n;
}
float xrr_mixer_iso_gain(int louder, int r)      /* the player's table (read 2026-12-24): silence, a straight line to 1, flat, a straight line to +6 dB */
{
    float g = r < 5 ? r * .003f : r < 124 ? r / 122.0f - .023f : r <= 131 ? 1 : 1 + (r - 131) * .9953f / 124;
    return g < 0 ? 0 : louder && g > 1 ? g * g : g;
}
static int t_knobs(int d, int k[3], int *iso) { if (!t_know[d]) return -1; memcpy(k, t_knob[d], sizeof t_knob[d]); *iso = t_iso; return 0; }
#define eqset_knobs t_knobs
#include "../src/mods/mixer/eq_page.c"
/* and the page: a style asked for is there at once */
static int t_sets, t_lock, t_cu2, t_no;
int xrr_mixer_set_eq_deck(int who, int st, const int *c)
{
    if (t_no) return -1;
    t_sets++;
    for (int d = 0; d < 2; d++) if (who >> d & 1) { t_style[d] = st; if (c && st == EQP_CUSTOM) memcpy(t_cu[d], c, sizeof t_cu[d]); }
    return 0;
}
int set_club(void) { return t_lock; }
int playerset_now(int r) { (void)r; return t_iso; }
int playerset_apply(int r, int k) { (void)r; t_iso = k; t_cu2++; return 0; }
static int t_two_ok(void) { return 1; }
#define eqset_two t_two_ok
#define draw page_draw
#define look page_look
#define settle page_settle
#define take page_take
#include "../src/mods/mixer/eq_style.c"
#undef draw
#undef look
#undef settle
#undef take
#undef eqset_two

static void player_tables(void)
{
    for (int b = 0; b < 3; b++) for (int r = 0; r < 256; r++) {
        double db = r < 126 ? -26.0 * (126 - r) / 126 : r > 129 ? 6.0 * (r - 129) / 126 : 0;
        eqp_row(b, EQP_PLAYER.band[b].f, EQP_PLAYER.band[b].q, db, t_tab + b * EQP_FLOATS + 5 * r);
    }
    static const uintptr_t W[7] = { EQ_FN_EXEC, EQ_LD_MID1_W, EQ_LD_MID2_W, EQ_LD_HI1_W, EQ_LD_HI2_W, EQ_ADD_LOW_W, EQ_ADD_LOW_W };
    memcpy(t_code, W, sizeof W);
    t_lit[0] = EQ_TAB_MID; t_lit[1] = EQ_TAB_HI;
}
static void fresh(void) { player_tables(); SET(g_l[0].step, EQSET_STEPS); SET(g_ok, 0); }

/* ------------------------------- the tables ------------------------------ */
static float t_out[EQP_ALL];
static int table_ok(const float *t, const char *what, double top)
{
    double most_step = 0, own_step = 0, pole = 0, loud = -99, sum = -99, own_sum = -99;
    int flat = 1, deep = 1, rise = 1;
    for (int b = 0; b < 3; b++) {
        const float *a = t + b * EQP_FLOATS, *s = stock()[b];
        double ref = b == EQ600_LOW ? 0 : b == EQ600_HI ? 22050 : 1000;
        if (b == EQ600_MID) { double g = 0; for (double f = 300; f < 3500; f *= 1.003) { double x = eq600_gain_db(a, f); if (x < g) { g = x; ref = f; } } }     /* where it cuts most */
        for (int r = 0; r < 256; r++) {
            const float *o = a + 5 * r;
            double g = eq600_gain_db(o, ref), w = eqp_player_db(b, s, r);
            if (w == 0) flat &= o[0] == 1 && o[1] == o[3] && o[2] == o[4];
            if (r == 0) deep &= fabs(g - w) < 0.1;
            pole = fmax(pole, eq600_pole(o));
            for (double f = 20; f < 22000; f *= 1.2) {      /* from one step to the next, at every pitch */
                double x = eq600_gain_db(o, f), y = eq600_gain_db(s + 5 * r, f); loud = fmax(loud, x);
                if (r) { double d = x - eq600_gain_db(o - 5, f); rise &= d > -0.02; most_step = fmax(most_step, d); own_step = fmax(own_step, y - eq600_gain_db(s + 5 * r - 5, f)); }
            }
        }
    }
    for (double f = 20; f < 22000; f *= 1.03) {
        double x = 0, y = 0;
        for (int b = 0; b < 3; b++) { x += eq600_gain_db(t + b * EQP_FLOATS + 5 * 255, f); y += eq600_gain_db(stock()[b] + 5 * 255, f); }
        sum = fmax(sum, x); own_sum = fmax(own_sum, y);
    }
    int ok = flat && deep && rise && most_step <= own_step + 0.03 && pole < 0.9999 && loud < 6.01 && sum <= own_sum + 0.03;
    static int said; if ((!ok && said++ < 6) || what) printf("  %-8s full right %+.2f, all three %+.2f (player %+.2f), largest step %.3f dB (player %.3f), pole %.4f, loudest %+.2f%s%s%s\n", what ? what : "?", top, sum, own_sum, most_step, own_step, pole, loud, flat ? "" : " NOT FLAT", deep ? "" : " NOT DEEP", rise ? "" : " NOT RISING");
    return ok;
}
static void t_tables(void)
{
    static const struct { const eqp_shape *s; const char *n; } P[] = { { &EQP_PLAYER, "PLAYER" }, { &EQP_WIDE, "WIDE" }, { &EQP_PRECISE, "PRECISE" }, { &EQP_SUB, "SUB" } };
    char why[128] = ""; double top, d = 0, e = 0; int ok = 1, n = 0, k[EQC_N];
    for (int i = 0; i < 4; i++) { int r = !eqp_build(P[i].s, stock(), t_out, &top, why, sizeof why); ok &= r && table_ok(t_out, P[i].n, top); }
    CHECK(ok, "T1 every profile: flat in the middle to the bit, as deep as the player, no louder than it (one knob, all three), steps no bigger, stable");
    eqp_build(&EQP_PLAYER, stock(), t_out, &top, why, sizeof why);
    for (int i = 0; i < EQP_ALL; i++) d = fmax(d, fabs(t_out[i] - t_tab[i]));
    printf("  largest difference of a coefficient: %.2g\n", d);
    CHECK(d < 1e-3 && top == 6, "T2 the player's own corners give the player's own tables");
    ok = 1;
    static const int H[] = { 0, 4, 9, 13 };
    for (k[0] = 0; k[0] < eqc_count(0); k[0] += 5) for (k[1] = 0; k[1] < eqc_count(1); k[1] += 4) for (int h = 0; h < 4; h++) for (k[3] = 0; k[3] < eqc_count(3); k[3]++, n++) {
        eqp_shape s; k[2] = H[h]; eqc_shape(k, &s);
        int b = !eqp_build(&s, stock(), t_out, &top, why, sizeof why) && table_ok(t_out, NULL, top) && top > 3.9;
        if (!b && ok) printf("  CUSTOM %d %d %d %d: %s, top %.2f\n", k[0], k[1], k[2], k[3], why, top);
        ok &= b;
    }
    int all = 0; double least = 9; for (k[0] = 0; k[0] < eqc_count(0); k[0] += SOME(1, 5)) for (k[1] = 0; k[1] < eqc_count(1); k[1] += SOME(1, 5)) for (k[2] = 0; k[2] < eqc_count(2); k[2]++) for (k[3] = 0; k[3] < eqc_count(3); k[3]++, all++) { eqp_shape s; eqc_shape(k, &s); least = fmin(least, 6 * eqp_cap(&s, stock())); }
    printf("  %d combinations looked at closely; full right in all %d: %+.2f dB or more\n", n, all, least);
    CHECK(ok && least > 3.9, "T3 CUSTOM from every style: the same for every combination tried, its ends included; every combination there is can be built");
    ok = 1; for (int i = 0; i < 4; i++) { eqp_shape s; int was[EQC_N]; eqc_start(i, k); eqc_shape(k, &s); ok &= !memcmp(&s, P[i].s, sizeof s); memcpy(was, k, sizeof k); for (int w = 0; w < 3; w++) { k[w] = was[w] ? was[w] - 1 : 1; eqc_shape(k, &s); int moved = 0; for (int b = 0; b < 3; b++) moved += memcmp(&s.band[b], &P[i].s->band[b], sizeof(eqp_band)) != 0; ok &= moved == 1; k[w] = was[w]; } }
    CHECK(ok, "T3b begun at a style CUSTOM is that style to the bit, and moving one band leaves the two others alone");
    eqp_shape bad = EQP_PLAYER; bad.band[0].q = 0; int r1 = eqp_build(&bad, stock(), t_out, &top, why, sizeof why);
    bad = EQP_PLAYER; bad.band[2].f = NAN; int r2 = eqp_build(&bad, stock(), t_out, &top, why, sizeof why);
    float keep = t_tab[EQP_FLOATS + 5 * 128]; t_tab[EQP_FLOATS + 5 * 128] = 1.1f; int r3 = eqp_build(&EQP_WIDE, stock(), t_out, &top, why, sizeof why); t_tab[EQP_FLOATS + 5 * 128] = keep;
    CHECK(r1 == -1 && r2 == -1 && r3 == -1 && strstr(why, "not flat in the middle"), "T4 a shape that is none, and a player's table that is not as known: refused");
    ok = eqset_init() == 0;
    for (int p = EQP_WIDE_; p < EQP_N; p++) {
        eqp_shape own; eqp_build(profile_shape(p, t_custom, &own), stock(), t_out, &top, why, sizeof why);
        for (int b = 0; b < 3; b++) for (int r = 0; r < 256; r += 5) { float o[5]; double tp; ok &= !eqset_row(p, t_custom, b, r, o, &tp) && !memcmp(o, t_out + b * EQP_FLOATS + 5 * r, sizeof o) && fabs(tp - top) < 1e-9; }
    }
    CHECK(ok, "T5 what is drawn is worked out from the same numbers as the tables, to the bit");
    float v[9]; eqp_points(9, 20, 20000, v);
    for (int i = 0; i < 9; i++) for (int r = 0; r < 256; r += 15) { const float *w[1] = { t_out + 2 * EQP_FLOATS + 5 * r }; e = fmax(e, fabs(eqp_db(w, 1, v[i]) - eq600_gain_db(w[0], 20 * pow(1000, i / 8.0)))); }
    printf("  drawing against the exact gain: %.4f dB\n", e);
    CHECK(e < 0.02, "T6 the drawn gain is right within 0.02 dB");
}

/* -------------------------------- the walk ------------------------------- */
static int t_stop, t_reads, t_odd;
static void *audio(void *a)                      /* takes the words, then the rows, as the player does once per block */
{
    (void)a;
    while (!GET(t_stop)) {
        const float *hi = (const float *)__atomic_load_n(&t_lit[1], __ATOMIC_ACQUIRE), *ml = (const float *)__atomic_load_n(&t_lit[0], __ATOMIC_ACQUIRE);
        int odd = !hi || !ml;
#ifndef NO_TABLE_READS
        for (int b = 0; b < 3; b++) for (int r = 0; r < 256; r += 9) {
            float c[5]; memcpy(c, b == 0 ? hi + 5 * r : ml + (b - 1) * EQP_FLOATS + 5 * r, sizeof c);
            odd |= !(eq600_pole(c) < 0.9999) || !(fabsf(c[0]) < 5) || (r == 126 && !(fabsf(c[0] - 1) < 1e-6f && fabsf(c[1] - c[3]) < 1e-6f && fabsf(c[2] - c[4]) < 1e-6f));
        }
#endif
        SET(t_odd, t_odd + odd); SET(t_reads, t_reads + 1); usleep(700);
    }
    return NULL;
}
static void *other(void *a) { for (int i = 0; i < 12; i++) { eqset_go(EQ_BOTH, (int)(intptr_t)a + i % 3, t_custom); usleep(150000); } return NULL; }      /* All mods and the menu may ask at once */
static int working(void) { pthread_mutex_lock(&g_mx); int w = g_worker || eqset_moving(); pthread_mutex_unlock(&g_mx); return w; }
static void settle(void) { for (int i = 0; i < 1500 && working(); i++) usleep(10000); usleep(20000); }
static int words_own(void) { return __atomic_load_n(&t_lit[0], __ATOMIC_ACQUIRE) == EQ_TAB_MID && __atomic_load_n(&t_lit[1], __ATOMIC_ACQUIRE) == EQ_TAB_HI; }
static const int CU[3][EQC_N] = { { 0, 16, 0, 1 }, { 15, 0, 13, 2 }, { 4, 6, 8, 3 } };
static float t_all[EQP_N + 2][EQP_ALL];
static void t_between(void)                      /* every table on the way from any style to any other, with the knobs right */
{
    static const int KN[][3] = { { 255, 255, 255 }, { 255, 128, 128 }, { 128, 255, 128 }, { 128, 128, 255 }, { 200, 230, 180 }, { 255, 0, 255 }, { 160, 255, 160 } };
    char why[64]; double worst = -99, pole = 0, peak = -99, peak5 = -99, loud = -99; int wp = 0, wq = 0, wj = 0;
    for (int p = 0; p < EQP_N + 2; p++) {
        eqp_shape own; int s = p < EQP_N ? p : EQP_CUSTOM;
        if (s == EQP_STOCK) memcpy(t_all[p], t_tab, sizeof t_all[p]); else if (s == EQP_DJM600) memcpy(t_all[p], g_djm, sizeof g_djm);
        else eqp_build(profile_shape(s, CU[p < EQP_N ? 0 : p - EQP_N + 1], &own), stock(), t_all[p], 0, why, sizeof why);
    }
    for (int p = 0; p < EQP_N + 2; p++) for (int q = 0; q < EQP_N + 2; q++) if (p != q) for (int j = 0; j < SOME(7, 1); j++) { double top[17]; for (int i = 0; i < 17; i++) top[i] = -99; for (double f = 20; f < 21000; f *= 1.12) {
        double end[2], most = -99;
        for (int i = 0; i <= 16; i++) {
            double g = 0; float o[5];
            for (int b = 0; b < 3; b++) { for (int c = 0; c < 5; c++) { float x = t_all[p][b * EQP_FLOATS + 5 * KN[j][b] + c], y = t_all[q][b * EQP_FLOATS + 5 * KN[j][b] + c]; o[c] = x + (y - x) * (float)i / 16; } g += eq600_gain_db(o, f); pole = fmax(pole, eq600_pole(o)); }
            if (i == 0) end[0] = g; if (i == 16) end[1] = g; most = fmax(most, g); top[i] = fmax(top[i], g);
        }
        double over = most - fmax(end[0], end[1]);
        if (KN[j][0] >= 128 && KN[j][1] >= 128 && KN[j][2] >= 128 && over > worst) { worst = over; wp = p; wq = q; wj = j; }
    } for (int i = 1; i < 16; i++) { double x = top[i] - fmax(top[0], top[16]); peak = fmax(peak, x); if (p < EQP_CUSTOM && q < EQP_CUSTOM) peak5 = fmax(peak5, x); if (p != EQP_DJM600 && q != EQP_DJM600) loud = fmax(loud, top[i]); } }
    printf("  on the way from %s to %s, knobs %d: %.3f dB above the louder of the two at one pitch; loudest pitch of all %.3f dB; largest pole %.4f\n", EQP_NAME[wp < EQP_N ? wp : EQP_CUSTOM], EQP_NAME[wq < EQP_N ? wq : EQP_CUSTOM], wj, worst, peak, pole);
    printf("  between the five styles themselves %.3f dB; without DJM600 the loudest anywhere on any way is %+.2f dB (the player with all three right: +8.63)\n", peak5, loud);
    CHECK(peak5 < 0.05 && peak < 0.3 && worst < 1 && loud < 8.93 && pole < 0.9999, "W0 from any style to any other with knobs right: on the way the loudest pitch is no louder than at the start or the end (extreme CUSTOM settings: within 0.3 dB), no single pitch 1 dB louder; always stable");
}
static void t_two(void)                          /* each deck its own */
{
    char why[64];
    fresh(); t_swaps = 0; eqset_init();
    int ok = eqset_two() && !eqset_apart() && eqset_go(2, EQP_SUB_, CU[0]) == 0 && eqset_apart() && t_on; settle();
    eqp_build(&EQP_SUB, stock(), t_out, 0, why, sizeof why);
    ok &= words_own() && !memcmp((void *)t_twin[1], t_out, EQP_FLOATS * 4) && !memcmp((void *)t_twin[0], t_out + EQP_FLOATS, 2 * EQP_FLOATS * 4) && eqset_now(0) == EQP_STOCK && eqset_now(1) == EQP_SUB_;
    CHECK(ok, "D1 deck 2 on SUB: its own words end at exactly its tables, deck 1's stay the player's");
    eqset_go(1, EQP_WIDE_, CU[0]); usleep(200000); eqset_go(2, EQP_WIDE_, CU[0]); int still = eqset_apart(); settle();
    CHECK(still && !eqset_apart() && !t_on && eqset_now(1) == EQP_WIDE_ && t_swaps == 2, "D2 both reach the same style on their own: deck 2 is back on the player's routine, not before both have arrived");
    eqset_go(1, EQP_CUSTOM, CU[0]); eqset_go(2, EQP_CUSTOM, CU[1]); settle(); int two = eqset_apart(); eqset_go(EQ_BOTH, EQP_STOCK, CU[0]); settle();
    CHECK(two && !eqset_apart() && words_own() && !t_on, "D3 CUSTOM with other places on each deck are two styles; STOCK for both: all the player's");
    eqset_go(2, EQP_SUB_, CU[0]); settle(); t_twin[1] = 4711; int r = eqset_go(1, EQP_WIDE_, CU[0]);
    CHECK(r == -1 && t_twin[1] == 4711 && !eqset_ok() && !t_on && words_own(), "D4 deck 2's words changed by somebody else: refused, and deck 2 goes back to the player's routine");
    fresh(); t_can = 0; eqset_init(); r = eqset_go(2, EQP_SUB_, CU[0]); int b = eqset_go(EQ_BOTH, EQP_SUB_, CU[0]); settle();
    CHECK(r == -1 && b == 0 && !eqset_two() && eqset_now(1) == EQP_SUB_, "D5 no copy: one deck alone is refused, both together as before"); t_can = 1;
}
static void t_walk(void)
{
    char why[64]; pthread_t a, b, c;
    fresh();
    CHECK(eqset_init() == 0 && words_own(), "W1 ready, and both words still the player's");
    t_between();
    pthread_create(&a, 0, audio, 0);
    long t0 = h_now(); int rc = eqset_go(EQ_BOTH, EQP_WIDE_, t_custom), soon = eqset_now(0);
    settle(); long took = h_now() - t0;
    eqp_build(&EQP_WIDE, stock(), t_out, 0, why, sizeof why);
    CHECK(!rc && soon == EQP_WIDE_ && !memcmp((void *)t_lit[1], t_out, EQP_FLOATS * 4) && !memcmp((void *)t_lit[0], t_out + EQP_FLOATS, 2 * EQP_FLOATS * 4) && took > 700, "W2 WIDE: the words end at exactly its tables, not before 0.7 s (on the player 1.8 s)");
    eqset_go(EQ_BOTH, EQP_DJM600, t_custom); usleep(300000); eqset_go(EQ_BOTH, EQP_SUB_, t_custom); usleep(200000); eqset_go(EQ_BOTH, EQP_STOCK, t_custom); settle();
    CHECK(words_own() && eqset_now(0) == EQP_STOCK, "W3 changed three times on the way, the last one STOCK: both words the player's own");
    eqset_go(EQ_BOTH, EQP_DJM600, t_custom); settle();
    CHECK(t_lit[1] == (uintptr_t)g_djm && t_lit[0] == (uintptr_t)(g_djm + EQP_FLOATS), "W4 DJM600 ends at its own tables, as before");
    pthread_create(&b, 0, other, (void *)(intptr_t)0); pthread_create(&c, 0, other, (void *)(intptr_t)3); pthread_join(b, 0); pthread_join(c, 0);
    eqset_go(EQ_BOTH, EQP_STOCK, t_custom); settle();
    printf("  the sound read %d times\n", GET(t_reads));
    CHECK(words_own() && GET(t_reads) > 100 && !GET(t_odd), "W5 two threads ask at once, the sound reads all the while: every table it saw was whole, stable and flat in the middle");
    SET(t_stop, 1); pthread_join(a, 0);
    eqset_go(EQ_BOTH, EQP_WIDE_, t_custom); settle(); t_lit[1] = 4711;
    int r1 = eqset_go(EQ_BOTH, EQP_SUB_, t_custom);
    CHECK(r1 == -1 && t_lit[1] == 4711 && !eqset_ok() && eqset_now(0) == EQP_STOCK && log_has("changed by someone else"), "W6 a word changed by somebody else: left alone, refused from then on");
    fresh(); eqset_init(); t_noprot = 1; eqset_go(EQ_BOTH, EQP_WIDE_, t_custom); settle(); t_noprot = 0;
    CHECK(!eqset_ok() && words_own() && log_has("mprotect errno"), "W7 the page cannot be written: refused, the player's own words");
    fresh(); t_code[5]++; CHECK(eqset_init() == -1 && log_has("not as expected"), "W8 another firmware: refused");
    fresh(); t_lit[0]++; CHECK(eqset_init() == -1 && log_has("not stock"), "W9 a word that is not the player's: refused");
}

/* ------------------------------- the picture ----------------------------- */
#define PIC_W 800
#define PIC_H 420
static uint16_t t_px[PIC_W * PIC_H]; static page_pen t_pen; static int t_out_of, t_words, t_cap[3]; static double t_wide[3];
static void in(int x, int y, int w, int h, const char *s) { if (x < t_pen.x || y < t_pen.y || x + w > t_pen.x + t_pen.w || y + h > t_pen.y + t_pen.h) { if (t_out_of++ < 5) printf("  outside: %d,%d %dx%d \"%s\"\n", x, y, w, h, s); } }
static void p_fill(int x, int y, int w, int h, uint16_t c) { in(x, y, w, h, "fill"); for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (i >= 0 && j >= 0 && i < PIC_W && j < PIC_H) t_px[j * PIC_W + i] = c; }
static int p_w(int z, const char *t) { return (int)(strlen(t) * t_wide[z] + .5); }
static struct { int x, y, w, h; char s[32]; } t_line[64]; static int t_lines;
static int p_text(int x, int y, int z, const char *t, uint16_t f, uint16_t b)
{
    int w = p_w(z, t); (void)f; (void)b;
    in(x, y, w, t_cap[z], t); t_words++;
    for (int i = 0; i < t_lines; i++) if (x < t_line[i].x + t_line[i].w && t_line[i].x < x + w && y < t_line[i].y + t_line[i].h && t_line[i].y < y + t_cap[z] && t_out_of++ < 5) printf("  \"%s\" runs into \"%s\"\n", t, t_line[i].s);
    if (t_lines < 64) { t_line[t_lines].x = x; t_line[t_lines].y = y; t_line[t_lines].w = w; t_line[t_lines].h = t_cap[z]; snprintf(t_line[t_lines++].s, 32, "%s", t); }
    return x + w;
}
static int p_cap(int z) { return t_cap[z]; }
static void pen(int full)                        /* the small menu's ground below four rows, and the full screen's, each with its letters */
{
    static const double W[2][3] = { { 7.0, 8.0, 9.6 }, { 8.2, 9.4, 11 } }; static const int C[2][3] = { { 10, 12, 12 }, { 12, 14, 16 } };
    memcpy(t_wide, W[full], sizeof t_wide); memcpy(t_cap, C[full], sizeof t_cap);
    t_pen = (page_pen){ t_px, PIC_W, 12, 10, full ? 392 : 376, full ? 194 : 105, 0, { 0, 0xffff, 0x8410, 0x2104, 0x07e0, 0xfd20, 0xf800, 0x05ff, 0xf81f }, p_fill, p_text, p_w, p_cap, NULL, NULL, 22 };
}
static int drawn_ok(int offer)
{
    for (int j = 0; j < PIC_H; j++) for (int i = 0; i < PIC_W; i++) t_px[j * PIC_W + i] = j >= t_pen.y && j < t_pen.y + t_pen.h && i >= t_pen.x && i < t_pen.x + t_pen.w ? 0 : 0x1111;
    t_lines = 0; xrr_eq_under.draw(&t_pen, offer);
    for (int j = 0; j < PIC_H; j++) for (int i = 0; i < PIC_W; i++) if (t_px[j * PIC_W + i] != 0x1111 && !(j >= t_pen.y && j < t_pen.y + t_pen.h && i >= t_pen.x && i < t_pen.x + t_pen.w)) return 0;
    return !t_out_of;
}
static int said(const char *t) { for (int i = 0; i < t_lines; i++) if (!strcmp(t_line[i].s, t)) return 1; return 0; }
static int begins(const char *t) { for (int i = 0; i < t_lines; i++) if (!strncmp(t_line[i].s, t, strlen(t))) return 1; return 0; }      /* a line that goes on */
static int px_of(uint16_t c) { int n = 0; for (int i = 0; i < PIC_W * PIC_H; i++) n += t_px[i] == c; return n; }
static int tick_(void) { static long t; return xrr_eq_under.tick(t += 40); }
static void set(int d, int low, int mid, int high) { t_knob[d][EQ600_LOW] = low; t_knob[d][EQ600_MID] = mid; t_knob[d][EQ600_HI] = high; }
static void t_picture(void)
{
    int ok = 1;
    fresh(); eqset_init(); eqc_start(0, t_cu[0]); eqc_start(0, t_cu[1]); set(0, 128, 128, 128); set(1, 128, 128, 128); t_iso = 0;
    for (int o = 0; o < 2; o++) for (int st = 0; st < EQP_N; st++) for (int is = 0; is < 2; is++) {
        pen(o); t_style[0] = t_style[1] = st; t_iso = is; tick_();
        ok &= drawn_ok(-1) && said("LOW ") && said("HIGH ") && !said("Grey: STOCK");
        for (int i = 0; i <= g_w; i++) ok &= g_y[CV_NOW][i] >= DB_TOP * g_h * SUB / 42 - 1 && g_y[CV_NOW][i] <= DB_TOP * g_h * SUB / 42 + 1;
    }
    CHECK(ok, "P1 knobs in the centre: every style is a straight line at 0 dB, on EQUALIZER and ISOLATOR, in both menu sizes");

    ok = 1; t_style[0] = t_style[1] = EQP_STOCK; t_iso = 0; pen(1); tick_(); ok &= tick_() == 0;
    set(0, 127, 128, 128); ok &= tick_() == 0; set(0, 128, 128, 128); ok &= tick_() == 0; set(0, 90, 128, 128); ok &= tick_() == 1 && tick_() == 0; set(0, 91, 128, 128); ok &= tick_() == 0;
    set(0, 1, 128, 128); ok &= tick_() == 1; set(0, 0, 128, 128); ok &= tick_() == 1; t_style[1] = EQP_SUB_; ok &= tick_() == 1 && tick_() == 0; t_iso = 1; ok &= tick_() == 1 && tick_() == 0;
    CHECK(ok, "P2 drawn again when a knob is turned, at its end, with another style and with the player's EQ CURVE; not for a knob that trembles by one step");

    ok = 1; t_iso = 0; t_style[0] = t_style[1] = EQP_STOCK; set(0, 0, 128, 255); set(1, 128, 0, 128); tick_(); ok &= drawn_ok(-1) && said("-26") && said("0") && said("+6") && !said("OUT") && px_of(0x05ff) > 100 && px_of(0xf81f) > 100;
    t_iso = 1; tick_(); ok &= drawn_ok(-1) && said("OUT") && said("+6") && !said("-26");
    t_iso = 0; t_style[0] = t_style[1] = EQP_DJM600; tick_(); ok &= drawn_ok(-1) && said("+12") && said("Grey: STOCK"); t_iso = 1; tick_(); set(0, 0, 128, 255); ok &= drawn_ok(-1) && said("OUT") && said("+12");
    CHECK(ok, "P3 in words: LOW -26, HIGH +6; on ISOLATOR OUT; with +12 DB +12; STOCK in grey beside another style");

    ok = 1; t_iso = 0; t_style[0] = t_style[1] = EQP_STOCK; set(0, 60, 128, 128); set(1, 128, 128, 128); tick_(); drawn_ok(-1); short own[MAX_W + 1]; memcpy(own, g_y[CV_NOW], sizeof own);
    ok &= drawn_ok(1) && memcmp(own, g_y[CV_NOW], sizeof own) && !memcmp(own, g_y[CV_OWN], sizeof own) && drawn_ok(0) && !memcmp(own, g_y[CV_NOW], sizeof own);
    t_iso = 1; tick_(); drawn_ok(-1); short cut[MAX_W + 1]; memcpy(cut, g_y[CV_NOW], sizeof cut); ok &= memcmp(cut, own, sizeof own) && drawn_ok(1) && !memcmp(cut, g_y[CV_OWN], sizeof cut);
    CHECK(ok, "P4 a style under the knob is shown before it is taken, with STOCK in grey; SUB on ISOLATOR as ISOLATOR, because taking it leaves the player's EQ CURVE as it is");

    /* measured in the player's own mixer with tones, 2026-12-24 (dB): MID right out, and HIGH alone */
    static const struct { int hz; float mid, high; } M[] = { { 100, -.13f, -99 }, { 200, -1.90f, -99 }, { 250, -4.06f, -99 }, { 315, -7.97f, -99 }, { 400, -13.83f, -99 }, { 500, -20.49f, -99 }, { 2500, -23.09f, -23.09f },
        { 3150, -15.74f, -15.74f }, { 4000, -9.21f, -9.21f }, { 5000, -4.73f, -4.73f }, { 6300, -2.f, -2.f }, { 8000, -.69f, -.69f }, { 10000, -.22f, -.22f } };
    float split[2], v, worst = 0; eqp_points(2, SPLIT_LOW, SPLIT_HIGH, split);
    for (unsigned i = 0; i < sizeof M / sizeof *M; i++) {
        const float a[3] = { 1, 0, 1 }, h[3] = { 1, 0, 0 }; eqp_points(1, (float)M[i].hz, (float)M[i].hz, &v);      /* HIGH, MID, LOW */
        float e = iso_db(a, v, split[0], split[1]) - M[i].mid; if (e < 0) e = -e; if (e > worst) worst = e;
        if (M[i].high > -90) { e = iso_db(h, v, split[0], split[1]) - M[i].high; if (e < 0) e = -e; if (e > worst) worst = e; }
    }
    printf("  the ISOLATOR as drawn is at most %.2f dB off what was measured\n", (double)worst);
    CHECK(worst < 1.0f, "P5 the ISOLATOR's curve is the one of the player's own code");

    ok = 1; unsigned rnd = 7; int n = 0;
    for (int i = 0; i < SOME(1500, 60) && ok; i++) {
        rnd = (rnd * 1103515245u + 12345u) & 0x7fffffffu; unsigned q = rnd >> 8;
        t_know[0] = (q & 7) != 0; t_know[1] = (q >> 3 & 7) != 0; t_iso = q >> 6 & 1; t_only = !(q >> 7 & 7); t_style[0] = (int)(q >> 10) % EQP_N; t_style[1] = (int)(q >> 13) % EQP_N;
        for (int d = 0; d < 2; d++) for (int b = 0; b < 3; b++) { rnd = (rnd * 1103515245u + 12345u) & 0x7fffffffu; t_knob[d][b] = (int)(rnd >> 12) % 256; if (!(rnd & 0x700)) t_knob[d][b] = rnd & 0x800 ? 0 : 255; }
        pen(q >> 16 & 1); tick_(); ok &= drawn_ok((int)(q >> 17 & 3) - 1); n++;
        if (!ok) printf("  picture %d: style %d %d iso %d\n", i, t_style[0], t_style[1], t_iso);
    }
    t_know[0] = t_know[1] = 1; t_only = 0; printf("  %d pictures, %d pieces of text\n", n, t_words);
    CHECK(ok, "P6 any knobs, styles and decks by chance: never a pixel or a letter outside, no words over others");
    SET(g_ok, 0); t_know[0] = t_know[1] = 0; tick_(); ok = drawn_ok(-1) && !t_lines; t_know[0] = t_know[1] = 1;
    CHECK(ok, "P7 the EQ part refused or switched off: no picture");
}
#include "host_eqstyle.h"
int main(void)
{
    player_tables(); t_tables(); t_walk(); t_two(); t_picture(); t_page();
    RESULT();
}
