/* tele_core.h -- ExtendRR: the telemetry recorder's memory and its file (FORMAT.md), without the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Three threads meet here. The key thread only puts keys into tc_ring, without a lock. The recorder's own thread takes
 * them out and is the only one that writes records. The thread that saves reads the records below `floor`, which
 * nobody changes while it is set. Plain `unsigned` and not uint32_t for what goes into the file: 4 bytes everywhere,
 * also in the host tests.
 */
#ifndef XRR_TELE_CORE_H
#define XRR_TELE_CORE_H
#include <stddef.h>
#include <stdint.h>

#define TC_FORMAT 1
enum { TK_KEY = 1, TK_KNOB, TK_LOAD, TK_STATE, TK_PLACE, TK_JUMP, TK_TEMPO, TK_BEAT, TK_LOOP, TK_TURN, TK_CFX, TK_BFX, TK_CURVES, TK_NOTE, TK_RATE };
enum { TN_THIN = 1, TN_FULL, TN_LOST, TN_SAVED, TN_OFF, TN_ON };               /* the notes */
enum { TB_PLAY = 1, TB_LOOP = 2, TB_SLIP = 4, TB_SYNC = 8, TB_MASTER = 16, TB_MT = 32, TB_QUANT = 64, TB_RANGE = 8 };   /* TK_STATE; the range from bit 8 */

/* ---- one record: 8 bytes ---- */
struct tc_rec { unsigned ms, v; };                     /* v: kind | deck << 5 | value << 8. Decks 3 and up: room for the mods' own decks */
#define TC_V(kind, deck, val) ((unsigned)(kind) | (unsigned)(deck) << 5 | ((unsigned)(val) & 0xffffffu) << 8)
static inline unsigned tc_kind(struct tc_rec r) { return r.v & 31; }
static inline unsigned tc_deck(struct tc_rec r) { return r.v >> 5 & 7; }
static inline unsigned tc_val(struct tc_rec r) { return r.v >> 8; }

/* ---- keys on their way from the key thread ---- */
#define TC_KEYS 512u                                   /* a power of 2 */
struct tc_ring { unsigned w, r, lost, most; struct { unsigned seq; struct tc_rec k; } s[TC_KEYS]; };
void tc_key_put(struct tc_ring *q, unsigned ms, unsigned id, unsigned ch, unsigned op);        /* any thread; never waits */
int  tc_key_get(struct tc_ring *q, unsigned until, struct tc_rec *out);                        /* the next key not later than until, or 0 */

/* ---- the records ---- */
#define TC_SPARE 4u                                    /* kept free for the last notes */
struct tc_store {
    struct tc_rec *r;
    unsigned n, cap, floor;                            /* below floor nothing changes: a save reads it */
    unsigned refused, thinned, turns;                  /* did not fit; passes over the places; passes over the turns */
    unsigned minute, in_minute, fullest;               /* most records in one minute */
};
int  tc_put(struct tc_store *s, unsigned ms, unsigned kind, unsigned deck, unsigned val);      /* in order of time. 0 = no room */
int  tc_note(struct tc_store *s, unsigned ms, unsigned what, unsigned val);
/* Makes room, once: places first, then turns. 0 = nothing left to thin out. Not while floor is set. */
int  tc_thin(struct tc_store *s, unsigned now);

/* ---- the songs ---- */
#define TC_PHRASES 64
struct tc_song {
    unsigned nr, bpm_x100, len_ms, id, file;
    uint8_t stick, key;                                /* 1, 2 = USB1, 2; 0 = unknown, 1..12 = 1A..12A, 13..24 = 1B..12B */
    unsigned phrases, phrase[TC_PHRASES];              /* start in ms | kind << 24 */
    char title[120], artist[120], name[128];
};
struct tc_songs { uint8_t *b; unsigned used, cap, full; };                                     /* one after the other: length (4), then a SONG chunk's content */
int  tc_song_put(struct tc_songs *g, const struct tc_song *s);                                 /* 0 = no room */
int  tc_utf8(char *s);                                 /* cuts half a letter off the end; the length */

/* ---- the file ---- */
unsigned tc_crc(unsigned crc, const void *p, size_t n);                                        /* as zlib's crc32: begin with 0 */
struct tc_head { unsigned session, ms, songs, lost, thinned, full; const char *versions; };
/* everything up to n records and used bytes of songs, through out (0 = written); 0 = all of it */
int  tc_file(int (*out)(void *ctx, const void *p, size_t n), void *ctx, const struct tc_store *s, unsigned n,
             const struct tc_songs *g, unsigned used, const struct tc_head *h);

/* ---- a knob or fader: when it is worth a record ---- */
#define TC_STEP    16                                  /* 1/64 of its way, in 1/1000 */
#define TC_REST    4                                   /* at rest: less than this is the knob trembling */
#define TC_KNOB_MS 100
#define TC_REST_MS 300
struct tc_knob { int have, val, last; unsigned wrote, moved; };                                /* val: written; last: seen */
int  tc_knob_feed(struct tc_knob *k, unsigned ms, int val);                                    /* call it also when nothing changed. 1 = write val */

#endif
