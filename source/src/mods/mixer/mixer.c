/* mixer.c -- ExtendRR mixer module (d40): DJM-600 style channel EQ, Beat FX on MIC / AUX,
 * mic peak log.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings:  mixer = on          (default off: nothing below runs)
 *            eqcurve = djm600 | wide | precise | sub | custom   (default stock; the MODS menu changes it for this boot)
 *            eqcurve2 = the same words for deck 2 alone   (default: as eqcurve)
 *            eq_low, eq_mid, eq_high, eq_from   (CUSTOM: its three frequencies, and whose widths it has)
 *            mic_peaks = on      (default off; the mic peak log)
 * Addresses: rr108.h "d40".
 *
 * 1. Channel EQ (UTILITY EQ CURVE = EQ). The stock EQ reads its three 256-step coefficient tables
 *    through two literal words in Equalizer::execute, which we point at tables of our own (eqset.c):
 *    DJM600: steps 0..130 copied from the stock tables (cut side and centre bit-exact stock), 131..255
 *    redrawn with the same shape and twice the stock dB (+6 -> +12 dB; eq600.c). WIDE, PRECISE, SUB
 *    and CUSTOM: other corners and widths with the stock gain at every step (eqprof.c). STOCK = the
 *    stock words back. No audio-thread code of ours; the mic EQ and AUX (no EQ stage) are not touched.
 *    Nothing of Pioneer's is in the repo: the copy is made in RAM. Only DJM600 also does something
 *    while EQ CURVE = ISOLATOR (1b).
 * 2. Beat FX on MIC / AUX. The engine runs Beat FX on the mic (select 2) or AUX (select 6); only
 *    the panel switch handler refuses those values. SHIFT + moving the Beat FX channel switch to
 *    position 0 picks MIC, to position 1 AUX (the stock handler runs first; the positions' panel
 *    labels are *unconfirmed*, logged). Moving the switch without SHIFT is all stock. The menu line
 *    does the same (and SWITCH = back to the switch's own value). Readout "FX: MIC" / "FX: AUX".
 * 3. Mic peak log: the mic's TwoBandEqualizer execute is wrapped (stock first; only the mic has one,
 *    CODE: InputChannel ctor 0x77414) to keep the peaks of its input and output and the samples at
 *    or over 1.0 (full scale, *unconfirmed* at this point of the chain); the poll thread logs a line every
 *    2 s while the mic carries sound. Audio thread: no locks, no allocation, no log.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/msgask.h"
#include "../../ui/say.h"
#include "mixer.h"
#include "eqset.h"
#include "eqtwin.h"
#define logmsg xrr_log

static int g_running;                            /* init succeeded */
static volatile int g_off;                       /* mixer = off while running */

/* --------------------------------- small helpers ---------------------------------------- */
static int word_is(uint32_t a, uint32_t w) { return *(const volatile uint32_t *)(uintptr_t)a == w; }
static float db_f(float a)                       /* 20 log10(a), a > 0; no libm */
{
    if (!(a > 1e-10f)) return -200.0f;
    union { float f; uint32_t u; } v = { a };
    int e = (int)((v.u >> 23) & 0xff) - 127;
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;      /* m in [1, 2) */
    float m = v.f, z = (m - 1) / (m + 1), z2 = z * z;
    float ln = 2 * z * (1 + z2 * (1.0f / 3 + z2 * (1.0f / 5 + z2 * (1.0f / 7 + z2 / 9)))) + e * 0.69314718f;
    return ln * 8.6858896f;                      /* 20 / ln 10 */
}

/* ------------------------------------ 1. channel EQ --------------------------------------- */
static pthread_mutex_t g_eqmx = PTHREAD_MUTEX_INITIALIZER;
static int g_custom[2][EQC_N];                   /* CUSTOM on each deck: each value's place in its list (eqprof.h) */

static void custom_from_file(void)
{
    static const char *const KEY[] = { "eq_low", "eq_mid", "eq_high" };
    char v[16];
    int *c = g_custom[0];
    eqc_start(xrr_cfg("eq_from", v, sizeof v) ? eqset_from(eqset_profile(v)) : 0, c);
    for (int w = EQC_LOW; w <= EQC_HIGH; w++) {
        int x = 0; const char *p = v;
        if (!xrr_cfg(KEY[w], v, sizeof v)) continue;
        while (*p >= '0' && *p <= '9' && x < 100000) x = x * 10 + (*p++ - '0');
        if (x > 0 && !*p) c[w] = eqc_nearest(w, x);      /* a value between two steps, or outside: the nearest step */
    }
    memcpy(g_custom[1], c, sizeof g_custom[1]);
}

