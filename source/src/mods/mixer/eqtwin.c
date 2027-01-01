/* eqtwin.c -- ExtendRR: EQ tables of its own for deck 2, so that each deck can have its own style.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both decks run Equalizer::execute, and that takes its tables from two words both decks share (rr108.h "d40"). It gives each
 * row it picks from them to three filter objects (HIGH, MID, LOW), through their table of functions; each deck's EQ object
 * has three of its own, made with it. That is where we come in, for deck 2 only and only while its style is another one:
 *
 *   its EQ object       our h_exec stands where execute was: it notes which tables deck 2 has now, calls whatever stands in
 *                       the player's own table (the routine, or a hook on it), and forgets it. So a block has one set
 *                       of tables from its first sample to its last, as the routine itself does it
 *   its three filters   our h_set stands where setCoefficients was: in such a block it takes the row with the same number from
 *                       deck 2's tables and gives that one to the player's setCoefficients. In any other block it gives on
 *                       what came
 *
 * All the sums are done by the player's routine, where it lies. Nothing of it is copied, neither here nor in RAM, no
 * instruction and no word of the program is changed for deck 2, and no page is made writable. Our two tables of functions
 * hold addresses only, each compared with the player's before anything is changed. Going in and out is one word, in the EQ
 * object. With one style for both decks it is the player's again; h_set then stays in the filters and only hands on, so
 * nothing has to wait for a block that may be on its way.
 * Audio thread (h_exec, h_set): no lock, no call to the system, no log; what looks odd is counted.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "eqtwin.h"
#define logmsg xrr_log
#define LOAD(v)     __atomic_load_n(&(v), __ATOMIC_SEQ_CST)
#define STORE(v, x) __atomic_store_n(&(v), (x), __ATOMIC_SEQ_CST)

typedef void (*fn_exec)(void *self, const float *in, float *out, int n);
typedef void (*fn_set)(void *filter, const float *row);

static uint32_t g_words[2] = { EQ_TAB_MID, EQ_TAB_HI };       /* deck 2's: MID with LOW behind it, HIGH. HIGH is written last, and MID always begins where HIGH ends */
static uint32_t g_from[EQT_TABLES];                           /* where each set of tables begins that deck 1 can be on */
static uint32_t g_now;                                        /* the audio thread's: where this block's tables begin; 0 = no block of deck 2's own */
static unsigned g_odd;                                        /* rows that are in none of them */
static int g_ok;
static uint32_t g_obj;                                        /* deck 2's EQ object while ours is in it */

/* ------------------------------- audio --------------------------------- */
static void h_set(void *filter, const float *row)
{
    uint32_t now = g_now;
    if (now) {
        uint32_t at = (uint32_t)(uintptr_t)row, off = 0;
        int i = 0;
        while (i < EQT_TABLES && (off = at - g_from[i]) >= 3 * EQ_LOW_OFF) i++;      /* below the start: a very big number */
        if (i < EQT_TABLES && off % EQ_ROW_BYTES == 0) row = (const float *)(uintptr_t)(now + off);
        else __atomic_store_n(&g_odd, g_odd + 1, __ATOMIC_RELAXED);                  /* the player's row, as it came */
    }
    CALL(fn_set, EQ_FN_SET)(filter, row);
}
static void h_exec(void *self, const float *in, float *out, int n)
{
    g_now = LOAD(g_words[1]);
    CALL(fn_exec, U32(EQ_VT_EXEC, 0))(self, in, out, n);
    g_now = 0;
}

/* As the player's two tables, with ours in one place of each: offset, type information, functions. In rr108.h, in their order */
#define AT(a) (const void *)(uintptr_t)(a)
static const void *const g_vt[EQ_VT_WORDS] = { EQ_VT_LIST(AT, (const void *)h_exec) };
static const void *const g_fvt[EQF_VT_WORDS] = { EQF_VT_LIST(AT, (const void *)h_set) };
#undef AT
#define AT(a) (a)
static const uint32_t STOCK_VT[EQ_VT_WORDS] = { EQ_VT_LIST(AT, EQ_FN_EXEC) }, STOCK_FVT[EQF_VT_WORDS] = { EQF_VT_LIST(AT, EQ_FN_SET) };
#undef AT
static uint32_t ours_f(void) { return (uint32_t)(uintptr_t)(g_fvt + 2); }

int eqtwin_ok(void) { return g_ok; }
volatile uint32_t *eqtwin_words(void) { return g_words; }
uint32_t eqtwin_vptr(void) { return (uint32_t)(uintptr_t)(g_vt + 2); }

