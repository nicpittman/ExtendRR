/* xd_int.h -- ExtendRR: the parts of the extra decks' engine. The outside is decks.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The way of the sound, the same code for every extra deck (an array, never a copy):
 *   xd_file.c    the whole file into memory, in small pieces ...
 *   xd_load.c    ... only while the real decks need nothing                                             (thread xrr_xd_read)
 *   xd_dec.c     MP3 / FLAC / WAV / AIFF from there (FLAC opens before the file ends; xd_rate.c: 48 kHz brought to 44.1) ...
 *   xd_load.c    ... into the window, 11.9 s of sound around the place                                  (thread xrr_xd_dec)
 *   xd_tempo.c   blocks of 64 frames from the window: with Master Tempo by the player's own tempo engine, once more;
 *                without it xd_vary.c, which costs much less
 *   xd_engine.c  about 0.1 s of such blocks ahead in a ring, and the commands                            (thread xrr_xd)
 *   xd_hop.c     jumps and loops: which frame of the song the tempo engine gets for each frame it asks for
 *   xd_hand.c    the same while the wheel leads: fewer ahead, any speed, both ways
 *   xd_hold.c    the emergency loop: the last bars that were heard once more, instead of the ring         (audio thread)
 *   xd_mix.c     a block out of the ring, EQ and volume                                                  (audio thread)
 *   xd_out.c     into the headphones, or into the place of deck 1 or 2                                   (audio thread)
 * So the audio thread only copies, filters and adds. Whatever takes long is made ahead at a priority below
 * everything the real decks do, and if it comes too late the extra deck is silent for a block, never a real one.
 */
#ifndef XD_INT_H
#define XD_INT_H
#include "../../core/xrr.h"
#include "../../platform/aac.h"
#include "../../core/pairbq.h"
#include "decks.h"
#include "xd_look.h"
#include "xd_read.h"
#include "xd_hop.h"

/* ---- xd_tempo.c ---- */
struct xd_self { uint32_t us; int there; };       /* a worker's own notes, zero at first (xd_power.c) */
struct xd_tempo {
    uint32_t mgr;                                /* dsp::TimeStretchManager, kept for good once made */
    uint32_t obj[4];                             /* what it takes for a reader: vtable, xd_tempo */
    int (*read)(void *who, int32_t from, xd_f2 *out, int n); int (*length)(void *who); void *who;
    int32_t pos;                                 /* the next block starts here */
    uint32_t frac;                               /* ... and so much of a frame later, of 2^32 (xd_vary.c) */
    float speed; int mt;                         /* as it is set now */
    int hurry;                                   /* the ring is nearly empty: do not wait for Master Tempo's worker, better the plain way than nothing */
    int plain, fresh; long waits;                /* blocks made the plain way since it began; the next one begins anew because we want it; since when we wait for the worker */
    int stale;                                   /* what waits is still of the sound before: the worker has not begun yet */
    uint32_t anew;                               /* how often Master Tempo began anew by itself: for the log */
    pthread_t owner; volatile int worker_known; struct xd_self worker;
};
int  xd_tempo_known(void);                       /* 1 = the player's code is the known one */
int  xd_tempo_make(struct xd_tempo *t);          /* once; the thread that calls run() */
void xd_tempo_new_song(struct xd_tempo *t);
void xd_tempo_set(struct xd_tempo *t, float speed, int mt);
int  xd_tempo_run(struct xd_tempo *t, xd_f2 *out);           /* one block: 1 = made, 0 = Master Tempo's worker is not that far yet */
int  xd_tempo_waiting(uint32_t mgr);             /* frames Master Tempo has made ahead, of any deck; -1 = not on, or cannot tell */

/* ---- xd_vary.c: another tempo, and the pitch goes with it ---- */
void xd_vary_make(void);
void xd_vary_run(struct xd_tempo *t, xd_f2 *out);
void xd_vary_way(struct xd_tempo *t, xd_f2 *out, float v0, float v1);     /* one block whose speed goes evenly from v0 to v1, forwards or backwards, XD_FASTEST at most */

/* ---- xd_power.c: what it costs. The worker says so itself, now and then ---- */

