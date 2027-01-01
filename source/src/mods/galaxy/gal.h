/* gal.h -- ExtendRR: GALAXY, the songs of a stick as a map. Pure code: it knows no player, no stick, no thread and no clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Songs that go together form islands. Where an island and a song lie depends on the songs handed in alone, never on what plays: the same
 * songs give the same map. What plays is the centre (gal_centre): every song then has a cost, how well it follows, and the
 * order of the knob. Whole numbers only, no chance, equal ones by their place in the library: player and Studio agree.
 *
 *   gal_lib.c     the songs, playlists and HISTORY lists handed in        gal_place.c   where islands and songs lie
 *   gal_sound.c   a small waveform to two numbers                         gal_land.c    sea, coast and land as a picture
 *   gal_follow.c  how well B follows A, in words too; the order           gal_draw.c    the screen
 *   gal_isles.c   which songs are an island, and its name                 gal_space.c   dark space and nebulae as a picture
 *   gal_walk.c    from one star to the next, and which are stars          gal_sky.c     the screen of GAL_STARS
 *   gal_board.c   GAL_ROWS: which name stands where, and the way          gal_page.c    the screen of GAL_ROWS
 */
#ifndef XRR_GAL_H
#define XRR_GAL_H
#include <stddef.h>
#include <stdint.h>
#include "../browse/best.h"

enum { GAL_HARMONIC, GAL_SOUND, GAL_SETS, GAL_GENRE, GAL_FOLDERS, GAL_BYS };             /* what makes an island. FOLDERS: the folder or playlist that a song is in, right below what is shown (gal_kid) */
enum { GAL_FIT, GAL_KEY, GAL_ENERGY, GAL_FAMILY, GAL_COLOURS };              /* what the colour means */

#define GAL_W     6400                           /* the map, 8 for each pixel when all of it is on the screen */
#define GAL_H     2752
#define GAL_ISLES 28
#define GAL_NAME  40
#define GAL_MARKS 5                              /* the songs played most, they keep their names */
#define GAL_OUT   1000                           /* a cost from here on: it does not mix with the one that plays */
#define GAL_USED  3000                           /* .. from here on: it was played tonight */

enum { SND_NONE, SND_BANDS, SND_LEVEL, SND_HAS_NONE };                       /* not read yet; from PWV6; from PWAV; it has no waveform */
enum { SND_BRIGHT, SND_DRIVE };                  /* the two axes: dark .. bright, calm .. driving */

typedef struct {
    uint32_t id, title, artist;                  /* its number on its stick; places in gal.text */
    uint16_t bpm, plays;                         /* x 100, 0 = not known; how often it stands in the HISTORY lists */
    int8_t   key;                                /* keys.h 0 .. 23, -1 = not known */
    uint8_t  genre;                              /* pick_song.genre */
    uint8_t  isle, mark;                         /* its island; one of the most played, from 1 */
    uint8_t  sound : 2, from : 3, mixes : 1, src : 2;        /* SND_; it is a star from this level on; gal_centre: key and tempo both fit; its stick, 2 or 3 */
    uint8_t  why, times, tie;                    /* gal_centre: see gal_why_text */
    uint16_t kid;                                /* the folder or playlist it is in, gal.kid[], from 1; 0 = in none */
    uint8_t  rank[2];                            /* SND_BRIGHT, SND_DRIVE among the songs of this map, 0 .. 255 */
    uint16_t raw[2];                             /* the same as measured, 0 .. 1000 */
    int16_t  x, y;                               /* on the map */
    uint16_t cost;
    int16_t  tempo;                              /* the change it needs, 0.01 % */
} gal_song;

typedef struct { char name[GAL_NAME]; uint32_t n; int32_t x, y, r; uint32_t gap, list, fits; int best; uint8_t kind, hue; } gal_isle;      /* gap: from one of its songs to the next; list: the playlist it is, from 1, 0 = none; kind: GI_;
                                                                                                              * hue: its colour, 0 .. 11, HARMONIC: its key; gal_centre: so many of its songs mix with what plays, and the best one, -1 = none */
