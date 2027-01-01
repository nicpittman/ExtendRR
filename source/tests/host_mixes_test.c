/* host_mixes_test.c -- ExtendRR: host test of src/mods/browse/mixes.c (which tracks mix well, in which order)
 * and of the key names it is fed with (xrr_keys_index in src/mods/keys/keys.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What is right is worked out here a second way: keys from their notes, tempo in floating point, the
 * order by sorting everything. Not with host.h: mixes.c counts on the real 32-bit uint32_t.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/mods/browse/mixes.h"
#include "../src/mods/keys/keys.h"
#include "../src/core/xrr.h"
extern const xrr_module xrr_mod_keys;

long xrr_now_ms(void) { return 0; }
void xrr_log(const char *f, ...) { (void)f; }
int  xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int  xrr_inline_hook(uint32_t a, uint32_t b, uint32_t c, void *f, void **o) { (void)a; (void)b; (void)c; *o = f; return 0; }
int  xrr_call_hook_plain(uint32_t a, uint32_t b, void *f) { (void)a; (void)b; (void)f; return -1; }

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* ------------------------------ keys from their notes ---------------------- */
/* the 12 roots (0 = C) in every way they are written; a key is root + 12 * major */
static const char *const ROOT[12][4] = { { "C" }, { "C#", "Db", "C\xe2\x99\xaf", "D\xe2\x99\xad" }, { "D" }, { "D#", "Eb", "D\xe2\x99\xaf", "E\xe2\x99\xad" }, { "E" }, { "F" },
    { "F#", "Gb", "F\xe2\x99\xaf", "G\xe2\x99\xad" }, { "G" }, { "G#", "Ab", "G\xe2\x99\xaf", "A\xe2\x99\xad" }, { "A" }, { "A#", "Bb", "A\xe2\x99\xaf", "B\xe2\x99\xad" }, { "B" } };