/* ---- 1b. ISOLATOR (d41): the same setting raises the ISOLATOR boost to +12 dB ----
 * Each deck's Isolator reads its gain table through its own pointer (+96); we point it at a table
 * built in RAM from the stock one (steps 0-131 copied: kill and centre bit-exact; above, each gain
 * squared = twice the stock dB). volumeConvert reads the pointer on every knob move and on every
 * UTILITY EQ CURVE change (CODE, rr108.h "d41"), so the boost follows the mode on its own. After a
 * switch the poll thread (within 250 ms) has the message thread run volumeConvert once more for each
 * active isolator with its stored knob values, so the knobs' current positions take the new table
 * without a knob move. Not from init: the library loads on a thread that is not the message thread.
 * The panel's knob moves most likely run on another thread (d40 log: panel handlers on a thread
 * other than the message thread; *unconfirmed* for the EQ knobs): if a knob moves during our call,
 * we read the band value again after it and call once more if it changed, so the last call carries
 * the newest value. */
#define ISO_MAX 8
static float g_iso_tab[ISO_ROWS] __attribute__((aligned(8)));
static void *g_iso_ch[ISO_MAX], *g_iso[ISO_MAX];
static int g_iso_n, g_iso_ok, g_iso_on;          /* on: bit 0 deck 1, bit 1 deck 2 */
typedef void (*fn_volconv)(void *self, int band, float v);

static uint32_t ours_iso(void) { return (uint32_t)(uintptr_t)g_iso_tab; }
static int iso_code_ok(void)
{
    return word_is(ISO_SLOT_VOLCONV, ISO_FN_VOLCONV) && word_is(ISO_VOLCONV_LD, ISO_VOLCONV_LD_W) &&
           word_is(ISO_CVG_LD, ISO_CVG_LD_W) && word_is(ISO_TAB_STOCK + 4 * 254, ISO_TOP_W) &&
           word_is(ISO_TAB_STOCK + 4 * 255, ISO_TOP_W) && ISO_ROWS == ISO600_ROWS &&
           ISO_UNITY_FIRST == ISO600_UNITY_FIRST && ISO_UNITY_LAST == ISO600_UNITY_LAST;
}

static int iso_init(void)
{
    if (!iso_code_ok()) { logmsg("MIX_ISO_REFUSED Isolator code or gain table not as expected -- ISOLATOR stock"); return -1; }
    char why[128];
    if (iso600_build((const float *)(uintptr_t)ISO_TAB_STOCK, g_iso_tab, why, sizeof why) != 0) {
        logmsg("MIX_ISO_REFUSED gain table: %s -- ISOLATOR stock", why); return -1;
    }
    void *me = *(void **)(uintptr_t)A_ME_SINGLETON;
    if (!me) { logmsg("MIX_ISO_REFUSED no MixerEngine -- ISOLATOR stock"); return -1; }
    void **b = *(void ***)me, **e = *(void ***)((char *)me + 4);
    if (!b || e < b || e - b > 16) { logmsg("MIX_ISO_REFUSED mixer input list looks wrong -- ISOLATOR stock"); return -1; }
    int n = 0;
    for (void **p = b; p < e; p++) {
        if (!*p || U32(*p, 0) != MIXCH_VPTR) continue;                /* decks only (AUX runs no EQ) */
        void *iso = (void *)(uintptr_t)U32(*p, IC_ISO);
        if (!iso || U32(iso, 0) != ISO_VPTR || U32(iso, ISO_GAINTAB) != ISO_TAB_STOCK) {
            logmsg("MIX_ISO_REFUSED deck channel %d: isolator %p vptr 0x%x table 0x%x not stock -- ISOLATOR stock",
                   n, iso, iso ? U32(iso, 0) : 0, iso ? U32(iso, ISO_GAINTAB) : 0);
            return -1;
        }
        if (n == ISO_MAX) { logmsg("MIX_ISO_REFUSED more than %d deck channels -- ISOLATOR stock", ISO_MAX); return -1; }
        g_iso_ch[n] = *p; g_iso[n] = iso; n++;
    }
    if (!n) { logmsg("MIX_ISO_REFUSED no deck channel -- ISOLATOR stock"); return -1; }
    g_iso_n = n; g_iso_ok = 1;
    logmsg("MIX_ISO_READY %d deck isolators; gain table built: full right %+.1f dB (stock %+.1f), kill and centre stock",
           n, iso600_db(g_iso_tab[ISO_ROWS - 1]), iso600_db(((const float *)(uintptr_t)ISO_TAB_STOCK)[ISO_ROWS - 1]));
    return 0;
}

