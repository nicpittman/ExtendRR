/* decks.h -- ExtendRR platform: the two decks' load records, the file a deck
 * plays, and loading a library track by id.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Load record: stTotalWk + 0x1610 + deck * 0x5c (stride from
 * db::DbIF::request_DuplicateLoad): state at +0, music_id {node, device kind,
 * browse kind, 0, track id} at +8. Device kind 2 = USB1, 3 = USB2.
 */
#ifndef RRP_DECKS_H
#define RRP_DECKS_H
#include <stddef.h>
#include <stdint.h>

#define RRP_REC_BYTES 32u

/* raw load record of deck 0/1 (RRP_REC_BYTES bytes). 0 = read */
int rrp_deck_rec_raw(int deck, uint8_t *rec);
/* 1 = that record is of a load by id (ours), 0 = of a load from the player's own list. +16 is the song's number in its list, +20 the kind of
 * list, +24 how many songs it has. HW (test8 to test10, all 14 songs): by id 1 / 50 / 0, from its lists n / 5 / how many. A 0 at +16 is what
 * the code alone says (rr108.h "autoplay") */
static inline int rrp_rec_byid(const uint8_t *rec)
{
    return !(rec[16] | rec[17] | rec[18] | rec[19]) || (rec[20] == 50 && !(rec[21] | rec[22] | rec[23]));
}
/* Stock UI elapsed milliseconds and the stock playing indication, deck 0/1.
 * 0 = valid; unavailable while the stock snapshot is absent or not settled. */
struct rrp_transport { int32_t elapsed_ms, total_ms; int playing; };
/* 0 = valid; else which check refused, *seen = the word it saw (mode for MOVING / RANGE). While the values move it looks again by itself,
 * five times at most. Not 0 never means "stopped": rrp_deck_plays below. */
enum { RRP_TR_ARG = 1, RRP_TR_CELL, RRP_TR_VTABLE, RRP_TR_WATCHER, RRP_TR_STAT, RRP_TR_MOVING, RRP_TR_RANGE, RRP_TR_CODE };
int rrp_deck_transport(int deck, struct rrp_transport *out, uint32_t *seen);
/* Does the deck play? "Not to be read" is never the same as "stopped": 1 = it plays; 0 = it is stopped or has no song; -1 = this moment could not be read
 * (it changed under the look, or its times are not right yet): ask again, or keep what was; -2 = this player does not say it at all.
 * MOVING is rare since the transport looks again by itself, but one such look must not decide anything that matters */
static inline int rrp_deck_plays(int deck)
{
    struct rrp_transport t; uint32_t mode = 0; const int rc = rrp_deck_transport(deck, &t, &mode);
    if (!rc) return t.playing != 0;
    if (rc == RRP_TR_RANGE) return mode == 2 || mode == 5 || mode == 6 ? -1 : 0;
    return rc == RRP_TR_MOVING ? -1 : -2;
}
static inline int rrp_deck_may_play(int deck) { const int is = rrp_deck_plays(deck); return is == 1 || is == -1; }      /* before work that a playing song must not meet */
/* The deck's tempo from the same record, also of an empty deck: BPM x 100 with and without the
 * slider (0 = unknown), the range the slider has (6, 10, 16, 100 = WIDE), Master Tempo. 0 = read. */
struct rrp_tempo { uint32_t bpm, own; uint8_t range, master_tempo; };
int rrp_deck_tempo(int deck, struct rrp_tempo *out);
/* d30 step 8: slipping now, and the slip background playhead in ms; 0 = read */
int rrp_deck_slip(int deck, int *slipping, int32_t *slip_ms);
/* The rest of the same record: what the player shows about the deck. 0 = read; RRP_TR_CODE = the
 * player's getters are not the known ones; RRP_TR_MOVING = it changed under each of six looks. */
#define RRP_NO_MS 0xffffffffu
struct rrp_hotcue { uint32_t in_ms, out_ms; uint8_t loop, rgb[3]; };        /* in_ms RRP_NO_MS = not set */
struct rrp_status {
    uint8_t range, master_tempo, quantize, sync, master, looping;           /* range: 6, 10, 16; 100 = WIDE */
    int16_t  rate_x100;                                                     /* tempo, % x 100: also without a beat grid */
    uint16_t beats_num, beats_den;                                          /* the loop's length in beats; den 0 = none */
    uint32_t loop_in_ms, loop_out_ms;                                       /* the loop that runs, else RRP_NO_MS */
    struct rrp_hotcue hot[8];                                               /* A..H, always the whole set */
};
int rrp_deck_status(int deck, struct rrp_status *out);
/* d35: deck 0/1's ui::Player and PlayerInnards, identity-checked; 0 = found (else an RRP_TR_ code) */
int rrp_deck_innards(int deck, uint32_t *player, uint32_t *inn);
/* deck 0/1 load record: state, device kind, id. 0 = read */
enum { RRP_DECK_EMPTY = 1, RRP_DECK_UNLOADED = 6, RRP_DECK_LOADING = 7, RRP_DECK_LOADED = 18, RRP_DECK_NO_FILE = 19 };        /* others are on the way from one to the next */
int rrp_deck_rec(int deck, uint32_t *state, int *kind, uint32_t *id);
static inline int rrp_deck_bare(uint32_t state) { return state == RRP_DECK_EMPTY || state == RRP_DECK_UNLOADED; }      /* no song on it, and none on its way */
/* One number for a song on a stick, to compare two of them; never 0 */
static inline uint32_t rrp_song_key(int kind, uint32_t id) { return (id ^ (uint32_t)kind << 28) | 1u << 31; }
/* The song that is loaded on deck 0/1, 0 = none is; and 1 = one is on its way there (or the record is being changed: 0). Any thread, no lock */
static inline uint32_t rrp_deck_song(int deck) { uint32_t st = 0, id = 0; int kind = 0; return rrp_deck_rec(deck, &st, &kind, &id) || st != RRP_DECK_LOADED ? 0 : rrp_song_key(kind, id); }
static inline int rrp_deck_loading(int deck) { uint32_t st = 0, id = 0; int kind = 0; return !rrp_deck_rec(deck, &st, &kind, &id) && st == RRP_DECK_LOADING; }
/* the file deck 0/1 plays (PlayEngine -> player -> ReaderOwner -> ReaderImpl). 0 = ok */
int rrp_deck_path(int deck, char *path, size_t cap);
/* load track (kind, id) to deck 0/1 through the player's load-by-id path.
 * 1 = the player took it, 0 = it refused, -3 = function not stock, -4 = deck busy loading, -5 = a song loaded by hand is on its way there */
