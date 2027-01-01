/* kart.h -- ExtendRR: RR Arcade, RACERR: the road, the karts and the numbers to tune.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Lengths are mm, speeds mm a second, times ms. x: from the middle of the road, right is positive.
 */
#ifndef XRR_KART_H
#define XRR_KART_H
#include "fishkart.h"

/* How it drives. Everything that a hand on a real jog wheel may want otherwise is here and only here */
struct ka_tune {
    int32_t top[ARC_LEVELS];              /* full speed, mm a second */
    int32_t pieces[ARC_LEVELS];           /* to a song: pieces of road a second, before it is rounded to whole ones a beat */
    int32_t slow, fast;                   /* % of full speed with TEMPO at its two ends */
    int32_t speed_up, brake, roll;        /* ms: from nothing to full, from full to nothing with CUE, and without a hand on anything */
    int32_t grass;                        /* % of full speed beside the road */
    int32_t lock;                         /* wheel steps from straight on to full lock; a turn has FK_TURN */
    int32_t hold, centre;                 /* ms the steering takes to come back: hand on the wheel's top, hand off */
    int32_t cross, grip;                  /* mm a second sideways at full lock; ms until the kart follows */
    int32_t push[ARC_LEVELS];             /* % of a curve that one has to steer oneself */
    int32_t boost, drift, help;           /* % of full speed; ms to a full drift; % more for whoever is far behind */
    int32_t line, scrub;                  /* thousandths: gained on the inside of the sharpest bend; lost at full lock */
};
extern struct ka_tune ka_tune;

#define KA_SEG 4000                       /* the road is made of pieces this long */
#define KA_ROAD 1024                      /* pieces kept: a lap, or the part of a song's road around the karts */
#define KA_AHEAD 150                      /* pieces that are always there to look at */
enum { KR_GROOVE, KR_BREAK, KR_BUILD, KR_DROP, KR_OUT };                  /* what the road goes through */
enum { KW_LANE = 3, KW_PAD = 4, KW_BOX = 8, KW_LINE = 16, KW_PART = 5 };  /* seg.what: lane 0 left .. 2 right; a boost pad there; a row of boxes; start or finish; part << 5 */
struct ka_seg { int16_t y; int8_t curve; uint8_t half, what, amp; };      /* cm up; -100 left .. 100 right; dm from the middle to the edge; amp: the song's loudness here */

enum { KI_NONE, KI_SLIPMAT, KI_AIRHORN, KI_ECHO, KI_LEECH };
enum { KS_NONE, KS_ROCKET, KS_BEAT, KS_DRIFT, KS_PAD, KS_SLIP, KS_HORN, KS_LEECHED, KS_LEAD, KS_LAST, KS_BREAK, KS_BUILD, KS_DROP, KS_TOW, KS_SONG_OVER, KS_SHIFT, KS_WORDS };
enum { KA_SYNC = 2, KA_VINCE, KA_MC, KA_LARRY, KA_WHO };                  /* who: 0 and 1 are the decks */
struct ka_kart {
    int32_t z, x, v, vx, steer;           /* steer -1000 .. 1000 */
    int32_t done;                         /* ms at the finish, 0 = still racing */
    int32_t head;                         /* where it looks, for the horizon: all its bends together */
    int16_t boost, spin, slow, drift;     /* ms left; ms left; ms left; charge 0 .. 1000 */
    int16_t item_t, leech, say_t;         /* since it was picked up; ms left; since the word came */
    int16_t wait;                         /* rivals: until something of their own; Larry's update, counting down */
    int32_t lane;                         /* rivals: where they want to be */
    int32_t box;                          /* the last row of boxes and pads it touched */
    uint8_t who, item, place, lap, drifts, echo, say, said;    /* drifts: 1 left, 2 right; said: which of a rival's lines, 0 = none */
    uint8_t rocket, updates, tow, off, lit;     /* off: beside the road; lit: brake lights */
    int8_t  host;                         /* whom the leech sits on */
    uint8_t gear, by_hand;                /* 1 .. KA_GEARS, only of players; a hand has just chosen it */
    int16_t gear_t, low_t;                /* since the last change; how long the gear has been too high */
};
#define KA_GEARS 4
#define KA_KARTS 6
struct ka_mat { int32_t z, x; int16_t t; uint8_t on, from; };
#define KA_MATS 6