enum { XD_C_READ, XD_C_DECODE, XD_C_AHEAD, XD_C_TEMPO, XD_C_AUDIO, XD_COSTS };         /* xd_power.cost */
void xd_power_mine(int which, struct xd_self *me);           /* the calling worker: its processor time so far; the first time it goes to XD_CORE. Not the audio thread */
void xd_power_audio(uint32_t us);                /* the audio thread's part */

/* ---- xd_mix.c ---- */
struct xd_eq {                                   /* bass shelf, mid bell, high shelf; a band at 1 is not in the way at all */
    volatile float want[3][5]; volatile unsigned set;        /* the filters asked for; `set` is odd while they change */
    unsigned seen; float to[3][5], c[3][5], z[3][4]; int on[3];          /* audio thread */
    float by[3]; int iso;                        /* asked for: the gains less 1; 1 = as the player's ISOLATOR: three bands, split and added again, each down to silence */
    float now[3], mix; xrr_pairbq s[9];          /* audio thread: the gains less 1 now; how much of the sound is the isolator's, 0 .. 1 */
};
void xd_eq_set(struct xd_eq *e, const float gain[3]);        /* any one thread but the audio thread */
void xd_eq_run(struct xd_eq *e, xd_f2 *x);       /* one block. Audio thread, as the rest */
void xd_gain_run(float *now, float want, xd_f2 *x);          /* one block, from *now to want without a step */
float xd_peak(const xd_f2 *x);
void xd_bound(xd_f2 *x);                         /* one block: nothing above 2 or below -2 */

/* ---- one extra deck ---- */
#define XD_WIN   (1u << 19)                      /* frames of the window: 11.9 s, 4.2 MB */
#define XD_BACK  (3u * XD_RATE)                  /* of them kept behind the place, for a jump back */
#define XD_AHEAD 96u                             /* blocks made ahead: 139 ms */
struct xd_block { xd_f2 s[XD_BLOCK]; int32_t pos, next; uint32_t turn; int32_t v; uint32_t frac; int plain; };         /* frames of the song: its first, the one after it; of the line (xd_hop.c), and whether it can be made again */

/* ---- xd_hop_grid.c ---- */
struct xd_grid { uint32_t n; double *at; double one; };      /* the beats as frames; without them one beat's length by the BPM, 0 = unknown */
int    xd_grid_make(struct xd_grid *g, const struct bm_beat *b, uint32_t n);
double xd_grid_beat(const struct xd_grid *g, double frame);
double xd_grid_frame(const struct xd_grid *g, double beat);

