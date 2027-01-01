/* host_eqtwin_test.c -- ExtendRR: host test of src/mods/mixer/eqtwin.c (EQ tables of its own for deck 2).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's EQ routine is a stand-in that does what eqtwin.c counts on, and no more: it takes the two shared words once a
 * block and gives rows of them to three filter objects by their table of functions. What is looked at is which row arrives.
 * That the sound is the same to the bit is a matter for the real program (it is not in this repository). See tests/host.h.
 */
#include "host.h"
#include "../src/abi/rr108.h"
#include "../src/platform/peek.h"

static uintptr_t t_vt[EQ_VT_WORDS], t_fvt[EQF_VT_WORDS], t_lit[2] = { EQ_TAB_MID, EQ_TAB_HI };
static uintptr_t t_flt[2][3], t_eq[2][6], t_chan[2][40], t_mep;
static uint8_t t_code[2][4 * EQ_FN_WORDS]; static uintptr_t t_sum[2];
static int t_deaf;                               /* 1, 2: that code cannot be read */
static uintptr_t t_row[3]; static void (*t_mid)(int); static int t_parts = 1, t_n, t_mixed; static uintptr_t t_first;
static void p_set(void *f, const float *row) { for (int d = 0; d < 2; d++) for (int i = 0; i < 3; i++) if (f == (void *)&t_flt[d][i]) t_row[i] = (uintptr_t)row; }
static int t_at[3];                              /* the rows the knobs stand at */
static void p_exec(void *self, const float *in, float *out, int n)
{
    uintptr_t ml = __atomic_load_n(&t_lit[0], __ATOMIC_SEQ_CST), hi = __atomic_load_n(&t_lit[1], __ATOMIC_SEQ_CST); (void)in; (void)out; (void)n;
    for (int k = 0; k < t_parts; k++) {
        for (int i = 0; i < 3; i++) {
            uintptr_t f = ((uintptr_t *)self)[2 + i];
            if (t_mid) t_mid(3 * k + i);
            ((void (*)(void *, const float *))((uintptr_t *)__atomic_load_n((uintptr_t *)f, __ATOMIC_SEQ_CST))[2])((void *)f, (const float *)((i ? ml + (i == 2) * EQ_LOW_OFF : hi) + EQ_ROW_BYTES * t_at[i]));
            t_n++;
        }
        uintptr_t set = t_row[0] - EQ_ROW_BYTES * t_at[0];
        if (t_row[1] != set + EQ_LOW_OFF + EQ_ROW_BYTES * t_at[1] || t_row[2] != set + 2 * EQ_LOW_OFF + EQ_ROW_BYTES * t_at[2] || (k && set != t_first)) t_mixed++;
        t_first = set;
    }
}
int rrp_peek(uintptr_t a, void *o, size_t n)
{
    static const uintptr_t F[2] = { (uintptr_t)p_exec, (uintptr_t)p_set }; static uintptr_t next; static int of;
    uintptr_t *w = o;
    if (a == 0x5000) { *w = t_mep; return 0; }                    /* the mixer and its list of channels, in steps of four bytes as on the unit */
    if (a == 0x6000) { w[0] = 0x7000; w[1] = 0x7008; return 0; }
    if (a == 0x7000 || a == 0x7004) { *w = (uintptr_t)t_chan[(a - 0x7000) / 4]; return 0; }
    if (a < 4096) return -1;
    if (a == F[0] || a == F[1]) next = a, of = a == F[1];         /* the routine is read from its start on, piece by piece: here its bytes are t_code's */
    if (a == next) { if (t_deaf == of + 1) return -1; memcpy(o, t_code[of] + (a - F[of]), n); next += n; return 0; }
    memcpy(o, (void *)a, n == 4 ? sizeof *w : n); return 0;       /* a word is a pointer here */
}
#undef EQ_VT
#undef EQ_VPTR
#undef EQ_VT_EXEC
#undef EQF_VT
#undef EQF_VPTR
#undef EQ_FN_EXEC
#undef EQ_FN_SET
#undef EQ_FN_SUM
#undef EQ_SET_SUM
#undef EQO_FILTERS
#undef IC_EQ
#undef EQK_CHANNEL
#undef A_ME_SINGLETON
#define EQ_VT          ((uintptr_t)t_vt)
#define EQ_VPTR        ((uintptr_t)(t_vt + 2))
#define EQ_VT_EXEC     ((uintptr_t)(t_vt + 4))
#define EQF_VT         ((uintptr_t)t_fvt)
#define EQF_VPTR       ((uintptr_t)(t_fvt + 2))
#define EQ_FN_EXEC     ((uintptr_t)p_exec)
#define EQ_FN_SET      ((uintptr_t)p_set)
#define EQ_FN_SUM      t_sum[0]
#define EQ_SET_SUM     t_sum[1]
#define EQO_FILTERS    (2 * sizeof(uintptr_t))
#define IC_EQ          (4 * sizeof(uintptr_t))
#define EQK_CHANNEL    (2 * sizeof(uintptr_t))
#define A_ME_SINGLETON 0x5000
#include "../src/mods/mixer/eqtwin.c"