enum { GI_KNOWN, GI_UNKNOWN };                   /* UNKNOWN: they are together because something is not known */

typedef struct { uint32_t name, id, n; uint8_t folder; } gal_kid;            /* a folder or a playlist right below what is shown: its number on the stick, and how many songs have it as gal_song.kid */

typedef struct { uint32_t k, i; } gal_key;       /* to sort by: k, then i */

typedef struct gal {
    pick_lib lib;                                /* the songs as BEST MATCHES and Radio see them, in the same places */
    gal_song *song; uint32_t n, cap;
    char *text; size_t used, room;               /* 0 is "" */
    uint32_t *list_name, *hist; uint32_t hists, hist_cap;                    /* of each playlist; the HISTORY lists one after another, GAL_END between them, and where a song that is not on the map was */
    gal_kid *kid; uint32_t kids, kid_cap;
    int src; uint32_t *twin;                     /* gal_add: the stick the next songs are of; with two sticks: the number that a song also has on the other one, 0 = it is only on this one */
    gal_key *a, *b;                              /* room to sort in, n each */
    int levels;                                  /* so many are of use: at the last one every song is a star */
    int by, look; int axes;                      /* the map there is now, GAL_LOOKS; axes: SOUND without islands, every song on its two axes */
    gal_isle isle[GAL_ISLES + 1]; int isles;
    /* what plays */
    int me; mix_ask ask; uint32_t what; uint8_t genre, sound, rank[2];       /* its place, -1 = not on this map */
    int has;                                     /* a song plays */
    uint32_t *order, orders;                     /* the others, the best first */
} gal;
#define GAL_END 0xffffffffu
_Static_assert(sizeof(gal_song) == 40, "5,000 songs: 200 KB");

/* ---- gal_lib.c: begin, every song, every list, end. 0 = no memory; free it in any case ---- */
int  gal_begin(gal *g, uint32_t songs, uint32_t lists, uint32_t entries, uint32_t hist, size_t text);
void gal_add(gal *g, uint32_t id, const char *path, const char *title, const char *artist, const char *genre, uint32_t bpm_x100, int key, int plays);
void gal_add_list(gal *g, const char *name, const uint32_t *song, uint32_t n, int by_hand);
void gal_add_hist(gal *g, const uint32_t *song, uint32_t n);                 /* in the order they were played; GAL_END: one that is not on the map */
int  gal_two(gal *g);                            /* before the songs: there are two sticks (gal.twin) */
int  gal_kids(gal *g, uint32_t n);               /* before gal_add_kid: room for so many */
void gal_add_kid(gal *g, const char *name, uint32_t id, int folder);
void gal_end(gal *g);
void gal_free(gal *g);
size_t gal_size(const gal *g);                   /* bytes it holds */
int  gal_find(const gal *g, int src, uint32_t id);           /* the place of song id of that stick, -1 = not there. src 0: of any */
static inline const char *gal_text(const gal *g, uint32_t at) { return g->text + at; }

/* ---- gal_sound.c ---- */
void gal_sound_bands(const uint8_t *e, uint32_t n, uint16_t raw[2]);         /* PWV6: n times low, mid, high */
void gal_sound_level(const uint8_t *e, uint32_t n, uint16_t raw[2]);         /* PWAV: n times height (5 bits) and whiteness (3 bits) */
void gal_ranks(gal *g);                          /* after some were read: gal_song.rank */

/* ---- the map: gal_isles.c, then gal_place.c. gal_map does both ---- */
enum { GAL_ISLANDS, GAL_TITLES, GAL_STARS, GAL_ROWS };       /* land in the sea; SOUND without islands, the titles are the picture; groups as spiral nebulae, about a dozen of them; a row for each group (gal_board.h) */
void gal_map(gal *g, int by, int look);
void gal_isles(gal *g, int by);
void gal_place(gal *g);