/* ---- xd_hop.c. All of it under the deck's lock (xd_hop_lock), but for what is said to be the decoder's ---- */
#define XD_FADE   256                            /* frames, 5.8 ms: the old sound goes over into the new one before a joint */
#define XD_LOOKS  8448                           /* so far back the tempo engine looks (NEEDS_BEFORE), and a bit */
#define XD_STAYS  16896                          /* so long after a joint the window stays before it */
#define XD_LAND   65536                          /* frames of a landing, 1.49 s, 512 KB; XD_LOOKS of them lie before the place */
#define XD_LANDS  (XD_CUES + 5)                  /* one for each hot cue, the others for jumps and loops */
#define XD_PIECES 16
#define XD_HOP_MORE (2u * XD_RATE)              /* decoded after a loop's end, for the way out of it */
enum { XD_LAND_READY = 2 };                      /* xd_land.st, the others: xd_hop.c */
struct xd_land { xd_f2 *s; int32_t at, n; int st; };         /* frames at .. at + n of the song; s stays once it is there */
struct xd_piece { int32_t v, r, in, out; int8_t to, back, cue; };        /* from the line's v on it is the song's r; out > in: round and round. to, back: the landings at r and in, -1 = none is needed */
struct xd_plan {                                 /* asked for, not in the line yet */
    int on, jump;                                /* jump: to r, at first + any number of `every` (0 = as soon as it can be). Else the line goes on so that its v is the song's r */
    int32_t v, r, in, out; double first, every;
    int8_t to, back, cue, slip;                  /* slip: out of a loop; where r cannot be had it goes on from the loop */
};
struct xd_hop {
    struct xd_grid g; struct xd_cue c[XD_CUES]; int cues_new;
    int np; struct xd_piece p[XD_PIECES]; struct xd_plan plan;
    int32_t read_to;                             /* everything before this frame of the line was read, by whoever */
    int hopped;                                  /* since the last new place: the line's end is not the song's */
    int set; int32_t set_in, last_in, last_out;          /* LOOP IN was pressed: there; the last loop, for RELOOP */
    int32_t slip_v, slip_r;                      /* the line's frame and the song's when this loop was asked for: without it the song would have gone on from there */
    uint32_t jumps, failed;
    struct xd_land land[XD_LANDS]; int fills;    /* fills: the decoder's */
    volatile int32_t lim;                        /* a loop fits into the window: nothing after this has to be decoded, as long as the place is in it; 0 = there is none */
    volatile uint32_t urgent;                    /* one bit for each landing somebody waits for */
    /* Two read-side scratch buffers, protected by this deck's line lock.
     * A joint keeps its outgoing and incoming PCM separate. */
    xd_f2 stm_source[2][16384];
    xd_f2 fade[XD_FADE];
};
/* ---- xd_hand.c: the wheel leads (xd_wheel, decks.h) ---- */
#define XD_FASTEST 8.f                           /* times the song's own speed: as fast as the player takes a wheel */
#define XD_HAND_FADE 4                           /* blocks */
struct xd_hand {
    volatile uint32_t ask;                       /* the order, all in one word: 1 = it leads, in so many ms, to that speed */
    volatile int on;                             /* the thread that works ahead: it leads; it is over and the ring fills up again */
    volatile uint32_t rough;                     /* the audio thread: blocks that were not there meanwhile */
    uint32_t few, seen; float v; int fade; xd_f2 was[XD_HAND_FADE][XD_BLOCK];
    uint32_t back_at, back_n, back_has;          /* the decoder: the piece before the window that it is making, 0 = none */
};
/* ---- xd_hold.c: the emergency loop (xd_hold, decks.h) ---- */
struct xd_kept { int16_t s[XD_BLOCK][2]; int32_t pos, tempo, loud; };    /* a block as it was heard, 32768 = 1, or 2 if it is loud: Master Tempo goes over 1; its first frame of the song; the tempo then, without the bend */
#define XD_KEPT_MOST 32768u                      /* blocks: 47.5 s, 8.3 MB of addresses. How many are taken: xd_hold_room */
struct xd_hold {
    struct xd_kept *s; volatile uint32_t there, room, took;  /* blocks that are taken; that are to be used; the audio thread keeps to that */
    /* the order: written before ask goes on, and not again before the audio thread has taken it */
    double len; int beats, known;                /* blocks; how many beats that is; the song's own, or half seconds because it has none */
    volatile uint32_t ask, taken; volatile int on, want;     /* want: enum xd_hold_way */
    /* the audio thread */
    volatile uint32_t nb, has, rounds;           /* the next block's number; how many before it follow each other; the round that is heard, from 1 on */
    uint32_t had, have; xd_f2 last;              /* room and has, as it goes by them; the last frame that was heard */
    int runs, fade, out_n, sure, leaves, go;     /* it loops; blocks of the way in, of the way out at once; the end of this round is decided; 1 = out at its end, 2 = at once, 3 = at its end with another tempo; the place is chosen */
    uint32_t at, frac, this, next, was_all, turn, go_at, go_round; int32_t r;             /* the frame of the round, and so much of one, of 2^32; blocks of this round and the next, frames of the last; r: the song goes on from here */
    /* out at once: the audio thread says from which place, the thread that works ahead says which turn has it */
    volatile uint32_t go_n, went, go_turn; int32_t go_pos;
};
struct xd_deck; struct xd_block;
void xd_hold_room(struct xd_deck *k, uint32_t bpm_x100, int left_mb);
uint32_t xd_hold_give_back(struct xd_deck *k);
void xd_hold_clear(struct xd_deck *k);
void xd_hold_ahead(struct xd_deck *k);
void xd_hold_keep(struct xd_deck *k, const struct xd_block *b, int anew);
int  xd_hold_take(struct xd_deck *k, uint32_t *out, uint32_t in, uint32_t turn, int there);
void xd_new_place(struct xd_deck *k, int32_t pos);           /* (xd_engine.c) the thread that works ahead: the ring begins anew there */
enum xd_phase { XD_P_NONE, XD_P_CLOSE, XD_P_CLOSED, XD_P_FILL };         /* who may touch the file: reader, decoder, reader, both */
struct xd_deck {
    struct xd_info i;                            /* g_m: what the commands say, and the song's texts */
    char path[512]; volatile int want;           /* g_m: a song to load (1), to let go of (2) */
    volatile int opens;                                /* g_m: that song is taken on, and `phase` does not say so yet: its file is being opened, which takes as long as the stick does */
    volatile int why;                            /* what went wrong with this song */
    volatile int left;                           /* USB STOP: its stick wants to go. Nothing more is read of it, and its file is closed (xd_stick_goes) */

