/* dc_core.h -- ExtendRR, deck C: whose buttons work it, and whose place in the mixer it may have. Numbers in, commands out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The keys, on every screen the same:
 *   SHIFT + LOAD 1, 2   the song under the cursor, on deck C. The left side of the unit works it from now on
 *   DECK 1/2            deck 1, 2, 3 and back to 1 (setting deckc_hand: tap; off = the player's own 1 and 2). It never moves a song. With 4 decks both
 *                       sides at once: decks 1 and 2, or decks 3 and 4
 *                       Held: the mixer with three channels, there and away
 *   PLAY                it starts at once, on the beat of the MASTER deck (QUANTIZE off: exactly where it stands), or stops
 *   CUE                 stop, back to where it started. Once more: to its first beat
 *   jog wheel           running, with VINYL on: a hand on the top holds the song and moves it both ways, let go it runs on (dc_wheel.h); the ring nudges.
 *                       VINYL off: all of it nudges. Standing: searches
 *   tempo slider        more or less than the tempo it has now; it is no longer in sync then
 *   SYNC                on and off, as on decks 1 and 2: tempo and beat of the MASTER deck (dc_syrule.h). Held twice: its song goes on on deck 1 or 2 (dc_give.h). The first time only asks
 *   MASTER TEMPO        off and on
 *   SHIFT + MASTER TEMPO, SHIFT + TEMPO RANGE   its headphones CUE, off and on ("SHIFT + TEMPO" on the screen). On with every song that comes; nothing
 *                       else changes it, the crossfader neither
 *   VINYL               the left side: deck C, and back to deck 1. SHIFT + VINYL: the player's vinyl mode of deck 1, and deck C goes by it
 *   SHIFT + BACK        hands off deck C. Its song stays, playing or not
 * One side of the unit is its own deck or deck C, all of it and never half: everything else on that side is kept from the player and says
 * so. Deck 3 is always the left side, deck 4 the right one: one of these for each (dc_in.n). The headphones CUE of that channel goes with the hands, too;
 * FADER 1, TRIM 1, HI, MID and LOW 1 only where the DJ has chosen that, and deck 1 keeps its own values meanwhile (dc_left.c). LOAD without
 * SHIFT is the player's, and once that song is on the left deck the side is that deck's again.
 *
 * The processor of this player has little room for a third deck. So a song only comes onto it while the measured rest is
 * enough, and Master Tempo only while there is more. If not, the screen says so and what would help.
 *
 * Its place in the mixer (setting: mix), one of four:
 * MIC EQ HI, whichever deck the hands are on, with a channel of its own beside decks 1 and 2 (dc_own.h). As delivered. Deck 1 keeps all it has.
 * FADER 1, while the hands are on it, with a channel of its own beside decks 1 and 2 (dc_hands.h).
 * THE CROSSFADER, with a channel of its own beside decks 1 and 2 (dc_cross.h). Three songs can be heard at once.
 * THE FADER OF AN EMPTY DECK. Deck C has no fader then. It gets the one of its side when that deck is EMPTY: it has stopped and its
 * fader is down. So a deck that is faded out and brought back is the old song again. While it is not empty, C waits.
 * A deck gets its place back when it starts or another song is loaded on it, and that only shows once the fader is down (the
 * engine sees to that, decks/xd_out.c). Once C was heard in the room and was faded out for that, it has done its work and is put away.
 *
 * Nothing of the player in here, no clock and no lock: whoever calls it has both.
 */
#ifndef XRR_DC_CORE_H
#define XRR_DC_CORE_H
#include <stdint.h>
#include "dc_cross.h"
#include "dc_heard.h"

