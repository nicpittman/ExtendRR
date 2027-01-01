/* host_tempo_test.c -- ExtendRR: host test of src/mods/tempo (custom tempo ranges): reading the
 * setting, the step table, the slider sums over it, the sync comparison (tempo_table.h), and how the
 * module follows the setting while the player runs (tempo.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The slider and sync sums here follow rr108.h's description of the player's code ("tempo"). For
 * tempo.c the player's memory is a list of words, and its calls are the stand-ins below.
 */
#include "host.h"
#include "../src/platform/decks.h"

/* ---- stand-ins ---- */
static struct { uintptr_t a, v; } t_mem[64]; static int t_nmem;
static uintptr_t *t_word(uintptr_t a) { for (int i = 0; i < t_nmem; i++) if (t_mem[i].a == a) return &t_mem[i].v; return NULL; }
int rrp_peek(uintptr_t a, void *out, size_t n) { (void)n; uintptr_t *w = t_word(a); if (!w) return -1; *(uintptr_t *)out = *w; return 0; }
static char t_cfg[80]; static int t_line;        /* the setting; no line at first */
static const char *t_own;                        /* tempo_own */
int xrr_mods_on(void) { return 1; }
int xrr_cfg(const char *k, char *o, size_t n) { if (!strcmp(k, "tempo_own") && t_own) { snprintf(o, n, "%s", t_own); return 1; } if (strcmp(k, "tempo_ranges") || !t_line) return 0; snprintf(o, n, "%s", t_cfg); return 1; }
static int t_patches, t_patch_rc, t_hooks, t_hook_fail;
int xrr_patch_all(const xrr_patch *p, int n)
{
    if (t_patch_rc) return t_patch_rc;
    for (int i = 0; i < n; i++) if (*t_word(p[i].slot) != p[i].expect) return -1;
    for (int i = 0; i < n; i++) { *t_word(p[i].slot) = (uintptr_t)p[i].fn; t_patches++; }
    return 0;
}
int xrr_inline_hook(uintptr_t a, uintptr_t w0, uintptr_t w1, void *f, void **o)
{
    if (*t_word(a) != w0 || *t_word(a + 4) != w1 || ++t_hooks == t_hook_fail) return -1;
    *t_word(a) = 0xea000000u; *o = f; return 0;
}
static int t_play[2], t_sync[2], t_ui[2], t_row[2] = { 0, 3 }, t_calls, t_sets, t_msgs, t_no_msg, t_start;
static int t_fplay(void *d, int c) { (void)d; t_calls++; return t_play[c]; }
static int t_free(void *d, int c) { (void)d; t_calls++; return !t_sync[c]; }
static int t_get(void *d, int c) { (void)d; t_calls++; return t_row[c]; }
static void t_set(void *d, int c, int r) { (void)d; t_calls++; if (t_row[c] == r) t_sets++; }
int rrp_deck_transport(int d, struct rrp_transport *t, uintptr_t *s) { *s = 0; t->playing = t_ui[d]; return t_ui[d] ? 0 : RRP_TR_RANGE; }
void *xrr_dj(void) { static int dj; return &dj; }
static void *t_msg(void *m, void *(*f)(void *), void *a) { (void)m; if (t_no_msg) return NULL; t_msgs++; if (t_start) t_play[1] = 1; return f(a); }
static int t_mmo; static void *t_mm = &t_mmo;
static char t_ro[16]; static int t_ros;
void xrr_say(const char *t) { snprintf(t_ro, sizeof t_ro, "%s", t); t_ros++; }
#undef A_DJ_ISPLAYING
#undef A_DJ_TEMPOFREE
#undef A_DJ_GETRANGE
#undef A_DJ_SETRANGE
#undef A_MM_CALLONMSG
#undef A_MM_INSTANCE
#define A_DJ_ISPLAYING ((uintptr_t)t_fplay)
#define A_DJ_TEMPOFREE ((uintptr_t)t_free)
#define A_DJ_GETRANGE  ((uintptr_t)t_get)
#define A_DJ_SETRANGE  ((uintptr_t)t_set)
#define A_MM_CALLONMSG ((uintptr_t)t_msg)
#define A_MM_INSTANCE  ((uintptr_t)&t_mm)
#define __builtin___clear_cache(a, b) ((void)0)  /* the stand-in words have no code */
#include "ask_here.h"
#include "../src/mods/tempo/tempo.c"

