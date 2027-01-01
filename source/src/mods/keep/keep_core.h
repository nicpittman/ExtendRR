/* keep_core.h -- ExtendRR: a deck's song in memory, the copy and who may touch it when (keep.c is the module).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A song is kept in pieces of 64 KB, any of them: `at` says for each piece of the file where in the store it lies, 0 = not here. So a part
 * of a song is worth something, a song can grow and shrink, and memory goes back piece by piece. The store is one stretch of addresses for
 * all decks; memory stands behind a place of it only while a piece lies there.
 * A complete file may have a second deck as a borrower. The owner alone frees its pieces; `borrowers` keeps that owner and its
 * table unchanged until every borrower has gone. A borrower compares its own file first and never grows or shrinks the shared copy.
 *
 * Threads. None of them is the audio thread, which never comes here: it has 17 s of decoded sound.
 *   - The reader (ours, one) reads the stick into a buffer of its own and only then puts the piece in, if the song is still the
 *     same. It is the only one that waits for a stick. While it does it holds nothing but the file: `busy`.
 *   - The keeper (ours, one) takes songs in, says how much each may have, and gives memory back. It never waits for a stick.
 *   - The page thread of the player's stream comes through kp_read; there is one for each stream, and it has ended before the stream is
 *     deleted (kp_closed). `inside` = it copies out of the store now, 12 KB and nothing else: whoever takes a piece out clears `at` first,
 *     then waits for that. `looks` is the same for the reader, when it compares. `here` = it is somewhere in kp_read, perhaps waiting for a dead stick: the song keeps its place, and the page thread
 *     closes the player's FILE itself, on its way out. That it reads this stream now is known without a place, too (rd_in).
 *   - The player's own threads say that the stick goes (kp_gone, kp_leave) and that a stream is deleted (kp_closed). They wait for nothing
 *     but g_mx, which nobody holds for longer than a few words or an open() take. g_mx also keeps the stream itself alive while kp_gone works on it.
 */
#ifndef KEEP_CORE_H
#define KEEP_CORE_H
#include <stdint.h>

#define KP_SONGS 4                               /* two decks, and the songs before them that are on their way out */
#define KP_PIECE 65536u
#define KP_MOST  16384u                          /* pieces of one song: a file of 1 GB */
#ifndef KP_STORE
#define KP_STORE 2048u                           /* pieces for all songs together: 128 MB of addresses. How much memory that may be at most is the plan's (keep.c) */
#define KP_NEAR  24u                             /* ahead of what the player has read: this first, and all that a deck gets that stands. 1.5 MB, 8 s of WAV, and the player itself has 30 s more */
#define KP_BACK  48u                             /* behind it: 3 MB, the player reads so far back after a jump */
#define KP_ENOUGH 4u                             /* less than this ahead of what the player has read is not worth it */
#endif
#define KP_SMALL 1024u                           /* no song */
#define KP_PINS  8                               /* hot cues of a song that is not here as a whole */
#define KP_PATH  0x316                           /* the longest path the player opens, with its 0 */
enum kp_state { KP_NONE, KP_COPY, KP_WHOLE, KP_FAILED };
enum kp_why { KP_OK, KP_W_OPEN, KP_W_SIZE, KP_W_BIG, KP_W_DIFF, KP_W_OFF, KP_W_LEFT, KP_W_NEXT };

struct kp_song {
    uint32_t stream, page;                       /* the player's LocalInputStream, 0 = it has let go; the page stream around it, only for a careful look */
    int state, inside, looks, here, drop, gone;
    int busy, leave;                             /* the reader is at the stick for it; the stick goes, so nobody may */
    int used, deck, kind, why, fd;
    uint32_t size, pieces, held, cap; int all;   /* bytes, pieces; how many are here; how many may be; 1 = it goes for the whole song */
    struct kp_song *share; int borrowers, shared; /* a whole file: the owner has the bytes and borrower count; the borrower only points at it */
    uint32_t span, span0; long turn;             /* the page thread's: which pieces it has read in these 2 s and the 2 s before, first and last in one word */
    int slow; long again;                        /* the reader's: bad reads in a row; not before then */
    int seen;                                    /* all of it is here, its stick had gone, and the stick is in again with this very file. Nothing is read from it, the deck stays on our copy */
    int check;                                   /* the deck loaded the same song again and this copy is from before: 1 = the reader has not compared it with the file yet, -1 = it is not the same. Nobody gets a byte of it as long */
    uint32_t id;                                 /* keep.c's: the song's number in its stick's library, 0 = not known */
    int back, went, away; long got;                    /* its stick had gone and is in again: 1 = with this very file, -1 = with another one of that name. How often it went, and which of these times it was seen gone; the reader got a piece then */
    uint32_t pin[KP_PINS];                       /* the keeper's: pieces that come before what is far ahead, first and last in one word; 0 = none */
    uint32_t same, served, rescued;              /* the page thread's: bytes that were the same as the player's, given from here, given because the stick failed */
    uint32_t read_ms, worst_ms, wait_ms; long since, closed; int dry, over, told, woken; uint32_t wait_at; long wait_since;      /* dry: its stick is gone and the player wants what is not here; over: it has read the end of the song */
    int played, other; long began;               /* keep.c's */
    char path[KP_PATH];                          /* of its file, as the player opened it */
    uint16_t at[KP_MOST];
};
typedef int (*kp_stock)(void *stream, void *buf, int n);