static volatile int g_iso_refreshed, g_iso_pending;
static void *msg_isorefresh(void *arg)            /* message thread */
{
    (void)arg;
    int k = 0;
    for (int i = 0; i < g_iso_n; i++) {
        void *iso = g_iso[i];
        uint32_t t = U32(iso, ISO_GAINTAB);
        if (U32(g_iso_ch[i], IC_EQ_ACTIVE) != (uint32_t)(uintptr_t)iso || U32(iso, 0) != ISO_VPTR ||
            (t != ISO_TAB_STOCK && t != ours_iso())) continue;
        for (int band = 0; band < 3; band++) {
            uint32_t u = U32(iso, ISO_VOL + 4 * band);
            for (int tries = 0; tries < 2; tries++) {
                float v;
                memcpy(&v, &u, 4);
                if (!(v >= 0.0f && v <= 1.0f)) break;                  /* never pass an odd value on */
                CALL(fn_volconv, ISO_FN_VOLCONV)(iso, band, v);
                uint32_t u2 = U32(iso, ISO_VOL + 4 * band);            /* a knob move meanwhile? */
                if (u2 == u) break;
                u = u2;
            }
        }
        k++;
    }
    g_iso_refreshed = k;
    return NULL;
}

/* Under g_eqmx. on: the decks that get the boost, the others stock. 0 = done. */
static int iso_set(int on)
{
    for (int i = 0; i < g_iso_n; i++) {
        uint32_t t = U32(g_iso[i], ISO_GAINTAB);
        if (U32(g_iso[i], 0) != ISO_VPTR || (t != ISO_TAB_STOCK && t != ours_iso())) {
            logmsg("MIX_ISO_REFUSED deck isolator %d changed by someone else (vptr 0x%x, table 0x%x) -- left alone",
                   i, U32(g_iso[i], 0), t);
            for (int j = 0; j < g_iso_n; j++)                          /* ours goes back to stock */
                if (U32(g_iso[j], 0) == ISO_VPTR && U32(g_iso[j], ISO_GAINTAB) == ours_iso()) {
                    __atomic_store_n((volatile uint32_t *)((char *)g_iso[j] + ISO_GAINTAB), ISO_TAB_STOCK, __ATOMIC_SEQ_CST);
                    logmsg("MIX_ISO deck isolator %d back on the stock table", j);
                    g_iso_pending = 1;
                }
            g_iso_ok = 0;
            return -1;
        }
    }
    for (int i = 0; i < g_iso_n; i++)
        __atomic_store_n((volatile uint32_t *)((char *)g_iso[i] + ISO_GAINTAB), on >> (U32(g_iso_ch[i], EQK_CHANNEL) & 1) & 1 ? ours_iso() : ISO_TAB_STOCK, __ATOMIC_SEQ_CST);
    g_iso_pending = 1;
    logmsg("MIX_ISO %s%s (%d deck isolators, table 0x%x)", on ? "DJM600: boost to +12 dB" : "STOCK", on == 1 ? ", deck 1" : on == 2 ? ", deck 2" : "", g_iso_n, on ? ours_iso() : ISO_TAB_STOCK);
    return 0;
}

static void iso_poll(void)                       /* poll thread */
{
    if (!g_iso_pending) return;
    g_iso_pending = 0;
    g_iso_refreshed = -1;
    if (rrp_ask("the EQ knobs", msg_isorefresh, NULL, RRP_ASK_MS) == RRP_NO_ANSWER) { g_iso_pending = 1; return; }      /* the next look asks again; no lock held */
    int k = g_iso_refreshed;
    if (k < 0) logmsg("MIX_ISO_KNOBS the message thread did not run the re-read -- the table applies at the next knob move");
    else logmsg("MIX_ISO_KNOBS %d of %d deck isolators re-read the knobs (only those active on a known table)", k, g_iso_n);
}