static int is(const char *s, int a, int b, int c, int d)
{ int r[4] = { 0 }; return tt_parse(s, r) == TT_OK && r[0] == a && r[1] == b && r[2] == c && r[3] == d; }
static int no(const char *s, int why)
{
    int r[4] = { -7, -7, -7, -7 }, g = tt_parse(s, r);
    if (g != why || r[0] != -7 || r[3] != -7) { printf("     \"%s\" gave %d, want %d\n", s, g, why); return 0; }
    return 1;
}
/* the player's tempo in 0.01 % for a slider position -1..1 */
static int tempo(const tt_row *r, float slider)
{
    int t = (int)((double)((float)r->range * slider) * r->inv * 100.0) * r->step;
    return t > 10000 ? 10000 : t < -10000 ? -10000 : t;
}
/* BpmSync::compareBpm with the player's own numbers */
static int stock_compare(double t, double m)
{
    return !(0.94 * t > m) && 1.06 * t >= m ? 4 : !(0.9 * t > m) && 1.1 * t >= m ? 3 :
           !(0.84 * t > m) && 1.16 * t >= m ? 2 : !(0.0 * t > m) && t + t >= m ? 1 : 0;
}

/* ---- tempo.c ---- */
static void t_stock(void)
{
    t_nmem = 0;
#define T_ADD(A, V) (t_mem[t_nmem].a = (A), t_mem[t_nmem++].v = (V))
    for (unsigned i = 0; i < sizeof KEEP / sizeof *KEEP; i++) T_ADD(KEEP[i][0], KEEP[i][1]);
    for (int i = 0; i < 4; i++) { T_ADD(HOOK[i][0], HOOK[i][1]); T_ADD(LIT[i].at, TR_STEP_TBL); }
}
static void t_want(const char *v) { t_line = v != NULL; snprintf(t_cfg, sizeof t_cfg, "%s", v ? v : ""); }
static void polls(int n) { while (n--) tempo_poll(); }
static int words_name(uintptr_t t) { for (int i = 0; i < 4; i++) if (*t_word(LIT[i].at) != t) return 0; return 1; }
static int rows_are(const tt_ranges *t, int a, int b, int c, int d)
{ return t && t->row[0].range == a && t->row[1].range == b && t->row[2].range == c && t->row[3].range == d; }
static int hooked(void) { return *t_word(TR_UI_RANGE) == 0xea000000u && *t_word(TR_CMP_BPM) == 0xea000000u; }