static float t_ours[4][3 * 1280];                /* what deck 1's words can say besides the player's: +12 dB and the three it glides through */
static float t_two[2][3 * 1280];                 /* deck 2's */
static const float *const FROM[EQT_TABLES] = { (const float *)(uintptr_t)EQ_TAB_HI, t_ours[0], t_ours[1], t_ours[2], t_ours[3] };
static void words(uintptr_t *w, uintptr_t hi) { __atomic_store_n(&w[0], hi + EQ_LOW_OFF, __ATOMIC_SEQ_CST); __atomic_store_n(&w[1], hi, __ATOMIC_SEQ_CST); }
static void deck2(const float *t) { words((uintptr_t *)g_words, (uintptr_t)t); }
static void fresh(void)
{
    static const uintptr_t V[] = { EQ_VT_LIST((uintptr_t), EQ_FN_EXEC) }, W[] = { EQF_VT_LIST((uintptr_t), EQ_FN_SET) };
    memcpy(t_vt, V, sizeof t_vt); memcpy(t_fvt, W, sizeof t_fvt);
    for (int k = 0; k < 2; k++) { uintptr_t s = 0x811c9dc5u; for (unsigned i = 0; i < 4 * (k ? EQ_SET_WORDS : EQ_FN_WORDS); i++) s = (s ^ (t_code[k][i] = (uint8_t)(i * 31 + k))) * 0x01000193u; t_sum[k] = s; }
    for (int d = 0; d < 2; d++) {
        t_eq[d][0] = EQ_VPTR; for (int i = 0; i < 3; i++) { t_flt[d][i] = EQF_VPTR; t_eq[d][2 + i] = (uintptr_t)&t_flt[d][i]; }
        t_chan[d][0] = MIXCH_VPTR; t_chan[d][2] = d; t_chan[d][4] = (uintptr_t)t_eq[d];
    }
    t_mep = 0x6000;
    words(t_lit, EQ_TAB_HI); deck2(t_two[0]);
    g_ok = 0; g_obj = 0; g_now = 0; t_deaf = 0; t_mid = NULL; t_parts = 1;
}
static void block(int d) { ((fn_exec)((uintptr_t *)__atomic_load_n(&t_eq[d][0], __ATOMIC_SEQ_CST))[2])(t_eq[d], NULL, NULL, 64); }
static int rows_are(uintptr_t hi) { for (int i = 0; i < 3; i++) if (t_row[i] != hi + i * EQ_LOW_OFF + EQ_ROW_BYTES * t_at[i]) return 0; return 1; }
static int stock(int d) { return t_eq[d][0] == EQ_VPTR && t_flt[d][0] == EQF_VPTR && t_flt[d][1] == EQF_VPTR && t_flt[d][2] == EQF_VPTR; }
static int out(void) { return t_eq[1][0] == EQ_VPTR && g_now == 0; }      /* deck 2 on the player's words: h_set may be in its filters, and hands on */