#define DC_NAME     "3"           /* what the DJ reads. In the code it is deck C, because the player counts its own from 0. dc_words_of() makes it a 4 */
#define DC_OURS     2             /* deck 3 on the left side, deck 4 on the right one: the same rules, by dc_in.n */
#define DC_DECKS    3            /* so many decks DECK 1/2 goes through */
#define DC_SIDE_OF(n) (((n) & 1) ^ 1)            /* the side of the unit that works deck n of the DJ's count: 3 the left (0), 4 the right (1) */
#define DC_NUMBER   3             /* the same as a number */
#define DC_SIDE     DC_SIDE_OF(DC_NUMBER)
#define DC_AIR_XF   3            /* dc_words.air: it is heard over the crossfader */
#define DC_DOWN     1            /* a fader at or below this, of 256, is down */
#define DC_LEFT_MS  3000         /* so long PLAY and CUE of the side do nothing after a real deck took the song over */
#define DC_WHY_MS   2500
#define DC_LISTEN_MS 6000        /* so long after PLAY or its headphones CUE it is said why the headphones are silent */
#define DC_ASK_MS   5000         /* so long "HOLD AGAIN" counts, and stays on the screen */
#define DC_HOLD_MS  700          /* SYNC held so long, with the hands on deck C: whether its song is to go to a real deck; held once more: it goes */
#define DC_TAP_MS   250          /* longer than that it is not a tap: what holding it does is said */
#define DC_MIXER_MS 500          /* DECK 1/2 held so long: the mixer */
#define DC_BRUSH    20           /* the slider, of 1000 to one side: less than that is no hand. 0.2 % of tempo */
#define DC_BOX_MS   2500         /* the boxes 1 2 3 stay so long after DECK 1/2 */
#define DC_PAGE_GONE 2500        /* the mixer is wanted and has not been seen for so long: it closes, and does not come back by itself */

enum dc_mode { DC_OFF, DC_PHONES, DC_MIX };
enum dc_hand { DC_H_OFF, DC_H_TAP };
enum dc_x { DC_X_NONE, DC_X_FAILED, DC_X_LOADS, DC_X_STANDS, DC_X_PLAYS };
enum dc_key { DC_K_LOAD, DC_K_PLAY, DC_K_CUE, DC_K_VINYL, DC_K_DECK, DC_K_BACK, DC_K_MT, DC_K_TOUCH, DC_K_SYNC, DC_K_OTHER, DC_K_RANGE, DC_K_BEGIN, DC_K_NEXT, DC_K_SBACK, DC_K_SON,          /* TRACK SEARCH back, on; SEARCH back, on */
              DC_K_HPCUE,                /* CUE of channel 1, for the headphones */
              DC_K_MASTER,               /* only says that deck C follows */
              DC_K_HOTCUE, DC_K_BEATLOOP, DC_K_BEATJUMP, DC_K_SLIPLOOP, DC_K_LOOPIN, DC_K_LOOPOUT, DC_K_RELOOP, DC_K_CALLPREV, DC_K_CALLNEXT, DC_K_PAD };          /* dc_pads.c; the pads are PAD .. PAD + 3 */
enum dc_op { DC_C_NONE, DC_C_LOAD, DC_C_PLAY, DC_C_CUE, DC_C_EJECT, DC_C_MT, DC_C_TEMPO, DC_C_JOG, DC_C_PLACE, DC_C_GIVE, DC_C_SYNC, DC_C_MIXER,
             DC_C_HOT, DC_C_LOOP, DC_C_JUMP, DC_C_IN, DC_C_OUT, DC_C_EXIT, DC_C_SIZE, DC_C_UNCUE,
             DC_C_CUE_UP, DC_C_BEGIN, DC_C_CALL, DC_C_SEARCH, DC_C_SLIP, DC_C_PHONES,
             DC_C_GIVE_ASK };         /* dc_cue.c: CUE is let go; the start of the song; CALL, a memory cue: 1 = the next, 0 = the one before;
             SEARCH: -1, 1 = that way as long as it is held, 0 = let go.
             SLIP: a loop of so many 32nds of a beat as long as its pad is held, 0 = let go;
             HOT, UNCUE 0 .. 7; LOOP 32nds of a beat; JUMP beats; SIZE 1 = twice, 0 = half */