int rrp_load_id(int deck, int kind, uint32_t id, const char *title);
/* The same for a LOAD that somebody pressed: it always wins (load_hand.h). 2 = the deck is loading: kept, and carried out when it can take it.
 * rrp_load_go does that: the menu thread, every time round. rrp_load_waits: 1 = one is kept. rrp_load_drop: BACK, the deck it was for + 1, 0 = none */
int  rrp_load_hand(int deck, int kind, uint32_t id, const char *title);
void rrp_load_go(void);
int  rrp_load_waits(void);
int  rrp_load_drop(void);
/* 1 = that song was the last one asked for there, and no press asked for it: Automix, Radio or Autoplay did (rrp_load_id) */
int  rrp_load_by_itself(int deck, int kind, uint32_t id);
int  rrp_load_by_hand(int deck);         /* 1 = a song loaded by hand is kept for that deck or on its way: its choice is made, ask for nothing there */
int rrp_load_asked(int deck, int *kind, uint32_t *id);  /* 1 = that song was asked for and the player has not answered yet (0.3 s to some seconds).
                                                          * A press that is kept counts, and before the one on its way: it is what comes next */
/* The player marks a song that did not load as "cannot be played" until its stick goes out. Takes the mark off library song id on every
 * stick, id 0 = off all of them (files from folders too): the player tries them again. Returns how many there were, -1 = not the known code.
 * rrp_load_id does it for its song: with the mark on, the deck could say LOADING for ever (25 Dec 2026, a FLAC tried before the mods were there) */
int rrp_unmark(uint32_t id);
/* result of the last load on deck 0/1, read once: 1 loaded, 2 not loaded (8 s), 3 taken, but its file is not there (NO FILE), 0 none yet;
 * and of a kept press: 4 asked for now; over without a load: 5 another song came there, 6 it took too long, 7 its stick is out (2: it plays) */
enum { RRP_LOAD_THERE = 1, RRP_LOAD_NOT, RRP_LOAD_NO_FILE, RRP_LOAD_ASKED, RRP_LOAD_OTHER, RRP_LOAD_LATE, RRP_LOAD_OUT };
int rrp_load_result(int deck, uint32_t *id);
/* Is a song on its way to deck 0/1, from the press on? RRP_LOADS: yes, kind and id say which. RRP_NOT_LOADED, RRP_NO_FILE: the last one did not
 * come, said for LOAD_SAID_MS. 0 = neither. The one answer for every screen that says LOADING: the player's own record shows an accepted load
 * only 0.13 to 0.31 s after the press, and a refused one never. Any thread. NULLs are allowed */
enum { RRP_LOADS = 1, RRP_NOT_LOADED, RRP_NO_FILE };          /* the last two as rrp_load_result */
#define LOAD_SAID_MS 4000
int rrp_deck_loads(int deck, int *kind, uint32_t *id) __attribute__((weak));
static inline int rrp_loads_now(int deck, int *kind, uint32_t *id) { return rrp_deck_loads ? rrp_deck_loads(deck, kind, id) : 0; }
static inline const char *rrp_loads_say(int is) { return is == RRP_LOADS ? "LOADING" : is == RRP_NO_FILE ? "NO FILE" : is ? "NOT LOADED" : ""; }
/* confirm pending loads from the load records (call every ~200 ms from one worker) */
void rrp_load_tick(void);

/* d24 fix round: BPM of player 0/1 with the tempo slider, from the beat grid:
 * PlayEngine::getQBpmForDisplay(ch, true), const (rr108.h FN_PE_QBPM). 0 = no grid,
 * not stock or no engine; raw = the value returned, unit = 100 or 10 (taken by range). */
float rrp_deck_bpm(int ch, unsigned *raw, int *unit);
/* the same without the slider: the grid's own BPM */
float rrp_deck_bpm_grid(int ch, unsigned *raw, int *unit);

/* What the DJ's hands do with deck 0/1 on the mixer. level: channel fader and cross fader together, 0 .. 256;
 * low, mid, high: the EQ knobs, 0 .. 255, 128 = centre; fader, cross: the two alone, 0 .. 256; shut: TRIM is all the way down (and was
 * open before, so it is known to be read). 0 = read; RRP_TR_CODE = not the known code. */
struct rrp_mix { uint16_t level; uint8_t low, mid, high; uint16_t fader, cross; uint8_t shut; };
int rrp_deck_mix(int deck, struct rrp_mix *out);
int rrp_deck_phones(int deck);                   /* the headphones CUE of its channel: 1 on, 0 off, 2 not to be read */
int rrp_deck_trim(int deck, float *gain);        /* what the deck's TRIM knob gives now, as a factor: 1 = right up, 0.36 = in the middle. 0 = known */

#endif