static const char *const MODE[2][5] = { { "m", "min", " minor", " min", "Minor" }, { "", "maj", " major", " maj", " Major" } };
/* 8A = A minor, 8B = C major; a fifth up is one number up */
static int camelot(int root, int major) { int r = major ? root : (root + 3) % 12; return (7 * r + 7) % 12; }     /* 0..11 */
#define SPELL 40
static char g_name[24][SPELL][16]; static int g_nname[24];
static void spell(int k, const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(g_name[k][g_nname[k]++], 16, fmt, a); va_end(a); }
static void names(void)
{
    for (int k = 0; k < 24; k++) {
        int root = k % 12, major = k / 12, n = camelot(root, major) + 1, o = (n + 4) % 12 + 1;       /* Open Key 1 = Camelot 8 */
        spell(k, "%d%c", n, major ? 'B' : 'A'); spell(k, "%02d%c", n, major ? 'B' : 'A'); spell(k, "%d%c", n, major ? 'b' : 'a');
        spell(k, "%d%c", o, major ? 'd' : 'm'); spell(k, "%02d%c", o, major ? 'd' : 'm');
        for (int i = 0; i < 4 && ROOT[root][i]; i++) for (int j = 0; j < 5; j++) spell(k, "%s%s", ROOT[root][i], MODE[major][j]);
    }
}
static unsigned notes(int k)
{
    static const int MAJ[7] = { 0, 2, 4, 5, 7, 9, 11 }; unsigned s = 0;
    for (int i = 0; i < 7; i++) s |= 1u << (k % 12 + (k / 12 ? 0 : 3) + MAJ[i]) % 12;
    return s;
}
static int related(int a, int b)                 /* from the notes: 7 in common = same or relative, 6 = a step */
{
    int up = (b % 12 - a % 12 + 12) % 12, mode = a / 12 == b / 12, common = __builtin_popcount(notes(a) & notes(b));
    if (common == 7) return mode ? MIX_SAME : MIX_RELATIVE;
    if (!mode) return -1;
    if (common == 6) return up == 7 ? MIX_UP : MIX_DOWN;
    return up == 1 || up == 2 ? MIX_BOOST : -1;
}
static void test_keys(void)
{
    int bad = 0, n = 0, pairs = 0, idx[24];
    for (int k = 0; k < 24; k++) {
        idx[k] = 2 * camelot(k % 12, k / 12) + k / 12;
        for (int i = 0; i < g_nname[k]; i++, n++) if (xrr_keys_index(g_name[k][i]) != idx[k]) { bad++; printf("     '%s' = %d, want %d\n", g_name[k][i], xrr_keys_index(g_name[k][i]), idx[k]); }
    }
    CHECK(!bad && n == 24 * 5 + 2 * 5 * (7 + 5 * 4), "X1 all 24 keys, %d spellings (Camelot, Open Key, classic with sharps, flats, their signs, m / min / minor) are read", n);
    static const char *const NOT[] = { "", " ", "0A", "13A", "8", "A8", "8C", "H", "Hm", "8A/9A", "All", "unknown", "124", "\xe2\x99\xad", "Am7" };
    bad = xrr_keys_index(NULL) != -1;
    for (unsigned i = 0; i < sizeof NOT / sizeof *NOT; i++) if (xrr_keys_index(NOT[i]) != -1) { bad++; printf("     '%s' taken for a key\n", NOT[i]); }
    CHECK(!bad, "X2 %u texts that are no key are none", (unsigned)(sizeof NOT / sizeof *NOT));
    bad = n = 0;
    for (int a = 0; a < 24; a++) for (int b = 0; b < 24; b++) {
        int want = related(a, b); n += want >= 0;
        for (int i = 0; i < g_nname[a]; i++) for (int j = 0; j < g_nname[b]; j++, pairs++)
            bad += mix_relation(xrr_keys_index(g_name[a][i]), xrr_keys_index(g_name[b][j]), 0) != want;
    }
    CHECK(!bad && n == 24 * 6, "X3 all 576 pairs of keys in all spellings (%d): the relation the notes give; 6 of 24 keys fit each", pairs);
    bad = 0;
    for (int a = 0; a < 24; a++) for (int b = 0; b < 24; b++) for (int s = -24; s <= 24; s++) bad += mix_relation(idx[a], idx[b], s) != related(a, b / 12 * 12 + (b % 12 + s + 24) % 12);
    CHECK(!bad, "X4 the same with key b heard up to 24 semitones lower or higher");
    CHECK(mix_relation(-1, 3, 0) == MIX_NOKEY && mix_relation(3, -1, 0) == MIX_NOKEY && mix_relation(24, 3, 0) == MIX_NOKEY && mix_relation(3, 24, 1) == MIX_NOKEY, "X5 a key that is unknown or out of range: relation unknown");
    int k; bad = xrr_mod_keys.init();
    for (int m = 0; m < 4; m++) for (int a = 0; a < 24; a++) for (int i = 0; i < g_nname[a]; i++) for (int s = -13; s <= 13; s++) {
        char t[16]; xrr_keys_set(m); xrr_keys_shifted(g_name[a][i], s, t, sizeof t);
        int want = a / 12 * 12 + (a % 12 + s + 24) % 12, digit = t[0] >= '0' && t[0] <= '9', open = digit && strpbrk(t, "md") != NULL;
        if (xrr_keys_index(t) != idx[want]) { bad++; printf("     '%s' %+d = '%s' in notation %d\n", g_name[a][i], s, t, m); }
        if (m && s % 12 && (digit != (m != 2) || (digit && open != (m == 3)))) bad++;
    }
    CHECK(!bad && !xrr_keys_info(&k), "X6 a key moved by -13 .. 13 semitones is written as the right key in the notation chosen, or as exported");
}