/* The profile of the EQ, and with DJM600 also the ISOLATOR's +12 dB (every other profile: the stock isolator) */
static int eq_set(int who, int profile, const int *custom)
{
    if (!g_running || (!eqset_ok() && !g_iso_ok) || profile < 0 || profile >= EQP_N || who < 1 || who > EQ_BOTH) return -1;
    if ((profile > EQP_DJM600 && !eqset_ok()) || (who != EQ_BOTH && !eqset_two())) return -1;
    int rc = 0, k[EQC_N];
    pthread_mutex_lock(&g_eqmx);
    memcpy(k, custom ? custom : g_custom[who == 2], sizeof k);
    if (eqset_ok() && eqset_go(who, profile, k) != 0) rc = -1;
    else if (profile == EQP_CUSTOM) for (int d = 0; d < 2; d++) if (who >> d & 1) memcpy(g_custom[d], k, sizeof k);
    int on = profile == EQP_DJM600 ? g_iso_on | who : g_iso_on & ~who;
    if (g_iso_ok && (rc == 0 || who == EQ_BOTH) && on != g_iso_on) { if (iso_set(on) == 0) g_iso_on = on; else { g_iso_on = 0; rc = -1; } }
    pthread_mutex_unlock(&g_eqmx);
    return rc;
}
static void eq_said(int who, int profile)        /* for the log: what could be heard of it. In the centre all styles are flat, and on ISOLATOR only DJM600 does anything */
{
    int k[2][3] = { { -1, -1, -1 }, { -1, -1, -1 } }, iso = -1;
    for (int d = 0; d < 2; d++) eqset_knobs(d, k[d], &iso);
    logmsg("MIX_EQ_ASKED %s%s: EQ CURVE is %s; knobs of 255, LOW MID HIGH: deck 1 %d %d %d, deck 2 %d %d %d", EQP_NAME[profile], who == EQ_BOTH ? "" : who == 1 ? " (deck 1)" : " (deck 2)",
           iso < 0 ? "not known" : iso ? "ISOLATOR" : "EQ", k[0][EQ600_LOW], k[0][EQ600_MID], k[0][EQ600_HI], k[1][EQ600_LOW], k[1][EQ600_MID], k[1][EQ600_HI]);
}
int xrr_mixer_set_eq_deck(int who, int profile, const int *custom)
{
    int rc = g_off ? -1 : eq_set(who, profile, custom);
    if (!rc) eq_said(who, profile);
    return rc;
}
int xrr_mixer_eq_styles(int p[EQP_N])
{
    int n = 0;
    p[n++] = EQP_STOCK;
    if (eqset_ok()) { p[n++] = EQP_SUB_; p[n++] = EQP_WIDE_; p[n++] = EQP_PRECISE_; }
    p[n++] = EQP_DJM600;
    if (eqset_ok()) p[n++] = EQP_CUSTOM;
    return n;
}
int xrr_mixer_eq_centred(int *isolator)
{
    int k[3], iso = 0, mid = 1;
    *isolator = 0;
    for (int d = 0; d < 2; d++) {
        if (eqset_knobs(d, k, &iso)) return 0;
        *isolator |= iso;
        mid &= k[0] >= 124 && k[0] <= 131 && k[1] >= 124 && k[1] <= 131 && k[2] >= 124 && k[2] <= 131;
    }
    return mid;
}
float xrr_mixer_iso_gain(int louder, int step)
{
    if (!g_iso_ok || step < 0 || step >= ISO_ROWS) return -1;
    return louder ? g_iso_tab[step] : ((const float *)(uintptr_t)ISO_TAB_STOCK)[step];
}
int xrr_mixer_set_eq(int profile) { return xrr_mixer_set_eq_deck(EQ_BOTH, profile, NULL); }
int xrr_mixer_eq(int deck)
{
    int e = eqset_now(deck);
    return e == EQP_STOCK && g_iso_on >> deck & 1 ? EQP_DJM600 : e;      /* only the isolator could be switched: it is not STOCK */
}
const int *xrr_mixer_eq_custom(int deck) { return g_custom[deck & 1]; }
static const char *name_of(int deck)
{
    int e = eqset_now(deck), iso = g_iso_on >> deck & 1;
    if (e == EQP_STOCK && iso) return "DJM600 ISO";            /* one of the two could not be switched */
    return e == EQP_DJM600 && !iso ? "DJM600 EQ" : EQP_NAME[e];
}
const char *xrr_mixer_eq_name(void)
{
    static char two[28];
    const char *a = name_of(0), *b = name_of(1);
    if (!strcmp(a, b)) return a;
    snprintf(two, sizeof two, "%s / %s", a, b);
    return two;
}