    volatile int phase; struct xd_file f; struct xd_dec d;                   /* xd_load.c */
    /* Fixed channel: the reader and decoder may use it only while phase is FILL. */
    struct xd_feed feed;
    int partial_flac;                            /* decoder publishes whether the advertised end can be trusted */
    volatile uint32_t song;                      /* another number for every song that can be played; 0 = none */
    volatile uint32_t len;                       /* its frames; 0 = not known yet */
    volatile uint32_t wait_ms;                   /* it had something to read, but a real deck needed the stick */
    volatile int hungry;                         /* the decoder waits for more of the file */
    const char *volatile format;                 /* "FLAC" and so on, set once the song is open; NULL = none */
    volatile long t0; volatile uint32_t ready_ms;         /* from LOAD to the first block that can be heard */
    xd_f2 *win; volatile uint32_t from, to, shift;           /* frames from .. to are in it; shift: counts the jumps of the window */

    struct xd_tempo t; volatile uint32_t t_song;          /* xd_engine.c, the thread that works ahead */
    volatile int32_t place;                      /* it is here: the window follows */
    volatile int32_t go; volatile uint32_t go_n, went;              /* a jump: where to, how many so far, how many done */
    long went_ms; int hurries;                   /* when the last one was done; it came right after another: SEARCH held, the jog wheel */
    volatile int32_t tempo, bend; volatile int mt;
    struct xd_block *ring; volatile uint32_t in, out, turn;  /* blocks of an older turn are thrown away */
    struct xd_hop h;                             /* xd_hop.c */
    struct xd_hand w;                            /* xd_hand.c */
    struct xd_hold hold;                         /* xd_hold.c */

    volatile int made_all;                       /* the song's last block is in the ring */
    volatile int play, runs; volatile float vol, peak; float gain;           /* the audio thread */
    struct xd_eq eq; volatile int32_t heard, heard_next, heard_v; volatile uint32_t heard_turn; volatile int ended;
    uint32_t start, opened, missed;              /* the audio thread: the turn it starts, the turn that was heard with its volume up, blocks missing before that */

    volatile int where;                          /* enum xd_out bits asked for */
    xd_f2 now[XD_BLOCK]; int sounds;             /* the audio thread: this round's block, zeros when there is none */
    volatile int cue;                            /* xd_out.c: CUE of the channel it is in is on */
    volatile float fader; volatile int squeezed; /* xd_join.c: of its own channel; the least reduction since the last look, of 1000 */
};
extern struct xd_deck xd_deck[XD_MAX];
extern pthread_mutex_t xd_m;                     /* never held for longer than a copy */
extern volatile unsigned xd_run;                 /* 0 = let go of everything; else this run's number */
extern volatile int xd_threads;                  /* how many are still there */
void xd_dec_end(struct xd_deck *k);              /* reader thread: no more bytes, or this decoder is to close */
long xd_us(void);           /* the same in 32 bits: it begins again after 35.8 minutes and then every 71.6. Only for (uint32_t)(later - before) */

