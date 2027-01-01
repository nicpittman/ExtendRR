/* eqset.c -- ExtendRR: which coefficient tables the player's channel EQ reads.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Equalizer::execute takes its tables from two literal words at the start of every block (rr108.h "d40"): one for HIGH, one
 * for MID with LOW behind it. We point them at tables of our own; no code of ours runs on the audio thread for that.
 *
 * A plain change of the words is heard when a knob is not in the middle: the filter goes on with the other profile's memory.
 * So a change walks: a table a little nearer to the new one, written into a buffer nobody reads, then the words, 130 times in
 * 1.8 s, every second or third block of sound (the player's own way with a knob: one step of 256 per block), and
 * the bench finds no change that the menu offers louder than turning a knob in the same place. Between two stable filters a straight line is
 * stable too (the stable (a1, a2) are a triangle), and in the middle position every table on the way is flat, because both
 * ends are. At the end the words point at the player's own tables for STOCK, at the d40 tables for DJM600, or at the buffer
 * that then holds the profile to the bit.
 *
 * Two lanes, each with words, buffers and a walk of its own. Lane 0 has the player's words: both decks run on it while
 * they have one style, else deck 1. Lane 1 has two words of our own, for deck 2 alone (eqtwin.c). Deck 2 changes lanes
 * only while both hold the same tables to the bit, so that change makes no sound: it leaves with a copy of what it hears, and
 * comes back when both have arrived at the same style.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "eqset.h"
#include "eqtwin.h"
#define logmsg xrr_log

const char *const EQP_NAME[EQP_N] = { "STOCK", "DJM600", "WIDE", "PRECISE", "SUB", "CUSTOM" };
int eqset_profile(const char *w) { for (int i = 0; i < EQP_N; i++) if (!strcasecmp(w, EQP_NAME[i])) return i; return -1; }

/* HIGH, then MID, then LOW at MID + 0x1400: what the two words need */
static float g_djm[EQP_ALL] __attribute__((aligned(8)));
typedef struct {
    float buf[3][EQP_ALL], from[EQP_ALL], to[EQP_ALL];
    int now, was, custom[EQC_N];                 /* the style asked for last, the one the walk began at */
    int at, last, step;                          /* the words: at buffer 0..2 (last: the one written last), AT_DJM, AT_STOCK */
} lane;
static lane g_l[2] __attribute__((aligned(8)));
static float g_new[EQP_ALL];
static int g_ok, g_apart, g_worker;              /* g_apart: deck 2 is on lane 1 */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
enum { AT_DJM = 3, AT_STOCK = 4 };
#define GET(v)    __atomic_load_n(&(v), __ATOMIC_RELAXED)                        /* changed under g_mx, read without it by the menu */
#define SET(v, x) __atomic_store_n(&(v), (x), __ATOMIC_RELAXED)
int eqset_now(int deck) { return GET(g_l[deck && GET(g_apart)].now); }
int eqset_ok(void) { return GET(g_ok); }
int eqset_from(int p) { return p == EQP_WIDE_ ? 1 : p == EQP_PRECISE_ ? 2 : p == EQP_SUB_ ? 3 : 0; }
int eqset_two(void) { return eqset_ok() && eqtwin_ok(); }
int eqset_apart(void) { return GET(g_apart); }
int eqset_moving(void) { return GET(g_l[0].step) < EQSET_STEPS || GET(g_l[1].step) < EQSET_STEPS; }

static const float *const *stock(void)
{
    static const float *const T[3] = { (const float *)(uintptr_t)EQ_TAB_HI, (const float *)(uintptr_t)EQ_TAB_MID, (const float *)(uintptr_t)EQ_TAB_LOW };
    return T;
}
static int word_is(uint32_t a, uint32_t w) { return *(const volatile uint32_t *)(uintptr_t)a == w; }
static uint32_t hi_of(const lane *l) { return l->at == AT_STOCK ? EQ_TAB_HI : (uint32_t)(uintptr_t)(l->at == AT_DJM ? g_djm : l->buf[l->at]); }
static uint32_t ml_of(const lane *l) { return l->at == AT_STOCK ? EQ_TAB_MID : (uint32_t)(uintptr_t)((l->at == AT_DJM ? g_djm : l->buf[l->at]) + EQP_FLOATS); }
static void tables_of(const lane *l, float *out)       /* what it plays now, also in the middle of a walk */
{
    if (l->at != AT_STOCK) memcpy(out, l->at == AT_DJM ? g_djm : l->buf[l->at], EQP_ALL * sizeof(float));
    else for (int b = 0; b < 3; b++) memcpy(out + b * EQP_FLOATS, stock()[b], EQP_FLOATS * sizeof(float));
}
static volatile uint32_t *lit_ml(const lane *l) { return l == g_l ? (volatile uint32_t *)(uintptr_t)EQ_LIT_MIDLOW : eqtwin_words(); }
static volatile uint32_t *lit_hi(const lane *l) { return l == g_l ? (volatile uint32_t *)(uintptr_t)EQ_LIT_HI : eqtwin_words() + 1; }