static void following(void)
{
    t_stock();
    uintptr_t *w = t_word(TR_LIMIT_TBL); *w = 9;
    CHECK(xrr_mod_tempo.def_on == 0 && xrr_mod_tempo.dynamic == 1 && xrr_mod_tempo.init() == -1 && log_has("0x3c32b8 holds 00000009, expected 00000003"), "F1 always started; a word that is not stock: refused at the start");
    t_stock(); t_nmem--; CHECK(tempo_init() == -1 && log_has("cannot be read"), "F1 a word that cannot be read: refused, no crash");
    t_stock(); CHECK(tempo_init() == 0, "F1 all stock: started");
    polls(5); t_want("off"); polls(5);
    CHECK(!t_hooks && !t_patches && !t_calls && !t_msgs && !in_force(), "F2 no line, then off: no hook, no word, no engine call, no message");
    t_want("4,8,16,"); polls(5);
    CHECK(!t_hooks && !t_patches && !t_calls && log_has("TEMPO_REFUSED tempo_ranges = 4,8,16,") == 1 && log_has("In force stays 6,10,16,WIDE"), "F2 a bad value first: one line, nothing touched");

    t_hook_fail = 2; t_want("4,8,16,50"); polls(3);
    CHECK(t_hooks == 2 && *t_word(TR_UI_RANGE) == TR_UI_RANGE_W0 && *t_word(TR_CMP_BPM) == TR_CMP_BPM_W0 && words_name(TR_STEP_TBL) && !in_force() && log_has("TEMPO_REFUSED not set") == 1,
          "F3 the second hook does not go in: the first is taken back, refused once, no further try");
    t_hook_fail = 0; t_want("off"); polls(2);

    t_play[0] = 1; t_want("4,8,16,50"); polls(4);
    CHECK(words_name(TR_STEP_TBL) && !hooked() && !t_sets && log_has("TEMPO_WAIT for 4,8,16,50: deck 1") == 1 && t_ros == 1 && !strcmp(t_ro, "RNG WAIT"), "F4 off to custom while deck 1 plays: nothing touched, said once in the log and once on the screen");
    t_row[1] = 0; polls(3); CHECK(t_ros == 2 && log_has("TEMPO_WAIT") == 1, "F4 RANGE pressed while waiting: RNG WAIT again, no log line");
    t_play[0] = 0; t_ui[1] = 1; polls(2); t_ui[1] = 0; t_sync[1] = 1; polls(2);
    CHECK(!hooked() && !t_msgs, "F4 deck 2 plays by the UI's word, then holds a SYNC tempo: still waiting");
    t_sync[1] = 0; t_start = 1; polls(1); t_start = 0;
    CHECK(t_msgs == 1 && words_name(TR_STEP_TBL) && !in_force(), "F4 a deck starts before the message thread gets there: still waiting");
    t_play[1] = 0; t_no_msg = 1; polls(2); t_no_msg = 0; CHECK(words_name(TR_STEP_TBL) && !in_force(), "F4 no message thread: tried again later");
    polls(1); const tt_ranges *A = in_force();
    CHECK(hooked() && rows_are(A, 4, 8, 16, 50) && words_name((uintptr_t)A->row) && t_sets == 2 && log_has("TEMPO_SET ranges 4,8,16,50") == 1, "F5 both stopped: hooks in, four words name our table, both decks worked out anew");
    int c0 = t_calls; polls(5); CHECK(t_calls == c0, "F5 then nothing more is asked of the engine");

    tt_ranges before = *A; t_play[1] = 1; t_want("3,6,10,16"); polls(3);
    CHECK(in_force() == A && !memcmp(&before, A, sizeof before) && words_name((uintptr_t)A->row), "F6 custom to custom while deck 2 plays: the ranges in force stay, their table unedited");
    t_want("8,16,32,100"); polls(2); t_play[1] = 0; polls(1); const tt_ranges *B = in_force();
    CHECK(B != A && rows_are(B, 8, 16, 32, 100) && words_name((uintptr_t)B->row) && !log_has("TEMPO_SET ranges 3,6,10,16") && !memcmp(&before, A, sizeof before) && t_hooks == 4,
          "F6 the latest choice counts; it is in the other table; no hook goes in twice");
    t_want("3,6,10,16"); polls(1); CHECK(in_force() == A && rows_are(A, 3, 6, 10, 16) && rows_are(B, 8, 16, 32, 100), "F6 the next change uses the first table again, never the one in use");

    int p0 = t_patches; t_play[0] = 1; t_want("off"); polls(3); t_want("3,6,10,16"); polls(2); t_play[0] = 0; polls(3);
    CHECK(in_force() == A && t_patches == p0 && log_has("TEMPO_KEPT 3,6,10,16") == 1, "F7 back to what is in force while waiting: the wait is over, nothing changed when the decks stop");
    t_want("3,6,10,10"); polls(4);
    CHECK(in_force() == A && t_patches == p0 && log_has("TEMPO_REFUSED tempo_ranges = 3,6,10,10: each must be larger") == 1 && log_has("In force stays 3,6,10,16") == 1, "F8 a bad value while good ones are in force: one line, they stay");
    t_play[0] = 1; t_want("4,8,16,50"); polls(2); t_want("on"); polls(2); t_play[0] = 0; polls(2);
    CHECK(in_force() == A && t_patches == p0 && log_has("TEMPO_KEPT") == 2, "F8 a bad value while waiting: what is in force stays, the wait is over");
    t_want("1,2,3,4                                                               5"); polls(2); CHECK(in_force() == A && log_has("tempo_ranges = 1,2,3,4     ") == 1, "F8 a line too long to read whole: refused");

    t_sets = 0; t_want(NULL); polls(1);
    CHECK(!in_force() && words_name(TR_STEP_TBL) && t_sets == 2 && hooked() && log_has("TEMPO_SET ranges 6,10,16,WIDE") == 1, "F9 the line is gone: the four words name the player's table again, both decks worked out anew");
    *t_word(LIT[2].at) = 77; t_want("4,8,16,50"); p0 = t_patches; polls(3);
    CHECK(!in_force() && t_patches == p0 && log_has("Tempo::updateRange table: 0x8f5b0 holds 0000004d") == 1, "F10 a word changed by someone else: refused once");
    *t_word(LIT[2].at) = TR_STEP_TBL; t_want("off"); polls(1); t_want("4,8,16,50"); polls(1); CHECK(rows_are(in_force(), 4, 8, 16, 50), "F10 as known again: the next choice works");
    t_patch_rc = -2; t_want("3,6,10,16"); polls(2); t_patch_rc = 0; const tt_ranges *N = in_force(); p0 = t_patches;
    t_want("8,16,32,100"); polls(2); CHECK(in_force() == N && rows_are(N, 4, 8, 16, 50) && t_patches == p0, "F11 a word could not be put back: no table is touched again");
}

