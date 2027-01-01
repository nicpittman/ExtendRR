/* host_playerset_test.c -- ExtendRR: host test of src/mods/menu/playerset.c, settings of the player's own UTILITY menu
 * as rows of the MODS menu, against a small stand-in player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in keeps a table by id and has a setter for each row that stores what the player's stores for that number, and
 * a message thread the setters must be called on. autoplay.c is here for its search of the table. See tests/host.h.
 */
#include "host.h"
#include <sys/wait.h>
#include "../src/abi/rr108.h"
static void *t_mm = &t_mm;
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg);
static void t_ap(int on) { (void)on; }
static void t_level(int n), t_hot(int n), t_quant(int n), t_lock(int n), t_eq(int n), t_phones(int n), t_light(int n);
static void t_cuecolor(int n), t_onair(int n), t_fader(int n), t_att(int n), t_saver(int n), t_standby(int n);
#undef A_UI_SET_CUECOLOR
#undef A_UI_SET_ONAIR
#undef A_UI_SET_CHFADER
#undef A_UI_SET_MASTERATT
#undef A_UI_SET_SAVER
#undef A_UI_SET_STANDBY
#define A_UI_SET_CUECOLOR ((uintptr_t)t_cuecolor)
#define A_UI_SET_ONAIR ((uintptr_t)t_onair)
#define A_UI_SET_CHFADER ((uintptr_t)t_fader)
#define A_UI_SET_MASTERATT ((uintptr_t)t_att)
#define A_UI_SET_SAVER ((uintptr_t)t_saver)
#define A_UI_SET_STANDBY ((uintptr_t)t_standby)
#undef A_UI_SET_AUTOPLAY
#undef A_UI_SET_CUELEVEL
#undef A_UI_SET_HOTLOAD
#undef A_UI_SET_QUANTVAL
#undef A_UI_SET_LOADLOCK
#undef A_UI_SET_EQCURVE
#undef A_UI_SET_PHONES
#undef A_SET_BRIGHTNESS
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
#define A_UI_SET_AUTOPLAY ((uintptr_t)t_ap)
#define A_UI_SET_CUELEVEL ((uintptr_t)t_level)
#define A_UI_SET_HOTLOAD ((uintptr_t)t_hot)
#define A_UI_SET_QUANTVAL ((uintptr_t)t_quant)
#define A_UI_SET_LOADLOCK ((uintptr_t)t_lock)
#define A_UI_SET_EQCURVE ((uintptr_t)t_eq)
#define A_UI_SET_PHONES ((uintptr_t)t_phones)
#define A_SET_BRIGHTNESS ((uintptr_t)t_light)
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_onmsg)
#include "ask_here.h"
#include "../src/mods/autoplay/autoplay.c"
#undef GIVE_UP_MS
#define set_it ps_set_it
#define fn_set ps_fn_set
#include "../src/mods/menu/playerset.c"

int rrp_deck_rec_raw(int d, uint8_t *r) { (void)d; (void)r; return -1; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; (void)o; (void)seen; return -1; }
int rrp_load_id(int d, int kind, uint32_t id, const char *t) { (void)d; (void)kind; (void)id; (void)t; return -1; }
int rrp_load_asked(int d, int *kind, uint32_t *id) { (void)d; (void)kind; (void)id; return 0; }                 /* nothing asked for */
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
static int p_begins; int rrp_standby_begin(void) { p_begins++; return 1; }      /* platform/awake.c; tests/harness_sleep.c has the real one */
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { (void)site; (void)callee; (void)fn; return 0; }
int  xrr_acue_decks(void) { return -1; }
void xrr_acue_switched(int on, int before) { (void)on; (void)before; }

