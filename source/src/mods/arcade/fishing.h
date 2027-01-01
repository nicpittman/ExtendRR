/* fishing.h -- ExtendRR: RR Arcade, FISHRR: the pond as the rules keep it and the picture shows it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FISHING_H
#define XRR_FISHING_H
#include "fishkart.h"

/* The pond in pixels of the picture; places are x 256. */
#define FI_TOP 70                         /* the water */
#define FI_BED 214
#define FI_LEFT 10
#define FI_RIGHT 390
#define FI_TIP_Y 20                       /* the rod's tip: over the boat's side */
#define FI_TIP_X 42

#define FI_FULL 1                         /* drawn at 800 x 480 */
#define FI_AMEN 0x1c15                    /* the hits of a well-used break, in sixteenths */

enum { FI_KICK, FI_SNARE, FI_HAT, FI_ACID, FI_BAITS };
enum { FI_LAGOON = 1, FI_REEF = 2, FI_HOUSE = 4, FI_TRENCH = 8, FI_RAPIDS = 16, FI_ANY = 31 };
/* How a fish pulls: fishing.c fi_way() */
enum { FW_PLAIN, FW_KICK, FW_DUCK, FW_CLIP, FW_ACID, FW_SYNC, FW_PAIR, FW_WOBBLE, FW_STEADY, FW_HALF, FW_TICK, FW_ECHO, FW_LOOP, FW_BREAK, FW_RAVE, FW_DEAD };
enum { FF_RARE = 1, FF_BED = 2, FF_JUNK = 4, FF_TUNED = 8 /* always the same Hz */, FF_REVERB = 16, FF_QUIET = 32, FF_DROP = 64, FF_ONCE = 128 };
enum {                                    /* the order of the catch book */
    FK_SNAPPER, FK_HAT, FK_KICK, FK_FLOUNDER, FK_PLAICE, FK_CRAB, FK_EEL, FK_WHITE, FK_BSIDE, FK_LOOP, FK_CHUB, FK_MULLET, FK_TENCH, FK_HALIBUT,
    FK_BRILL, FK_ACID, FK_DETUNA, FK_CARP, FK_COD, FK_SWORD, FK_RAY, FK_DUBPLATE, FK_DRUM, FK_BASS, FK_WOBBLE, FK_SUB,
    FK_USB, FK_PHONE, FK_JACK, FK_PLUG, FK_BAND, FK_HUM, FK_BIN, FK_TOP, FK_KINDS
};
struct fi_kind {
    const char *name, *line;
    uint16_t small, big;                  /* 10 g */
    uint16_t bites;                       /* the sixteenths of a bar at which it bites, bit 0 = the one */
    uint8_t  flags, water, way, common;   /* common: how often, 0 = never by itself */
    uint8_t  bait[FI_BAITS];              /* how much it likes each, 0 .. 100 */
    uint8_t  pull, stamina, speed;        /* x 10; seconds; pixels a second */
    uint32_t hz10;                        /* where it lives: Hz x 10. The surface is the highs, the bed the sub */
    uint8_t  tries;                       /* how often it bites before it leaves */
};
extern const struct fi_kind fi_kinds[FK_KINDS];
extern const char *const fi_waters[5], *const fi_baits[FI_BAITS];

enum { FM_NONE, FM_SWIM, FM_COME, FM_NIBBLE, FM_BITE, FM_HOOKED, FM_FLEE };
struct fi_fish {
    int32_t x, y;                         /* x 256 */
    int16_t vx, vy;                       /* pixels a second */
    uint16_t t;                           /* ms in this mode */
    int16_t stamina;                      /* 0 .. 1000 */
    uint32_t grams;
    uint8_t kind, mode, hooks;            /* hooks: bit per player whose line it is on */
    uint8_t want, tries;                  /* whose bait it comes for */
    int8_t  mate, face;                   /* the other of a pair, or -1; -1 looks left */
    uint8_t fake, seen;                   /* a copy by Reverb Ray: which one; 0 .. 255 faded in */
    uint16_t seed;
    uint8_t warn, run;                    /* on the line: about to run, from the next beat; beats of a run left */
    int32_t lane;                         /* the depth it likes, x 256 */
};
#define FI_FISH 18

enum { FA_READY, FA_POWER, FA_FLY, FA_WAIT, FA_BITE, FA_FIGHT, FA_CARD, FA_LOST, FA_DONE };
/* One line of text on a player's own side; the picture has the words */
enum { FS_NONE, FS_CLEAN, FS_EARLY, FS_ATE, FS_BEAT, FS_HOOK, FS_REVERB, FS_SNAP, FS_SLACK, FS_THEFT, FS_TUG, FS_TUG_LOST, FS_TOOK, FS_SCRATCH, FS_EMPTY, FS_MIX, FS_SAYS };
struct fi_angler {
    int32_t x, y, vx, vy;                 /* the bait, x 256; its flight a step */
    int32_t tip;                          /* x of the rod's tip, pixels */
    int32_t grams;                        /* landed in all */
    uint32_t best;
    int16_t power, tension;               /* 0 .. 1000; at 1000 the line suffers */
    int16_t over, slack;                  /* ms */
    int16_t t, say_t;                     /* ms in this phase; since the text came */
    int32_t reel;                         /* wheel steps in a step, smoothed, x 256 */
    int16_t scratch;                      /* 0 .. 1000: moved to and fro */
    uint8_t phase, bait, say, streak, landed;
    int8_t  dir, fish, last_jog;          /* dir 1 = looks right; fish -1 = none */
    uint8_t card, card_pair;              /* what the card shows: a kind; its mate came too */
    uint32_t card_grams, card_hz10;
    uint8_t card_new, card_best, pocket, beat_hook;
};
struct fi_book { uint16_t n; uint16_t best; };                          /* best in 10 g */
struct fi_game {
    struct fk_ear ear;
    uint32_t rng;
    struct fi_fish f[FI_FISH];
    struct fi_angler a[2];
    struct fi_book book[FK_KINDS];        /* both players' */
    int32_t eyes_x; int16_t eyes_t; uint8_t eyes;             /* Sub Bass: x 256, and 0 .. 255 open */
    uint8_t players, level, water, water_was, phase, key;     /* water: a number, 0 .. 4 */
    uint16_t water_t, bars, bars_all;     /* ms since the water changed; bars left */
    uint8_t legend, legend_bars, legend_lost, kinds;          /* 0 not yet, 1 on the way, 2 in the pond, 3 landed, 4 gone */
    uint8_t used[FK_KINDS];               /* 1 = came, and comes only once */
    uint32_t end_t;
};
enum { FP_FISH, FP_LAST, FP_END };        /* the round; its last fights; over */

int32_t fi_dist(const struct fi_game *g, const struct fi_fish *f, int p);   /* line between the rod's tip and a fish, pixels */
int  fi_way(const struct fi_game *g, const struct arc_music *m, const struct fi_fish *f, int32_t reel);   /* its pull now, 1024 = as usual */
int32_t fi_depth(uint32_t hz10);          /* y of a frequency, x 256 */
uint32_t fi_hz10(int kind, uint32_t grams);               /* of one fish: the heavier, the lower */
char *fi_hz(char *o, uint32_t hz10);      /* "41.2 Hz", "303 Hz" or "8.0 kHz": at least 12 bytes; returns the end */
char *fi_weight(char *o, uint32_t grams); /* "12.4 kg" or "340 g": the same */
void fishing_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void fishing_summary(const void *g, struct arc_canvas *c, const struct arc_final *f);      /* one player: the catch book; two: the scales */
void fishing_cover(struct arc_canvas *c, float x, float y, float z, float beat);
#endif
