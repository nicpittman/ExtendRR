/* groove_listen.c -- ExtendRR: the groovebox (src/mods/groove) into WAV files on the build machine, over a plain beat made here,
 * to choose kits, rhythms and levels by ear. It is the same code as on the player, at the same loudness beside the song.
 *   cc -O2 -o groove_listen tools/groove_listen.c -lm && ./groove_listen <folder> [new | synth]        new: only the chord sets and FOLLOW; synth: only the field SYNTH
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "../src/mods/groove/gro_kit.c"
#include "../src/mods/groove/gro_stab.c"
#include "../src/mods/groove/gro_chord.c"
#include "../src/mods/groove/gro_rhythm.c"
#include "../src/mods/groove/gro_song.c"
#include "../src/mods/groove/gro_clock.c"
#include "../src/mods/groove/gro_play.c"

#define BPM  126.0
#define FPB  (GRO_RATE * 60 / BPM)
static float g_loud = 3.2f;               /* the song's peak is 0.25 before the MASTER knob */
static struct gro G; static float g_echo[2 * GRO_ECHO]; static struct gro_kit K[GRO_KITS]; static struct gro_set S[2];
static struct gro_ask A; static int32_t g_pos; static FILE *g_f; static uint32_t g_n; static int g_song = 1;
/* a song with parts, for FOLLOW: its first bars, and what it plays in them */
static const struct gro_sec SEC[] = { { 0, PHR_INTRO }, { 4, PHR_FULL }, { 12, PHR_BREAK }, { 20, PHR_BUILD }, { 24, PHR_FULL }, { 32, PHR_OUTRO }, { 36, 0 } };
static const struct { float kick, bass, pad; } HAS[] = { { 1, 0, 0 }, { 1, 1, 0 }, { 0, 0, 0.09f }, { 0.35f, 0, 0.11f }, { 1, 1, 0 }, { 1, 0, 0 }, { 1, 0, 0 } };
static int g_parts, g_follow; static unsigned g_which; static int g_low_out;       /* the song's LOW knob is at the left */