static int code_ok(void)
{
    return word_is(EQ_VT_EXEC, EQ_FN_EXEC) && word_is(EQ_LD_MID1, EQ_LD_MID1_W) && word_is(EQ_LD_MID2, EQ_LD_MID2_W) &&
           word_is(EQ_LD_HI1, EQ_LD_HI1_W) && word_is(EQ_LD_HI2, EQ_LD_HI2_W) &&
           word_is(EQ_ADD_LOW1, EQ_ADD_LOW_W) && word_is(EQ_ADD_LOW2, EQ_ADD_LOW_W) &&
           ((EQ_LIT_HI ^ EQ_LIT_MIDLOW) & ~(uintptr_t)0xfff) == 0 && EQ_TAB_LOW == EQ_TAB_MID + EQ_LOW_OFF && EQP_FLOATS * sizeof(float) == EQ_LOW_OFF;
}
/* both words to what l->at says; lane 0's page is the player's code, so it is writable only for the two stores */
static int point(const lane *l)
{
    volatile uint32_t *h = lit_hi(l), *m = lit_ml(l);
    void *pg = (void *)(uintptr_t)(EQ_LIT_MIDLOW & ~(uintptr_t)0xfff);
    if (*h == hi_of(l) && *m == ml_of(l)) return 0;
    if (l == g_l) {
        xrr_code_lock();
        if (mprotect(pg, 4096, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) { xrr_code_unlock(); return -1; }
        xrr_code_note(EQ_LIT_MIDLOW, "EQ table"); xrr_code_note(EQ_LIT_HI, "EQ table");
    }
    __atomic_store_n(m, ml_of(l), __ATOMIC_SEQ_CST);
    __atomic_store_n(h, hi_of(l), __ATOMIC_SEQ_CST);
    if (l == g_l) { __builtin___clear_cache((char *)m, (char *)(h + 1)); mprotect(pg, 4096, PROT_READ | PROT_EXEC); xrr_code_unlock(); }
    return 0;
}
static void settled(lane *l, int now) { SET(l->step, EQSET_STEPS); SET(l->now, now); }

int eqset_init(void)
{
    static const char *const NM[3] = { "HI", "MID", "LOW" };
    const float *const *st = stock();
    char why[128];
    if (!code_ok()) { logmsg("MIX_EQ_REFUSED Equalizer::execute not as expected -- EQ stock"); return -1; }
    if (!word_is(EQ_LIT_HI, EQ_TAB_HI) || !word_is(EQ_LIT_MIDLOW, EQ_TAB_MID)) {
        logmsg("MIX_EQ_REFUSED table words 0x%x / 0x%x not stock -- EQ stock",
               *(volatile uint32_t *)(uintptr_t)EQ_LIT_HI, *(volatile uint32_t *)(uintptr_t)EQ_LIT_MIDLOW);
        return -1;
    }
    for (int b = 0; b < 3; b++)
        if (eq600_build(b, st[b], g_djm + b * EQP_FLOATS, 2.0, why, sizeof why) != 0) { logmsg("MIX_EQ_REFUSED %s table: %s -- EQ stock", NM[b], why); return -1; }
    for (int i = 0; i < 2; i++) { g_l[i].at = AT_STOCK; settled(&g_l[i], EQP_STOCK); }
    SET(g_apart, 0); SET(g_ok, 1);
    logmsg("MIX_EQ_READY tables built: HI %+.1f dB at 13 kHz, MID %+.1f dB at 1 kHz, LOW %+.1f dB at 70 Hz (DJM600, full right; stock %+.1f / %+.1f / %+.1f); full left and centre stock",
           eq600_gain_db(g_djm + 255 * 5, 13000), eq600_gain_db(g_djm + EQP_FLOATS + 255 * 5, 1000), eq600_gain_db(g_djm + 2 * EQP_FLOATS + 255 * 5, 70),
           eq600_gain_db(st[0] + 255 * 5, 13000), eq600_gain_db(st[1] + 255 * 5, 1000), eq600_gain_db(st[2] + 255 * 5, 70));
    const float *const from[EQT_TABLES] = { st[0], g_djm, g_l[0].buf[0], g_l[0].buf[1], g_l[0].buf[2] };       /* all that lane 0's words can say */
    eqtwin_init(from);                           /* refused: one style for both decks, as before */
    return 0;
}

/* ------------------------------ the profiles ----------------------------- */
static const eqp_shape *profile_shape(int profile, const int custom[EQC_N], eqp_shape *own)
{
    if (profile == EQP_CUSTOM) { eqc_shape(custom, own); return own; }
    return profile == EQP_WIDE_ ? &EQP_WIDE : profile == EQP_PRECISE_ ? &EQP_PRECISE : profile == EQP_SUB_ ? &EQP_SUB : &EQP_PLAYER;
}
float eqset_centre(int profile, const int custom[EQC_N]) { eqp_shape own; return profile_shape(profile, custom, &own)->band[EQ600_MID].f; }
int eqset_row(int profile, const int custom[EQC_N], int band, int r, float out[5], double *top)
{
    static struct { eqp_shape s; double cap; } seen[2]; static int turn;      /* the menu's thread only; two: each deck its own */
    eqp_shape own;
    if (!eqset_ok() || band < 0 || band > 2 || r < 0 || r >= EQ600_ROWS) return -1;
    if (profile == EQP_STOCK || profile == EQP_DJM600) {
        const float *t = profile == EQP_STOCK ? stock()[band] : g_djm + band * EQP_FLOATS;
        memcpy(out, t + 5 * r, 5 * sizeof(float));
        if (top) *top = profile == EQP_STOCK ? 6 : 12;
        return 0;
    }
    const eqp_shape *s = profile_shape(profile, custom, &own);
    if (memcmp(&seen[turn].s, s, sizeof *s)) turn ^= 1;
    if (memcmp(&seen[turn].s, s, sizeof *s) || seen[turn].cap == 0) { seen[turn].cap = eqp_cap(s, stock()); seen[turn].s = *s; }
    double cap = seen[turn].cap;
    if (cap <= 0) return -1;
    eqp_step(s, cap, band, stock()[band], r, out);
    if (top) *top = 6 * cap;
    return 0;
}


/* ------------------------------- the walk -------------------------------- */
/* under g_mx. The words are what we left there, or somebody else changed them: then hands off */
static void give_up(int now)                     /* now: what lane 0 is left with */
{
    SET(g_ok, 0);
    settled(&g_l[0], now); settled(&g_l[1], now);
    if (g_apart && eqtwin_use(0) == 0) SET(g_apart, 0);
}
static int ours(const lane *l)
{
    uint32_t h = *lit_hi(l), m = *lit_ml(l);
    if (h == hi_of(l) && m == ml_of(l)) return 1;
    logmsg("MIX_EQ_REFUSED table words changed by someone else (0x%x / 0x%x) -- left alone", h, m);
    give_up(EQP_STOCK);
    return 0;
}
static int all_ours(void) { return g_ok && ours(&g_l[0]) && (!g_apart || ours(&g_l[1])); }
static void to(lane *l, int at)
{
    int was = l->at, er;
    l->at = at;
    if (point(l) == 0) return;
    er = errno; l->at = AT_STOCK;
    int stuck = point(l) != 0;
    if (stuck) l->at = was;
    logmsg("MIX_EQ_REFUSED mprotect errno %d -- EQ %s", er, stuck ? "stays on the last table" : "stock");
    give_up(stuck ? l->was : EQP_STOCK);
}
static void step(lane *l)
{
    if (!g_ok || l->step >= EQSET_STEPS) return;
    SET(l->step, l->step + 1);
    int last = l->step == EQSET_STEPS;
    if (last && l->now <= EQP_DJM600) to(l, l->now == EQP_STOCK ? AT_STOCK : AT_DJM);
    else {
        int b = l->last = (l->last + 1) % 3;      /* the sound left this one two steps ago, or was never there */
        float k = (float)l->step / EQSET_STEPS;
        if (last) memcpy(l->buf[b], l->to, sizeof l->to);
        else for (int i = 0; i < EQP_ALL; i++) l->buf[b][i] = l->from[i] + (l->to[i] - l->from[i]) * k;
        to(l, b);
    }
    if (last && g_ok) logmsg("MIX_EQ %s%s", l->now == EQP_DJM600 ? "DJM600: boost to +12 dB" : EQP_NAME[l->now], !g_apart ? "" : l == g_l ? " (deck 1)" : " (deck 2)");
}
static int same_style(void) { const lane *a = &g_l[0], *b = &g_l[1]; return a->now == b->now && (a->now != EQP_CUSTOM || !memcmp(a->custom, b->custom, sizeof a->custom)); }
int eqset_step(void)
{
    pthread_mutex_lock(&g_mx);
    if (eqset_moving() && all_ours()) {
        step(&g_l[0]);
        if (g_apart) step(&g_l[1]);
        if (g_apart && !eqset_moving() && same_style() && eqtwin_use(0) == 0) SET(g_apart, 0);       /* both have the same tables: together again */
    }
    int more = eqset_moving();
    if (!more) g_worker = 0;                      /* under the lock: whoever asks next starts another worker */
    pthread_mutex_unlock(&g_mx);
    return more;
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("eq", "xrr-eq");
    do usleep(EQSET_STEP_MS * 1000); while (eqset_step());
    return NULL;
}
static int part(void)                            /* deck 2 to lane 1, with everything as it is, a walk on its way included */
{
    const lane *a = &g_l[0]; lane *b = &g_l[1];
    if (!eqtwin_ok()) return -1;
    b->at = b->last = (b->last + 1) % 3;         /* the sound may still be in the one it had when the decks came together */
    tables_of(a, b->buf[b->at]);
    memcpy(b->from, a->from, sizeof b->from); memcpy(b->to, a->to, sizeof b->to); memcpy(b->custom, a->custom, sizeof b->custom);
    b->was = a->was;
    if (point(b) != 0 || eqtwin_use(1) != 0) return -1;
    SET(b->now, a->now); SET(b->step, a->step); SET(g_apart, 1);
    return 0;
}

int eqset_go(int who, int profile, const int custom[EQC_N])
{
    if (profile < 0 || profile >= EQP_N || who < 1 || who > EQ_BOTH) return -1;
    pthread_mutex_lock(&g_mx);
    int rc = all_ours() ? 0 : -1;
    const float *const *st = stock();
    if (!rc && profile == EQP_STOCK) for (int b = 0; b < 3; b++) memcpy(g_new + b * EQP_FLOATS, st[b], EQP_FLOATS * sizeof(float));
    else if (!rc && profile == EQP_DJM600) memcpy(g_new, g_djm, sizeof g_new);
    else if (!rc) {
        eqp_shape own; char why[128]; double top; const eqp_shape *s = profile_shape(profile, custom, &own);
        if (eqp_build(s, st, g_new, &top, why, sizeof why) != 0) { logmsg("MIX_EQ_REFUSED %s: %s -- the EQ stays as it is", EQP_NAME[profile], why); rc = -1; }
        else logmsg("MIX_EQ_BUILT %s: LOW %.0f Hz, MID %.0f Hz Q %.2f, HIGH %.0f Hz, full right %+.1f dB", EQP_NAME[profile],
                    (double)s->band[EQ600_LOW].f, (double)s->band[EQ600_MID].f, (double)s->band[EQ600_MID].q, (double)s->band[EQ600_HI].f, top);
    }
    if (!rc && who != EQ_BOTH && !g_apart) rc = part();
    if (rc) { pthread_mutex_unlock(&g_mx); return -1; }
    for (int i = 0; i < (g_apart ? 2 : 1); i++) if (who & (1 << i)) {
        lane *l = &g_l[i];
        tables_of(l, l->from); memcpy(l->to, g_new, sizeof l->to);
        if (profile == EQP_CUSTOM) memcpy(l->custom, custom, sizeof l->custom);
        if (l->step == EQSET_STEPS) l->was = l->now;
        SET(l->now, profile); SET(l->step, 0);
    }
    int start = !g_worker;
    g_worker = 1;
    pthread_mutex_unlock(&g_mx);
    if (start) {
        if (!eqset_step()) return eqset_ok() ? 0 : -1;      /* the first step here: whoever asks hears at once if the words cannot be written */
        pthread_t t; pthread_attr_t a;
        pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 128 * 1024);
        if (pthread_create(&t, &a, worker, NULL) != 0) { logmsg("MIX_EQ no thread: the walk runs here"); worker(NULL); }
        pthread_attr_destroy(&a);
    }
    return 0;
}

/* ------------------------------- the knobs ------------------------------- */
int eqset_knobs(int deck, int knob[3], int *isolator)
{
    uint32_t ch, eq, vt, k[3];
    if (!eqset_ok() || eqtwin_channel(deck, &ch) || rrp_peek_word(ch + IC_EQ_ACTIVE, &eq) || !eq || rrp_peek_word(eq, &vt)) return -1;
    if ((vt != EQ_VPTR && vt != ISO_VPTR && vt != eqtwin_vptr()) || rrp_peek(eq + ISO_VOL, k, sizeof k)) return -1;
    for (int i = 0; i < 3; i++) {
        float f; memcpy(&f, &k[i], 4);
        if (!(f >= 0.0f && f <= 1.0f)) return -1;
        knob[i] = (int)(0.5f + f * 255.0f);       /* as the player picks the step */
    }
    *isolator = vt == ISO_VPTR;
    return 0;
}