/* ------------------------------ the stand-in ------------------------------ */
enum { SET = 0x20000, TAB = 0x30000 };
static const int ID[PS_N] = { 96, 98, 99, 101, 128, 132, 145, 100, 103, 129, 130, 146, 160 };                /* as the enum has them */
static int p_v[PS_N], p_there[PS_N], p_calls, p_wrong, p_stuck, p_peeks, p_light; static unsigned p_bad_word;
static __thread int on_msg;
int rrp_peek(uint32_t a, void *out, size_t n)
{
    static const uint32_t A[][2] = { AP_SETTING_CODE }, B[][2] = { PS_CODE, PS_CODE2 };
    unsigned v = 0; int ok = 0, c = 0, id[PS_N], val[PS_N];
    if (n != 4) return -1;
    for (unsigned i = 0; !ok && i < sizeof A / sizeof *A; i++) if (A[i][0] == a) { v = (unsigned)A[i][1]; ok = 1; }
    for (unsigned i = 0; !ok && i < sizeof B / sizeof *B; i++) if (B[i][0] == a) { v = (unsigned)B[i][1]; ok = 1; }
    if (ok) { v ^= a == p_bad_word; memcpy(out, &v, 4); return 0; }
    p_peeks++;
    for (int i = 0; i < PS_N; i++) if (p_there[i]) {      /* sorted by id, as the player keeps it */
        int at = c++;
        for (; at && id[at - 1] > ID[i]; at--) { id[at] = id[at - 1]; val[at] = val[at - 1]; }
        id[at] = ID[i]; val[at] = p_v[i];
    }
    if (a == AP_SETTINGS_CELL) { v = SET; ok = 1; }
    else if (a == SET) { v = AP_SETTINGS_VPTR; ok = 1; }
    else if (a == SET + AP_SET_ARRAY) { v = TAB; ok = 1; }
    else if (a == SET + AP_SET_COUNT) { v = (unsigned)c; ok = 1; }
    else if (a >= TAB && a < TAB + (unsigned)c * AP_SET_STRIDE) {
        unsigned k = (unsigned)(a - TAB) / AP_SET_STRIDE, off = (unsigned)(a - TAB) % AP_SET_STRIDE;
        if (off == 0 || off == AP_SET_VALUE) { v = (unsigned)(off ? val[k] : id[k]); ok = 1; }
    }
    if (ok) memcpy(out, &v, 4);
    return ok ? 0 : -1;
}
static void store(int r, int v) { p_calls++; if (!on_msg) p_wrong++; if (!p_stuck) { p_v[r] = v; p_there[r] = 1; } }
/* number -> value as the player's setters do it, also for a number they do not know */
static void t_level(int n)  { store(PS_CUELEVEL, (unsigned)n <= 7 ? -78 + 6 * n : 1); }
static void t_hot(int n)    { static const int T[] = { 64, 66, 65 }; store(PS_HOTCUE, (unsigned)n <= 2 ? T[n] : 65); }
static void t_quant(int n)  { store(PS_QUANTIZE, (unsigned)n <= 3 ? 51 - n : 51); }
static void t_lock(int n)   { store(PS_LOADLOCK, n == 1 ? 17 : 16); }
static void t_eq(int n)     { store(PS_EQCURVE, n == 1 ? 161 : 160); }
static void t_phones(int n) { store(PS_PHONES, n ? 193 : 192); }
static void t_cuecolor(int n) { store(PS_CUECOLOR, n == 1 ? 81 : 80); }
static void t_onair(int n)    { store(PS_ONAIR, n ? 113 : 112); }
static void t_fader(int n)    { store(PS_CHFADER, (unsigned)n <= 2 ? 176 + n : 177); }
static void t_att(int n)      { store(PS_MASTERATT, n == 0 ? -12 : n == 1 ? -6 : 0); }
static void t_saver(int n)    { store(PS_SAVER, n ? 225 : 224); }
static void t_standby(int n)  { store(PS_STANDBY, n ? 241 : 240); }
static void t_light(int n)  { p_light = n; store(PS_BRIGHT, n >= 1 && n <= 5 ? n : 3); }
struct call { void *(*fn)(void *); void *arg; };
static void *th_call(void *a) { struct call *c = a; on_msg = 1; return c->fn(c->arg); }
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg) { (void)mm; pthread_t t; struct call c = { fn, arg }; pthread_create(&t, NULL, th_call, &c); pthread_join(t, NULL); return NULL; }

static void factory(void) { static const int F[PS_N] = { 16, 51, 65, 1, 160, 193, 3, 80, 113, 177, 0, 225, 241 }; for (int i = 0; i < PS_N; i++) { p_v[i] = F[i]; p_there[i] = 1; } g_read = 0; p_calls = 0; }