#define KA_BARS 512
struct ka_song {
    uint32_t spb, first, sig;             /* samples a beat as made; the first downbeat; which song this is */
    int32_t road, off, jump;              /* beats of road driven past, x 65536; the song is this many beats ahead of the road; steps a jump has lasted */
    int32_t speed, now_z;                 /* of the road, and where the song is on it */
    int32_t front, y, half;               /* pieces laid; height and width there */
    int32_t end;                          /* the song's beat with the finish line */
    int32_t silent;                       /* ms without the song */
    uint16_t bars; uint8_t per_beat, part, next;              /* pieces a beat; now; the next that is another one */
    uint8_t parts[KA_BARS], loud[KA_BARS];
};
enum { KP_GRID, KP_COUNT, KP_RACE, KP_END };
#define KA_TRACKS 4
#define KA_COATS 6                        /* colours a player's car may have: ka_coat() */
struct ka_game {
    struct fk_ear ear;
    uint32_t rng;
    struct ka_seg road[KA_ROAD];
    struct ka_kart k[KA_KARTS];
    struct ka_mat mat[KA_MATS];
    struct ka_song s;
    int32_t lap_len, finish_z;            /* mm; finish_z 0 = not in sight yet */
    int32_t top;                          /* full speed of a quick race, mm a second: ka_full() */
    int16_t tempo[2], tempo_t[2]; uint8_t tempo_is[2];                    /* each player's slider, ms since it was last moved, and whose it is: struct arc_input */
    int32_t t, late;                      /* ms of this phase; ms since the race could be over */
    int32_t turn;                         /* wheel steps on the grid: chooses the track */
    uint8_t players, karts, level, phase, song, track, laps, count, ready, done, flip, coat[2];     /* coat: the players' colours, 0 .. KA_COATS - 1. flip: the seed's coin, for what would otherwise always favour one deck */
};
extern int16_t ka_coats;                  /* the colours last chosen, 1 .. KA_COATS each: 10 x deck 1's + deck 2's. arcade.c keeps it */
extern const char *const ka_tracks[KA_TRACKS], *const ka_names[KA_WHO], *const ka_items[5];
extern const char *const ka_says[KA_WHO][5];                              /* [who][said - 1] */

const struct ka_seg *ka_at(const struct ka_game *g, int32_t piece);
int32_t ka_place(const struct ka_game *g, int32_t z);                     /* z, or z within the lap */
static inline int ka_coat(const struct ka_game *g, int who) { int k = who < KA_SYNC ? g->coat[who] : who; return who < KA_SYNC && k > 1 ? k + KA_WHO - 2 : k; }      /* its place in ka_colour and ka_paint: a player's choice, a rival's own */
int  ka_slides(const struct ka_game *g, int p);                           /* does this player's TEMPO slider change anything? */
int32_t ka_pace(int32_t v, int tempo);                                    /* v with the slider there */
void ka_row_up(const struct ka_game *g, int32_t gap, int32_t z[KA_KARTS]);        /* where everybody is, at least gap apart, for a map: deck 1 exactly, the others in their order around it */
int32_t ka_full(const struct ka_game *g);                                 /* full speed now: this level's, or the song's */
int32_t ka_gears(struct ka_kart *k, int up, int down, int32_t full);      /* a step of them; % of the pull it has */
int32_t ka_revs(const struct ka_kart *k, int32_t full);                   /* 0 .. 1000 in this gear, a little more at the very end */
int  ka_green(const struct ka_kart *k, int32_t full);                     /* now is the time to go up */
void ka_lay_track(struct ka_game *g, int track);
void ka_song_start(struct ka_game *g, const struct arc_music *m);
void ka_song_step(struct ka_game *g, const struct arc_music *m);
void ka_rival(struct ka_game *g, struct ka_kart *k, const struct arc_music *m);
void ka_speak(struct ka_game *g, struct ka_kart *k, int line);            /* 0 = any */
void kart_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void kart_summary(const void *g, struct arc_canvas *c, const struct arc_final *f);
void kart_cover(struct arc_canvas *c, float x, float y, float z, float beat);
extern const struct arc_game arc_kart_song;                               /* the same karts, to a song. arc_kart: arcade.h */
#endif
