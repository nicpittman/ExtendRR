/* deckc_int.h -- ExtendRR, deck C: what its parts share. See deckc.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECKC_INT_H
#define XRR_DECKC_INT_H
#include "../../core/xrr.h"
#include "../decks/decks.h"
#include "dc_core.h"
#include "dc_eq.h"
#include "dc_give.h"
#include "dc_hands.h"
#include "../../ask/dc_line.h"
#include "dc_own.h"
#include "dc_syrule.h"
#include "../../ask/dc_sign.h"
void dc_obey(unsigned n) __attribute__((weak));      /* dc_obey.c: off is silent, also while its poll stands. In deckc_thread(), after step(n) */
#include "dc_song.h"
#include "dc_sync.h"
#include "dc_teach.h"
#include "dc_wheel.h"
#include "dc_ladder.h"

enum dc_mt { DC_MT_AUTO, DC_MT_ON, DC_MT_OFF };
enum dc_fader { DC_F_LEFT, DC_F_RIGHT, DC_F_EMPTY, DC_F_ONE, DC_F_KNOBS };       /* mix: the crossfader, silent at this end; an empty deck's fader; FADER 1 while the hands are on it; MIC EQ HI, as delivered (dc_own.h) */
/* Deck 3 and deck 4 are two of these with the same rules; n says which: 0 = deck 3 on the left side, 1 = deck 4 on the right one, and the same number in the engine */
struct deckc {
    int             n;
    struct dc       h;                   /* the hands and the place */
    struct dc_in    in;
    struct dc_sync  s;                   /* the timing ... */
    struct dc_look  l;
    struct bm_grid  g; int beats;        /* ... and its song's beats */
    int ref; uint32_t ref_song;          /* the deck it is in time with, -1 = none */
    struct xd_info  x;
    struct dc_wheel wheel;               /* the hand on the record (dc_turn.c) */
    struct dc_song  pick, song;          /* picked and not loaded yet; on deck C */
    int32_t  cue, from; int held, mt_wish;           /* the cue point; where PLAY started it; CUE is held on it and it plays */
    long     key_at;                     /* the last key for deck C: over the player's list its line shows for a moment */
    char     halted[52]; long halted_at;     /* the guard stopped its song, it stays on: why. PLAY starts it again */
    struct dc_busy {                     /* dc_busy.c: too much at once */
        uint8_t loops, warned, seen, short_of;       /* in the emergency loop: 1, 2 = its last round; 1 + DL_POWER or DL_MEMORY: the warning names it; the loop was there; it only waits for room on the processor */
        int beats, rounds, brings, n; long since, no_at, hand_at; char why[52]; const char *end;       /* of the loop; what the deck cost before it, thousandths; commands that wait; since when; it had no loop; a hand wants the song back */
        struct dc_cmd wait[4];
    } busy;
    long     asked_at;                   /* LOAD, until the song is ready: for the log */
    int      set; int32_t by_hand;           /* its tempo was set while it stands, for the deck that plays; what it had before */
    int      own; long in_at, play_at, cue_at; uint8_t known; int next; long next_at;        /* enum dc_syoff: SYNC is off, its tempo is the DJ's own; it was in sync then; the deck that became the MASTER, since when, */
    uint32_t next_song;                  /* with this song */
    volatile int side;                   /* h.side, for a look without the lock */
    struct dc_eq    eq;                  /* MIC EQ LOW and HI */
    struct dc_hands st; struct desk_ctl back[LH_N]; int16_t trims[2]; long moved_at;          /* when a hand last moved one of them. Its side's fader and knobs, and what it has from them; those of deck 1 that wait for the hand; where they all stand, 0 .. 1000, -1 = not known; the TRIM of decks 1 and 2 */
    float    loud, trim, eq_was[3];      /* what it was told to play at, times its TRIM; the EQ the engine has */
    struct hd_cue full;                  /* its headphones CUE goes off by itself near full volume (dc_heard.h) */
    struct dc_cross xf; int phones, place, sent;             /* the crossfader; its headphones CUE is on; the place in the mixer it asked for, XD_DECK1, 2; where the sound was last sent */
    int      knob[2], picks;             /* where MIC EQ LOW, HI are, 0 .. 1000, -1 = not moved yet; DC_EQ_* that do nothing yet, -1 MIC is on, -2 they do something else */
    int      new_song;                   /* its bass has to be set */
    long     give_at; int give_to; unsigned give_n;          /* hold SYNC in a loop: out of it first; since when, and for which deck */
    int      vol;                        /* what the room would hear of it by the crossfader alone, 0 .. 1000 */
    struct teach_run teach; struct dc_cross txf; volatile int teach_over; int teach_xf, teach_pct;          /* "Show me how", deck 3's; its crossfader, which goes nowhere; 1 = left, 2 = all steps done */
    struct { volatile int how; int todo, over; struct dc_song song; } hear;       /* the deck test's last step, deck 3's, see deckc.h */
    int squeezed; uint32_t asked; int32_t ready_was; uint8_t was; unsigned was_gen; long beside, sy_at, fade_at; int fade_ms;          /* crossfader(); follow_master(): the song for which the line has said it; stands_ready(); step(): a song can fail so fast that nobody saw it load; dc_show.c: off the beat since; the guard fades it out: since when, and how long that takes, 0 = it does not */
};
/* What there is once for both, and the lock of all of it: never held for longer than a few small reads. The key thread waits for it */
struct dc_shared {
    pthread_mutex_t m;
    volatile long out_at;                /* the setting went to OFF: since then what the room hears is faded out (deckc.c, ends). 0 = no */
    volatile int ours;                   /* so many of them run: 1, or 2 with 4 decks */
    volatile int four;                   /* 4 decks are chosen */
    volatile int used;           /* Deck 3 or 4 has had a song since power-on: xrr_deckc_used() */
    const char *volatile no_four; volatile long no_four_at;  /* they are, and the fourth cannot come: why, and since when. NULL = nothing is in the way */
    volatile int last, act;              /* which of ours had the last key; the player's own deck in hand, 0, 1 */
    struct dc_room  room[2];             /* decks 1 and 2 */
    long     awake;                      /* the player was told that somebody is here */
    int      mixing, level;              /* the headphones' knobs, 0 .. 1000 */
    char     stopped[52]; volatile long stopped_at;          /* it goes off by itself: why */
    struct { volatile int on; int n, after; struct dc_song song; long at; } wish;   /* the song that switched it on: SHIFT + LOAD in our list; n: for which deck; after: not before the other one is empty, its song made room */
    volatile int ever; volatile long off_at;     /* it was on since power-on; SHIFT + LOAD was pressed while it is off */
    volatile int measured;               /* seconds of the processor since it was switched on */
    volatile int sy_player;              /* deckc_sync: SYNC is a switch, as on decks 1 and 2 (dc_syrule.h) */
    volatile int cueoff, fader, hand, vinyl_both;        /* the settings deckc_cueoff; enum dc_fader; enum dc_hand; deckc_vinyl: with 4 decks VINYL changes both sides */
    struct own_vol own_vol[DECKS_MOST - 2];      /* MIC EQ HI, LOW as the volume of decks 3 and 4 */
    volatile int mixer, page; volatile long page_at;         /* the mixer is wanted (DECK 1/2 held); what really lies over the whole screen at this moment, enum dc_page, and since when: wanted is not seen */
};
extern struct dc_shared DS;
int  dk_wish(const struct dc_song *s, int n);     /* the song waits for deck 3 + n to wake. 0 = the other one's waits already */
int  dk_wakes(int n);                            /* 1 = a song is picked for deck 3 + n, and the deck still wakes. With the lock */
extern struct deckc dc_decks[DC_OURS];
/* D is the deck in work. dc_lock(n) says which, and it is deck 3 again when the lock is let go: whoever has not got the lock names the deck himself, D3 or
 * dc_decks[n], and reads only what is volatile there */
