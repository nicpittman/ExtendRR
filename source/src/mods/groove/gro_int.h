/* gro_int.h -- ExtendRR: the groovebox, inside: sounds, chords, rhythms, beat clock, and what plays them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Everything declared here is plain C without a call to the player, so tests/host_groove_test.c runs all of it. What knows the
 * player is in gro_room.c, gro_out.c, gro_keys.c, gro_led.c, gro_show.c and groove.c (gro_mod.h).
 *
 * All sounds, the chords too, are calculated once into memory by the groove's own thread (gro_kit.c, gro_stab.c, gro_voices.h). The
 * sound thread only plays them back: that is the cheap part.
 */
#ifndef XRR_GRO_INT_H
#define XRR_GRO_INT_H
#include <stdint.h>

#define GRO_RATE  44100
#define GRO_BLOCK 64                      /* frames of one block of the player */
#define GRO_FADE  132                     /* 3 ms */
#define GRO_BEAT  ((int64_t)1 << 32)      /* one beat of the clock */
#define GRO_STEP  (GRO_BEAT / 4)

/* ---- sounds ---- */
enum { GRO_HAT, GRO_OPEN, GRO_CLAP, GRO_SHAKER, GRO_TICK, GRO_KICK, GRO_SOUNDS };
enum { GRO_P_HATS, GRO_P_CLAP, GRO_P_PERC, GRO_P_KICK, GRO_PARTS };           /* pads 1 to 4 */
enum { GRO_K_HOUSE, GRO_K_808, GRO_K_GARAGE, GRO_K_DUB, GRO_KITS };        /* its drums, and how its chords sound */
struct gro_snd { const int16_t *pcm; uint32_t n, loop; float even; };        /* n frames, left and right in turn; loop: from its last frame it goes on at this one, 0 = it ends; even: chords, times this it is as loud as the other synths, 0 = it is */
struct gro_kit { struct gro_snd s[GRO_SOUNDS]; int16_t *mem; int kit, made; };
int  gro_kit_begin(int kit, struct gro_kit *k);       /* 0, -1 = no memory. Never on the sound thread */
int  gro_kit_more(struct gro_kit *k);                 /* one sound of it, some ms: 1 = all of it is there, -1 = no memory */
int  gro_kit_make(int kit, struct gro_kit *k);        /* both */
void gro_kit_free(struct gro_kit *k);
const char *gro_kit_name(int kit);

/* ---- keys and chords ---- */
#define GRO_KEYS   24                     /* as xrr_keys_index: 1A, 1B, 2A ... 12B */
#define GRO_CHORDS 4                      /* pads 5 to 8 */
enum { GRO_C_SEVENTHS, GRO_C_COMMON, GRO_C_NINTHS, GRO_C_DARK, GRO_C_SUS, GRO_CSETS };
/* Which four chords, in one word so that every thread reads all of it at once ("which" below): the set, and for a pad with another
 * chord than the set's own its step in the key (4 bits a pad, 1..7; 0 = the set's). 0 = as at the start */
const char *gro_cset_name(unsigned which);            /* "7THS"; "YOURS" once a pad has another chord */
unsigned gro_cset_turn(unsigned which, int by);       /* the next set, all four pads its own */
unsigned gro_cset_pad(unsigned which, int key, int chord, int by);    /* the next chord of the key for this pad */
int  gro_cset_order(unsigned which, int n);           /* which pad is the n-th when they play one after the other, 0.. */
/* What pads 5 to 8 sound like, the field SYNTH. The first four are the ones that the kits bring along, in the order of the kits */
enum { GRO_Y_STAB, GRO_Y_KEYS, GRO_Y_ORGAN, GRO_Y_DUB, GRO_Y_PAD, GRO_Y_PLUCK, GRO_Y_SUB, GRO_Y_ACID, GRO_SYNTHS };
#define GRO_AUTO (-1)                     /* the kit's own */
const char *gro_synth_name(int synth);
static inline int gro_sound(int synth, int kit) { return synth < 0 ? kit : synth; }
/* How a pad plays it. ONCE: with the press, and again and again in the dub rhythm while held. MONO: the same, one note at a time. HOLD: as long
 * as the pad. LINE: a line of 16ths out of the notes of the chord, while held */
