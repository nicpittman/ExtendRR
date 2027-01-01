/* visual_draw.h -- ExtendRR: the full-screen visualiser (renderer only).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Draws an 800 x 480 RGB565 picture that moves with what the decks play, from one state struct.
 * Pure: no xrr.h, no player addresses, clock, allocation or log, so the same C runs in the tests,
 * the preview tool and a browser. There is no sound here: the music is the track's own 3-band
 * waveform (PWV7) read at the play position, so what comes next is known as well as what was.
 *
 *   static struct vis_canvas canvas;               (zeroed, or vis_reset() first)
 *   vis_draw(&state, &canvas);                     about 20 to 25 times a second
 *   copy canvas.px to the screen                   all of it: every picture is new
 *
 * The same calls give the same pictures: state.now_ms is the only clock and state.seed the only
 * source of chance. Every field has a "have" bit; with the bit clear the field is never looked at,
 * and the picture does with what is left (a track without a waveform still moves on its beats).
 */
#ifndef VISUAL_DRAW_H
#define VISUAL_DRAW_H
#include <stdint.h>

#define VIS_W 800
#define VIS_H 480
#define VIS_SMP_PER_ENTRY 294u            /* 44100 / 150: samples per PWV7 waveform entry, exact */

enum {                                    /* vis_deck.have */
    VIS_PLAY   = 1 << 0,                  /* playing */
    VIS_POS    = 1 << 1,                  /* pos_smp */
    VIS_WAVE   = 1 << 2,                  /* bands, band_count */
    VIS_GRID   = 1 << 3,                  /* beats, nbeats */
    VIS_BPM    = 1 << 4,                  /* bpm_x100: with the tempo slider */
    VIS_TITLE  = 1 << 5,
    VIS_ARTIST = 1 << 6,
    VIS_KEY    = 1 << 7,
    VIS_LEVEL  = 1 << 8,                  /* level: how much of this deck the faders let through */
    VIS_EQ     = 1 << 9,                  /* low, mid, high */
    VIS_LEFT   = 1 << 10,                 /* left_ms */
    VIS_PITCH  = 1 << 11,                 /* pitch_x100 */
    VIS_CUES   = 1 << 12,                 /* cues, ncues */
    VIS_LOOP   = 1 << 13,                 /* a loop runs: loop_in, loop_out, loop_name */
    VIS_LOADS  = 1 << 14,                 /* a song is being loaded: what else is said of this deck is still the one before */
    VIS_SYNC   = 1 << 15,                 /* its SYNC is on */
    VIS_MASTER = 1 << 16                  /* it is the tempo master */
};
enum { VIS_AUTO = 0, VIS_AURORA, VIS_LASERS, VIS_PULSAR, VIS_KALEIDO, VIS_TUNNEL, VIS_TERRAIN, VIS_SWARM, VIS_RING,
       VIS_WORMHOLE, VIS_VORTEX, VIS_PRISM, VIS_NEBULA, VIS_RIPPLE, VIS_HYPER, VIS_HIVE, VIS_JULIA, VIS_CRYSTAL,      /* light ones, as LASERS and PULSAR: visual_lite.h */
       VIS_LIZARD, VIS_PARTY,                 /* PARTY: LASERS with a crowd in front, only when it is asked for */
       VIS_SCENES, VIS_IDLE = VIS_SCENES,
       VIS_CLIP };                        /* a film from the stick (mods/clip): only when it is asked for, AUTO never takes it */

#define VIS_ALARM_H 40                    /* rows of a deck's red band */

enum { VIS_FX_MIRROR = 1, VIS_FX_COLOUR = 2, VIS_FX_FREEZE = 4, VIS_FX_BURST = 8 };       /* vis_state.fx: while a pad is held */

struct vis_beat { uint32_t ms; uint8_t in_bar, pad[3]; };   /* sorted; in_bar 1..4, only for the strip's marks: it is not known for sure */

struct vis_cue { uint32_t smp; uint8_t rgb[3], hot; };       /* a cue point, for the strip; hot: 1 = one of the pads, VIS_CUE_PLAN = no cue: where Automix does something */
#define VIS_CUE_PLAN 2
#define VIS_MAX_CUES 24
#define VIS_DECKS 4                       /* so many fit: 1, 2 and the extra ones */