#define DC_C_LAST DC_C_GIVE_ASK
enum dc_pad_mode { DC_PADS_HOT, DC_PADS_LOOP, DC_PADS_JUMP, DC_PADS_SLIP, DC_PADS_ALL };
#define DC_THIRD 11             /* as XD_THIRD: a loop of a third of a beat, which is no whole number of 32nds */
enum dc_sy { DC_SY_OFF, DC_SY_ON, DC_SY_WAITS };               /* SYNC: off, the tempo is the DJ's own; on (it stands, or is on the beat); on, but not on the beat now or nothing to be in sync with: it flashes */
enum dc_follow { DC_FW_FREE, DC_FW_IN, DC_FW_WILL };            /* deck C's tempo: its own; the MASTER's; the MASTER's as soon as it is heard */
enum { DC_KN_PLAY = 1, DC_KN_ROOM = 2 };                     /* a song of deck 3 was started; the room has heard it */
enum dc_power { DC_P_NONE, DC_P_PLAIN, DC_P_ALL };           /* what the processor has room for: nothing; deck C without Master Tempo; with it */
enum dc_why { DC_W_NONE, DC_W_NOT_HERE, DC_W_NO_SONG, DC_W_LOADS, DC_W_ON_AIR, DC_W_LOCK, DC_W_SLIDER, DC_W_NO_PICK, DC_W_UNSURE, DC_W_NO_LIB, DC_W_POWER, DC_W_WAITS, DC_W_MT_POWER, DC_W_BACK, DC_W_AUTO_OFF, DC_W_AUTO_WAITS, DC_W_EQ, DC_W_HOLD, DC_W_G_XF, DC_W_G_EMPTY, DC_W_G_PLAY, DC_W_G_NOT, DC_W_G_HAS, DC_W_G_FAILED,
              DC_W_SYNCED, DC_W_M_STANDS, DC_W_M_GRID, DC_W_M_FAR, DC_W_M_NONE, DC_W_X_GRID, DC_W_X_BEATS, DC_W_WILL, DC_W_OWN,
              DC_W_G_FADER, DC_W_G_RANGE, DC_W_G_STICK, DC_W_G_MT, DC_W_G_LOAD, DC_W_G_USED, DC_W_G_OFF, DC_W_G_UP, DC_W_G_QUIET, DC_W_G_CUE, DC_W_G_SOON, DC_W_HOLD_OFF,
              DC_W_PADS, DC_W_H_GIVE, DC_W_H_CUE, DC_W_H_BEATS, DC_W_H_RANGE, DC_W_H_NOT, DC_W_H_SET, DC_W_H_GONE,         /* dc_pads.c */
              DC_W_U_HOLD, DC_W_U_ROOM, DC_W_U_LOCK, DC_W_U_DONE, DC_W_MENU,
              DC_W_CUE_HERE, DC_W_NO_TRACK, DC_W_NEXT, DC_W_NO_MEM, DC_W_LAST_MEM, DC_W_MEM, DC_W_MEM_STAND, DC_W_LOOP_FIRST, DC_W_AT_ONCE,
              DC_W_CUE_ON, DC_W_CUE_OFF, DC_W_CUE_CH,
              DC_W_ST, DC_W_ST1, DC_W_ST_PHONES,
              DC_W_G_ASK, DC_W_TAP,
              DC_W_VINYL,              /* why_n: the player's VINYL was switched on (1) or off, and deck 3 goes by it */
              DC_W_NO_MASTER,
              DC_W_K_LEFT,             /* MIC EQ HI was turned and does nothing yet: 0 = first to its left end, 1, 2 = or left, right to where its volume is */
              DC_W_LOW_MEM,            /* LOAD while memory is short */
              DC_W_LAST };             /* dc_left.c: a control of deck 3's was turned; one of deck 1's that still waits; the fader, but it is only in the headphones */
#define DC_ST_WAITS 8            /* with DC_W_ST: 0 .. 4 the control (dc_hands.h), + it does nothing yet, + the way is up, or to the right */
#define DC_ST_UP    16