enum { GRO_ONCE, GRO_MONO, GRO_HOLD, GRO_LINE };
#define GRO_STAB_N GRO_RATE               /* frames of one chord of the kits */
#define GRO_OPENS  8                      /* LINE: so many places of its filter, closed to open */
#define GRO_SET_N  (GRO_CHORDS * GRO_OPENS)
struct gro_set {
    struct gro_snd c[GRO_SET_N];          /* the four chords, then the four an octave up; LINE: one note of each chord, GRO_OPENS times */
    int key, made, sound; unsigned which;
    int16_t *mem; uint32_t all, room;     /* all: samples of sounds in mem; room: bytes of it */
    int plays; int32_t rate; float send;  /* GRO_ONCE ..; its frames for each of ours, x 65536; how much of it goes into the echo */
    int32_t line[GRO_CHORDS][16]; unsigned loud;                         /* LINE: rate of the note on each 16th, 0 = none; a bit for each loud one */
};
void gro_key_text(int key, char *out, unsigned n);                    /* "8A Am" */
void gro_chord_text(int key, unsigned which, int chord, char *out, unsigned n);       /* "Am7" */
void gro_root_text(int key, unsigned which, int chord, char *out, unsigned n);        /* "A" */
void gro_chord_notes(int key, unsigned which, int chord, int up, int note[4]);        /* MIDI numbers */
int  gro_set_begin(int key, unsigned which, int sound, struct gro_set *s);        /* sound: GRO_Y_... 0, -1 = no memory. s: all 0, or one that nobody plays any more */
int  gro_set_more(struct gro_set *s, const struct gro_set *old);      /* one note of it, some ms: 1 = all of it is there. old: chords that are in there are copied, may be NULL */
int  gro_set_make(int key, unsigned which, int sound, struct gro_set *s);        /* both, for a new s. Never on the sound thread */
void gro_set_free(struct gro_set *s);

/* ---- rhythms ---- */
enum { GRO_R_HOUSE, GRO_R_MINIMAL, GRO_R_SHUFFLE, GRO_R_TECHNO, GRO_R_GARAGE, GRO_R_BREAKS, GRO_RHYTHMS };
const char *gro_rhythm_name(int r);
int  gro_rhythm_rank(int r, int sound, int step);     /* step 0..31; from which ENERGY on it sounds: 1..4, 0 = never */
int64_t gro_rhythm_swing(int r);                      /* how much later every second 16th comes */
int  gro_dub(int step);                               /* a held chord comes again on this step */

/* ---- along with the song (gro_song.c). Bars count from the first beat 1 of the grid, as the clock's do ---- */
enum { GRO_S_NONE, GRO_S_INTRO, GRO_S_FULL, GRO_S_BREAK, GRO_S_BUILD, GRO_S_OUTRO, GRO_S_KINDS };
enum { GRO_FOLLOW_OFF, GRO_FOLLOW_DRUMS, GRO_FOLLOW_ALL, GRO_FOLLOWS };        /* ALL: chords by themselves, too */
struct xrr_phrase;
struct gro_sec { int32_t bar; int kind; };            /* a section's first bar, and its name: PHR_... of phrases.h */
struct gro_where { int kind, nth, next, left; };      /* the section a bar is in, how many bars into it, the next one and in how many bars; left -1 = none comes */
struct gro_bar {                          /* what the song asks for in one bar */
    uint8_t on;                           /* 0 = nothing is known: as the DJ set it */
    uint8_t most, parts;                  /* ENERGY at most; the parts that may play */
    uint8_t fill;                         /* before another section: 1 = its last beat, 2 = its last two */
    uint8_t chord, again;                 /* 1 + the pad whose chord comes by itself, 0 = none; again and again in this bar */
    uint8_t nth, none;                    /* bar of its section, 0..7 */
};
struct gro_plan { int32_t bar; struct gro_bar b[2]; };                /* this bar of the song and the next one */
int  gro_song_kind(int phr);              /* what a section with this name is to us: GRO_S_... */
int32_t gro_song_bar_of(int64_t q, int one);          /* which bar a beat of the grid is in; one: as in gro_line */
int  gro_song_secs(const struct xrr_phrase *p, int n, int one, struct gro_sec *out, int room);         /* how many */
void gro_song_look(const struct gro_sec *s, int n, int32_t bar, struct gro_where *w);
void gro_song_bar(const struct gro_sec *s, int n, int32_t bar, int follow, unsigned which, struct gro_bar *o);