struct vis_deck {
    uint32_t have;
    uint32_t load_gen;                    /* another value for every load: the look at the whole track is kept by it */
    uint8_t  playing, low, mid, high;     /* EQ knobs 0 .. 255, 128 = centre */
    uint32_t pos_smp;                     /* 44.1 kHz samples */
    uint32_t bpm_x100;
    uint32_t level;                       /* 0 .. 256 */
    uint32_t left_ms;                     /* to the end of the track */
    int32_t  pitch_x100;                  /* % x 100 */
    char     key[8];
    const char *title, *artist;           /* UTF-8, NUL-terminated. All pointers: valid during the call only */
    const char *alarm;                    /* the player says that something is wrong with this deck; NULL = nothing */
    const uint8_t *bands;                 /* PWV7: low, mid, high per entry, 150 entries/s */
    uint32_t band_count;
    const struct vis_beat *beats; uint32_t nbeats;
    double own_first, own_beat;           /* our own grid (cdjv_deck.ours), without VIS_GRID: lines in the strip only, no picture moves with it. beat 0 = none */
    uint32_t own_end; int own_one; uint8_t own_sure;
    const struct vis_cue  *cues;  uint32_t ncues;            /* any order */
    uint32_t loop_in, loop_out;           /* 44.1 kHz samples */
    char     loop_name[12];               /* "LOOP 4" */
    uint8_t  file_type;                    /* platform/songfile.h, copied while the deck is read; no file access here */
    uint8_t  flac;                         /* CDJV_X_FILE and CDJV_FLAC were both present */
};
/* The strip along the bottom: the same row for each deck. What an extra deck needs said is written on it afterwards (deckc/dc_vj.c) */
#define VIS_LANE_H  32
#define VIS_STRIP_OF(decks) ((decks) * VIS_LANE_H + 2)
#define VIS_STRIP_H VIS_STRIP_OF(2)
struct vis_state {
    struct vis_deck deck[VIS_DECKS];      /* [2], [3]: decks 3 and 4 */
    uint8_t  decks;                       /* how many there are; 0 = two */
    uint32_t now_ms;                      /* any steady clock; it may wrap */
    uint32_t seed;
    uint8_t  scene;                       /* VIS_AUTO = chosen by the music, else always this one */
    uint8_t  no_text;                     /* 1 = no title, artist, BPM or key */
    uint8_t  strip;                       /* 1 = both waveforms, time left and BPM along the bottom */
    uint8_t  fx;                          /* VIS_FX_ bits */
    uint8_t  shout;                       /* 1 = the picture LIZARD, for as long as this is 1; then the one from before */
    uint8_t  hint;                        /* 0 .. 255: how much of the line along the top that names the keys */
    const char *hint_text;                /* what that line says; NULL = VJ View's own keys */
    const uint32_t *clip;                 /* VIS_CLIP: the film's picture now, 400 x 240, 0x00RRGGBB; NULL = the night sky ... */
    const char *clip_says;                /* ... and these words in the middle, NULL = none */
    uint8_t  tight;                       /* 1 = time is short: VIS_AUTO keeps to the light ones */
    uint8_t  rate;                        /* not 0: only so many pictures a second for now, said by a small sign in the corner */
    uint8_t  foot;                        /* rows at the bottom that another line covers (Beatmatching): the strip stands on it */
    uint16_t under;                       /* rows at the bottom that belong to somebody else (the decks one mixes with), even, at most 400: not
                                          * touched, and the picture's middle stands in the rows above */
    uint16_t sense;                       /* x 256: how strongly the music moves the picture; 0 = 256, as it is measured */
};

#ifdef VIS_GUARD                          /* tests only: room around the arrays, to catch a write outside them */
#define VIS_GUARD_ROOM(name) uint16_t name[VIS_W * 2];
#else
#define VIS_GUARD_ROOM(name)
#endif
#define VIS_PRIV_BYTES 2292000u
struct vis_canvas {                       /* owned by the caller, 3.0 MB: static or one allocation, never the stack */
    VIS_GUARD_ROOM(guard0)
    uint16_t px[VIS_W * VIS_H];
    VIS_GUARD_ROOM(guard1)
    uint8_t  scene, fading;               /* what the last picture shows; 1 = a change of scene is under way */
    uint16_t gain_q8;                     /* 256 = as drawn; less = the flash limit held this picture down */
    uint32_t light_q16;                   /* its mean relative luminance, estimated: 65536 = all white */
    /* Memory that may only be written, from front to back (the graphics chip copies it to the screen, platform/display.h), or NULL. When it is there
     * vis_draw may put the picture's rows far_from .. far_to - 1 there and not into px: those that nothing is written on afterwards. Multiples of 30 */
    uint16_t *far; int far_from, far_to;
    VIS_GUARD_ROOM(guard2)
    uint64_t priv[VIS_PRIV_BYTES / 8];
    VIS_GUARD_ROOM(guard3)
};

void vis_reset(struct vis_canvas *c);     /* forget everything: the next draw starts from black */
int  vis_draw(const struct vis_state *s, struct vis_canvas *c);          /* -> the scene shown, VIS_TUNNEL .. VIS_IDLE */
const char *vis_scene_name(int scene);    /* as vj_picture has it */
#define VIS_FOUR_BIG   "NOT ENOUGH POWER"
#define VIS_FOUR_SMALL "for 4 decks and VJ View. SHIFT + BACK: out"
void vis_says(uint16_t *px, const char *big, const char *small);            /* no picture: two lines in the middle of a dark screen */
const char *vis_scene_title(int scene);   /* as a DJ reads it: JULIA is FRACTAL there */

#endif