static int t_when; static int t_what;            /* in the middle of a block: before filter call t_when */
static void mid(int at) { if (at == t_when) { if (t_what == 0) deck2(t_two[1]); else if (t_what == 1) words(t_lit, (uintptr_t)t_ours[2]); else eqtwin_use(0); } }
static int g_hooked; static void hook(void *s, const float *i, float *o, int n) { g_hooked++; p_exec(s, i, o, n); }

static volatile int t_stop; static int t_bad_blocks, t_blocks;
static void *sound(void *a)
{
    (void)a;
    while (!t_stop) for (int d = 0; d < 2; d++) { t_mixed = 0; t_parts = 1 + t_blocks % 3; block(d); if (t_mixed) t_bad_blocks++; t_blocks++; }
    return NULL;
}

int main(void)
{
    setbuf(stdout, NULL);
    int bad = 0;
    fresh();
    for (int i = 0; i < (int)EQ_VT_WORDS; i++) { fresh(); t_vt[i] ^= 4; bad += eqtwin_init(FROM) != -1 || eqtwin_ok(); }
    for (int i = 0; i < (int)EQF_VT_WORDS; i++) { fresh(); t_fvt[i] ^= 4; bad += eqtwin_init(FROM) != -1 || eqtwin_ok(); }
    for (int k = 0; k < 2; k++) for (unsigned i = 0; i < 4 * (k ? EQ_SET_WORDS : EQ_FN_WORDS); i++) { fresh(); t_code[k][i] ^= 1u << (i % 8); bad += eqtwin_init(FROM) != -1 || eqtwin_ok(); }
    for (int k = 1; k < 3; k++) { fresh(); t_deaf = k; bad += eqtwin_init(FROM) != -1 || eqtwin_use(1) != -1 || !stock(1); }
    CHECK(!bad && log_has("MIX_EQ_TWIN refused"), "T1 one word of the functions or one bit of the routine changed, or not to be read: refused, nothing changed");

    fresh(); int ok = eqtwin_init(FROM) == 0 && eqtwin_ok() && stock(0) && stock(1) && eqtwin_use(1) == 0;
    int d1 = stock(0); block(0); d1 &= rows_are(EQ_TAB_HI);
    for (int s = 0; s < EQT_TABLES; s++) for (int r = 0; r < 256; r++) { words(t_lit, (uintptr_t)FROM[s]); t_at[0] = r; t_at[1] = 255 - r; t_at[2] = r * 7 % 256; block(1); ok &= rows_are((uintptr_t)t_two[0]); block(0); d1 &= rows_are((uintptr_t)FROM[s]); }
    CHECK(ok && d1 && g_odd == 0, "T2 deck 2 on its own: every row of every table deck 1 can be on becomes the same row of deck 2's; deck 1 has its own");

    /* a row from nowhere */
    t_at[0] = t_at[1] = t_at[2] = 9; int same = 1, n = 0;
    static float other[3 * 1280];
    const uintptr_t W[] = { (uintptr_t)other, EQ_TAB_HI - 3 * EQ_LOW_OFF, EQ_TAB_HI + 3 * EQ_LOW_OFF, EQ_TAB_HI + 4 };
    for (int i = 0; i < 4; i++) { words(t_lit, W[i]); block(1); same &= rows_are(W[i]); n += 3; }
    CHECK(same && g_odd == (unsigned)n, "T3 a row that is in none of our tables, or between two rows: handed on as it came, and counted");
    int was = log_has("MIX_EQ_ODD"); eqtwin_poll(); eqtwin_poll(); CHECK(!was && log_has("MIX_EQ_ODD 12 rows") == 1, "T4 it is the poll thread that says so, once");

    /* one block, one table */
    fresh(); eqtwin_init(FROM); eqtwin_use(1); t_parts = 3; ok = 1; t_mid = mid;
    for (t_when = 0; t_when < 9; t_when++) { t_what = 0; deck2(t_two[0]); t_mixed = 0; block(1); ok &= !t_mixed && rows_are((uintptr_t)t_two[0]); t_what = 3; t_mid = NULL; block(1); ok &= rows_are((uintptr_t)t_two[1]); t_mid = mid; }
    CHECK(ok, "T5 deck 2's words change in the middle of a block, at each place: the block goes on with the ones it began with, the next has the new ones");
    ok = 1; for (t_when = 0; t_when < 9; t_when++) { words(t_lit, EQ_TAB_HI); deck2(t_two[0]); t_what = 1; t_mixed = 0; block(1); ok &= !t_mixed && rows_are((uintptr_t)t_two[0]); block(0); ok &= t_when < 0 || !t_mixed; }
    CHECK(ok, "T6 the same with deck 1's words: deck 2 is not touched by it");

    /* off in the middle of a block */
    ok = eqtwin_use(0) == 0;
    for (t_when = 0; t_when < 9; t_when++) {
        words(t_lit, EQ_TAB_HI); t_what = 2; t_mid = mid; t_mixed = 0; ok &= eqtwin_use(1) == 0;
        block(1); ok &= !t_mixed && rows_are((uintptr_t)t_two[0]) && t_eq[1][0] == EQ_VPTR;
        t_mid = NULL; block(1); ok &= rows_are(EQ_TAB_HI) && out();
    }
    ok &= eqtwin_use(1) == 0; block(1); ok &= rows_are((uintptr_t)t_two[0]); ok &= eqtwin_use(0) == 0 && out(); block(1); ok &= rows_are(EQ_TAB_HI);
    CHECK(ok, "T7 back to the player's words in the middle of a block: that block ends as it began, the next is the player's; and in and out again");

    /* somebody else */
    fresh(); eqtwin_init(FROM); ok = 1; t_eq[1][0] = 0x1234; ok &= eqtwin_use(1) == -1 && t_eq[1][0] == 0x1234 && t_flt[1][0] == EQF_VPTR && t_flt[1][2] == EQF_VPTR; t_eq[1][0] = EQ_VPTR;
    for (int i = 0; i < 3; i++) { t_flt[1][i] = 0x5678; ok &= eqtwin_use(1) == -1 && t_flt[1][i] == 0x5678; t_flt[1][i] = EQF_VPTR; ok &= stock(1); }
    CHECK(ok, "T8 one of the four objects has somebody else's functions: refused, all four left as they were");
    ok = eqtwin_use(1) == 0; t_eq[1][0] = 0x1234; ok &= eqtwin_use(0) == -1 && t_eq[1][0] == 0x1234; t_eq[1][0] = eqtwin_vptr();
    t_flt[1][1] = 0x5678; ok &= eqtwin_use(0) == 0 && out() && t_flt[1][1] == 0x5678 && eqtwin_use(1) == -1 && out() && t_flt[1][1] == 0x5678;
    CHECK(ok, "T9 the same while ours are in: theirs is not written over, and deck 2 does not come back");
    fresh(); eqtwin_init(FROM); t_mep = 0; ok = eqtwin_use(1) == -1; t_mep = 0x6000; t_chan[1][4] = 0; ok &= eqtwin_use(1) == -1 && eqtwin_use(0) == -1;
    CHECK(ok, "T10 no mixer, or no EQ object: refused");

    /* a hook in the player's own table, before and after */
    fresh(); eqtwin_init(FROM); eqtwin_use(1); t_vt[4] = (uintptr_t)hook; block(1); block(0); ok = g_hooked == 2; block(1); ok &= rows_are((uintptr_t)t_two[0]) && g_hooked == 3; t_vt[4] = EQ_FN_EXEC; block(1); ok &= g_hooked == 3;
    CHECK(ok, "T11 a hook in the player's own table counts for deck 2 as well, whenever it comes or goes");

    /* the sound on a thread of its own */
    fresh(); eqtwin_init(FROM); pthread_t t; pthread_create(&t, NULL, sound, NULL); bad = 0;
    for (int i = 0; i < 600; i++) { deck2(t_two[i & 1]); bad += eqtwin_use(1) != 0; deck2(t_two[~i & 1]); if (i % 5 == 0) usleep(100); bad += eqtwin_use(0) != 0; }
    t_stop = 1; pthread_join(t, NULL);
    CHECK(!bad && !t_bad_blocks && t_blocks > 100 && out(), "T12 in and out 600 times while the sound runs: no block with two tables in it"); printf("  %d blocks, %d with two tables\n", t_blocks, t_bad_blocks);
    RESULT();
}