/* ----------------------------------- tempo --------------------------------- */
static mix_ask ask(int key, uint32_t bpm, int reach) { return (mix_ask){ .key = key, .bpm = bpm, .reach = reach }; }
static void test_tempo(void)
{
    static const uint32_t REF[] = { 3000, 6000, 8700, 12345, 12800, 17400, 30000 }; static const int REACH[] = { 200, 600, 1000, 1600, 2499 };
    int bad = 0, in[3] = { 0, 0, 0 };
    for (unsigned r = 0; r < 7; r++) for (unsigned q = 0; q < 5; q++) for (uint32_t b = 1; b <= 100001; b += b < 70000 ? 1 : 997) {
        mix_ask a = ask(15, REF[r], REACH[q]); mix_fit f; int want = -1; long w = 0;
        static const double X[3] = { 1, .5, 2 };      /* as it is, half time, double time */
        for (int x = 0; x < 3 && b <= 100000; x++) { double p = floor(1e4 * REF[r] * X[x] / b + 0.5) - 1e4; if (fabs(p) <= REACH[q]) { want = x; w = (long)p; break; } }
        int got = mix_judge(&a, 15, b, &f);
        if (b > 100000) { bad += !got || !f.nobpm; continue; }        /* 1000 BPM and more: not a BPM */
        if (got != (want >= 0) || (got && (f.beat != want || f.tempo != w || f.nobpm))) { if (!bad++) printf("     %u against %u: %d %d %d, want %d %ld\n", b, REF[r], got, f.beat, f.tempo, want, w); }
        if (got) in[f.beat]++;
    }
    CHECK(!bad && in[0] && in[1] && in[2], "X7 every BPM from 0.01 to 700 against 7 BPMs and 5 ranges: in or out, tempo change and half / double as in floating point (%d / %d / %d fit)", in[0], in[1], in[2]);
    mix_ask a = ask(15, 12720, 600); mix_fit f;
    CHECK(mix_judge(&a, 15, 12000, &f) && f.tempo == 600 && !mix_judge(&a, 15, 11999, &f), "X8 upper edge: 120.00 to 127.20 is +6.00%% and fits, 119.99 (+6.01%%) does not");
    a.bpm = 11280;
    CHECK(mix_judge(&a, 15, 12000, &f) && f.tempo == -600 && !mix_judge(&a, 15, 12002, &f), "X8 lower edge: 120.00 to 112.80 is -6.00%% and fits, 120.02 (-6.02%%) does not");
    a.bpm = 17400;
    CHECK(mix_judge(&a, 15, 8700, &f) && f.beat == MIX_HALF && !f.tempo && f.cost == MIX_WEIGHTS.octave, "X9 87 fits 174 at half time, no tempo change");
    a.bpm = 8700;
    CHECK(mix_judge(&a, 15, 17250, &f) && f.beat == MIX_DOUBLE && f.tempo == 87, "X9 172.5 fits 87 at double time, +0.87%%");
    CHECK(!mix_judge(&a, 15, 4350 * 3, &f) && !mix_judge(&a, 15, 2175, &f), "X9 three times as fast or a quarter does not");
    bad = 0;
    for (uint32_t x = 3000; x <= 30000; x += 7) for (uint32_t y = 3000; y <= 30000; y += 701) { double c = 1200 * log2((double)x / y); if (fabs(c) < 2400) bad += fabs(mix_cents(x, y) - c) > (fabs(c) < 350 ? 0.501 : 0.52); }
    CHECK(!bad && !mix_cents(0, 5) && !mix_cents(5, 0) && mix_cents(40000, 1) == 2400 && mix_cents(1, 40000) == -2400, "X10 cents between two speeds: the nearest whole cent as far as a slider goes, 0.52 at most up to two octaves; 0 when one is unknown");
}