/* ------------------------------------ 2. Beat FX on MIC / AUX ------------------------------ */
typedef int  (*fn_bfxch)(void *mi, int sw);
typedef void (*fn_setsel)(void *dj, int sel);
typedef int  (*fn_getsel)(void *dj);
static int g_fx_ok;
static volatile int g_shift[3];
static volatile unsigned g_fx_bad;

static void *find_mi(void)
{
    void *mgr = *(void **)(uintptr_t)(A_UIOBJMGR_HOLDER + 0x110);
    if (!mgr) return NULL;
    void *mixer = *(void **)((char *)mgr + 0xe4);
    if (!mixer) return NULL;
    void *mi = *(void **)((char *)mixer + 0xa0);
    return mi && *(uint32_t *)mi == MSI_VPTR ? mi : NULL;
}
static int get_sel(void)
{
    void *dj = xrr_dj();
    return dj ? CALL(fn_getsel, A_DJ_GETBFXSEL)(dj) : -1;
}
static int sel_to_fx(int sel) { return sel == BFXSEL_MIC ? MIX_FX_MIC : sel == BFXSEL_AUX ? MIX_FX_AUX : MIX_FX_SWITCH; }
const char *xrr_mixer_fx_name(int w) { return w == MIX_FX_MIC ? "MIC" : w == MIX_FX_AUX ? "AUX" : "SWITCH"; }

/* d41: the engine takes a select later (CODE: BeatEffectManager::setBeatEffectSelectChannel 0x6abdc
 * stores the request at +4; getBeatEffectSelectChannel 0x6abd4 reads +0; operateBeatEffect copies
 * +4 to +0 when a fade ends, 0x6b954-0x6b968, in the audio path and only while the selected
 * channel's update runs it). How long that takes: *unconfirmed* (d40 run 1: taken within 1.4 s).
 * So nothing reads the select back right after setting it: the log says what was asked; the poll
 * thread looks every 250 ms and logs one MIX_FX_CHECK line when the engine reports the value
 * ("taken within N ms"), or NOT TAKEN after 3 s. Until then xrr_mixer_info reports the value
 * asked (the menu steps from it). */
#define FX_CHECK_MS  250
#define FX_GIVEUP_MS 3000
static volatile int g_ask = -1;                  /* last select asked by us or by the stock switch */
static volatile long g_ask_at;                   /* when; 0 = no check pending                     */
static void ask_note(int sel) { g_ask = sel; __atomic_store_n(&g_ask_at, xrr_now_ms(), __ATOMIC_SEQ_CST); }
static int cur_sel(void)                          /* the asked value while its check is pending */
{
    return g_ask_at && g_ask >= 0 ? g_ask : get_sel();
}

/* Engine select on the calling thread (the stock handler's thread, or the message thread). */
static int apply_fx(int which, const char *why)
{
    void *dj = xrr_dj(), *mi = find_mi();
    if (!dj) return -1;
    int sel;
    if (which == MIX_FX_MIC) sel = BFXSEL_MIC;
    else if (which == MIX_FX_AUX) sel = BFXSEL_AUX;
    else {                                        /* back to what the switch chose */
        sel = mi ? (int)U32(mi, MSI_BFXCH) : -1;
        if (sel != 0 && sel != 1 && sel != 5) { logmsg("MIX_FX SWITCH refused: switch value %d unknown", sel); return -1; }
    }
    int was = cur_sel();
    CALL(fn_setsel, A_DJ_SETBFXSEL)(dj, sel);
    ask_note(sel);
    logmsg("MIX_FX %s: Beat FX select asked %d (was %d)", why, sel, was);
    if (which != MIX_FX_SWITCH) xrr_say(which == MIX_FX_MIC ? "FX: MIC" : "FX: AUX");
    return 0;
}