/* ---- the keeper's ---- */
int  kp_open_store(void);                        /* 0 = the addresses are there */
/* A deck plays what the player itself has of a song we do not have, and its stick is gone: the player's FILE is closed, so that the stick is free. mark: kp_mark before the stream was looked up */
void kp_shut(int deck, unsigned mark, uint32_t stream);
unsigned kp_mark(void);                          /* ask before looking at the player's objects, and give it to kp_take */
struct kp_song *kp_find(uint32_t stream);        /* the place that has this stream, whatever became of it */
/* A place for a song the player has open. NULL = there is none, or the stream went meanwhile. Failed ones have a place too, so nobody tries twice */
struct kp_song *kp_take(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size);
/* 1 = this deck has a held copy for its own song coming back: that reuse comes before cross-deck sharing. */
int kp_again_waits(int deck, int kind, uint64_t size);
/* Another deck has this whole file: compare it, then use its pieces without copying them. */
struct kp_song *kp_share(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size);
/* The deck has loaded the very song again that it had (TRACK SEARCH back, LOAD): its copy was held (kp_hold), and goes on for the new stream. By its path, its size
 * and its stick, and then the reader compares it with the file (check), as for a stick that comes back. NULL = there is none: kp_take */
struct kp_song *kp_again(unsigned mark, uint32_t stream, int deck, int kind, uint64_t size);
extern int (*kp_hold)(struct kp_song *k);        /* asked by kp_sweep for a song its deck has let go of: 1 = the same one is on its way to that deck, so it stays a moment. NULL = never */
void kp_allow(struct kp_song *k, uint32_t pieces, int all);      /* so many; what is too much goes back at once, the least useful first */
uint32_t kp_needs(struct kp_song *k);            /* pieces: what a deck that stands should have */
uint32_t kp_rest(struct kp_song *k);             /* pieces: from there to the end of the song */
void kp_fail(struct kp_song *k, int why);        /* it is not kept any more; the player reads its stick as if we were not here. Not for one whose stick is gone, but for KP_W_NEXT */
void kp_forget(struct kp_song *k);               /* a failed one may be tried again */
struct kp_back { int deck, why; uint32_t pieces; long ms; };      /* a song whose memory has just gone back: how long after its deck let go of it */
int  kp_sweep(struct kp_back *b);                /* gives back what nobody uses any more. 1 = b holds one, call again */
uint32_t kp_held(void);                          /* pieces, all songs */
const char *kp_word(int why);

/* ---- the reader's ---- */
int  kp_wants(struct kp_song *k);                /* 0 = nothing; 1 = what it needs first; 2 = enough for a long loop, 8 MB on and 3 MB back; 3 = the rest; 4 = more of one
                                                  * that will never be here as a whole. One song after another would leave the
                                                  * second one with a few seconds as long as the first is copied: 14 to 20 s for a FLAC */
int  kp_piece(struct kp_song *k);                /* 1 = one more is here, 0 = whole now, 2 = nothing to do or no room, 3 = the stick did not answer, try later */
/* A song that plays on from memory: is its stick in again? By its name, there is nothing else left of it. So it is only believed when the size is
 * the same and the pieces we look at are, byte for byte: up to KP_LOOKS of those that are here. From then on we read that file again and the deck
 * goes on from our copy; the player itself never opens it. 1 = it is back, 0 = no, -1 = there is another song of that name.
 * Between the word that a stick goes and the moment it is unmounted its files are still there: opened now, one would keep it from going. So kp_away has
 * to have seen it gone first, 1 = it has. That one opens nothing */
#define KP_LOOKS 5
int  kp_away(struct kp_song *k);
int  kp_look_back(struct kp_song *k);            /* one that is whole gets `seen`, not `back`: nothing is read, and its file is closed again at once */

/* ---- the player's threads ---- */
extern int (*kp_hears)(int deck, uint32_t page);      /* asked by kp_go_on for a deck that plays from memory: 1 = its decoder sleeps, and hears of the next failed read when it is woken. NULL = nobody knows */
extern void (*kp_wake)(void);                    /* called when a song is over: there is memory to give back */
int  kp_read(uint32_t stream, void *buf, int n, kp_stock stock);
void kp_closed(uint32_t stream);                 /* before it is deleted */
struct kp_song *kp_of(int deck, int kind);       /* the song this deck has open from this stick (0 = any), kept or not */
int  kp_whole(struct kp_song *k);                /* 1 = every byte of it is here and was compared: it needs its stick for nothing */
int  kp_ready(int deck, int kind);               /* its stick may go. 1 = all is here to its end, 2 = a part, enough to go on for a while */
int  kp_gone(int deck, int kind, int anyway);    /* the stick goes: 1 = this song stays, and holds no file open on the stick any more. anyway: also with nothing of it here */
void kp_leave(int deck, int kind);               /* the stick goes and this song does not stay: the copy lets go of it at once */
int  kp_is_gone(int deck);
/* The player's page thread reads nothing any more after one read that came up short, until another song is loaded. For a song whose stick is
 * gone: when what the deck wants next is here, that is taken back, else dry is set. Asked by the keeper again and again */
int kp_go_on(struct kp_song *k, int how);                 /* 1 = its page thread reads, or does again now, and its decoder may be woken (kp_hears) */
uint32_t kp_end(struct kp_song *k);              /* the first piece from where the player reads that is not here; = pieces: all is */
int kp_here(struct kp_song *k, uint32_t from, uint32_t to);      /* bytes: 1 = all of that is here */

extern struct kp_song kp_songs[KP_SONGS];
#endif