/* ---------------------------------- unknown, Master Tempo ------------------ */
static void test_judge(void)
{
    mix_fit f; const mix_weights *w = &MIX_WEIGHTS; int ok = 1, n = 0;
    for (int m = 0; m < 16; m++) {               /* key / BPM of what plays, key / BPM of the track */
        mix_ask a = ask(m & 1 ? 15 : -1, m & 2 ? 12800 : 0, 600);
        int got = mix_judge(&a, m & 4 ? 15 : -1, m & 8 ? 12800 : 0, &f), key = (m & 5) == 5, bpm = (m & 10) == 10;
        ok &= got == (key || bpm); n += got;
        if (got) ok &= f.rel == (key ? MIX_SAME : MIX_NOKEY) && f.nobpm == !bpm && f.cost == (key ? 0 : w->key[MIX_NOKEY]) + (bpm ? 0u : w->nobpm) && !f.tempo;
    }
    CHECK(ok && n == 7, "X11 key or BPM unknown on either side: fits by the other one, and says which is unknown; nothing in common: left out");
    mix_ask a = ask(15, 12800, 1600); a.follows = 1;
    ok = mix_judge(&a, 13, 12800, &f) && f.rel == MIX_DOWN && !f.semis;                      /* 7B, no tempo change */
    ok &= mix_judge(&a, 15, 12080, &f) && f.rel == MIX_BOOST && f.semis == 1 && !f.off;      /* +5.96 % = 1 semitone: 8B sounds as 3B */
    ok &= mix_judge(&a, 1, 12080, &f) && f.rel == MIX_SAME && f.semis == 1;                  /* 1B a semitone up = 8B */
    ok &= mix_judge(&a, 15, 13561, &f) == 0;                                                 /* a semitone down: 1B, no relation */
    CHECK(ok, "X12 Master Tempo off on the next deck: the key counts as it is heard, a semitone for 5.95%%");
    ok = mix_judge(&a, 15, 12500, &f) && f.semis == 0 && f.off == 41 && f.cost == 24 + w->off;           /* +2.40 % = 41 cents */
    ok &= mix_judge(&a, 15, 13107, &f) && f.off == -41 && mix_judge(&a, 15, 12620, &f) && !f.off;       /* +1.43 % = 25 cents */
    CHECK(ok, "X13 between two keys: more than 25 cents off is marked (sharp +, flat -) and costs %u", w->off);
    a.shift = mix_cents(12800, 12080);           /* what plays is 12080 BPM at +5.96 %, its Master Tempo off too */
    ok = mix_judge(&a, 15, 12080, &f) && f.rel == MIX_SAME && !f.semis && !f.off;
    a.follows = 0;
    ok &= mix_judge(&a, 1, 12800, &f) == 0 && mix_judge(&a, 15, 12800, &f) == 0;             /* it sounds as 3B now */
    ok &= mix_judge(&a, 5, 12800, &f) && f.rel == MIX_SAME && f.semis == -1;
    CHECK(ok, "X14 Master Tempo off on what plays: its key is taken as heard; both off at the same tempo cancel out");
    static const struct { int key; uint32_t bpm; } T[] = { { 15, 12800 }, { 14, 12800 }, { 17, 12800 }, { 13, 12800 }, { 15, 12500 }, { 14, 12500 }, { 19, 12800 }, { 15, 12100 }, { 19, 12150 }, { -1, 12800 }, { -1, 12100 }, { 15, 0 }, { 13, 0 } };
    a = ask(15, 12800, 600); uint32_t last = 0; ok = 1;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) { ok &= mix_judge(&a, T[i].key, T[i].bpm, &f) && f.cost >= last; last = f.cost; }
    CHECK(ok, "X15 the order a DJ expects: same key, relative, a step, the same with more tempo, boost, no key, no BPM");
}

