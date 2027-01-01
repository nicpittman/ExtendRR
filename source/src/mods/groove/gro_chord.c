/* gro_chord.c -- ExtendRR: the groovebox: which chords belong to a key. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only notes of the key's own scale, so a chord can never be wrong as long as the key is right. The sets are a table: four steps of
 * the key and a kind of chord. A pad can have another step of the seven. Low to high: root, fifth, seventh (or the root again),
 * third, which keeps them open and clear.
 * How they sound is gro_stab.c's.
 */
#include <stdio.h>
#include "gro_int.h"

static const char *const NOTE[2][12] = { { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" }, { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } };
static const uint8_t MINOR[7] = { 0, 2, 3, 5, 7, 8, 10 }, MAJOR[7] = { 0, 2, 4, 5, 7, 9, 11 };
/* The sets: steps of the key from 0, in a minor and in a major key, and the order in which they follow each other */
enum { TRIAD, SEVENTH, NINTH, SUS };
static const struct { const char *name; uint8_t kind, step[2][GRO_CHORDS], order[GRO_CHORDS]; } SET[GRO_CSETS] = {
    [GRO_C_SEVENTHS] = { "7THS", SEVENTH, { { 0, 3, 4, 5 }, { 0, 3, 4, 5 } }, { 0, 3, 1, 2 } },       /* Am7 Dm7 Em7 Fmaj7 */
    [GRO_C_COMMON]   = { "COMMON",   TRIAD,   { { 0, 5, 2, 6 }, { 0, 4, 5, 3 } }, { 0, 1, 2, 3 } },       /* Am F C G; C G Am F */
    [GRO_C_NINTHS]   = { "9THS",   NINTH,   { { 0, 5, 2, 3 }, { 0, 3, 5, 1 } }, { 0, 1, 2, 3 } },       /* Am9 Fmaj9 Cmaj9 Dm9 */
    [GRO_C_DARK]     = { "DARK",     TRIAD,   { { 0, 3, 4, 1 }, { 5, 1, 2, 6 } }, { 0, 1, 0, 2 } },       /* only the minor ones, and the diminished: Am Dm Em Bdim */
    [GRO_C_SUS]      = { "SUS",      SUS,     { { 0, 5, 2, 6 }, { 0, 4, 5, 3 } }, { 0, 1, 2, 3 } },       /* neither minor nor major: Asus2 Fsus2 Csus2 Gsus2 */
};
static unsigned set_of(unsigned which) { return (which & 15) % GRO_CSETS; }
static int own(unsigned which, int chord) { return (int)(which >> (4 + 4 * chord) & 15) - 1; }        /* -1 = the set's */
static int step_of(int key, unsigned which, int chord) { int s = own(which, chord); return s >= 0 ? s % 7 : SET[set_of(which)].step[key & 1][chord]; }
const char *gro_cset_name(unsigned which) { return which >> 4 ? "YOURS" : SET[set_of(which)].name; }
unsigned gro_cset_turn(unsigned which, int by)
{
    int s = (int)set_of(which) + (which >> 4 ? 0 : by);               /* from YOURS first back to the set it was made from */
    return (unsigned)(s < 0 ? 0 : s >= GRO_CSETS ? GRO_CSETS - 1 : s);
}
unsigned gro_cset_pad(unsigned which, int key, int chord, int by)
{
    int s = ((step_of(key < 0 ? 0 : key, which, chord) + by) % 7 + 7) % 7, at = 4 + 4 * chord;
    return (which & ~(15u << at)) | (unsigned)(s + 1) << at;
}
int gro_cset_order(unsigned which, int n) { return SET[set_of(which)].order[n % GRO_CHORDS]; }

/* 1A is A flat minor, each number on is a fifth up; the B of a number is the major with the same notes */
static int tonic(int key) { int minor = (8 + 7 * (key / 2)) % 12; return key & 1 ? (minor + 3) % 12 : minor; }
static int scale(int key, int step) { return (key & 1 ? MAJOR : MINOR)[step % 7] + 12 * (step / 7); }
/* As musicians write them: a key's notes with sharps, or with flats. G, D, A, E, B and F# major, and the minor keys with the same notes, have sharps */
static int sharp(int key) { int major = (tonic(key) + (key & 1 ? 0 : 3)) % 12; return major == 7 || major == 2 || major == 9 || major == 4 || major == 11 || (major == 6 && key & 1); }
/* The chord: its root, four notes above it, and what stands behind the root's name. Nothing but notes of the key: where a ninth or a
 * suspended second would be none (on the 2nd and 5th step of a minor key) it is the nearest that is one */
static const char *parts(int key, unsigned which, int chord, int *root, int up[4])
{
    int s = step_of(key, which, chord), kind = SET[set_of(which)].kind, r = scale(key, s), e[7];
    for (int i = 0; i < 7; i++) e[i] = scale(key, s + i) - r;         /* second .. seventh above the root: e[1] .. e[6] */
    int minor = e[2] == 3, whole = e[4] == 7;
    *root = (tonic(key) + r) % 12; up[0] = 0; up[1] = e[4]; up[2] = 12; up[3] = 12 + e[2];
    if (kind == SUS && whole && (e[1] == 2 || e[3] == 5)) { up[3] = 12 + (e[1] == 2 ? 2 : 5); return e[1] == 2 ? "sus2" : "sus4"; }
    if (kind == TRIAD || kind == SUS) return !whole ? "dim" : minor ? "m" : "";
    if (kind == NINTH && whole && e[1] == 2) { up[1] = e[2]; up[2] = e[6]; up[3] = 14; return minor ? "m9" : e[6] == 11 ? "maj9" : "9"; }
    up[2] = e[6];
    return !whole ? "m7b5" : minor ? "m7" : e[6] == 11 ? "maj7" : "7";
}
void gro_key_text(int key, char *out, unsigned n)
{
    if (key < 0 || key >= GRO_KEYS) { snprintf(out, n, "-"); return; }
    snprintf(out, n, "%d%c %s%s", key / 2 + 1, key & 1 ? 'B' : 'A', NOTE[sharp(key)][tonic(key)], key & 1 ? "" : "m");
}
void gro_chord_text(int key, unsigned which, int chord, char *out, unsigned n)
{
    int root, up[4];
    if (key < 0 || key >= GRO_KEYS) { snprintf(out, n, "-"); return; }
    const char *kind = parts(key, which, chord, &root, up);
    snprintf(out, n, "%s%s", NOTE[sharp(key)][root], kind);
}
void gro_root_text(int key, unsigned which, int chord, char *out, unsigned n)
{
    int root, up[4];
    if (key < 0 || key >= GRO_KEYS) { snprintf(out, n, "-"); return; }
    parts(key, which, chord, &root, up); snprintf(out, n, "%s", NOTE[sharp(key)][root]);
}
const char *gro_synth_name(int synth) { static const char *const N[GRO_SYNTHS] = { "STAB", "KEYS", "ORGAN", "DUB", "PAD", "PLUCK", "SUB", "ACID" }; return (unsigned)synth < GRO_SYNTHS ? N[synth] : "AUTO"; }
void gro_chord_notes(int key, unsigned which, int chord, int octave, int note[4])
{
    int root, up[4];
    parts(key, which, chord, &root, up);
    for (int i = 0; i < 4; i++) note[i] = 52 + (root + 12 - 4) % 12 + 12 * octave + up[i];       /* the root: E below middle C, or up to 11 above it */
}
