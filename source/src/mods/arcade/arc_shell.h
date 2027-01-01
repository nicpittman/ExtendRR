/* arc_shell.h -- ExtendRR: RR Arcade, everything around the games: the list, the start screen, the song, the
 * pause, the results.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Pure C, like the games: arcade.c brings the keys and what the decks play, the preview and the tests bring made-up ones.
 */
#ifndef XRR_ARC_SHELL_H
#define XRR_ARC_SHELL_H
#include "arc_gfx.h"
#include "arc_music.h"
#include "arc_score.h"

/* A deck as the picture's data has it. Pointers: valid during the call only */
struct arc_deck {
    uint8_t  loaded, playing, key;        /* key as in arc_music */
    uint16_t level;                       /* its faders, 0 .. 256 */
    uint32_t gen;                         /* another value for every load, never 0 */
    uint32_t pos_smp, bpm_x100, rate_q16; /* rate: 65536 = as recorded */
    uint32_t left_ms, total_ms; uint8_t left_known;
    const char *title, *artist, *alarm;   /* alarm: the player's red text over this deck, or NULL */
    const uint8_t *bands; uint32_t nbands; const struct arc_beat *beats; uint32_t nbeats;
};
enum { SH_LIST, SH_START, SH_SONG, SH_COUNT, SH_PLAY, SH_PAUSE, SH_RESULT };
enum { ASK_KIND, ASK_PLAYERS, ASK_LEVEL, ASK_SONG, ASK_READY };      /* the start page asks one thing at a time; what a game has no choice in is left out */
#define SH_END_MS 30000                   /* a song that is heard and has no more left than this: the decks are the DJ's */
#define SH_END_OWN_MS 15000               /* the same for a song a game was started with */
#define SH_AIR 6                          /* of 256: a fader just off its stop is not heard (as in CDJ View) */
#define SH_COUNT_MS 1800

struct arc_shell {
    const struct arc_game *const *games; int ngames;
    int16_t slid[2]; uint8_t slid_by;     /* the TEMPO sliders, and which was moved last */
    int state, pick, other, choice, option;      /* the entry, its first or its other game; how it is started: 0 .. 2 one player, 3 .. 5 two */
    int ask, lev, another, leaves;        /* ASK_; the level last chosen; another song than the one that plays; BACK in the list: close the arcade */
    float slide;                          /* the first page: where the row of covers is, moving to pick */
    int turned; uint32_t turned_at;       /* wheel steps towards the next choice */
    uint32_t ms, since, count_ms;         /* running; when this state began */
    int game_on, over, lead, own;         /* own: the deck whose song this game plays, -1 = any */
    uint32_t own_gen, was_playing, song, seed;       /* song: its number for the scores, 0 = none */
    uint32_t read_gen, read_bands, read_beats;
    int seen_ms;                          /* arcade.c: from the last step to the moment its picture is seen */
    int ends_soon, saved;                 /* saved: SAVE SCORES, 0 not asked, 1 asked, 2 done, 3 no, 4 no stick with the mods, 5 two of them; from 3 on a press asks again */
    int last, waits, goes_on;             /* last: a song that is heard is at its end; waits: it stopped the game, which comes back by itself; goes_on: Radio, Automix or AUTO PLAY has the next one (arcade.c) */
    struct arc_final fin; uint8_t newbest[2];
    /* the flash limit */
    float low; int rising; uint32_t rise_at[3]; int rises;
    uint32_t still, moved_at, drawn_at, whole_at; int dimmed;      /* arc_shell_rows */
    const char *no;                       /* the start page: why the game can not start now (arcade.h, missing) */
    struct arc_music m;
    struct arc_scores *scores;            /* arcade.c's: they outlive this */
    struct arc_song read;                 /* the song that leads */
    uint64_t game[ARC_STATE_MAX / 8];
};

void arc_shell_open(struct arc_shell *s, const struct arc_game *const *games, int n, uint32_t seed, struct arc_scores *scores);
const struct arc_game *arc_shell_game(const struct arc_shell *s);        /* the one that is chosen */
int  arc_shell_asks(const struct arc_shell *s, int ask);      /* has the chosen game this step? */
int  arc_shell_options(const struct arc_shell *s, int *at);   /* how many the present step has to choose from, and which one it is */
int arc_shell_slider(const struct arc_shell *s);         /* 1 = a game runs that has the TEMPO sliders to itself */
int  arc_shell_best(const struct arc_shell *s, int32_t *v);       /* the best so far of what is chosen there; 1 = there is one */
char *arc_clock(char *o, long ms);        /* "1:23.45"; returns the end */
int  arc_shell_song(const struct arc_shell *s, const struct arc_deck d[2]);      /* the deck whose song a game would take now, -1 = none */
/* ARC_STEP_MS further. ago: how much older this step is than the decks' data, ms. in[].at_smp: here ms from the press to
 * the end of this step; the game gets it as a place in the music */
void arc_shell_step(struct arc_shell *s, const struct arc_input in[2], const struct arc_deck d[2], uint32_t ago);
/* Before arc_shell_draw, once for each picture: what of the last one is to be made anew, a bit for every ARC_STRIP rows. 0 = it stands, draw
 * nothing. Games are always drawn; a page that stands at once when something on it changes, otherwise twice a second */
#define ARC_STRIP 60
uint32_t arc_shell_rows(struct arc_shell *s, const struct arc_deck d[2]);
void arc_shell_draw(struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2]);
void arc_home_draw(const struct arc_shell *s, struct arc_canvas *c);      /* arc_home.c: the list */
void arc_start_draw(const struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2]);
void arc_key_line(struct arc_canvas *c, const char *const *t);      /* the keys, at the bottom: key, what, key, what ..., NULL */
int  arc_shell_wants(const struct arc_shell *s);      /* 1 = the keys are ours; 0 = the player's, also with the picture up */
int  arc_shell_loads(const struct arc_shell *s);      /* 1 = LOAD, the source keys and lists do not close the arcade now */
void arc_shell_away(struct arc_shell *s);             /* the picture went: a game stops where it is */
/* at how much of its brightness this picture may show, 0 .. 256: no more than three flashes a second. mean: 0 .. 1 */
int  arc_shell_dim(struct arc_shell *s, float mean);
#endif