extern struct deckc *dc_in_work;
#define D  (*dc_in_work)
#define D3 dc_decks[0]
static inline void dc_lock(int n) { pthread_mutex_lock(&DS.m); dc_in_work = &dc_decks[n]; }
static inline void dc_unlock(void) { dc_in_work = &dc_decks[0]; pthread_mutex_unlock(&DS.m); }
static inline int dc_of_side(int s) { return DS.ours > 1 ? s : 0; }              /* the one of ours that this side's buttons can work: with 3 decks it is deck 3 for both */
#define VOL3 (&DS.own_vol[D.n])          /* the knob that is its volume */
enum dc_page { DC_PAGE_NONE, DC_PAGE_MIXER, DC_PAGE_TEACH };

/* ---- deckc.c ---- */
int  dc_mode_now(void);                  /* enum dc_mode, DC_OFF also while it goes away. Any thread */
int  dc_deck_next(int d);                /* DECK 1/2 with 4 decks: the one after deck d, 1 .. 4, of those on the screens */
int  dc_is_shown(int x);                 /* 1 = that one of ours, 0 or 1, is on the screens: only then its side may be taken. Any thread */
void dk_asked(void);                     /* a LOAD or the menu asks for one of ours: it does not fall asleep now. Any thread */
const char *dc_wake(const struct dc_song *s, int side);  /* it is off: switch it on for this song, on MIX: silent until its fader was down once. NULL = it comes, else why not. The menu's thread */
/* the same, with the lock, on the thread that keeps it in time */
void dc_stand(int32_t pos, int move);    /* it stops; move: and stands there */
void dc_answer(int why, int n);          /* the line says so (enum dc_why) */
int  dc_load_song(void);                 /* the song in D.pick. 0 = it comes */
/* ---- dc_cue.c ---- */
#define DC_BESIDE_MS 2000                /* off the beat for so long before the line and the light of SYNC say it */
#define DC_CUE_NEAR (2 * XD_BLOCK)       /* so near its cue point it stands on it */
void dc_cue_new(void);                   /* a song was asked for */
void dc_cue_look(void);                  /* every 10 ms: AUTO CUE */
void dc_search_run(void);                /* every 10 ms: SEARCH is held */
int32_t dc_cue_begin(void);              /* where the song begins for TRACK SEARCH: at 0:00, or where AUTO CUE put it */
int  dc_cue_do(int op, int32_t v);       /* 1 = that was one of its commands */
int  dc_cue_is(int32_t *begin);          /* 1 = AUTO CUE has not been at the song yet; begin: as dc_cue_begin() */
void dc_cue_back(int32_t cue, int32_t begin);            /* a song that was here before: its cue point, and no AUTO CUE */
/* ---- dc_back.c: its song is there again after all mods were off ---- */
void dc_back_keep(int test);             /* the poll thread, before deck 3 goes away with its setting on; test: a test takes it. The others with the lock */
void dc_back_look(void);                 /* every 10 ms */
void dc_back_drop(void);                 /* nothing comes back */
void dc_back_load(void);                 /* another song is loaded: by the DJ, or by the deck test */
int  dc_back_waits(void);                /* a song is still to come back */
/* ---- dc_left.c: the left side's fader, knobs and headphones CUE ---- */
int  dc_left_in(void);                   /* the poll thread, before deck 3 comes; 0 = they can go with the hands */
void dc_left_look(void);                 /* every 10 ms */
void dc_left_sound(void);                /* its EQ and TRIM, from there and from MIC EQ */
int  dc_left_can(void);                  /* they go with the hands, as it is set now */
int  dc_knobs_in(void);                  /* the poll thread: 0 = MIC EQ HI and LOW can be read */
void dc_left_off(void);                  /* with the lock: switched off, and once more when that thread is gone. Nothing changes in the sound */
void dc_left_off_four(void);             /* the poll thread: deck 4 goes, the light on its side is the player's again */
void dc_loud(float v);                   /* instead of xd_volume(): its TRIM is in it */
/* ---- dc_heard.c: what the room hears of the left side's two decks ---- */
void dc_heard_look(void);                /* every 10 ms, after the volumes */
/* ---- dc_busy.c: too much at once. The deck in work, with the lock ---- */
int  dc_busy_loop(const char *why, int brings);          /* 0 = it goes into the emergency loop */
int  dc_busy_cannot(void);               /* it has none to go into now */
void dc_busy_ends(int at_end);           /* it goes on at the end of this round; 0: no, it stays */
int  dc_busy_key(const struct dc_cmd *c);                /* 1 = this one waits until the song is back */
void dc_busy_hand(void);                 /* a hand on the wheel */
int  dc_busy_look(struct dc_cmd *c);     /* every 10 ms. 1 = c waited and can be done now */
int  dc_busy_words(char *o, unsigned n); /* 0 = nothing, 1 = calm, 2 = a warning */
void dc_busy_new(void);
/* ---- dc_keys.c ---- */
int  dc_keys_in(void);                   /* takes its place before the other mods' keys, once; 0 = done */
/* ---- dc_hop.c: hot cues, beat jump and loops; the thread that keeps it in time, with the lock ---- */
int  dc_hop_there(void);                 /* the engine has them */
void dc_hop_look(void);
int  dc_hop_loop(int32_t *in, int32_t *out);             /* 1 = it loops, from .. to, frames */
int  dc_hop_do(int op, int32_t v, int32_t *from);
enum { DC_METER_NOT = -100 };
int  dc_meter_db(float peak);
void dc_meter_lend(volatile int32_t *rec, int after);                         /* before and after the player looks */
void dc_meter_look(int ours);           /* dc_meter.c: the channel's level lights */
void dc_meter_in(void);
int32_t dc_hop_here(int snap);            /* where a cue set now goes: with QUANTIZE (dc_room_snap) on the beat, also while it is paused. -1 = no song */
int  dc_hop_begin(int32_t to);           /* by whole bars back to there: 1 = it comes, 0 = it is there already, -1 = no beats */
int  dc_hop_colour(int cue);             /* 0 = its song has no such hot cue, 1 = it has, else its colour too */
/* ---- dc_turn.c: the jog wheel. All of it with the lock ---- */
enum { DC_TURN_NOT, DC_TURN_LEADS, DC_TURN_OVER };
void dc_turn_new(void);                  /* deck 3 goes on */
void dc_turn_touch(int down);            /* the key thread: a hand on the top, or gone */
int32_t dc_turn(float speed, int64_t us);                /* the key thread: a step of the wheel, so long after the one before. -> for DC_C_JOG: us of the song, to nudge it or, while it stands, to search; 0 = none */
int  dc_turn_hand(void);                 /* a hand is on it, or it was thrown and still turns */
int  dc_turn_look(unsigned n);           /* every 10 ms. LEADS: nothing else keeps it in time now; OVER: just this moment it runs by itself again */
/* ---- dc_led.c: the lights of the pads ---- */
void dc_led_look(void);                  /* the thread that keeps it in time, with the lock */
void dc_led_show(void *player, void *ls);        /* one round of the player's lights, after everyone else's */
void dc_led_poll(int up);                /* the poll thread; up = deck 3 is on */
/* ---- dc_move.c: its song goes on on a real deck. Called with the lock held, but its own thread never takes it ---- */
enum { DC_G_OK, DC_G_BUSY, DC_G_NOT_HERE, DC_G_RANGE };
int  dc_move_begin(int deck, int kind, uint32_t id, int32_t tempo);      /* RANGE: that deck's tempo range is too small for it. Nothing was changed */
void dc_move_off(void);                  /* called off; deck C plays on */
int  dc_move_busy(void);                 /* this deck's song is on its way */
int  dc_move_any(void);                  /* somebody's is. Any thread */
int  dc_move_share(void);                /* so much of deck C is left in the room, of 1000 */
int  dc_move_unheard(void);              /* done, and the room heard nothing of it: that deck's fader is still down */
int  dc_move_now(int *deck, int *why);   /* enum gv_state */
void dc_move_seen(void);                 /* over and said */
/* ---- dc_show.c: the thread that keeps it in time, and the poll thread once that is gone ---- */
void dc_show(long now);
void dc_show_off(void);
int dc_covered(void);                            /* another mod's box or line is up: a page of ours cannot be seen */
void dc_names(void);                     /* the poll thread: the titles of decks 1 and 2, for the mixer */
int  xrr_deck3_shown(void) __attribute__((weak)); /* dc_scene.c: it is in CDJ View's picture, or on VJ View's strip or decks */