/* ---- gal_follow.c: how well does B follow A. Radio may ask the same ---- */
typedef struct {                                 /* two songs, as far as it matters */
    int by;                                      /* GAL_HARMONIC .. */
    const mix_ask *ask;                          /* what plays, and what the next deck can do */
    int key; uint32_t bpm;                       /* of B */
    uint8_t genre_a, genre_b;                    /* 0 = not known */
    uint8_t sound_a, sound_b, rank_a[2], rank_b[2];
    uint8_t after, tie, tied;                    /* so often B was played right after A; else the points (and the reason, BEST_) of best_ties */
} gal_pair;
uint32_t gal_follow(const gal_pair *p, mix_fit *f, uint8_t *why);            /* 10 = 1 % of tempo, the lowest is the best; from GAL_OUT on they do not mix. f, why: for gal_why_text */
enum { WHY_KEY, WHY_CLASH, WHY_TEMPO, WHY_AFTER, WHY_TIE, WHY_SOUND, WHY_GENRE, WHY_NOTHING };

void gal_centre(gal *g, int src, uint32_t id, uint32_t what, const char *genre, const mix_ask *ask);         /* this one plays; id 0, or it is not on this map: what and genre say what it is; ask NULL: nothing plays */
void gal_why_text(const gal *g, uint32_t i, char *o, size_t cap);            /* "8A, +1.2 %, played after this twice" */
extern size_t (*gal_letters)(char *o, size_t cap, const char *t, size_t n);  /* gal_lib.c: a text as our letters have it; NULL: as it is */
extern void (*gal_key_words)(const char *key, char *o, size_t cap);          /* "8A" as the DJ wants to read it; NULL: like that */
void gal_key_text(int key, char *o, size_t cap);
unsigned gal_fit(uint32_t cost);                 /* 0 .. 255: how bright */

/* ---- gal_walk.c: how near one can come, which songs are stars from there, and from one star to the one beside it ---- */
#define GV_W 800                                 /* the map on the screen */
#define GV_H 344
typedef struct { int32_t x, y; int z; } gal_cam; /* the middle of what is seen, on the map; z: 256 = all of it, 512 = twice as large */
static inline int gal_px(const gal_cam *c, int32_t x) { return (int)((x - c->x) * c->z / 2048) + GV_W / 2; }
static inline int gal_py(const gal_cam *c, int32_t y) { return (int)((y - c->y) * c->z / 2048) + GV_H / 2; }
static inline int gal_in(const gal_cam *c, const gal_song *s) { const int x = gal_px(c, s->x), y = gal_py(c, s->y); return x >= 0 && y >= 0 && x < GV_W && y < GV_H; }
void gal_cam_hold(gal_cam *c);                   /* inside the map */
#define GAL_LEVELS 5
static const int GAL_Z[GAL_LEVELS] = { 256, 512, 1024, 2048, 4096 };         /* gal_cam.z: all of the map, and each time twice as near */
int  gal_levels(gal *g);                         /* after gal_centre: gal_song.from and gal.levels. 0 = no memory */
/* the view at this level with the chosen song in it: it stays where it is until that song comes near an edge. c->z 0 or another level: around the song */
void gal_see(gal_cam *c, const gal *g, int level, int at);
enum { GAL_LEFT, GAL_RIGHT, GAL_UP, GAL_DOWN };
int  gal_go(const gal *g, int level, int at, int way);       /* one click, slowly: the nearest song that way. Itself: there is none */
int  gal_far(const gal *g, int level, int at, int way, int px, int32_t line);          /* so many pixels that way at once, the star nearest to there; line: its y, up and down its x, on the map */
#define GAL_GEARS 6
typedef struct { long at[3]; int way, run; } gal_spin;       /* the last clicks. Begin with 0 */
int  gal_spin_gear(gal_spin *s, long now, int d, int way);   /* 0 = turned slowly, one small step; 1 .. GAL_GEARS: spun, and further with every click. d: +-1, or 10 and 20, how the player says that it was quick */

/* ---- small things ---- */
void gal_sort(gal_key *v, uint32_t n);
uint32_t gal_root(uint32_t v);
int gal_sin(uint32_t turn);                      /* turn: 65536 = once around; -32767 .. 32767 */
static inline int gal_cos(uint32_t turn) { return gal_sin(turn + 16384); }
unsigned gal_noise(int x, int y);                /* 0 .. 255, soft, the same for ever; 256 to the next knot */
#endif
