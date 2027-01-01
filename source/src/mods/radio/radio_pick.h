/* radio_pick.h -- ExtendRR: which song comes next. Pure code: it knows no player, no stick, no thread and no clock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How a song fits is judged by the list BEST MATCHES (browse/mixes.h) and by what it shares with the last songs: small
 * playlists say more than big ones, and one that holds the whole stick says nothing. The same goes for folder, artist
 * and genre, so nothing here is made for one stick. SAME VIBE begins with the closest songs and opens step by step, to the
 * playlists beside them, to their genre, to the whole stick, before a mix gets worse for it. There is always a next song: when
 * none keeps all the rules, they are given up one after another, in the order of the table in radio_pick.c.
 */
#ifndef XRR_RADIO_PICK_H
#define XRR_RADIO_PICK_H
#include <stdint.h>

/* ---- a stick, as far as choosing needs it ---- */
typedef struct {
    uint32_t id;                         /* its number on the stick, never 0 */
    uint32_t what, artist, folder;       /* the same number = the same one; 0 = not known. what: title and artist */
    uint32_t tune, pairs;                /* pick_more: the song, in whatever version, never 0; the letters of its name, a remix has those of the song (radio_title.h) */
    uint16_t bpm;                        /* x 100, 0 = not known */
    uint16_t used;                       /* it, or another version of it, was on in this session, as the used-th; 0 = not yet */
    uint16_t secs;                       /* its length, 0 = not known: pick_more */
    int8_t   key;                        /* keys.h 0 .. 23, -1 = not known */
    uint8_t  genre;                      /* from 1, the first ones are pick_lib.genre[]; 0 = not known */
    uint8_t  stars, played;              /* played: before this session, by its play count */
    uint8_t  colour;                     /* 0 = none: pick_more */
    uint8_t  near;                       /* pick_next's own: how close it is to what is on, VIBE_ */
} pick_song;
typedef struct { uint32_t id, first, n; uint8_t by_hand, kind; } pick_list;          /* a playlist: entry[first] .. entry[first + n - 1]; kind: browse/best.h LIST_ */

#define PICK_GENRES  12                  /* to choose from: the biggest */
#define PICK_LETTERS 13                  /* of a genre's name */
#define PICK_NAME    (2 * PICK_LETTERS + 1)
#define PICK_AFTER   24
typedef struct {
    pick_song *song; uint32_t n;
    pick_list *list; uint32_t lists;
    uint32_t *entry;                     /* places in song[] */
    uint32_t *own; uint32_t owns;        /* places, too: the list of PLAY_LIST, in its order */
    char genre[PICK_GENRES][PICK_NAME]; int genres;          /* capitals, UTF-8 */
    uint8_t keys, stars, plays;          /* enough songs have a key / there are starred ones / played and unplayed ones */
    uint32_t few;                        /* before pick_end: a genre with so many songs is one to choose; 0 = as many as Radio wants */
    uint32_t cap, lcap, ecap, entries, in_genre[256];
    uint32_t *link, *place;              /* pick_next's own */
    struct pick_tags *tags;              /* only while it is being filled */
    struct { uint32_t s, points; } after[PICK_AFTER]; int afters;            /* what the DJ played around the song that is on, on other evenings */
} pick_lib;

/* Fill it: begin, every song, every list (places in the order the songs came), end. 0 = no memory; free it in any case. */
int  pick_begin(pick_lib *l, uint32_t songs, uint32_t lists, uint32_t entries);
void pick_add(pick_lib *l, uint32_t id, const char *path, const char *title, const char *artist, const char *genre, uint32_t bpm_x100, int key, int stars, int played);
void pick_add_list(pick_lib *l, uint32_t id, const uint32_t *song, uint32_t n, int by_hand);         /* by_hand: its order is not the alphabet's or a date's */
void pick_end(pick_lib *l);
void pick_own(pick_lib *l, const uint32_t *id, uint32_t n);   /* the list of PLAY_LIST: songs by number, those that are not there are left out */
/* What only Radio asks for, after pick_end; without it these are not known. pick_same then finds the same recording under two names */
void pick_more(pick_lib *l, uint32_t place, const char *title, const char *artist, int secs, int colour);
void pick_same(pick_lib *l);
void pick_after(pick_lib *l, uint32_t place, int points);     /* this one stood beside the song that is on in a HISTORY list; points: 10 = 1 % of tempo. l->afters = 0 before the first */
void pick_free(pick_lib *l);
int  pick_find(const pick_lib *l, uint32_t id);              /* its place in song[], -1 = not there */
uint32_t pick_what(const char *title, const char *artist);   /* pick_song.what */
void pick_genre(const char *tag, char name[PICK_NAME]);      /* the family a genre tag belongs to, or itself; "" = no tag */