/* only with the whole menu, CDJ View, or a list */
struct cdjv_guest;
extern int  xrr_page_open(void) __attribute__((weak));
extern int  xrr_automix_deck(int deck) __attribute__((weak));     /* ../automix: it still uses this deck */
extern int  xrr_menu_list_open(void) __attribute__((weak));
extern int  xrr_cfg_set(const char *key, const char *val) __attribute__((weak));
extern int  xrr_cdjview_lent(void) __attribute__((weak));
extern int  xrr_cdjview_shows_any(void) __attribute__((weak));
extern int  xrr_cdjview_info(int *mode) __attribute__((weak));
extern int  xrr_cdjview_foot_free(void) __attribute__((weak));
extern int  xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap) __attribute__((weak));
extern int  xrr_screen_keys(void) __attribute__((weak));          /* ../menu/keyrule.c: the key alone is ours, with SHIFT stock */
extern int  xrr_brw_pick(int *kind, uint32_t *id) __attribute__((weak));
extern void xrr_brw_note(int good, const char *text) __attribute__((weak));
extern int  xrr_upnext_stock_pick(void (*to)(int kind, uint32_t id)) __attribute__((weak));
extern void xrr_deckc_stock_cancel(void) __attribute__((weak));
/* for them */

int  dc_stock_load(void);
#endif