/* ---- beat clock ---- */
struct gro_line {                         /* the song's grid around where it is now: a straight line */
    int32_t pos; int64_t q;               /* at this position (samples) it is this beat (GRO_BEAT = one) */
    int32_t qpf;                          /* clock units for each sample of the song */
    int32_t speed;                        /* samples of the song for each of ours, x 65536: its tempo */
    int32_t late;                         /* samples between the position and what is heard (Master Tempo) */
    int one;                              /* beat % 4 of the bar's first beat */
    int ok;
    struct gro_plan plan;                 /* what the song asks for */
};
struct gro_clock { int64_t q; int32_t last, sum, d[16]; unsigned n, since; int64_t r; int runs, good; };
void gro_clock_stop(struct gro_clock *c);
/* one block: 1 = the song runs, *q = where the block starts, *dq = how far it goes. The bar's first beat is at q % (4 beats) = 0 */
int  gro_clock_block(struct gro_clock *c, const struct gro_line *l, int32_t pos, int plays, int64_t *q, int64_t *dq);

/* ---- playing ---- */
#define GRO_VOICES 8
#define GRO_STABS  3
#define GRO_ECHO   32768                  /* samples, a power of two: 3/16 down to 61 BPM */
struct gro_voice { const int16_t *pcm; uint32_t n, at, wait; float l, r; int fade, snd; };
struct gro_stab { const int16_t *pcm; uint32_t n, at, fr, wait; float g; int fade; float of, send; uint32_t loop; int32_t rate; };       /* of: how long the fade was when it began */
struct gro_ask {                          /* what the DJ wants, a copy for this block */
    int parts;                            /* one bit for each part that should play */
    int energy, rhythm, volume;           /* 1..4; the rhythm; 0..100 */
    int leave;                            /* out on the next beat, and the echo fades */
    unsigned hits;                        /* one shots since the last block: a bit for each part */
    unsigned stabs, held;                 /* chords pressed since the last block, chords held: a bit for each of the 8 */
    int32_t pitch;                        /* of the chords, x 65536 */
    int even;                             /* their sound was chosen at SYNTH: all eight equally loud. 0 = AUTO: as loud as that kit has it */
    const struct gro_kit *kit; const struct gro_set *set;            /* set NULL: no key, no chords */
};
struct gro {
    struct gro_clock clk; struct gro_ask a;
    int live, open, rhythm;               /* parts that play; 0 = waits for a bar's first beat; the rhythm of this bar */
    struct gro_bar song; int hand;        /* what the song asks for in this bar; a chord by hand was in it: none by itself until the next */
    unsigned count;                       /* bars that began */
    const struct gro_kit *kit; const struct gro_set *set;            /* in use: they may not be freed */
    unsigned hits, stabs, bars;
    float gain;                           /* now */
    struct gro_voice v[GRO_VOICES]; struct gro_stab s[GRO_STABS]; int nextv, nexts;
    int pad, on, self; const struct gro_set *with; unsigned age;     /* one at a time: the pad that counts. HOLD: the pad that sounds, -1 none; by itself; out of this set. age: blocks (HOLD) or 16ths (LINE) since it began */
    float *echo; uint32_t at; float len, lo[2], back, beat; int ring, fresh, wipes;       /* echo: 2 x GRO_ECHO; beat: samples of ours; ring: blocks it still sounds */
    int64_t q; int step, runs, over;      /* for the screen; over: it left and nothing sounds any more */
    float peak;
};
void gro_start(struct gro *g, float *echo);
/* one block of GRO_BLOCK frames into out (left and right in turn), full scale 1.0 at volume 100. The sound thread */
void gro_block(struct gro *g, const struct gro_ask *a, const struct gro_line *l, int32_t pos, int plays, float *out);
/* ---- gro_tour.c: the DEMO, bar by bar ---- */
enum { GRO_T_NONE, GRO_T_TAP, GRO_T_HOLD };                    /* chords: none, one with each bar, held */
struct gro_tour { int bars, parts, energy, rhythm, kit, chords, field; unsigned which; int follow; const char *text; int synth; };        /* synth: 1 + it, 0 = AUTO */
const struct gro_tour *gro_tour_at(int bar);                   /* NULL = it is over */
#endif
