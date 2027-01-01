/* host_acue_test.c -- ExtendRR: host test of src/mods/autoplay/acue.c with autoplay.c's own setter: AUTO CUE comes
 * back when Autoplay is switched off in the MODS menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in player keeps its settings table, switches AUTO CUE off when AUTO PLAY MODE goes on, and has a real
 * message thread: every change of the table must come from there. See tests/host.h.
 */
#include "host.h"
#include <sys/wait.h>
#include "../src/abi/rr108.h"
static void *t_mm = &t_mm;
static void t_set(int on);
static void t_acue(int deck, int on);
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg);
#undef A_UI_SET_AUTOPLAY
#undef A_UI_SET_ACUE
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
#define A_UI_SET_AUTOPLAY ((uintptr_t)t_set)
#define A_UI_SET_ACUE ((uintptr_t)t_acue)
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_onmsg)
#include "ask_here.h"
#include "../src/mods/autoplay/autoplay.c"
#include "../src/mods/autoplay/acue.c"

/* ------------------------------ the stand-in ------------------------------ */
int rrp_deck_rec_raw(int d, uint8_t *r) { (void)d; (void)r; return -1; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; (void)o; (void)seen; return -1; }
int rrp_load_id(int d, int kind, uint32_t id, const char *t) { (void)d; (void)kind; (void)id; (void)t; return -1; }
int rrp_load_asked(int d, int *kind, uint32_t *id) { (void)d; (void)kind; (void)id; return 0; }                 /* nothing asked for */
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { (void)site; (void)callee; (void)fn; return 0; }

enum { SET = 0x20000, TAB = 0x30000, AP = 0, D1 = 1, D2 = 2 };
static pthread_mutex_t p_mx = PTHREAD_MUTEX_INITIALIZER;
static int p_v[3], p_there[3], p_acues, p_sets, p_wrong, p_stuck, p_rows;      /* values, is there an entry; calls; from another thread or with other arguments */
static unsigned p_bad_word; static int p_far;      /* this word is not stock; the entries are in another place */
static pthread_t p_msg;
static int entry_id(int i) { return i == AP ? AP_SET_ID : AC_SET_ID + i - 1; }
int rrp_peek(uint32_t a, void *out, size_t n)
{
    static const uint32_t A[][2] = { AP_SETTING_CODE }, B[][2] = { AC_CODE };
    unsigned v = 0; int ok = 0;
    if (n != 4) return -1;
    for (unsigned i = 0; !ok && i < sizeof A / sizeof *A; i++) if (A[i][0] == a) { v = (unsigned)A[i][1]; ok = 1; }
    for (unsigned i = 0; !ok && i < sizeof B / sizeof *B; i++) if (B[i][0] == a) { v = (unsigned)B[i][1]; ok = 1; }
    if (ok) { v ^= a == p_bad_word; memcpy(out, &v, 4); return 0; }
    pthread_mutex_lock(&p_mx);
    if (a == AP_SETTINGS_CELL) { v = SET; ok = 1; }
    else if (a == SET) { v = AP_SETTINGS_VPTR; ok = 1; }
    else if (a == SET + AP_SET_ARRAY) { v = TAB; ok = 1; }
    else {
        int id[3 + 40], val[3 + 40], c = 0;                       /* sorted: some others before, the ones that are there */
        for (int i = 0; i < p_far; i++) { id[c] = 60 + i; val[c++] = 7; }
        for (int i = 0; i < 3; i++) if (p_there[i]) { id[c] = entry_id(i); val[c++] = p_v[i]; }
        if (a == SET + AP_SET_COUNT) { v = (unsigned)c; ok = 1; }
        else if (a >= TAB && a < TAB + (unsigned)c * AP_SET_STRIDE) {
            unsigned k = (unsigned)(a - TAB) / AP_SET_STRIDE, off = (unsigned)(a - TAB) % AP_SET_STRIDE;
            if (off == 0 || off == AP_SET_VALUE) { v = (unsigned)(off ? val[k] : id[k]); ok = 1; }
        }
    }
    pthread_mutex_unlock(&p_mx);
    if (ok) memcpy(out, &v, 4);
    return ok ? 0 : -1;
}
static void put(int i, int v) { p_v[i] = v; p_there[i] = 1; }
static void t_set(int on)
{
    pthread_mutex_lock(&p_mx);
    p_sets++; if (!pthread_equal(pthread_self(), p_msg) || on >> 1) p_wrong++;
    if (!p_stuck && (p_there[AP] ? p_v[AP] == AP_SET_ON : 0) != on) { put(AP, on ? AP_SET_ON : AP_SET_OFF); if (on) { put(D1, 0); put(D2, 0); } }
    pthread_mutex_unlock(&p_mx);
}
static void t_acue(int deck, int on)
{
    pthread_mutex_lock(&p_mx);
    p_acues++; if (!pthread_equal(pthread_self(), p_msg) || (unsigned)deck > 1 || (on != 1 && !(p_rows && !on))) p_wrong++; else if (!p_stuck) put(D1 + deck, on);
    pthread_mutex_unlock(&p_mx);
}
/* the message thread: one job at a time, the caller waits for it */
static pthread_mutex_t q_mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t q_cv = PTHREAD_COND_INITIALIZER;
static void *(*q_fn)(void *); static void *q_arg; static int q_end;
static void *th_msg(void *a)
{
    (void)a;
    pthread_mutex_lock(&q_mx);
    while (!q_end) { if (q_fn) { q_fn(q_arg); q_fn = NULL; pthread_cond_broadcast(&q_cv); } else pthread_cond_wait(&q_cv, &q_mx); }
    pthread_mutex_unlock(&q_mx);
    return NULL;
}
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg)
{
    (void)mm;
    pthread_mutex_lock(&q_mx);
    q_fn = fn; q_arg = arg; pthread_cond_broadcast(&q_cv);
    while (q_fn) pthread_cond_wait(&q_cv, &q_mx);
    pthread_mutex_unlock(&q_mx);
    return NULL;
}
static void state(int ap, int d1, int d2) { put(AP, ap ? AP_SET_ON : AP_SET_OFF); put(D1, d1); put(D2, d2); p_acues = p_sets = 0; g_had = 0; }
static int is(int d1, int d2) { return p_v[D1] == d1 && p_v[D2] == d2; }

