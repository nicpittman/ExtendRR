/* host_groove_test.c -- ExtendRR: the groovebox (src/mods/groove) without a player: its sounds, chords, rhythms, beat clock and
 * what it makes of a song that plays, loops, jumps, slows down and stops. The song here is only a position on a grid.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "../src/mods/groove/gro_kit.c"
#include "../src/mods/groove/gro_stab.c"
#include "../src/mods/groove/gro_chord.c"
#include "../src/mods/groove/gro_rhythm.c"
#include "../src/mods/groove/gro_song.c"
#include "../src/mods/groove/gro_clock.c"
#include "../src/mods/groove/gro_play.c"
#undef STEP
#undef TOP
#include "../src/mods/groove/gro_cost.c"

static struct gro G; static float g_echo[2 * GRO_ECHO]; static struct gro_kit K[GRO_KITS]; static struct gro_set S[2];

/* ---- the song ---- */
struct song { double bpm, tempo, at, first; int one, chunk, plays, loop; double from, to; };     /* at: beats since the first; loop from..to */
static struct song T; static struct gro_plan P; static const struct gro_sec *t_sec; static int t_secs, t_follow; static struct gro_ask A; static long t_block; static float t_out[2 * GRO_BLOCK];
#define FPB (44100 * 60 / T.bpm)
static int32_t pos_of(double beats) { return (int32_t)floor(T.first + beats * FPB + 0.5); }
struct onset { double beat; long frame; int snd; float vel; };
static struct onset t_on[20000]; static int t_non; static float t_top;
static void run(int blocks)
{
    for (int b = 0; b < blocks; b++, t_block++) {
        struct gro_line l = { 0, 0, (int32_t)(GRO_BEAT / FPB), (int32_t)(65536 * (1 + T.tempo)), 0, T.one, 1 };
        int32_t around = pos_of(floor(T.at)), p = pos_of(T.at);
        l.pos = around; l.q = (int64_t)floor(T.at) * GRO_BEAT;
        if (T.chunk) p -= p % T.chunk;
        l.plan = P; if (t_secs) { l.plan.bar = gro_song_bar_of(l.q, l.one); for (int i = 0; i < 2; i++) gro_song_bar(t_sec, t_secs, l.plan.bar + i, t_follow, 0, &l.plan.b[i]); }
        gro_block(&G, &A, &l, p, T.plays, t_out);
        A.hits = A.stabs = 0;
        for (int i = 0; i < GRO_VOICES; i++) {
            struct gro_voice *v = &G.v[i];
            if (v->at && v->at <= GRO_BLOCK && v->at < v->n && t_non < 20000) t_on[t_non++] = (struct onset){ T.at + (GRO_BLOCK - (double)v->at) * (1 + T.tempo) / FPB, t_block * GRO_BLOCK + GRO_BLOCK - (long)v->at, v->snd, v->l + v->r };
        }
        for (int i = 0; i < 2 * GRO_BLOCK; i++) if (fabsf(t_out[i]) > t_top) t_top = fabsf(t_out[i]);
        if (T.plays == 1) T.at += GRO_BLOCK * (1 + T.tempo) / FPB;
        if (T.loop && T.at >= T.to) T.at -= T.to - T.from;
    }
}
static void fresh(double bpm, double tempo, double at)
{
    T = (struct song){ .bpm = bpm, .tempo = tempo, .at = at, .first = 1234, .plays = 1 };
    A = (struct gro_ask){ .parts = 1 << GRO_P_HATS, .energy = 1, .rhythm = GRO_R_HOUSE, .volume = 100, .pitch = 65536, .kit = &K[0], .set = &S[0] };
    gro_start(&G, g_echo); t_non = 0; t_top = 0; t_block = 0; t_secs = 0;
}
static int beats(double n) { return (int)(n * FPB / (1 + T.tempo) / GRO_BLOCK + 0.5); }
/* the worst distance of the hits in t_on from the places they belong to (beat + at), in ms; *n = how many, *odd = that are nowhere near */
static double worst(int snd, double every, double at, int *n, int *odd)
{
    double w = 0; *n = *odd = 0;
    for (int i = 0; i < t_non; i++) {
        if (t_on[i].snd != snd) continue;
        double x = (t_on[i].beat - at) / every, d = fabs(x - floor(x + 0.5)) * every * FPB / 44.1 / (1 + T.tempo);
        (*n)++; if (d > 10) (*odd)++; else if (d > w) w = d;
    }
    return w;
}