int main(void)
{
    following();
    CHECK(is("4,8,16,50", 4, 8, 16, 50) && is("6, 10 ,16,  100", 6, 10, 16, 100) && is(" 1,2,3,4 ", 1, 2, 3, 4) && is("97,98,99,100", 97, 98, 99, 100) &&
          is("04,008,16,0050", 4, 8, 16, 50), "T1 four rising whole numbers are read, spaces around them are fine");
    CHECK(no("", TT_SYNTAX) && no("on", TT_SYNTAX) && no("4;8;16;50", TT_SYNTAX) && no("4 8 16 50", TT_SYNTAX) && no("4,8,16,50,", TT_SYNTAX) &&
          no(",4,8,16", TT_SYNTAX) && no("4,,8,16", TT_SYNTAX) && no("4.5,8,16,50", TT_SYNTAX) && no("4,8,16,wide", TT_SYNTAX) && no("-4,8,16,50", TT_SYNTAX) &&
          no("4,8,16,50 x", TT_SYNTAX) && no("0x4,8,16,50", TT_SYNTAX), "T2 anything else in the text is refused and leaves the result alone");
    CHECK(no("4", TT_COUNT) && no("4,8,16", TT_COUNT) && no("4,8,16,50,60", TT_COUNT), "T3 fewer or more than four: refused");
    CHECK(no("0,8,16,50", TT_LIMIT) && no("4,8,16,101", TT_LIMIT) && no("4,8,16,99999999999999999999", TT_LIMIT) && no("4,8,16,4294967346", TT_LIMIT),
          "T3 0, more than 100 and numbers too long for an int: refused");
    CHECK(no("8,4,16,50", TT_ORDER) && no("4,8,8,50", TT_ORDER) && no("50,16,8,4", TT_ORDER), "T3 not rising, or the same number twice: refused");

    int rising = 1, there = 1, three = 1;
    static const int SETS[][4] = { { 6, 10, 16, 100 }, { 4, 8, 16, 50 }, { 3, 6, 10, 16 }, { 8, 16, 32, 100 }, { 1, 2, 3, 4 }, { 97, 98, 99, 100 } };
    for (unsigned k = 0; k < sizeof SETS / sizeof *SETS; k++) for (int own = TT_MIN; own <= TT_MAX; own++) {
        int r[4], kept = 0, in = 0; memcpy(r, SETS[k], sizeof r); tt_own(r, own);
        for (int i = 0; i < 4; i++) { kept += r[i] == SETS[k][i]; in += r[i] == own; if (i && r[i] <= r[i - 1]) rising = 0; }
        if (in != 1) there = 0;
        if (kept < 3) three = 0;
    }
    CHECK(rising && there && three, "T3b a range of one's own among six sets, 1 to 100: it is there once, the other three stay, still rising");
    char w[40]; static const char *const OWN[][3] = { { "off", "12", "6,12,16,100" }, { "off", "13", "6,10,13,100" }, { "off", "50", "6,10,50,100" }, { "off", "16", "off" }, { "4,8,16,50", "30", "4,8,30,50" },
        { "4,8,16,50", "off", "4,8,16,50" }, { "off", "0", "off" }, { "off", "101", "off" }, { "off", "12x", "off" }, { "off", "", "off" }, { "8,4,16,50", "12", "8,4,16,50" } };
    int all = 1;
    for (unsigned k = 0; k < sizeof OWN / sizeof *OWN; k++) { t_want(OWN[k][0]); t_own = OWN[k][1]; wanted(w, sizeof w); if (strcmp(w, OWN[k][2])) { all = 0; printf("     %s with %s gave %s\n", OWN[k][0], OWN[k][1], w); } }
    t_own = NULL; t_want(NULL);
    CHECK(all, "T3c tempo_own: 12 gives 6,12,16,100; what the player has, off and anything that is no range change nothing");

    static const int ST[4] = { 6, 10, 16, 100 };
    tt_ranges s; tt_build(&s, ST);
    static const unsigned W[16] = { 6, 2, 0, 0x3fe00000u, 10, 5, 0x9999999au, 0x3fc99999u, 16, 5, 0x9999999au, 0x3fc99999u, 100, 50, 0x47ae147bu, 0x3f947ae1u };
    CHECK(sizeof(tt_row) == 16 && !memcmp(s.row, W, sizeof W), "T4 6,10,16,100 gives the player's own table, byte for byte");

    int end = 1, mono = 1, mult = 1, fine = 1, near = 1, most = 0;
    for (int r = TT_MIN; r <= TT_MAX; r++) {
        int four[4] = { r, r, r, r }; tt_ranges t; tt_build(&t, four);
        const tt_row *w = &t.row[0];
        if (tempo(w, 1.f) != r * 100 || tempo(w, -1.f) != -r * 100 || tempo(w, 0.f) != 0) end = 0;
        int n = r * 100 / w->step; if (n > most) most = n;
        if (n > 320 || r * 100 % w->step) fine = 0;
        int before = -1000000;
        for (int k = -8184; k <= 8184; k++) {    /* the slider's 16368 positions */
            float x = (float)k / 8184.f; int v = tempo(w, x);
            if (v < before) mono = 0;
            if (v % w->step) mult = 0;
            double want = (double)x * r * 100;   /* cut towards 0: at most one step short, never past */
            if (fabs(want - v) > w->step + 0.01 || fabs((double)v) > fabs(want) + 0.01) { near = 0; }
            before = v;
        }
    }
    CHECK(end, "T5 every range 1 to 100: the slider's ends give exactly the range, the centre 0");
    CHECK(mono && mult && near, "T5 every range over 16368 slider positions: never backwards, whole steps, at most one step short");
    printf("     at most %d steps from centre to end\n", most);
    CHECK(fine && most == 320, "T6 no range is finer on the slider than the player's own 16 % row (320 steps from centre to end)");
    CHECK(tt_step(1) == 1 && tt_step(3) == 1 && tt_step(4) == 2 && tt_step(8) == 5 && tt_step(17) == 10 && tt_step(32) == 10 && tt_step(33) == 20 && tt_step(50) == 20 && tt_step(65) == 50,
          "T6 steps: 0.01 % up to 3, 0.02 to 6, 0.05 to 16, 0.10 to 32, 0.20 to 64, 0.50 to 100");

    int same = 1; double odd = 0;
    for (int bt = 1; bt < 65536 && same; bt += bt < 400 ? 1 : 997)
        for (double m = 0; m <= 2.2 * bt; m += bt / 400.0) if (tt_compare(&s, bt, m) != stock_compare(bt, m)) { same = 0; odd = m; printf("     track %d master %f\n", bt, odd); break; }
    static const double E[] = { 0.94, 1.06, 0.9, 1.1, 0.84, 1.16, 2.0 };
    for (int bt = 1; bt < 65536; bt++) for (unsigned e = 0; e < 7; e++) for (int d = -1; d <= 1; d++) {   /* the edges, and a hair to either side */
        double m = E[e] * bt; if (d) m = nextafter(m, d * 1e9);
        if (tt_compare(&s, bt, m) != stock_compare(bt, m)) same = 0;
    }
    CHECK(same, "T7 6,10,16,100: the sync comparison gives the player's own answer, also right at the edges");
    int c[4] = { 4, 8, 16, 50 }; tt_ranges t; tt_build(&t, c);
    CHECK(tt_compare(&t, 125, 129) == 4 && tt_compare(&t, 125, 131) == 3 && tt_compare(&t, 125, 140) == 2 && tt_compare(&t, 125, 180) == 1 && tt_compare(&t, 125, 188) == 0 &&
          tt_compare(&t, 125, 121) == 4 && tt_compare(&t, 125, 62) == 0, "T7 4,8,16,50: each row answers for its own range, beyond 50 % none does");
    int reach = 1;                               /* a row the comparison names can really get there */
    for (int bt = 60; bt <= 200; bt++) for (int m = 300; m <= 4000; m++) {
        int a = tt_compare(&t, bt, m / 10.0); if (!a) continue;
        if (fabs(m / 10.0 / bt - 1) * 100 > t.row[4 - a].range + 1e-9) reach = 0;
    }
    CHECK(reach, "T7 the row it names always reaches the master's BPM");
    CHECK(tt_row_of(6) == 0 && tt_row_of(10) == 1 && tt_row_of(16) == 2 && tt_row_of(100) == 3 && tt_row_of(0) == -1 && tt_row_of(50) == -1, "T8 the player's row names");
    RESULT();
}