/* ---- xd_load.c ---- */
void *xd_read_thread(void *run);
void *xd_dec_thread(void *run);
int  xd_win_read(void *deck, int32_t from, xd_f2 *out, int n);           /* any thread; what is not there is silence */
void xd_stems_segment(struct xd_deck *k, int32_t from, xd_f2 *out, int n); /* playback only; weak stems4 provider */
int  xd_stems_plain(struct xd_deck *k, int32_t from, xd_f2 *out, int n);
void xd_stems_begin(struct xd_deck *k);           /* reader identity, while the line lock is held */
void xd_stems_end(void);                           /* plain read is done: later decoder/analysis reads are not playback */
int  xd_win_has(const struct xd_deck *k, int32_t from, int32_t to);      /* 1 = all of it, or the song begins or ends in it */
static inline int xd_win_low(const struct xd_deck *k, uint32_t place) { return (place > XD_LOOKS ? place - XD_LOOKS : 0) < k->from; }       /* the window begins too late for this place: what the tempo engine looks back is not in it, and never comes */

/* ---- xd_hop.c: for xd_hop_ask.c, xd_engine.c and xd_load.c ---- */
void xd_hop_lock_by(struct xd_deck *k, const char *who);
#define xd_hop_lock(k) xd_hop_lock_by(k, __func__)
uint32_t xd_hop_waited(const char **by);         /* us the one that works ahead waited for it since the last call, and who had it. That thread asks */
void xd_hop_unlock(struct xd_deck *k);
struct xd_deck *xd_hop_deck(int x);              /* (xd_engine.c) NULL = it is not there */
int32_t xd_hop_wrap(int32_t r, int32_t in, int32_t out);
int32_t xd_hop_was(const struct xd_hop *h, int32_t v);       /* the song's frame at the line's v. The lock is held */
/* these take the lock themselves; the thread that works ahead, and Master Tempo's worker */
int32_t xd_hop_at(struct xd_deck *k, int32_t v);
int32_t xd_hop_place(struct xd_deck *k, int32_t v);          /* where the window has to be for that */
int  xd_hop_length(void *deck);
int  xd_hop_read(void *deck, int32_t v, xd_f2 *out, int n);
int  xd_hop_has(struct xd_deck *k, int32_t from, int32_t to);
int  xd_hop_step(struct xd_deck *k);
void xd_hop_new_place(struct xd_deck *k);
void xd_hop_gone(struct xd_deck *k);
void xd_hop_forget(struct xd_deck *k, uint32_t bpm_x100);    /* any thread */
void xd_hop_clear(struct xd_deck *k);
int  xd_hop_give_back(struct xd_deck *k);        /* bytes. The reader's thread, while there is no song: nobody has a landing then */
/* the decoder's thread */
int  xd_land_fill(struct xd_deck *k, int32_t place);
uint32_t xd_land_take(struct xd_deck *k, uint32_t at);

/* ---- xd_hand.c, for xd_engine.c: the thread that works ahead ---- */
int      xd_hand_wants(const struct xd_deck *k);
unsigned xd_hand_ahead(struct xd_deck *k);
int      xd_hand_fills(struct xd_deck *k);
float    xd_hand_loud(float v);

/* ---- xd_out.c ---- */
void xd_round(void);                             /* audio thread: this round's blocks, taken once */
void xd_round_over(void);
void xd_take_all(void);                          /* (xd_engine.c) */

/* Automix keeps a hook of its own in the channels' update once it was used (automix/fade.c), and can only put it in while the
 * player's is there. So it goes in first, ours on top of it, and it stays there. xrr_fade_hook() says which one it is; without that
 * call the place of a deck is refused once Automix was used, and Automix while we have a place. The crossfader needs none of this */
extern uintptr_t xrr_fade_hook(void) __attribute__((weak));
extern int xrr_fade_init(void) __attribute__((weak));

/* ---- xd_join.c ---- */
int  xd_join(void *master, xd_f2 *own);          /* audio thread, before and after the master's update */
void xd_join_back(void *master, const xd_f2 *own);
int  xd_join_heard(void);                        /* 0 = nobody is in the master, nor fading out of it. Any thread */

/* ---- xd_engine.c ---- */
#endif