static int g_last_sw = -1;                       /* last switch value seen (log on change only) */
static int h_bfxch(void *mi, int sw)
{
    int was = cur_sel();
    int r = CALL(fn_bfxch, MSI_ORIG_BFXCH)(mi, sw);           /* stock first, always */
    if (g_off) { g_last_sw = sw; return r; }
    if (!mi || *(uint32_t *)mi != MSI_VPTR) { g_fx_bad++; return r; }
    int shift = g_shift[1] || g_shift[2];
    if (shift && (sw == 0 || sw == 1)) apply_fx(sw == 0 ? MIX_FX_MIC : MIX_FX_AUX, sw == 0 ? "SHIFT + switch 0" : "SHIFT + switch 1");
    else {
        if ((sw == 0 || sw == 1 || sw == 5) && (sw != g_last_sw || shift || sel_to_fx(was) != MIX_FX_SWITCH))
            ask_note(sw);                         /* stock accepted it (CODE: 0, 1, 5 only); a repeat is not a new ask */
        if (sw != g_last_sw || shift || sel_to_fx(was) != MIX_FX_SWITCH)   /* the handler may be called again with the same value */
            logmsg("MIX_FX switch %d%s: stock (Beat FX select was %d)", sw, shift ? " with SHIFT" : "", was);
    }
    g_last_sw = sw;
    return r;
}