/* ---------------------------------- the order ------------------------------ */
static int cmp(const void *a, const void *b) { const mix_fit *x = a, *y = b; return x->cost != y->cost ? (x->cost > y->cost ? 1 : -1) : (x->at > y->at) - (x->at < y->at); }
static int alike(const mix_fit *a, const mix_fit *b)     /* field by field: a struct may have a gap at its end */
{ return a->at == b->at && a->cost == b->cost && a->tempo == b->tempo && a->rel == b->rel && a->beat == b->beat && a->nobpm == b->nobpm && a->semis == b->semis && a->off == b->off; }
static uint32_t rnd(void) { static uint32_t s = 2463534242u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
#define N 20000
static int g_k[N]; static uint32_t g_b[N];
/* the i-th track, as best.c hands it over; 1 = it fits */
static int add(mix_rank *r, const mix_ask *a, int i, int key, uint32_t bpm) { mix_fit f; if (!mix_judge(a, key, bpm, &f)) return 0; f.at = (uint32_t)i; mix_put(r, &f); return 1; }
static void test_rank(void)
{
    static mix_fit all[N], out[N + 1]; static const int CAP[] = { 0, 1, 2, 3, 199, 200, 201, N, N + 1 };
    mix_rank r; int bad = 0, sets = 0;
    for (int set = 0; set < 60; set++) {
        int n = set < 6 ? set : set < 40 ? (int)(rnd() % 400) : N, cap = CAP[set % 9], m = 0;
        mix_ask a = ask(set % 11 ? (int)(rnd() % 24) : -1, set % 13 ? 8000 + rnd() % 10000 : 0, set & 1 ? 600 : 1600);
        a.follows = set % 3 == 0; a.shift = set % 5 ? 0 : (int)(rnd() % 200) - 100;
        mix_begin(&r, out, cap);
        for (int i = 0; i < n; i++) {            /* few different BPMs: many ties */
            int k = rnd() % 10 ? (int)(rnd() % 24) : -1; uint32_t b = rnd() % 20 ? 100 * (80 + rnd() % 100) : 0;
            if (mix_judge(&a, k, b, &all[m])) all[m++].at = (uint32_t)i;
            add(&r, &a, i, k, b);
        }
        qsort(all, (size_t)m, sizeof *all, cmp);
        int got = mix_end(&r), want = m < cap ? m : cap;
        bad += got != want; sets++;
        for (int i = 0; i < want && got == want; i++) bad += !alike(&all[i], &out[i]);
    }
    CHECK(!bad, "X16 %d random lists of 0 to %d tracks, 0 to %d kept: the same tracks in the same order as sorting them all; ties stay in the order they came", sets, N, N + 1);
    mix_ask a = ask(15, 12800, 600);
    int found = 0; mix_begin(&r, out, 5); for (int i = 0; i < 50; i++) found += add(&r, &a, i, i < 9 ? -1 : 15, i < 9 ? 0 : 12800);
    CHECK(mix_end(&r) == 5 && out[0].at == 9 && out[4].at == 13 && found == 41, "X17 41 equal tracks: the first five, in order; those left out still count for the place");
}
static double now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec * 1e-3; }
/* gcc's AddressSanitizer gives every call a new piece of heap for its locals (to find a use after return),
 * which makes these small calls a thousand times slower: the time is no measure there */
#if defined __SANITIZE_ADDRESS__ || defined __SANITIZE_THREAD__
#define TIMED 0
#else
#define TIMED 1
#endif
static void test_time(void)
{
    static mix_fit out[200]; mix_rank r;
    for (int i = 0; i < N; i++) { g_k[i] = (int)(rnd() % 24); g_b[i] = 11000 + rnd() % 3000; }
    for (int mt = 0; mt < 2; mt++) {
        double best = 1e9; int found = 0; mix_ask a = ask(15, 12400, 600); a.follows = mt;
        for (int run = 0; run < 20; run++) {
            double t = now_us();
            found = 0; mix_begin(&r, out, 200); for (int i = 0; i < N; i++) found += add(&r, &a, i, g_k[i], g_b[i]);
            mix_end(&r); t = now_us() - t; if (t < best) best = t;
        }
        CHECK(r.n == 200 && (!TIMED || best < 20000), "X18 %d tracks ranked in %.0f us here%s (%d fit, 200 kept, Master Tempo %s)", N, best, TIMED ? "" : " (AddressSanitizer: not judged)", found, mt ? "off" : "on");
    }
}

/* ---------------------------------- which deck ----------------------------- */
static void test_deck(void)
{
    int bad = 0;
    for (int m = 0; m < 16; m++) for (int newer = -1; newer < 2; newer++) for (int now = -1; now < 2; now++) for (int held = 0; held < 2; held++) {
        int has[2] = { m & 1, m >> 1 & 1 }, plays[2] = { m >> 2 & 1, m >> 3 & 1 }, p[2] = { has[0] && plays[0], has[1] && plays[1] }, want;
        int last = newer < 0 ? 0 : newer;
        if (!has[0] && !has[1]) want = -1;
        else if (has[0] != has[1]) want = has[1];
        else if (now >= 0 && (held || p[now])) want = now;
        else if (p[0] && p[1]) want = last;
        else if (p[0] || p[1]) want = p[1];
        else want = now >= 0 ? now : last;
        int got = mix_deck(has, plays, newer, now, held);
        if (got != want) { bad++; printf("     has %d%d plays %d%d newer %d now %d held %d: %d, want %d\n", has[0], has[1], plays[0], plays[1], newer, now, held, got, want); }
    }
    CHECK(!bad, "X19 which deck counts, all 288 cases: the one that plays, of two the one loaded last, and it stays while it plays or when chosen");
}

int main(void)
{
    names();
    test_keys(); test_tempo(); test_judge(); test_rank(); test_time(); test_deck();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