static void sounds(void)
{
    int quiet_low = 1, level = 1, ends = 1, dc = 1; struct gro_kit again;
    int made = 0; for (int k = 0; k < GRO_KITS; k++) made += !gro_kit_make(k, &K[k]);
    CHECK(made == GRO_KITS, "all four kits are made");
    for (int k = 0; k < GRO_KITS; k++) for (int s = 0; s < GRO_SOUNDS; s++) {
        int peak = 0; const struct gro_snd *x = &K[k].s[s]; for (int c = 0; c < 2; c++) { double lo = 0, lo2 = 0, low = 0, all = 0, sum = 0; int top = 0;
        for (uint32_t j = 0; j < x->n; j++) {
            uint32_t i = 2 * j + (uint32_t)c; lo += 0.0142 * (x->pcm[i] - lo); lo2 += 0.0142 * (lo - lo2);             /* 100 Hz, twice */
            low += lo2 * lo2; all += (double)x->pcm[i] * x->pcm[i]; sum += x->pcm[i]; if (abs(x->pcm[i]) > top) top = abs(x->pcm[i]);
        }
        if (s != GRO_KICK && low > all * 0.003) { quiet_low = 0; printf("  kit %d sound %d: low part %.5f\n", k, s, low / all); }
        if (top > peak) peak = top;
        if (c && abs(peak - (int)(SOUND[k][s].level * 32767)) > 2) level = 0;
        if (top < 0.55 * SOUND[k][s].level * 32767) { level = 0; printf("  kit %d sound %d: side %d only %d\n", k, s, c, top); }
        if (abs(x->pcm[2 * x->n - 2 + (uint32_t)c]) > 40) { ends = 0; printf("  kit %d sound %d: ends at %d\n", k, s, x->pcm[2 * x->n - 2 + (uint32_t)c]); }
        if (fabs(sum / x->n) > 40) { dc = 0; printf("  kit %d sound %d: off centre %.0f\n", k, s, sum / x->n); }
        }
    }
    CHECK(quiet_low, "all sounds but the kick leave the lows to the song");
    CHECK(level, "every sound stands at its own level");
    CHECK(ends && dc, "no sound ends with a click or stands off centre");
    gro_kit_make(0, &again); int same = 1;
    for (int s = 0; s < GRO_SOUNDS; s++) if (again.s[s].n != K[0].s[s].n || memcmp(again.s[s].pcm, K[0].s[s].pcm, 4 * again.s[s].n)) same = 0;
    CHECK(same, "a kit is the same every time"); gro_kit_free(&again);
}
/* how each kit's chords sound: wide, at one level, nothing low, over before the next one, and another sound for every kit */
static void chord_sounds(void)
{
    int ok = 1; double bright[GRO_KITS], when[GRO_KITS];       /* when: the middle of its loudness in time, ms */
    for (int k = 0; k < GRO_KITS; k++) {
        struct gro_set s; if (gro_set_make(14, 0, k, &s)) { ok = 0; break; }
        for (int c = 0; c < 2 * GRO_CHORDS; c++) {
            const int16_t *p = s.c[c].pcm; double lo[2] = { 0 }, low = 0, all = 0, side = 0, step = 0, sum = 0, mid = 0; int top = 0, last = 0;
            for (int i = 0; i < GRO_STAB_N; i++) {
                double m = (p[2 * i] + p[2 * i + 1]) * 0.5, d = (p[2 * i] - p[2 * i + 1]) * 0.5; lo[0] += 0.0142 * (m - lo[0]); lo[1] += 0.0142 * (lo[0] - lo[1]);
                low += lo[1] * lo[1]; all += m * m; mid += m * m * i; side += d * d; sum += m; if (i) step += (m - last) * (m - last); last = (int)m;
                for (int e = 0; e < 2; e++) if (abs(p[2 * i + e]) > top) top = abs(p[2 * i + e]);
            }
            if (!c) { bright[k] = sqrt(step / all); when[k] = mid / all / 44.1; printf("  %-6s chord: peak %d, mean %.0f, side %.3f, low %.4f, brightness %.3f, middle %.0f ms\n", gro_kit_name(k), top, sqrt(all / GRO_STAB_N), side / all, low / all, bright[k], when[k]); }
            if (top < 20000 || top > 29000 || low > all * 0.01 || side < all * 0.004 || side > all * 0.6 || abs(p[2 * GRO_STAB_N - 2]) > 40 || fabs(sum / GRO_STAB_N) > 40) { ok = 0; printf("  kit %d chord %d: peak %d low %.4f side %.4f end %d\n", k, c, top, low / all, side / all, p[2 * GRO_STAB_N - 2]); }
        }
        gro_set_free(&s);
    }
    CHECK(ok, "every kit's chords: at their level, wide, without lows, and no click at the end");
    int other = 1; for (int a = 0; a < GRO_KITS; a++) for (int b = 0; b < a; b++) if (fabs(bright[a] - bright[b]) < 0.004 && fabs(when[a] - when[b]) < 15) other = 0;
    CHECK(other, "and each kit has a chord sound of its own");
}
static void chord_table(void)
{
    char t[12]; int in = 1, range = 1, names = 1;
    static const struct { int key; const char *name, *c[4]; } IS[] = {
        { 14, "8A Am", { "Am7", "Dm7", "Em7", "Fmaj7" } }, { 15, "8B C", { "Cmaj7", "Fmaj7", "G7", "Am7" } }, { 8, "5A Cm", { "Cm7", "Fm7", "Gm7", "Abmaj7" } },
        { 0, "1A G#m", { "G#m7", "C#m7", "D#m7", "Emaj7" } }, { 23, "12B E", { "Emaj7", "Amaj7", "B7", "C#m7" } }, { 20, "11A F#m", { "F#m7", "Bm7", "C#m7", "Dmaj7" } },
        { 2, "2A Ebm", { "Ebm7", "Abm7", "Bbm7", "Bmaj7" } }, { 5, "3B Db", { "Dbmaj7", "Gbmaj7", "Ab7", "Bbm7" } } };
    static const struct { int key; unsigned set; const char *c[4]; } MORE[] = {
        { 14, GRO_C_COMMON, { "Am", "F", "C", "G" } }, { 15, GRO_C_COMMON, { "C", "G", "Am", "F" } }, { 14, GRO_C_NINTHS, { "Am9", "Fmaj9", "Cmaj9", "Dm9" } }, { 15, GRO_C_NINTHS, { "Cmaj9", "Fmaj9", "Am9", "Dm9" } },
        { 14, GRO_C_DARK, { "Am", "Dm", "Em", "Bdim" } }, { 15, GRO_C_DARK, { "Am", "Dm", "Em", "Bdim" } }, { 14, GRO_C_SUS, { "Asus2", "Fsus2", "Csus2", "Gsus2" } }, { 15, GRO_C_SUS, { "Csus2", "Gsus2", "Asus2", "Fsus2" } } };
    for (unsigned i = 0; i < sizeof IS / sizeof *IS; i++) {
        gro_key_text(IS[i].key, t, sizeof t); if (strcmp(t, IS[i].name)) { names = 0; printf("  %s is %s\n", IS[i].name, t); }
        for (int c = 0; c < 4; c++) { gro_chord_text(IS[i].key, 0, c, t, sizeof t); if (strcmp(t, IS[i].c[c])) { names = 0; printf("  %s: %s is %s\n", IS[i].name, IS[i].c[c], t); } }
    }
    for (unsigned i = 0; i < sizeof MORE / sizeof *MORE; i++) for (int c = 0; c < 4; c++) { gro_chord_text(MORE[i].key, MORE[i].set, c, t, sizeof t); if (strcmp(t, MORE[i].c[c])) { names = 0; printf("  %s is %s\n", MORE[i].c[c], t); } }
    CHECK(names, "keys and chords have the names that musicians write, in all five sets");
    unsigned w = gro_cset_pad(GRO_C_SEVENTHS, 14, 1, 1); char u[12]; gro_chord_text(14, w, 1, t, sizeof t); gro_chord_text(14, w, 2, u, sizeof u);
    CHECK(!strcmp(t, "Em7") && !strcmp(u, "Em7") && !strcmp(gro_cset_name(w), "YOURS") && !strcmp(gro_cset_name(0), "7THS"), "one pad gets the next chord of the key, the others keep theirs, and the field says YOURS");
    for (int i = 0; i < 6; i++) w = gro_cset_pad(w, 14, 1, 1);
    gro_chord_text(14, w, 1, t, sizeof t); CHECK(!strcmp(t, "Dm7") && gro_cset_turn(w, 1) == GRO_C_SEVENTHS && gro_cset_turn(0, 1) == GRO_C_COMMON && gro_cset_turn(0, -1) == 0 && gro_cset_turn(GRO_C_SUS, 3) == GRO_C_SUS, "after all seven it is the first again; TURN goes back to the set, then to the next");
    gro_chord_text(14, gro_cset_pad(GRO_C_SUS, 14, 0, 4), 0, t, sizeof t); gro_chord_text(14, gro_cset_pad(GRO_C_NINTHS, 14, 0, 4), 0, u, sizeof u); CHECK(!strcmp(t, "Esus4") && !strcmp(u, "Em7"), "no note beside the key: Esus4 for a second that is none, Em7 for a ninth that is none");
    for (int k = 0; k < GRO_KEYS; k++) for (unsigned set = 0; set < GRO_CSETS; set++) for (int step = 0; step < 7; step++) for (int up = 0; up < 2; up++) {
        int n[4], c = step % 4; gro_chord_notes(k, step < 4 ? set : gro_cset_pad(set, k, c, step), c, up, n);
        for (int i = 0; i < 4; i++) {
            int is = 0; for (int s = 0; s < 7; s++) if ((tonic(k) + (k & 1 ? MAJOR : MINOR)[s]) % 12 == n[i] % 12) is = 1;
            if (!is) in = 0;
            if (n[i] < 52 || n[i] > 93 || (i && n[i] <= n[i - 1])) range = 0;
        }
    }
    CHECK(in, "all 24 keys, all sets, other chords on a pad too: every note is one of the key");
    CHECK(range, "all chords stay between the bass and the hats, low to high");
    CHECK(!gro_set_make(14, 0, 0, &S[0]) && !gro_set_make(15, 0, 0, &S[1]), "the chords of a key are made");
    int top = 0; for (int i = 0; i < 16 * GRO_STAB_N; i++) if (abs(S[0].mem[i]) > top) top = abs(S[0].mem[i]);
    chord_sounds();
    CHECK(top > 12000 && top < 28000, "they stand at the level of a chord behind a song");
    struct gro_set one, two = { 0 }; int calls = 0; w = gro_cset_pad(0, 14, 1, 3); gro_set_make(14, w, 0, &one); gro_set_begin(14, w, 0, &two); while (!gro_set_more(&two, &S[0])) calls++;
    CHECK(calls == 15 && !memcmp(one.mem, two.mem, 16 * GRO_STAB_N * sizeof *one.mem), "one other chord: the six that stay are copied, and it is the same as made anew"); gro_set_free(&one); gro_set_free(&two);
    gro_key_text(-1, t, sizeof t); CHECK(!strcmp(t, "-"), "no key: a dash");
}
static void rhythms(void)
{
    int ok = 1, more = 1;
    for (int r = 0; r < GRO_RHYTHMS; r++) for (int s = 0; s < GRO_SOUNDS; s++) {
        size_t n = strlen(R[r].line[s]);
        if ((n != 16 && n != 32) || strspn(R[r].line[s], ".1234") != n) { ok = 0; printf("  %s %d: %zu\n", R[r].name, s, n); }
    }
    CHECK(ok, "every rhythm is one or two bars long");
    for (int r = 0; r < GRO_RHYTHMS; r++) { int was = 0; for (int e = 1; e <= 4; e++) { int n = 0; for (int s = 0; s < GRO_SOUNDS; s++) for (int i = 0; i < 32; i++) { int k = gro_rhythm_rank(r, s, i); n += k && k <= e; } if (n <= was) more = 0; was = n; } }
    CHECK(more, "more ENERGY is always more hits");
}
static void in_time(void)
{
    static const struct { double bpm, tempo; int chunk; double ms; const char *what; } C[] = {
        { 126, 0, 0, 0.1, "126 BPM" }, { 126, 0.0613, 0, 0.1, "6 % faster" }, { 173.42, -0.0841, 0, 0.1, "173 BPM, 8 % slower" }, { 90, 0, 294, 3.5, "a position in steps of 294" }, { 128, 0.1, 512, 6, "a position in steps of 512" } };
    int n, odd;
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        fresh(C[i].bpm, C[i].tempo, 0.3); T.chunk = C[i].chunk; run(beats(128));
        double w = worst(GRO_HAT, 1, 0.5, &n, &odd); char t[96];
        printf("  %s: %d hats, worst %.2f ms, %d elsewhere\n", C[i].what, n, w, odd);
        snprintf(t, sizeof t, "%s: 31 bars of hats, none missing or doubled, all in time", C[i].what); CHECK(w < C[i].ms && !odd && n >= 123 && n <= 125, t);
    }
    fresh(126, 0, 0.3); A.energy = 3; A.rhythm = GRO_R_SHUFFLE; A.parts = 15; run(beats(40));
    int even = 0, late = 0, bad = 0;
    for (int i = 0; i < t_non; i++) { double x = t_on[i].beat * 4, k = floor(x + 0.1), d = x - k; if ((int)k & 1) { if (fabs(d - 0.33) < 0.02) late++; else bad++; } else { if (fabs(d) < 0.02) even++; else bad++; } }
    CHECK(even > 100 && late > 50 && !bad, "SHUFFLE: every second 16th comes a third later");
    fresh(126, 0, 0.3); run(beats(16)); T.tempo = 0.04; run(beats(1)); T.tempo = 0; t_non = 0; run(beats(16));
    double w = worst(GRO_HAT, 1, 0.5, &n, &odd); CHECK(w < 1 && !odd && n == 16, "after a push at the jog wheel it is in time again");
}
static void parts_and_bars(void)
{
    int n, odd;
    fresh(126, 0, 0.3); T.one = 2; run(beats(1.5)); CHECK(!t_non, "nothing before the bar's first beat"); run(beats(5));
    CHECK(t_non && fabs(t_on[0].beat - 2.5) < 0.01, "it comes in at the bar's first beat, wherever the grid has it");
    A.parts = 0; t_non = 0; run(beats(0.9)); worst(GRO_HAT, 1, 0.5, &n, &odd); CHECK(n, "a part that is switched off plays on"); run(beats(4)); t_non = 0; run(beats(8)); CHECK(!t_non, "and is out at the next bar");
    fresh(126, 0, 0.3); A.parts = 0; run(beats(6)); A.hits = 1 << GRO_P_CLAP; run(beats(1));
    CHECK(t_non == 1 && t_on[0].snd == GRO_CLAP && fabs(t_on[0].beat * 4 - floor(t_on[0].beat * 4 + 0.5)) < 0.15 && t_on[0].beat - 6.3 < 0.29, "one clap by hand, on the next 16th");
    A.kit = &K[1]; A.hits = 1; t_non = 0; run(beats(0.3)); CHECK(G.kit == &K[0], "another kit waits"); run(beats(4)); CHECK(G.kit == &K[1], "for the next bar");
    fresh(126, 0, 0.3); A.energy = 4; A.parts = 1 << GRO_P_CLAP; run(beats(60)); int fill = 0, elsewhere = 0;
    for (int i = 0; i < t_non; i++) { double b = fmod(t_on[i].beat + 0.01, 32); if (b > 31.2) fill++; else if (fmod(b, 4) > 3.2) elsewhere++; }
    CHECK(fill == 3 && !elsewhere, "ENERGY 4: a fill at the end of every eighth bar");
}
static void stops(void)
{
    int n, odd, i;
    fresh(126, 0, 0.3); A.energy = 4; A.parts = 15; A.held = 1; run(beats(17)); CHECK(t_top > 0.3, "it plays");
    T.plays = 0; run(3); t_top = 0; run(600); A.held = 0; CHECK(t_top == 0, "PLAY pressed: silent in 3 blocks, the echo too");
    T.plays = 1; t_non = 0; t_top = 0; double from = T.at; run(beats(1)); CHECK(!t_non && t_top == 0, "it goes on: nothing at once"); run(beats(8));
    CHECK(t_non && t_on[0].beat >= ceil(from / 4) * 4 - 0.01 && t_on[0].beat < ceil(from / 4) * 4 + 0.01, "but from the next bar's first beat on");
    T.plays = 2; for (i = 0, t_top = 1; i < 100 && t_top > 0; i++) { t_top = 0; run(1); }
    printf("  a deck held by hand: silent after %.0f ms\n", i * 1.451); CHECK(i * 1.451 < 50, "a song that stands still while PLAY is on: silent within 50 ms");
    T.plays = 1; run(beats(8)); t_non = 0; run(beats(4)); CHECK(t_non > 8, "and back");
    fresh(126, 0, 0.3); run(beats(9)); T.loop = 1; T.from = floor(T.at); T.to = T.from + 4; run(beats(33)); t_non = 0; run(beats(16));
    double w = worst(GRO_HAT, 1, 0.5, &n, &odd); CHECK(w < 0.3 && !odd && n == 16, "a loop of 4 beats: as if there was none");
    fresh(126, 0, 0.3); run(beats(9)); T.loop = 1; T.from = floor(T.at); T.to = T.from + 0.5; long b0 = t_block; t_non = 0; run(beats(32)); int even = 1;
    for (i = 1; i < t_non; i++) if (labs(t_on[i].frame - t_on[i - 1].frame - (long)FPB) > 30) even = 0;
    (void)b0; CHECK(t_non >= 31 && t_non <= 33 && even, "a loop of half a beat: the hats go on as before");
    T.loop = 0; run(beats(9)); t_non = 0; run(beats(8)); w = worst(GRO_HAT, 1, 0.5, &n, &odd); CHECK(w < 0.3 && !odd, "and after it");
    fresh(126, 0, 0.3); A.parts = 1 << GRO_P_CLAP; run(beats(9)); T.at += 1; run(beats(9)); t_non = 0; run(beats(16));
    w = worst(GRO_CLAP, 2, 1, &n, &odd); CHECK(w < 0.3 && !odd && n == 8, "a jump by one beat: two bars later the bar is right again");
    fresh(126, 0, 0.3); run(beats(9)); T.at += 0.37; run(beats(1.5)); t_non = 0; run(beats(8));
    w = worst(GRO_HAT, 1, 0.5, &n, &odd); printf("  %d hats, %d elsewhere, %.2f ms\n", n, odd, w); CHECK(w < 1 && !odd && n == 8, "a jump to a place between the beats: right again after a beat and a half");
}
static void chords_play(void)
{
    double e0 = 0, e1 = 0;
    fresh(126, 0, 0.3); A.parts = 0; run(beats(5)); t_top = 0; A.stabs = 1; run(beats(0.3)); CHECK(t_top > 0.2, "a chord on the next 16th");
    t_top = 0; run(beats(1)); CHECK(t_top > 0.05, "its echo"); run(beats(24)); t_top = 0; run(beats(1)); CHECK(t_top == 0 && !G.ring, "which ends");
    A.held = 2; int n = 0; for (int i = 0; i < beats(16); i++) { run(1); for (int k = 0; k < GRO_STABS; k++) if (G.s[k].at && G.s[k].at <= GRO_BLOCK && !G.s[k].fade) n++; }
    CHECK(n >= 19 && n <= 21, "held: it comes again in the dub rhythm, five times a bar"); A.held = 0; run(beats(8));
    A.pitch = 65536 * 103 / 100; A.stabs = 1; for (int i = 0; i < 200 && !(G.s[0].at && G.s[0].at < G.s[0].n); i++) run(1); uint32_t was = G.s[0].at; run(100);
    CHECK(labs((long)(G.s[0].at - was) - 6592) < 3, "Master Tempo off: the chords move with the song's pitch");
    while (fmod(T.at, 4) > 2) run(1);
    A.set = &S[1]; run(beats(0.3)); CHECK(G.set == &S[1], "another chord or key counts from the next 16th");
    A.set = NULL; A.stabs = 1; run(beats(12)); t_top = 0; A.stabs = 1; run(beats(1)); CHECK(!G.set && t_top == 0, "no key: no chord");
    fresh(126, 0.02, 0.3); A.parts = 15; A.energy = 4; A.held = 0x0f; A.volume = 100; run(beats(32)); printf("  everything at once: peak %.3f\n", t_top);
    CHECK(t_top > 0.6 && t_top <= 1.f, "everything at once stays below full scale"); A.volume = 50; run(4); t_top = 0; run(beats(32)); CHECK(t_top <= 0.5f && t_top > 0.3f, "and at 50 % below half of it");
    A.leave = 1; run(beats(1.05)); t_non = 0; for (int i = 0; i < 4 * GRO_BLOCK && !G.over; i++) run(1); (void)e0; (void)e1;
    int at = 0; for (; at < beats(20) && !G.over; at++) { t_top = 0; run(1); if (at == beats(4)) { printf("  a bar after leaving: %.5f\n", t_top); CHECK(t_top < 0.003, "out: a bar later there is next to nothing"); } }
    CHECK(!t_non && G.over, "no new sound after the next beat, and it says when it is over");
    t_top = 0; run(100); CHECK(t_top == 0 && G.over, "then nothing at all");
    fresh(126, 0, 0.3); A.parts = 15; run(beats(9)); CHECK(G.live != 0, "the drums play"); T.plays = 0; run(400); CHECK(!G.runs && !G.over, "the song stops: ours wait for it");
    A.leave = 1; run(400); CHECK(G.over, "OUT while no song plays: it says that it is over, the line ENDING does not wait for a deck");
}
/* along with the song: 4 bars INTRO, 8 FULL, 8 BREAK, 8 BUILD, 8 FULL, OUTRO */
static void song(void)
{
    static const struct xrr_phrase PH[] = { { 2, PHR_INTRO }, { 18, PHR_FULL }, { 51, PHR_BREAK }, { 82, PHR_BUILD }, { 114, PHR_FULL }, { 130, PHR_FULL }, { 146, PHR_OUTRO } };
    struct gro_sec s[8]; int n = gro_song_secs(PH, 7, 2, s, 8); struct gro_where w; struct gro_bar b, c;
    CHECK(n == 6 && s[0].bar == 0 && s[1].bar == 4 && s[2].bar == 12 && s[3].bar == 20 && s[4].bar == 28 && s[5].bar == 36, "beats become bars, an edge beside a first beat goes to it, two parts of one name are one");
    gro_song_look(s, n, 13, &w); CHECK(w.kind == PHR_BREAK && w.nth == 1 && w.next == PHR_BUILD && w.left == 7, "BREAK, BUILD in 7"); gro_song_look(s, n, 40, &w); CHECK(w.kind == PHR_OUTRO && w.left == -1, "nothing comes after the last one");
    gro_song_look(s, n, -1, &w); CHECK(!w.kind && w.next == PHR_INTRO && w.left == 1 && gro_song_bar_of(GRO_BEAT, 2) == -1 && gro_song_bar_of(6 * GRO_BEAT, 2) == 1, "before the first beat 1 it is bar -1");
    gro_song_bar(s, n, 13, GRO_FOLLOW_OFF, 0, &b); gro_song_bar(s, 0, 13, GRO_FOLLOW_ALL, 0, &c); CHECK(!b.on && !c.on && b.most == 4 && c.most == 4 && b.parts == 15 && !c.chord, "OFF, or a song without phrases: as the DJ set it");
    gro_song_bar(s, n, 13, GRO_FOLLOW_DRUMS, 0, &b); CHECK(b.on && b.most == 1 && b.parts == (1 << GRO_P_HATS | 1 << GRO_P_PERC) && !b.fill && !b.chord, "BREAK: few hits, no clap, no kick");
    int most = 0, up = 1; for (int i = 20; i < 28; i++) { gro_song_bar(s, n, i, GRO_FOLLOW_DRUMS, 0, &b); if (b.most < most || b.parts >> GRO_P_KICK & 1) up = 0; most = b.most; } CHECK(up && most == 4 && b.fill == 2 && b.parts >> GRO_P_CLAP & 1, "BUILD: more and more, the long fill before FULL");
    gro_song_bar(s, n, 11, GRO_FOLLOW_DRUMS, 0, &b); gro_song_bar(s, n, 5, GRO_FOLLOW_DRUMS, 0, &c); CHECK(b.fill == 1 && !c.fill && c.most == 4 && c.parts == 15, "FULL: as set; the short fill before the BREAK");
    gro_song_bar(s, n, 4, GRO_FOLLOW_ALL, 0, &b); gro_song_bar(s, n, 6, GRO_FOLLOW_ALL, 0, &c); CHECK(b.chord == 1 && !b.again && c.chord == 4, "ALL: the first chord with the part's first bar, another one two bars later"); gro_song_bar(s, n, 1, GRO_FOLLOW_ALL, 0, &b); gro_song_bar(s, n, 14, GRO_FOLLOW_ALL, 0, &c); CHECK(!b.chord && c.chord && c.again, "none in the INTRO, again and again in the BREAK");

    fresh(126, 0, 1.7); T.one = 2; t_sec = s; t_secs = n; t_follow = GRO_FOLLOW_DRUMS; A.parts = 15; A.energy = 3; run(beats(152));
    int hits[40] = { 0 }, kicks[40] = { 0 }, claps[40] = { 0 }; for (int i = 0; i < t_non; i++) { int bar = (int)floor((t_on[i].beat - 2 + 0.01) / 4); if (bar < 0 || bar > 39) continue; hits[bar]++; kicks[bar] += t_on[i].snd == GRO_KICK; claps[bar] += t_on[i].snd == GRO_CLAP; }
    printf("  hits a bar: "); for (int i = 0; i < 38; i++) printf("%d%s", hits[i], i == 3 || i == 11 || i == 19 || i == 27 || i == 35 ? " | " : " "); printf("\n");
    CHECK(hits[13] * 2 < hits[5] && !kicks[12] && !kicks[19] && !claps[13] && kicks[11] && kicks[28], "in the sound: less than half the hits in the BREAK, its first bar and its last too, the kick is back with FULL");
    CHECK(hits[26] > hits[20] && !kicks[26] && claps[27] >= 5 && claps[11] == claps[10] + 2 + (claps[10] == 2 ? 1 : 0), "more hits in the BUILD, a long fill at its end, a short one before the BREAK");
    fresh(126, 0, 1.7); T.one = 2; t_secs = n; t_follow = GRO_FOLLOW_ALL; A.parts = 0; int first = 0, brk = 0, last = -1;
    for (int i = 0; i < beats(80); i++) { run(1); int bar = (int)floor((T.at - 2) / 4); for (int k = 0; k < GRO_STABS; k++) if (G.s[k].at && G.s[k].at <= GRO_BLOCK && !G.s[k].fade) { if (last < 0) last = bar; if (bar == 4) first++; if (bar == 13) brk++; } }
    CHECK(last == 4 && first == 1 && brk == 5, "chords by themselves: from the first bar of FULL, one a bar; five in a bar of the BREAK");
    fresh(126, 0, 20.7); T.one = 2; t_secs = n; t_follow = GRO_FOLLOW_ALL; A.parts = 0; run(beats(6)); A.stabs = 4; run(beats(0.4)); int hand = G.hand && G.set; run(beats(4)); CHECK(hand && !G.hand, "a chord by hand: none by itself in that bar, and again from the next");
    fresh(126, 0, 2 + 4 * 25.1); T.one = 2; t_secs = n; t_follow = GRO_FOLLOW_DRUMS; A.parts = 1 << GRO_P_CLAP; A.energy = 2; run(beats(5)); T.loop = 1; T.from = 2 + 4 * 27; T.to = T.from + 4; run(beats(8)); run(beats(16)); t_non = 0; run(beats(16));
    printf("  a loop on the last bar: %d claps in 4 bars\n", t_non); CHECK(t_non <= 10, "a loop on the last bar of a part: not a fill in every bar"); t_secs = 0;
}
static void cost(void)
{
    const char *n; int k = 0, ok = 1; float top[PIECES] = { 0 };
    int drums = 0, chords = 0; xrr_groove_cost_begin(ALL);
    for (int i = 0; i < 260; i++) { xrr_groove_cost_block(); int d = 0, c = 0; for (int j = 0; j < GRO_SOUNDS; j++) d |= C->g.v[j].at < C->g.v[j].n; for (int j = 0; j < GRO_STABS; j++) c |= C->g.s[j].at < C->g.s[j].n; drums += d; chords += c; }
    printf("  all of it: a drum sounds in %d of 260 blocks, a chord in %d\n", drums, chords); CHECK(drums > 130 && chords > 130, "for the profile: ALL OF IT is counted while drums and chords sound");
    for (; (n = xrr_groove_cost_begin(k)); k++) for (int i = 0; i < 260; i++) { xrr_groove_cost_block(); for (int j = 0; j < 2 * GRO_BLOCK; j++) if (fabsf(C->out[j]) > top[k]) top[k] = fabsf(C->out[j]); }
    xrr_groove_cost_end();
    if (top[NOTHING] != 0 || !(top[DRUMS] > 0.01f) || !(top[CHORDS] > 0.01f) || !(top[ALL] > 0.05f)) { ok = 0; printf("  peaks %f %f %f %f\n", top[NOTHING], top[DRUMS], top[CHORDS], top[ALL]); }
    CHECK(k == PIECES && ok && !C, "for the profile: every piece does its work, and the memory is given back");
}
#include "host_groove_step.h"
#include "host_groove_synth.h"
int main(void)
{
    cost(); beside();
    sounds(); chord_table(); rhythms(); in_time(); parts_and_bars(); stops(); chords_play(); song(); synths();
    RESULT();
}