static void fx_check(void)                       /* poll thread, every 250 ms */
{
    long at = g_ask_at;
    if (!at) return;
    long age = xrr_now_ms() - at;
    if (age < FX_CHECK_MS) return;
    int asked = g_ask, now = get_sel();
    if (now != asked && age < FX_GIVEUP_MS) return;                    /* not yet: look again */
    if (!__atomic_compare_exchange_n(&g_ask_at, &at, 0L, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return;   /* asked again meanwhile */
    if (now == asked) logmsg("MIX_FX_CHECK Beat FX select %d taken within %ld ms", asked, age);
    else logmsg("MIX_FX_CHECK Beat FX select now %d (asked %d) NOT TAKEN after %ld ms", now, asked, age);
}

static int mix_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    (void)key;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(g_shift, ch, op);
    return 0;                                     /* never held back */
}

static volatile int g_setfx_rc;
static void *msg_setfx(void *arg) { g_setfx_rc = apply_fx((int)(intptr_t)arg, "menu"); return NULL; }
static int fx_set(int which)
{
    if (!g_running || !g_fx_ok || which < MIX_FX_SWITCH || which > MIX_FX_AUX) return -1;
    g_setfx_rc = -1;
    rrp_ask("the Beat FX channel", msg_setfx, (void *)(intptr_t)which, RRP_ASK_MS + (which == MIX_FX_SWITCH ? RRP_LATE : 0));      /* back to the switch however late */
    return g_setfx_rc;
}
int xrr_mixer_set_fx(int which) { return g_off ? -1 : fx_set(which); }

static int fx_init(void)
{
    if (!word_is(A_DJ_SETBFXSEL + 8, BFXSEL_W2) || !word_is(A_DJ_SETBFXSEL + 12, BFXSEL_W3) ||
        !word_is(A_DJ_GETBFXSEL + 8, GETBFXSEL_W2) || !word_is(A_DJ_GETBFXSEL + 12, GETBFXSEL_W3)) {
        logmsg("MIX_FX_REFUSED engine calls not stock -- Beat FX channel stock"); return -1;
    }
    if (!xrr_dj()) { logmsg("MIX_FX_REFUSED no DjEngineIF -- Beat FX channel stock"); return -1; }
    if (xrr_onkey_install() != 0) { logmsg("MIX_FX_REFUSED KeyManager::onKey not stock -- Beat FX channel stock"); return -1; }
    xrr_patch p = { MSI_SLOT_BFXCH, MSI_ORIG_BFXCH, (void *)h_bfxch, "MasterInnards::onEv_BeatEffectCh" };
    if (xrr_patch_all(&p, 1) != 0) { logmsg("MIX_FX_REFUSED switch handler not stock -- Beat FX channel stock"); return -1; }
    xrr_onkey_subscribe(mix_key);
    g_fx_ok = 1;
    void *mi = find_mi();
    logmsg("MIX_FX_READY SHIFT + Beat FX channel switch to position 0 = MIC, 1 = AUX; now select %d, switch %d",
           get_sel(), mi ? (int)U32(mi, MSI_BFXCH) : -1);
    return 0;
}

/* ------------------------------------ 3. mic peaks ----------------------------------------- */
typedef void (*fn_exec)(void *self, const float *in, float *out, int n);
typedef uint32_t (*fn_geteq)(void *dj, int ch, int band);
typedef int (*fn_getvalid)(void *dj, int ch);
static int g_pk_ok;
static volatile float g_pk_in, g_pk_out;
static volatile unsigned g_ov_in, g_ov_out, g_pk_blocks, g_pk_odd;
static volatile int g_pk_reset;

static void h_tbeq(void *self, const float *in, float *out, int n)
{
    if (!self || *(uint32_t *)self != TBEQ_VPTR || !in || !out || n <= 0 || n > 8192) {
        g_pk_odd++;
        CALL(fn_exec, TBEQ_ORIG_EXEC)(self, in, out, n);
        return;
    }
    if (g_pk_reset) { g_pk_in = g_pk_out = 0; g_ov_in = g_ov_out = 0; g_pk_blocks = 0; g_pk_reset = 0; }
    float pi = g_pk_in, po = g_pk_out;
    unsigned oi = 0, oo = 0;
    for (int i = 0; i < 2 * n; i++) { float a = in[i] < 0 ? -in[i] : in[i]; if (a > pi) pi = a; if (a >= 1.0f) oi++; }
    CALL(fn_exec, TBEQ_ORIG_EXEC)(self, in, out, n);
    for (int i = 0; i < 2 * n; i++) { float a = out[i] < 0 ? -out[i] : out[i]; if (a > po) po = a; if (a >= 1.0f) oo++; }
    g_pk_in = pi; g_pk_out = po; g_ov_in += oi; g_ov_out += oo; g_pk_blocks++;
}

static int pk_init(void)
{
    xrr_patch p = { TBEQ_SLOT_EXEC, TBEQ_ORIG_EXEC, (void *)h_tbeq, "TwoBandEqualizer::execute (mic EQ)" };
    if (xrr_patch_all(&p, 1) != 0) { logmsg("MIX_PEAK_REFUSED mic EQ vtable not stock -- no mic peak log"); return -1; }
    g_pk_ok = 1;
    logmsg("MIX_PEAK_READY mic EQ input / output peaks every 2 s while the mic carries sound (above -50 dBFS); dBFS and over: 1.0 = full scale (unconfirmed at this point of the chain)");
    return 0;
}

static void pk_poll(void)
{
    static long last;
    static unsigned lines;
    static float run_in, run_out;
    static unsigned run_oi, run_oo, run_s;
    long now = xrr_now_ms(), every = lines < 300 ? 2000 : 10000;
    if (now - last < every) return;
    last = now;
    /* reset still pending = no mic EQ block since the last poll (mic channel not running) */
    int fresh = !g_pk_reset;
    float pi = fresh ? g_pk_in : 0, po = fresh ? g_pk_out : 0;
    unsigned oi = fresh ? g_ov_in : 0, oo = fresh ? g_ov_out : 0, bl = fresh ? g_pk_blocks : 0;
    g_pk_reset = 1;
    if (pi > 0.00316f) {                          /* -50 dBFS */
        void *dj = xrr_dj();
        float e[3] = { -1, -1, -1 }; int st = -1;
        if (dj) {
            for (int b = 0; b < 3; b++) { uint32_t u = CALL(fn_geteq, DJIF_GETEQ)(dj, DJ_CH_MIC, b); memcpy(&e[b], &u, 4); }
            st = CALL(fn_getvalid, DJIF_GETVALID)(dj, DJ_CH_MIC);
        }
        lines++;
        logmsg("MIC_PEAK in %.1f dBFS out %.1f dBFS, over in %u out %u (%u blocks); mic EQ bands 0/1/2 %.3f %.3f %.3f; mic %d%s",
               (double)db_f(pi), (double)db_f(po), oi, oo, bl, (double)e[0], (double)e[1], (double)e[2], st,
               lines == 300 ? " (from now on every 10 s)" : "");
        if (pi > run_in) run_in = pi;
        if (po > run_out) run_out = po;
        run_oi += oi; run_oo += oo; run_s += (unsigned)(every / 1000);
    } else if (run_s) {                           /* the mic went quiet: one summary */
        logmsg("MIC_PEAK_RUN %u s: max in %.1f dBFS out %.1f dBFS, over in %u out %u",
               run_s, (double)db_f(run_in), (double)db_f(run_out), run_oi, run_oo);
        run_in = run_out = 0; run_oi = run_oo = run_s = 0;
    }
    if (g_pk_odd) { logmsg("MIC_PEAK_ODD %u calls with an unexpected object or size (passed to stock)", g_pk_odd); g_pk_odd = 0; }
}

/* ------------------------------------ module ------------------------------------------------ */
int xrr_mixer_info(int *eq, int *fx)
{
    if (!g_running || g_off) return -1;
    int e = eqset_now(0);
    if (eq) *eq = !eqset_ok() && !g_iso_ok ? -1 : e > EQP_DJM600 || e != eqset_now(1) ? 4 : e && g_iso_on ? 1 : e ? 2 : g_iso_on ? 3 : 0;
    if (fx) *fx = g_fx_ok ? sel_to_fx(cur_sel()) : -1;
    return 0;
}

static int mixer_init(void)
{
    char v[16];
    int want_eq = xrr_cfg("eqcurve", v, sizeof v) ? eqset_profile(v) : EQP_STOCK;
    if (want_eq < 0) { logmsg("MIX_EQ eqcurve = %s is not a profile: STOCK", v); want_eq = EQP_STOCK; }
    int want2 = xrr_cfg("eqcurve2", v, sizeof v) && *v ? eqset_profile(v) : want_eq;
    if (want2 < 0) { logmsg("MIX_EQ eqcurve2 = %s is not a profile: as deck 1", v); want2 = want_eq; }
    custom_from_file();
    int e = eqset_init(), i = iso_init(), f = fx_init(), p = xrr_cfg_on("mic_peaks", 0) ? pk_init() : 1;
    if (e != 0 && i != 0 && f != 0 && p != 0) { logmsg("MIX_REFUSED nothing installed"); return -1; }
    g_running = 1;
    if ((e == 0 || i == 0) && want_eq) eq_set(EQ_BOTH, want_eq, NULL);
    if (e == 0 && want2 != want_eq && eq_set(2, want2, NULL) != 0) logmsg("MIX_EQ eqcurve2: deck 2 cannot have its own, it is as deck 1");
    int one = eqset_now(0) == eqset_now(1);
    logmsg("MIX_READY EQ %s%s%s, ISOLATOR %s, Beat FX channel %s, mic peak log %s", e ? "refused" : EQP_NAME[eqset_now(0)], one ? "" : " / ", one ? "" : EQP_NAME[eqset_now(1)],
           i ? "refused" : g_iso_on ? "DJM600" : "STOCK", f ? "refused" : "ready", p == 0 ? "on" : p < 0 ? "refused" : "off");
    return 0;
}

static void mixer_poll(void)
{
    static unsigned last_bad;
    if (g_pk_ok) pk_poll();
    if (g_fx_ok) fx_check();
    if (g_iso_n) iso_poll();                     /* also after a refusal put a table back */
    eqtwin_poll();
    if (g_fx_bad != last_bad) { logmsg("MIX_FX_ODD %u switch events on an unexpected object (stock ran)", g_fx_bad); last_bad = g_fx_bad; }
}

/* Off: the player's own EQ on both decks (in the same small steps, 1.5 s; the poll then has the isolator's knobs read again),
 * and Beat FX back on the channel the switch stands at. On again: each deck's EQ as it was; MIC / AUX has to be picked again. */
static void mixer_live(int on)
{
    static int was[2];
    if (on) {
        int one = was[0] == was[1] && (was[0] != EQP_CUSTOM || !memcmp(g_custom[0], g_custom[1], sizeof g_custom[0]));
        g_off = 0;
        if (one && was[0]) eq_set(EQ_BOTH, was[0], NULL);
        for (int d = 0; !one && d < 2; d++) if (was[d]) eq_set(1 << d, was[d], NULL);
        return;
    }
    g_off = 1;
    for (int d = 0; d < 2; d++) was[d] = eqset_now(d) ? eqset_now(d) : g_iso_on >> d & 1 ? EQP_DJM600 : EQP_STOCK;
    if (was[0] || was[1]) eq_set(EQ_BOTH, EQP_STOCK, NULL);
    if (g_fx_ok && sel_to_fx(cur_sel()) != MIX_FX_SWITCH) fx_set(MIX_FX_SWITCH);
}

const xrr_module xrr_mod_mixer = { "mixer", 0, mixer_init, mixer_poll, 0, mixer_live };