static void word(uint32_t v, int n) { while (n--) { fputc((int)(v & 255), g_f); v >>= 8; } }
static void head(uint32_t n) { fseek(g_f, 0, SEEK_SET); fwrite("RIFF", 1, 4, g_f); word(36 + 4 * n, 4); fwrite("WAVEfmt ", 1, 8, g_f); word(16, 4); word(1, 2); word(2, 2); word(GRO_RATE, 4); word(GRO_RATE * 4, 4); word(4, 2); word(16, 2); fwrite("data", 1, 4, g_f); word(4 * n, 4); }
/* the plain beat: a kick on every beat and a bass on the offbeats, in A minor, as loud as a song at full scale */
static float beat_of_ours(int32_t i)
{
    static float ph, lo; double b = i / FPB; int n = (int)b; float t = (float)((b - n) * FPB / GRO_RATE), k, s;
    static const float ROOT[4] = { 55.f, 55.f, 43.65f, 48.99f };                     /* A A F G, two bars each */
    k = sinf(PI2 * (48 * t + 5.5f * (1 - expf(-t / 0.03f)))) * expf(-t / 0.16f);
    ph += ROOT[n / 8 % 4] / GRO_RATE; if (ph >= 1) ph -= 1;
    float u = t - (float)(FPB / 2 / GRO_RATE), e = u > 0 ? (u < 0.004f ? u / 0.004f : expf(-u / 0.2f)) : 0;
    lo += 0.05f * ((ph < 0.5f ? 1.f : -1.f) - lo); s = lo * e;
    if (g_parts) {
        int p = 0; while (p < g_parts - 1 && SEC[p + 1].bar <= n / 4) p++;
        float a = 0; for (int j = 0; j < 3; j++) a += sinf(PI2 * fmodf((float)i / GRO_RATE * (j == 0 ? 220.f : j == 1 ? 261.63f : 329.63f), 1.f));       /* A C E, soft */
        return 0.25f * tanhf(1.1f * k * HAS[p].kick + 0.7f * s * HAS[p].bass + a * HAS[p].pad);
    }
    float x = 0.25f * tanhf(1.1f * k + 0.7f * s); static float a, c, in = 1;
    a += 0.035f * (x - a); c += 0.035f * (a - c); in += 0.0005f * ((g_low_out ? 0.f : 1.f) - in);      /* below 250 Hz */
    return x - (1 - in) * (2 * a - c);
}
static void play(double bars)
{
    struct gro_line l = { 0, 0, (int32_t)(GRO_BEAT / FPB), 65536, 0, 0, 1 }; float o[2 * GRO_BLOCK];
    for (int32_t end = g_pos + (int32_t)(bars * 4 * FPB); g_pos < end; g_pos += GRO_BLOCK) {
        l.q = (int64_t)(g_pos / FPB) * GRO_BEAT; l.pos = (int32_t)((int)(g_pos / FPB) * FPB + 0.5);
        l.plan.bar = gro_song_bar_of(l.q, 0); for (int i = 0; i < 2; i++) gro_song_bar(SEC, g_parts, l.plan.bar + i, g_follow, g_which, &l.plan.b[i]);
        gro_block(&G, &A, &l, g_pos, 1, o); A.hits = A.stabs = 0;
        for (int i = 0; i < 2 * GRO_BLOCK; i++) {
            float x = g_loud * (o[i] * 0.25f + (g_song ? beat_of_ours(g_pos + i / 2) : 0));
            word((uint32_t)(int32_t)((x > 1 ? 1 : x < -1 ? -1 : x) * 32767), 2);
        }
        g_n += GRO_BLOCK;
    }
}
static void begin(const char *dir, const char *name)
{
    char p[600]; snprintf(p, sizeof p, "%s/%s", dir, name);
    if (!(g_f = fopen(p, "wb"))) { perror(p); exit(1); }
    g_n = 0; g_pos = 0; g_song = 1; head(0); gro_start(&G, g_echo);
    A = (struct gro_ask){ .energy = 2, .rhythm = GRO_R_HOUSE, .volume = 50, .pitch = 65536, .kit = &K[0], .set = &S[0] };
}
static void end(void) { head(g_n); fclose(g_f); }
/* the chord sets, each chord held for a bar, twice around; then a whole little song with FOLLOW off, on the drums, on all */
static int more(const char *dir)
{
    static const char *const F[GRO_FOLLOWS] = { "11-song-FOLLOW-OFF.wav", "12-song-FOLLOW-DRUMS.wav", "13-song-FOLLOW-ALL.wav" }; char n[40]; struct gro_set c = { 0 };
    for (unsigned w = 0; w < GRO_CSETS; w++) {
        gro_set_free(&c); if (gro_set_make(14, w, 0, &c)) return 1;
        snprintf(n, sizeof n, "9%c-chords-%s.wav", (char)('a' + w), SET[w].name);
        begin(dir, n); A.set = &c; A.parts = 5; play(0.95);
        for (int i = 0; i < 8; i++) { A.stabs = A.held = 1u << gro_cset_order(w, i); play(1); }
        A.held = 0; A.leave = 1; play(1.5); end();
    }
    g_parts = 6; g_which = GRO_C_COMMON; if (gro_set_make(14, GRO_C_COMMON, 0, &c)) return 1;
    for (g_follow = 0; g_follow < GRO_FOLLOWS; g_follow++) { begin(dir, F[g_follow]); A.set = &c; A.parts = 7; A.energy = 3; play(35.5); A.leave = 1; play(1); end(); }
    g_parts = g_follow = 0;
    return 0;
}
/* the field SYNTH: each of the eight over the same beat, first tapped, then held; then all eight, changed while they play. Its chords follow the beat's bass.
 * VOLUME 100 %, twice the other files: they are to be told apart here */