int main(void)
{
    static const uint32_t B[][2] = { PS_CODE, PS_CODE2 }, B1[][2] = { PS_CODE };
    static const char *const FACT[PS_N] = { "OFF", "1 BEAT", "REKORDBOX", "MEMORY", "EQUALIZER", "STEREO", "3", "OFF", "ON", "CURVE 2", "0 DB", "ON", "20 MIN" };
    static const int COUNT[PS_N] = { 2, 4, 3, 9, 2, 2, 5, 2, 2, 3, 3, 2, 2 };
    int nb = (int)(sizeof B / sizeof *B), n1 = (int)(sizeof B1 / sizeof *B1), ok = 1;

    for (int i = 0; i < nb; i++) {                                /* each in its own process: the words are checked once */
        pid_t c = fork();
        if (!c) {
            p_bad_word = (unsigned)B[i][0]; factory(); int r = 1;
            int from = i < n1 ? 0 : PS_FIRST2, to = i < n1 ? PS_FIRST2 : PS_N;
            for (int k = from; k < to; k++) r &= playerset_now(k) == -2 && playerset_apply(k, 0) == -1;
            for (int k = 0; k < PS_N; k++) if (k < from || k >= to) r &= playerset_now(k) >= 0;      /* the other part goes on */
            _exit(r && !p_calls && log_has("AUTOPLAY_REFUSED page Player settings") == 1 ? 0 : 1);
        }
        int st = 1; waitpid(c, &st, 0); ok &= st == 0;
    }
    CHECK(n1 == 78 && nb == 139 && ok, "R1 each of the 78 and 61 words, changed alone: no row of its part can be used, no setter is called, one line in the log, the other part works");

    ok = 1; factory();
    for (int r = 0; r < PS_N; r++) ok &= !strcmp(playerset_text(r, playerset_now(r)), FACT[r]) && playerset_choices(r) == COUNT[r] && !*playerset_text(r, COUNT[r]) && !*playerset_text(r, -1);
    CHECK(ok, "V1 a new player: every row says the factory setting of the operating instructions, page 28");
    ok = 1; for (int r = 0; r < PS_N; r++) { factory(); p_there[r] = 0; ok &= !strcmp(playerset_text(r, playerset_now(r)), FACT[r]); }
    CHECK(ok, "V2 no entry for a row: the same, as the player reads it");
    ok = 1; for (int r = 0; r < PS_N; r++) { factory(); p_v[r] = 999; ok &= playerset_now(r) == -1; }
    CHECK(ok, "V3 a value nobody knows: said so, not guessed");

    ok = 1; int all = 0;
    for (int r = 0; r < PS_N; r++) for (int from = 0; from < COUNT[r]; from++) for (int k = 0; k < COUNT[r]; k++, all++) {
        factory(); playerset_apply(r, from); int others = 1; p_calls = 0;
        int rc = playerset_apply(r, k);
        for (int o = 0; o < PS_N; o++) if (o != r) others &= !strcmp(playerset_text(o, playerset_now(o)), FACT[o]);
        ok &= !rc && playerset_now(r) == k && p_calls == 1 && others && p_v[r] == PS_ROWS[r].c[k].value;
    }
    CHECK(ok && all == 177, "A1 every choice from every other: one call, the player has exactly that, the other rows do not change");
    ok = 1; for (int k = 0; k < 9; k++) { factory(); playerset_apply(PS_CUELEVEL, k); ok &= k == 8 ? p_v[PS_CUELEVEL] == 1 : p_v[PS_CUELEVEL] == -36 - 6 * k; }
    CHECK(ok, "A2 the level: -36 to -78 dB in steps of 6, then MEMORY, as UTILITY has them");
    factory(); playerset_apply(PS_BRIGHT, 4); CHECK(p_light == 5 && p_v[PS_BRIGHT] == 5, "A3 brightness goes through the function that also changes the light");
    factory(); int bad = playerset_apply(PS_LOADLOCK, 2) & playerset_apply(PS_LOADLOCK, -1) & playerset_apply(PS_CUELEVEL, 9);
    CHECK(bad == -1 && !p_calls, "A4 a choice that is not there: no call");
    factory(); p_stuck = 1; int st = playerset_apply(PS_EQCURVE, 1); p_stuck = 0;
    CHECK(st == -1 && !strcmp(playerset_text(PS_EQCURVE, playerset_now(PS_EQCURVE)), "EQUALIZER") && log_has("NOT taken"), "A5 the player did not take it: the row says what really counts");
    { void *mm = t_mm; t_mm = NULL; factory(); int r = playerset_apply(PS_EQCURVE, 1); t_mm = mm; CHECK(r == -1 && !p_calls, "A6 no message thread yet: no call"); }

    factory(); p_begins = 0; playerset_apply(PS_STANDBY, 0); int never = p_begins; playerset_apply(PS_STANDBY, 1); playerset_apply(PS_SAVER, 1);
    CHECK(!never && p_begins == 1, "A7 POWER MANAGEMENT to 20 MIN: the time is started, which the player's setter does not do; NEVER and the other rows: not");

    factory(); playerset_now(0); p_peeks = 0; for (int i = 0; i < 1000; i++) playerset_now(i % PS_N);
    CHECK(!p_peeks, "C1 1000 questions for one picture: the table is not read again");
    p_v[PS_LOADLOCK] = 17; int old = playerset_now(PS_LOADLOCK); later(260);
    CHECK(old == 0 && playerset_now(PS_LOADLOCK) == 1, "C2 changed by My Settings while the page is open: there within 250 ms");
    later(100000); playerset_now(0); CHECK(p_peeks > 0 && !p_wrong, "C3 opened again later: read again. No setter ever ran on another thread");
    RESULT();
}
