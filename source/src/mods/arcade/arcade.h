/* arcade.h -- ExtendRR: RR Arcade, what a game gets and what it must keep to.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A game is pure C: no xrr.h, no player addresses, clock, allocation, log, file or thread. The same C runs
 * on the player, in the tests and in the browser. It can read the music and has no way to change it.
 * The same music, input and seed give the same game: that is how it is tested.
 */
#ifndef XRR_ARCADE_H
#define XRR_ARCADE_H
#include <stddef.h>
#include <stdint.h>

#define ARC_W 400                         /* the picture: doubled to 800 x 480, as VJ View does */
#define ARC_H 240
#define ARC_STEP_MS 10                    /* the game moves in steps of this, however many pictures there are */
#define ARC_STATE_MAX (64u * 1024)        /* all of a game's memory: with the picture, the sprites and the song it stays under 1 MB */

enum { ARC_EASY, ARC_NORMAL, ARC_HARD, ARC_LEVELS };
enum { ARC_PLAY = 1 << 0, ARC_CUE = 1 << 1, ARC_PAD1 = 1 << 2, ARC_PAD2 = 1 << 3, ARC_PAD3 = 1 << 4, ARC_PAD4 = 1 << 5, ARC_TOUCH = 1 << 6 };
enum { ARC_PUSH = 1, ARC_BACK = 2 };
/* A game with .slider has the TEMPO sliders to itself while it runs: the songs keep their tempo (arc_slider.h). For one player either of
 * them, the one moved last. STILL: not moved yet, so nobody knows where it is */
enum { ARC_TEMPO_STILL, ARC_TEMPO_FREE };

/* One player's controls during one step. Deck 1 is player 0, deck 2 is player 1, always. */
struct arc_input {
    uint8_t  held, down, up;              /* ARC_ bits: held at the end of the step, went down, let go during it */
    int32_t  jog;                         /* wheel steps since the last step, clockwise is positive; once round is 720 */
#define ARC_JOG_MAX 720     /* never more than this in one step, either way */
    int8_t   knob; uint8_t panel;         /* the browse knob and BACK, both players' and only in player 0's: clicks, clockwise is positive; ARC_PUSH, ARC_BACK pressed */
    int16_t  tempo; uint8_t tempo_is;     /* the TEMPO slider, -1000 .. 1000, more is faster; ARC_TEMPO_ */
    int32_t  at_smp[6];                   /* for each ARC_ bit in down: where the music was at that moment (music.pos_smp's
                                             clock), more exact than the step; only then */
};

/* What plays, read only. With nothing playing: a steady 120 BPM, real = 0, and everything below still moves. */
struct arc_note { uint32_t smp; uint8_t band, power, in_bar, pad; };     /* a beat or hit of the song: band 0 low, 1 mid, 2 high */
struct arc_music {
    uint8_t  real, deck;                  /* 1 = a deck plays and is heard; which one leads */
    uint8_t  low, mid, high, level;       /* now, 0 .. 255 */
    uint8_t  beat_in_bar, drop_known;     /* 1 .. 4 */
    uint16_t beat_q8;                     /* how far into this beat, 0 .. 255 */
    uint32_t beat;                        /* counts up by one with every beat */
    uint32_t bpm_x100, pos_smp, left_ms;
    int32_t  seen_smp;                    /* for draw() only: when the picture is seen, the music is this much further (the time it takes to draw and to show it) */
    int32_t  drop_beats;                  /* beats to the next big moment; only when drop_known */
    uint8_t  key;                         /* 1 .. 24 = 1A, 1B, 2A .. 12B; 0 = not known */
    const uint8_t *bands; uint32_t band_count;            /* the song's 3-band waveform, 150 entries a second; may be NULL */
    const struct arc_note *notes; uint32_t note_count;    /* sorted, the whole song; may be NULL */
    const char *title;                    /* UTF-8; valid during the call only, like every pointer here */
};

enum { ARC_RUNS = 0, ARC_OVER = 1 };
struct arc_result { int32_t score[2]; int8_t winner; uint8_t stars; const char *line; uint8_t record; };    /* winner -1 = none or a draw.
    record 0 .. 99: which best score this one belongs to, such as the track; 0 if there is only one. With a song of the game's own
    there is a best for each song, until power off unless keep_song is set */

struct arc_final {                        /* for a results page of the game's own */
    struct arc_result r; int players, level; uint32_t ms;       /* since it was over */
    int32_t best[2]; uint8_t known[2];    /* the best score before this one, for this level (and song); known 0 = there was none */
};
#define ARC_OPTION 0x10                   /* or-ed into start()'s level: the game's switch is on */
enum { ARC_SONG_ANY, ARC_SONG_CAN, ARC_SONG_MUST };       /* any music or none; may be started with a song of its own; only with one */

struct arc_canvas;                        /* arc_gfx.h: shapes, sprites, glow, text. Nothing else draws */
struct arc_game {
    const char *id, *name, *how;          /* id: for the score file, never changed. how: one line on the start screen */
    size_t state_bytes;                   /* <= ARC_STATE_MAX, zeroed before start */
    uint8_t full;                         /* 1 = drawn at 800 x 480, not 400 x 240 doubled: only when its cost is measured and fits */
    void (*start)(void *g, int players, int level, uint32_t seed);        /* players 1 or 2: both must be a full game */
    int  (*step)(void *g, const struct arc_input in[2], const struct arc_music *m);      /* ARC_STEP_MS of game */
    void (*draw)(const void *g, struct arc_canvas *c, const struct arc_music *m);        /* never changes the game; never before its first step */
    void (*result)(const void *g, struct arc_result *r);
    /* all of these may be left out */
    const char *says[ARC_LEVELS];         /* one short dry line about each level, for one player */
    const char *(*missing)(void);         /* why it can not start now: the start page says it, and PLAY does not start it. NULL = it can. Asked at every step there */
    const char *keys;                     /* what the keys do, on the start screen: "JOG bat   PLAY serve" */
    const char *option;                   /* a switch on the start screen, PAD 1, off at first: "extras", at most 20 letters. On: best scores of its own */
    uint8_t level2, song;                 /* level2 1: the level counts for two players too; ARC_SONG_ */
    uint8_t slider;                       /* 1 = it uses the TEMPO sliders */
    uint8_t less_is_better;               /* 1 = the score is a time in ms, and less is better */
    const char *kind;                     /* two games as one entry of the list, PAD 3 changes: what this one is called there, */
    const struct arc_game *other;         /* and the other one. Only the first stands in the list */
    void (*summary)(const void *g, struct arc_canvas *c, const struct arc_final *f);      /* the results page, but for the line of keys at the bottom (y > 222) */
    uint8_t keep_song;                    /* 1 = SAVE SCORES saves its best for each song too, under a number made of title, artist and length; never a name */
    const char *two[ARC_LEVELS], *two_says[ARC_LEVELS];   /* what two players choose between in place of a level, and a line about each: start() gets
                                             its number as the level, and each has a best of its own. Fewer than three: NULL */
    /* its picture on the arcade's first page: 176 x 112 units times z, its middle at x, y, and all of that filled. No sprites. beat: runs on
     * with the music. tint: the colour of the page around it */
    const uint32_t *pad_light;            /* the colours of the four pads, 0xRRGGBB: they are lit while the game runs, dark while pressed. NULL: they stay the player's */
    void (*cover)(struct arc_canvas *c, float x, float y, float z, float beat); uint32_t tint;
};
extern const struct arc_game arc_pong, arc_taptap, arc_invaders, arc_fishing, arc_kart, arc_blocks, arc_doom;
#endif