static volatile int t_stop;
static void *th_read(void *a) { (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_RELAXED)) { int v; xrr_autoplay_get(); xrr_player_setting(AC_SET_ID, &v); } return NULL; }

int main(void)
{
    static const uint32_t B[][2] = { AC_CODE };
    int nb = (int)(sizeof B / sizeof *B), ok = 1, v;

    /* any word of the switch changed: Autoplay as before, AUTO CUE left alone. Each in its own process, as the words are checked only
     * once; they are started before this one has its message thread (a copy of a process has only the thread that made it) */
    for (int i = 0; i < nb; i++) {
        pid_t c = fork();
        if (!c) {
            pthread_create(&p_msg, NULL, th_msg, NULL);
            p_bad_word = (unsigned)B[i][0]; state(0, 1, 1);
            int r = xrr_acue_set(0, 0) == -1 && xrr_acue_row() == -1 && !xrr_autoplay_set(1) && !xrr_autoplay_set(0) && !p_acues && is(0, 0) && p_sets == 2 && log_has("AUTOPLAY_REFUSED AUTO CUE") == 1;
            _exit(r ? 0 : 1);
        }
        int st = 1; waitpid(c, &st, 0); ok &= st == 0;
    }
    CHECK(nb == 23 && ok, "R1 each of the 23 words of the AUTO CUE switch, changed alone: Autoplay goes on and off, AUTO CUE is not touched, and the rows for it say N/A");
    pthread_create(&p_msg, NULL, th_msg, NULL);

    /* every start, one deck at a time */
    ok = 1;
    for (int m = 0; m < 4; m++) { state(0, m & 1, m >> 1); ok &= !xrr_autoplay_set(1) && is(0, 0) && !p_acues && !xrr_autoplay_set(0) && is(m & 1, m >> 1) && p_acues == (m & 1) + (m >> 1) && p_sets == 2; }
    CHECK(ok, "A1 both decks, deck 1, deck 2, none: after ON and OFF AUTO CUE is what it was, one call for each deck that had it");
    state(0, 5, 0); xrr_autoplay_set(1); xrr_autoplay_set(0);
    CHECK(is(1, 0), "A2 any value but 0 is on, as the player reads it");
    state(0, 0, 0); p_there[AP] = p_there[D1] = p_there[D2] = 0; int none = xrr_acue_decks(); xrr_autoplay_set(1); xrr_autoplay_set(0);
    CHECK(none == 0 && !p_acues, "A3 no entry (never changed) is off: nothing to give back");
    state(0, 1, 1); xrr_autoplay_set(1); xrr_autoplay_set(1); xrr_autoplay_set(1); xrr_autoplay_set(0);
    CHECK(is(1, 1) && p_acues == 2, "A4 ON three times: what was before the first one counts");
    xrr_autoplay_set(0); state(0, 0, 0); xrr_autoplay_set(0);
    CHECK(!p_acues, "A5 OFF again: nothing more is done");
    state(1, 0, 0); xrr_autoplay_set(0);
    CHECK(!p_acues && is(0, 0), "A6 Autoplay went on in UTILITY or before a power off: nothing is given back");
    state(0, 1, 1); xrr_autoplay_set(1); put(AP, AP_SET_OFF); put(D2, 1); xrr_autoplay_set(1); xrr_autoplay_set(0);
    CHECK(is(0, 1) && p_acues == 1, "A7 off in UTILITY, AUTO CUE on for deck 2, then ON and OFF here: the newer note counts");
    ok = 1;
    for (int d = D1; d <= D2; d++) { state(0, 1, 1); xrr_autoplay_set(1); put(d, 1); xrr_autoplay_set(0); ok &= !p_acues && is(d == D1, d == D2); }
    CHECK(ok && log_has("changed since, stays as it is") >= 2, "A8 AUTO CUE switched on by hand for one deck in between: both stay as they are");
    state(0, 1, 1); p_stuck = 1; int r1 = xrr_autoplay_set(1); p_stuck = 0; put(AP, AP_SET_ON); put(D1, 0); put(D2, 0); xrr_autoplay_set(0);
    CHECK(r1 == -1 && !p_acues, "A9 the player did not take ON: no note is kept");
    { void *mm = t_mm; t_mm = NULL; state(0, 1, 1); int r = xrr_autoplay_set(1); t_mm = mm; CHECK(r == -1 && !p_sets && !p_acues && is(1, 1), "A10 no message thread yet: nothing is called"); }
    ok = 1;
    for (p_far = 0; p_far < 40; p_far++) { state(0, 1, 1); ok &= xrr_acue_decks() == 3 && xrr_player_setting(AC_SET_ID + 1, &v) == 1 && v == 1 && xrr_player_setting(59, &v) == 0 && xrr_player_setting(AC_SET_ID + 2, &v) == 0; }
    p_far = 0;
    CHECK(ok, "A11 the entries are found behind 0 to 39 others; a number before, between or after them is not there");

    /* the two rows of the menu: each deck by itself, both ways, as often as somebody pushes */
    ok = 1; p_rows = 1; state(0, 1, 1);
    for (int i = 0, m[2] = { 1, 1 }; i < 200; i++) { int d = i * 7 % 5 & 1; m[d] = !m[d]; int before = p_acues; ok &= !xrr_acue_set(d, m[d]) && is(m[0], m[1]) && p_acues == before + 1 && xrr_acue_row() == (m[0] | m[1] << 1); }
    CHECK(ok, "B1 a row of the menu switches AUTO CUE of its own deck, one call on the message thread, and shows it at once");
    state(0, 1, 1); xrr_autoplay_set(1); xrr_acue_set(1, 1); xrr_autoplay_set(0);
    CHECK(is(0, 1), "B2 set while Autoplay is on: that is what counts afterwards, the note from before is given up");
    state(0, 1, 1); p_stuck = 1; int no = xrr_acue_set(0, 0); p_stuck = 0; int far = xrr_acue_set(2, 1) | xrr_acue_set(-1, 1); void *mm2 = t_mm; t_mm = NULL; int nobody = xrr_acue_set(0, 0); t_mm = mm2;
    CHECK(no == -1 && far == -1 && nobody == -1 && is(1, 1), "B3 the player does not take it, no such deck, no message thread yet: the row says so, nothing else");
    p_rows = 0;

    /* anything in any order against a plain model */
    srand(105); int wrong = 0, had = 0, back = 0; state(0, 1, 0);
    int ap = 0, m[2] = { 1, 0 };
    for (int i = 0; i < 60000; i++) {
        int before = p_acues, want = 0, k = rand() % 6;
        if (k < 2) { xrr_autoplay_set(1); if (!ap) { had = m[0] | m[1] << 1; m[0] = m[1] = 0; } ap = 1; }
        else if (k < 4) { xrr_autoplay_set(0); if (ap) { if (had && !m[0] && !m[1]) { m[0] = had & 1; m[1] = had >> 1; want = m[0] + m[1]; back += want; } had = 0; } ap = 0; }
        else if (k == 4) { int d = rand() & 1; m[d] = !m[d]; put(D1 + d, m[d]); }              /* by hand, on the player */
        else { int on = rand() & 1; if (on != ap) { ap = on; put(AP, on ? AP_SET_ON : AP_SET_OFF); if (on) { m[0] = m[1] = 0; put(D1, 0); put(D2, 0); } } }      /* in UTILITY */
        if (p_acues - before != want || !is(m[0], m[1]) || xrr_autoplay_get() != ap) wrong++;
    }
    CHECK(!wrong && back > 1000, "F1 60000 random steps, in the menu, in UTILITY and by hand: always what the model says");

    pthread_t th; pthread_create(&th, NULL, th_read, NULL);
    for (int i = 0; i < 3000; i++) xrr_autoplay_set(i & 1);
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); pthread_join(th, NULL);
    CHECK(!p_wrong, "T1 every setter call came on the message thread, with deck 0 / 1 and on, while another thread reads");
    pthread_mutex_lock(&q_mx); q_end = 1; pthread_cond_broadcast(&q_cv); pthread_mutex_unlock(&q_mx); pthread_join(p_msg, NULL);
    RESULT();
}