struct dc_in {
    long    ms;
    uint8_t n;                   /* which of ours this is: 0 = deck 3, whose side is the left one (0), 1 = deck 4, the right one (1) */
    uint8_t to;                  /* 4 decks, DECK 1/2: the deck that this tap goes to, 1 .. 4 */
    uint8_t mode, x;             /* enum dc_mode, dc_x */
    int8_t  seat;                /* whose place in the mixer it has now: 0, 1; -1 = none */
    uint8_t power, view, mt;     /* enum dc_power; 1 CDJ View, 2 VJ View is on the screen, 0 neither; deck C has Master Tempo */
    uint8_t hand;                /* enum dc_hand: DECK 1/2 without SHIFT */
    uint8_t lock;                /* the player's LOAD LOCK is on */
    uint8_t any;                 /* the deck test: the fader of either empty deck will do, no hand is needed */
    int8_t  act, master;         /* the deck the player's own screen works on (its DECK 1/2); the MASTER deck: 0, 1; -1 = not known */
    uint8_t follow;              /* enum dc_follow */
    uint8_t sync;                /* enum dc_sy: the light of the SYNC button */
    uint8_t sy_player;           /* a tap on a lit SYNC switches it off, as on decks 1 and 2 (dc_syrule.h) */
    int16_t at;                  /* the crossfader, 0 = its silent end .. 1000 */
    uint8_t cue;                 /* the headphones have it: its own CUE is on, or that of the channel whose place it has */
    uint8_t own, xf, pct, right, held;           /* a channel of its own on the crossfader: enum dc_xf, its volume 0 .. 100; its silent end is the right one; turned down, the sum is full */
    uint8_t give, give_to;       /* enum gv_state of a hand-over to a real deck (dc_give.h), 0 = none; that deck */
    uint8_t give_eq;             /* it would sound another way there: 1 = its LOW belongs down, 2 = TRIM and EQ belong in the middle */
    uint8_t hop, loop, loop_in; int16_t n32;     /* hot cues, jumps and loops are there, 2 = and SLIP LOOP; as in xd_hop_info: 2 = it loops; LOOP IN waits for LOOP OUT; the loop's size in 32nds of a beat */
    int8_t  low, high, mid, trim;        /* its bass, highs, mids and TRIM: -100 = gone, 0 = as in the song, 100 = twice */
    uint8_t one, strip, wait1;   /* its volume is its side's FADER; the headphones CUE of that channel is its now; those of its side's own deck that wait for the hand, 1 << LH_* */
    uint8_t lent, first_down;    /* the sides whose FADER works one of ours now, 1 << side; the fader of give_to stands elsewhere: down first */
    struct hd_rest rest;         /* the deck of the left side that is not in the hands and sounds in the room */
    int16_t fval;                /* one, knob: its volume as the hand has set it, 0 .. 1000. at is where the hand is then */
    uint8_t known;               /* DC_KN_*: the DJ has done it since power-on, so the line does not say how any more */
    uint8_t decks;               /* 3 or 4; 0 counts as 3 */
    uint8_t knob, mic;           /* its volume is MIC EQ HI's (dc_own.h); MIC is on, so both knobs are the microphone's */
    struct { uint8_t loaded, plays, itself; int level; uint32_t song; } d[2];      /* the player's decks. level: channel and cross fader, 0 .. 256; song: another number for every song; itself: no hand loaded it */
};
struct dc_cmd { uint8_t op; int32_t v; };
struct dc {
    int8_t   side;               /* whose buttons work deck C: 0, 1; -1 = none */
    int8_t   want;               /* the place it asks for */
    uint8_t  looked;             /* the decks were seen before: a song there is no news */
    uint8_t  done;               /* it was heard and is faded out: not again by itself */
    uint8_t  aired;
    uint8_t  heard[2], blocked[2];
    uint8_t  loaded[2]; uint32_t song[2];
    int8_t   had;                /* the place it had at the last look */
    int8_t   left; long left_until;
    long     sync_at; uint8_t hold_said;         /* SYNC is down since; 0 = it is not */
    long     give_until; int8_t give_deck;       /* it was held and has asked: until then, held once more, that deck gets the song */
    long     load_at, off_until; uint8_t load_said;          /* SHIFT + LOAD is down since, 0 = it is not; so long HOLD takes off a song that plays */
    long     tap_at;             /* DECK 1/2 was pressed: the boxes; 0 = not yet */
    int32_t  slid;               /* the way of the slider since it is deck C's, while it follows */
    long     deck_at; int8_t deck_was; uint8_t deck_mine;    /* DECK 1/2 is down since, 0 = it is not; whose hands it was then; the press is kept from the player */
    uint8_t  why; int8_t why_n; long why_at;
    struct { int32_t last, at; uint8_t known, away; } slider[2];
    struct { uint8_t mode, page[DC_PADS_ALL], n; struct { uint8_t pad; int16_t n32; } slip[4]; } pads;      /* enum dc_pad_mode; the button pressed again; the pads of SLIP LOOP that are held, the latest is the last */
    struct dc_cmd cmd[16]; int n;
};