/* ------------------------------- check --------------------------------- */
static int sum_is(uint32_t at, uint32_t words, uint32_t want)            /* read a little at a time, never kept */
{
    uint32_t sum = 0x811c9dc5u; uint8_t b[64];
    for (uint32_t end = at + 4 * words, n; at < end; at += n) {
        n = end - at < sizeof b ? end - at : sizeof b;
        if (rrp_peek(at, b, n)) return 0;
        for (uint32_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 0x01000193u;
    }
    return sum == want;
}
int eqtwin_init(const float *const from[EQT_TABLES])
{
    uint32_t v[EQ_VT_WORDS], f[EQF_VT_WORDS];
    _Static_assert(EQ_TAB_MID == EQ_TAB_HI + EQ_LOW_OFF && EQ_TAB_LOW == EQ_TAB_MID + EQ_LOW_OFF, "the player's three tables lie one behind the other");
    if (g_ok) return 0;
    if (!sum_is(EQ_FN_EXEC, EQ_FN_WORDS, EQ_FN_SUM) || !sum_is(EQ_FN_SET, EQ_SET_WORDS, EQ_SET_SUM)) {
        logmsg("MIX_EQ_TWIN refused: the EQ routine is another one -- one style for both decks"); return -1;
    }
    if (rrp_peek(EQ_VT, v, sizeof v) || rrp_peek(EQF_VT, f, sizeof f) || memcmp(v, STOCK_VT, sizeof v) || memcmp(f, STOCK_FVT, sizeof f)) {
        logmsg("MIX_EQ_TWIN refused: the EQ's or the filters' functions are others -- one style for both decks"); return -1;
    }
    for (int i = 0; i < EQT_TABLES; i++) g_from[i] = (uint32_t)(uintptr_t)from[i];
    STORE(g_ok, 1);
    logmsg("MIX_EQ_TWIN ready: the EQ routine and its filters are as expected");
    return 0;
}

int eqtwin_channel(int deck, uint32_t *out)
{
    uint32_t me, v[2], ch, w, nr;
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek(me, v, 8) || !v[0] || v[1] < v[0] || v[1] - v[0] > 64) return -1;
    for (uint32_t p = v[0]; p + 4 <= v[1]; p += 4) {
        if (rrp_peek_word(p, &ch) || !ch || rrp_peek_word(ch, &w) || w != MIXCH_VPTR || rrp_peek_word(ch + EQK_CHANNEL, &nr) || nr != (uint32_t)deck) continue;
        *out = ch;
        return 0;
    }
    return -1;
}

/* ------------------------------ in and out ------------------------------- */
static int swap(uint32_t obj, uint32_t from, uint32_t to)                /* an object's first word: which functions it has */
{
    uint32_t have;
    return !rrp_peek_word(obj, &have) && have == from && __atomic_compare_exchange_n((uint32_t *)(uintptr_t)obj, &have, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) ? 0 : -1;
}
static int enter(void)
{
    uint32_t ch, obj, f[EQO_NFILTERS], w, mine = ours_f(), did = 0;
    if (eqtwin_channel(1, &ch) || rrp_peek_word(ch + IC_EQ, &obj) || !obj || rrp_peek(obj + EQO_FILTERS, f, sizeof f)) return -1;
    int ok = 1;
    for (int i = 0; ok && i < EQO_NFILTERS; i++) {
        if (!rrp_peek_word(f[i], &w) && w == mine) continue;              /* there since the last time */
        if (swap(f[i], EQF_VPTR, mine) == 0) did |= 1u << i; else ok = 0;
    }
    if (ok && swap(obj, EQ_VPTR, eqtwin_vptr()) == 0) { g_obj = obj; return 0; }
    for (int i = 0; i < EQO_NFILTERS; i++) if (did >> i & 1) swap(f[i], mine, EQF_VPTR);      /* all four, or none */
    return -1;
}
static int leave(void)
{
    if (!g_obj || swap(g_obj, eqtwin_vptr(), EQ_VPTR)) return -1;
    g_obj = 0;
    return 0;
}
int eqtwin_use(int on)
{
    if (!g_ok) return -1;
    if (on ? enter() : leave()) { logmsg("MIX_EQ_TWIN deck 2's EQ object is not as expected -- left alone"); return -1; }
    logmsg("MIX_EQ_TWIN deck 2 on %s", on ? "its own tables" : "the player's tables");
    return 0;
}
void eqtwin_poll(void)
{
    static unsigned last;
    unsigned n = __atomic_load_n(&g_odd, __ATOMIC_RELAXED);
    if (n != last) logmsg("MIX_EQ_ODD %u rows of the EQ were in none of our tables: deck 2 played them as they came", n);
    last = n;
}