/* ---- what the DJ wants ---- */
enum { PLAY_VIBE, PLAY_LIST, PLAY_GENRE, PLAY_ALL };
enum { ORDER_STEADY, ORDER_FASTER, ORDER_SLOWER, ORDER_SHUFFLE, ORDER_ROW };         /* ROW: one after another, as they stand there */
enum { KEY_STAY, KEY_MOVE, KEY_ANY };
enum { SONGS_ALL, SONGS_STARRED, SONGS_NEW };
typedef struct {
    uint8_t play, order, key, songs;
    uint8_t genre;                       /* PLAY_GENRE: as in pick_song. One that is not there, or PLAY_LIST without a list: as PLAY_VIBE */
    uint8_t stays;                       /* the tempo that is heard stays (WIDE, or no mix of Automix). 0: after a mix the slider goes home to the song's own */
    int reach;                           /* what the tempo slider can do, 0.01 % */
    uint32_t heard;                      /* the tempo that is heard, BPM x 100: SYNC or the slider may have it away from the song's own. 0 = not known */
} pick_want;

/* ---- what was played ---- */
#define PICK_LAST  6                     /* that many songs without the same artist */
#define PICK_HEARD 1000
typedef struct {
    uint32_t last[PICK_LAST];            /* ids, the newest first; 0 = none */
    uint32_t seed, since;                /* the last one the DJ chose, and how many songs ago */
    uint32_t home, lo, hi;               /* the tempo to stay with, and between what it may move; BPM x 100 */
    unsigned seen;                       /* xrr_played.nr of the last song of HISTORY that was taken over */
    uint32_t rnd;                        /* 0 = always the best; else any number, another one every evening: a little chance */
    uint32_t heard[PICK_HEARD]; int nheard;       /* pick_song.what of all: they do not come again */
} pick_past;
void pick_heard(pick_lib *l, pick_past *a, uint32_t what);
void pick_again(pick_lib *l, const pick_past *a);            /* the library was read anew: marks what was heard */
void pick_plays(pick_lib *l, pick_past *a, const pick_want *w, uint32_t id, int by_hand);     /* this one plays now */

/* ---- the next song ---- */
enum { VIBE_CLOSE, VIBE_LISTS, VIBE_GENRE, VIBE_ALL };       /* close to the last songs; in a playlist beside those; of their genre; any */
enum { RULE_NONE, RULE_CLOSE, RULE_LISTS, RULE_ROUND, RULE_NEAR, RULE_GENRE, RULE_ARTIST, RULE_STAY, RULE_KEY, RULE_SONG, RULE_FAR, RULE_WAY, RULE_REACH, RULE_SONGS, RULE_PLACE, RULE_FRESH, RULES };
typedef struct {
    uint32_t id;
    uint8_t given_up;                    /* the last rule that had to go, RULE_NONE = it keeps them all */
    const char *why;                     /* a few words for the DJ, 24 letters at most */
    /* for the log */
    uint8_t vibe, key;                   /* VIBE_; mixes.h MIX_, MIX_RELS = they do not mix */
    uint16_t fit[VIBE_ALL + 1];          /* so many songs could be next without a worse mix, by VIBE_; up to 65535 */
    int tempo;                           /* how far its own tempo has to be moved, 0.01 %; half and double count as the same */
} pick_choice;
int  pick_next(pick_lib *l, pick_past *a, const pick_want *w, pick_choice *c);     /* 0 = the library is empty */
const char *pick_rule(int rule);         /* its name, for the log */

#endif