static int synths(const char *dir)
{
    static const uint8_t PAD_OF[8] = { 0, 0, 0, 0, 1, 1, 3, 3 }; static struct gro_set y[GRO_SYNTHS]; char n[40];       /* Am Am F G, two bars each */
    g_loud = 2.2f;
    for (int s = 0; s < GRO_SYNTHS; s++) if (gro_set_make(14, GRO_C_COMMON, s, &y[s])) return 1;
    for (int s = 0; s < GRO_SYNTHS; s++) {
        snprintf(n, sizeof n, "%d-%s.wav", s + 1, gro_synth_name(s));
        begin(dir, n); A.set = &y[s]; A.even = 1; A.volume = 100; A.parts = 5; g_low_out = s == GRO_Y_SUB; play(1.95);
        for (int i = 2; i < 6; i++) { A.stabs = 1u << PAD_OF[i % 8]; play(1); }
        for (int i = 6; i < 14; i++) { unsigned pad = 1u << PAD_OF[i % 8]; if (A.held != pad) A.stabs = A.held = pad; A.parts = i < 10 ? 5 : 7; play(1); }
        A.held = 0; A.leave = 1; play(1); end();
    }
    begin(dir, "9-all-eight.wav"); A.even = 1; A.volume = 100; A.set = &y[0]; A.parts = 5; g_low_out = 0; play(1.95);
    for (int i = 0; i < 2 * GRO_SYNTHS; i++) { A.set = &y[i / 2]; g_low_out = i / 2 == GRO_Y_SUB; A.stabs = A.held = 1u << PAD_OF[(i + 2) % 8]; if (i % 2 && PAD_OF[(i + 2) % 8] == PAD_OF[(i + 1) % 8]) A.stabs = 0; play(1); }
    A.held = 0; A.leave = 1; play(1); end(); g_low_out = 0;
    for (int s = 0; s < GRO_SYNTHS; s++) gro_set_free(&y[s]);
    return 0;
}
int main(int c, char **v)
{
    static const char *const KIT[GRO_KITS] = { "1-kit-HOUSE.wav", "2-kit-808.wav", "2b-kit-GARAGE.wav", "2c-kit-DUB.wav" }, *const RHY[GRO_RHYTHMS] = { "3-rhythm-HOUSE.wav", "4-rhythm-MINIMAL.wav", "5-rhythm-SHUFFLE.wav", "6-rhythm-TECHNO.wav", "6b-rhythm-GARAGE.wav", "6c-rhythm-BREAKS.wav" };
    if (c < 2) { fprintf(stderr, "usage: groove_listen <folder>\n"); return 2; }
    for (int k = 0; k < GRO_KITS; k++) if (gro_kit_make(k, &K[k])) return 1;
    if (gro_set_make(14, 0, 0, &S[0])) return 1;
    if (c > 2) return v[2][0] == 's' ? synths(v[1]) : more(v[1]);
    for (int k = 0; k < GRO_KITS; k++) {                              /* every sound alone, four times; its chords; then all of them over the beat */
        static struct gro_set own; gro_set_free(&own); if (gro_set_make(14, GRO_C_COMMON, k, &own)) return 1;
        begin(v[1], KIT[k]); A.kit = &K[k]; A.set = &own; g_song = 0; play(0.05);
        for (int p = 0; p < GRO_PARTS; p++) for (int i = 0; i < 4; i++) { A.hits = 1u << p; play(0.25); }
        for (int i = 0; i < 4; i++) { A.stabs = 1u << i; play(1); }
        play(0.95); g_song = 1; A.parts = 7; play(4); A.energy = 3; for (int i = 0; i < 4; i++) { A.stabs = A.held = 1u << i; play(1); } A.held = 0; A.energy = 4; A.parts = 15; play(4); end();
    }
    for (int r = 0; r < GRO_RHYTHMS; r++) {                                     /* two bars of the beat alone, then ENERGY 1 to 4, four bars each */
        begin(v[1], RHY[r]); A.rhythm = r; play(1.9); A.parts = 7;
        for (A.energy = 1; A.energy <= 4; A.energy++) play(4);
        A.energy = 4; play(0.1); end();
    }
    begin(v[1], "7-chords.wav"); play(1.9);                           /* each chord tapped, held, then with the drums */
    for (int i = 0; i < 4; i++) { A.stabs = 1u << i; play(1); }
    for (int i = 0; i < 4; i++) { A.stabs = A.held = 1u << i; play(2); }
    A.parts = 7; for (int i = 0; i < 4; i++) { A.stabs = A.held = 1u << (i == 1 ? 3 : i == 3 ? 6 : i); play(2); }
    A.held = 0; A.leave = 1; play(2); end();
    begin(v[1], "8-as-a-DJ-would.wav"); play(3.9);
    A.energy = 1; A.parts = 1; play(4); A.parts = 5; A.energy = 2; play(4); A.parts = 7; A.energy = 3; play(4);
    A.stabs = A.held = 1; play(4); A.held = 8; A.stabs = 8; play(2); A.held = 4; A.stabs = 4; play(2); A.held = 0; A.energy = 4; play(8); A.leave = 1; play(4); end();
    return more(v[1]) || synths(v[1]);
}