void dc_init(struct dc *h);
void dc_tick(struct dc *h, const struct dc_in *in);                    /* every 10 ms */
/* A key goes down. 1 = it is kept from the player, and so is all of it until it is up */
int  dc_press(struct dc *h, const struct dc_in *in, int key, int side, int shift);
void dc_sync_up(struct dc *h);
void dc_cue_up(struct dc *h);
void dc_search_up(struct dc *h);
void dc_load_down(struct dc *h, const struct dc_in *in);               /* SHIFT + LOAD, also in the song list: held, it takes the song off deck C */
void dc_deck_up(struct dc *h, const struct dc_in *in);                 /* DECK 1/2 is let go */
int  dc_slider(struct dc *h, const struct dc_in *in, int side, int32_t v);        /* -1000 .. 1000; 1 = kept */
int  dc_jog(struct dc *h, int side, int32_t us);                       /* so much of the song went by under the hand; 1 = kept */
int  dc_take(struct dc *h, struct dc_cmd *out);                        /* the next command; 0 = none */
void dc_say_why(struct dc *h, const struct dc_in *in, int why, int n);
void dc_order(struct dc *h, int op, int32_t v);                        /* a command for dc_take */
void dc_pads_up(struct dc *h, int pad);          /* a pad 0 .. 3 is let go */
int  dc_pads_key(struct dc *h, const struct dc_in *in, int key, int shift);       /* dc_pads.c: DC_K_HOTCUE and the ones behind it; 1 = kept */
int  dc_pads_say(int why, int k, char *o, unsigned n);
const char *dc_words_of(int n, const char *t, char *to, unsigned room);          /* a text or a format about deck 3 and its side: for deck 4 (n = 1) with the names of that one, in `to` */
void dc_loop_text(int n32, char *o, unsigned n);
int  dc_deck_of(const struct dc *h, const struct dc_in *in);           /* the deck DECK 1/2 stands on now: 1, 2, 3; 0 = not known */
int  dc_give_to(const struct dc_in *in);                               /* the deck that takes the song over: it stands with its fader down, else the one that is faded out sooner */
/* The fader is down, but the deck still runs: then PLAY is that deck's, to stop it, and deck C gets the fader */
int  dc_play_is_own(const struct dc *h, const struct dc_in *in, int side);

/* What the screen says besides the numbers */
struct dc_more {
    int  why;                    /* enum xd_why of a song that failed */
    int  starts_in;              /* beats until it is heard; 0 = it is, or stands */
    uint8_t mixing_at_master, level_zero;        /* the headphones say nothing of it */
    uint8_t time;                /* enum dc_time (dc_sync.h): in time with the deck that plays? */
    uint8_t listens;             /* PLAY or its headphones CUE was pressed a moment ago: only then the DJ wants to hear it now */
};
struct dc_words {
    uint8_t strong;              /* do this now */
    uint8_t phones, air, pct;    /* the headphones have it; heard in the room: on fader 1, 2, or DC_AIR_XF and so much of 100 */
    uint8_t warn;                /* amber */
    char    say[52];
};
void dc_words(const struct dc *h, const struct dc_in *in, const struct dc_more *m, struct dc_words *o);
#endif
