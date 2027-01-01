/* mix_run.h -- ExtendRR: AUTOMIX, what happens when: from one song to the next, and what a hand changes.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No player addresses, no clock, no thread: the module says what it sees (mx_look) and gives the few things that can be done
 * (mx_port), mx_step decides. The tests give it a player of their own and run whole evenings (tests/host_automix_test.c).
 *
 *   SETUP  something is still missing (MXP_)            PICK   one song plays, the next one is being loaded
 *   READY  it stands there, the mix is planned          START  it runs, not heard yet
 *   MIX    both are heard                               OUT    the old one is silent and is stopped
 *   YOURS  a hand took over                             LEAVE  switched off in the middle: slowly back to the faders
 * A hand never switches it off, and it can help. A fader or the LOW knob that is moved in a mix is the hand's from there on:
 * what we take away from it goes to nothing in a second, the rest of the mix goes on. The jog and TEMPO of the new song: the
 * beats are the hand's. HI or MID: ours of both on that deck goes back in the same way. Where two songs cannot run together, the
 * old one goes as an echo on a line (its tail sounds for some beats, tail_), or down over some bars. The old song does not go before the new one can be heard, and one whose fader the hand has stays until
 * that is down. Only what starts, stops or moves a song (PLAY, CUE, LOAD; in a mix also SEARCH, loops and pads) gives the whole
 * mix to the hand: YOURS. A LOAD on the free deck is the next song, whatever we had chosen or were loading there. It goes on with PUSH, or by itself when nothing was touched for a while and one song plays alone, or
 * has come to its end.
 * What counts is what can be heard, not what runs: a deck whose fader (or crossfader, or TRIM) has been down for MX_MUTE_US is
 * out, as if it stood. Beside one that is heard it is the free one: its song is over if it was on, else it is the next one, from
 * its beginning. The only one: nothing is heard any more (dark), and nothing starts by itself, not at its place and not when that
 * song has ended: PUSH starts the next one. Fader up again: as it was.
 */
#ifndef MIX_RUN_H
#define MIX_RUN_H
#include "mix_core.h"
#include "mix_hand.h"

enum { MXS_OFF, MXS_SETUP, MXS_PICK, MXS_READY, MXS_START, MXS_MIX, MXS_OUT, MXS_YOURS, MXS_LEAVE };
enum { MXP_NONE, MXP_PLAY, MXP_TWO, MXP_FADER1, MXP_FADER2, MXP_FADERS, MXP_CROSS, MXP_TRIM1, MXP_TRIM2, MXP_STICK, MXP_LIST, MXP_DECK3, MXP_PRACTICE, MXP_AUTOPLAY, MXP_BLIND };
/* what a hand did */
enum { MXT_NONE, MXT_FADER, MXT_CROSS, MXT_EQ, MXT_TRIM, MXT_JOG, MXT_PLAY, MXT_CUE, MXT_TEMPO, MXT_DECK, MXT_SYNC, MXT_LOAD, MXT_SEARCH };
/* why it went off by itself */
enum { MXO_NONE, MXO_LOAD, MXO_START, MXO_LAST, MXO_MODS, MXO_AUTOPLAY, MXO_DECK3 };
enum { MXC_MIX, MXC_START, MXC_HAND };           /* how it changes: a mix; the next one starts when this one ends; nothing starts by itself */
enum { MXL_NEXT, MXL_AGAIN, MXL_OTHER, MXL_HERE };         /* load: the next song; the last one asked for once more, on whichever deck; another one than that; the one that is on that deck, from its beginning */

struct mx_deck {
    uint8_t there, loading, plays, armed, known, sync;   /* a song is there; it sounds; it is in play, also when it stands at its end; beat and bpm are good */
    uint32_t rec, bpm_x100, own_x100;            /* another number = another song; its tempo now, with and without the slider */
    int64_t beat; int32_t pos_ms, left_ms;
    int level, low, mid, high; int32_t reach, step;      /* mix_hand.h, the two knobs the same; mx_ask.reach; mx_lock.step */
    uint8_t hand;                                /* a song that somebody loaded is on its way to it, or its LOAD is kept until the deck can take it (platform/load_hand.h) */
    uint8_t led;                                 /* SYNC is on there, and the other deck is its MASTER. SYNC without that holds the tempo it had last */
    uint8_t shut, side;                          /* TRIM is all the way down; its own fader is up, only the crossfader hides it */
};
struct mx_look {
    int64_t now;                                 /* us */
    struct mx_deck d[2];
    struct mx_song *song[2];                     /* NULL = its beats have not been read yet */
    uint8_t problem, style, slow;                /* problem: MXP_ of faders, sticks and screens; slow: once in a while: plan again */
    uint8_t want, off;                           /* it is switched on; off: MXO_, go off by yourself */
    uint8_t anew;                                /* what is wanted has changed: another next song, if there is time */
    uint8_t touch, touched, push, hold;          /* since the last look: MXT_ and on which deck; PUSH: next or carry on; a long one: stay */
    uint8_t change;                              /* MXC_ */
    uint8_t soon, later;                         /* MIX NOW; WAIT: at a later place, this song longer */
    uint8_t down;                                /* a deck's bit: CUE or a pad is held there, so it only sounds as long */
    uint8_t clash, brief, echo;                  /* mx_ask */
};
struct mx_port {                                 /* deck 0 / 1 */
    int  (*load)(void *c, int deck, int which);          /* MXL_. 1 = asked for (rec will be *want), 0 = not now, -1 = no song */
    uint32_t (*asked)(void *c);                          /* the rec of that song */
    int  (*play)(void *c, int deck, int on);             /* as the PLAY key. 0 = done */
    void (*fade)(void *c, int deck, float vol, float bass, int ms);
    int  (*heard)(void *c, int deck, float *vol, float *bass);       /* 1 = exactly the player's own */
    void (*tempo)(void *c, int deck, int32_t ppm);       /* against its own; its slider waits */
    int  (*home)(void *c, int deck);                     /* slowly to its own tempo. 0 = it cannot: the range is WIDE */
    void (*slider)(void *c, int deck);                   /* the tempo is the slider's again */
    void (*say)(void *c, const char *what, int a, int b);
    void (*tone)(void *c, int deck, float mid, float high, int ms);      /* what is left of mids and highs */
    void (*echo)(void *c, int deck, int what, int us, float level);      /* echo_dsp.h: ECHO_, us between two of them */
    int  (*loose)(void *c, int deck);                    /* SYNC off there, as its key does it; the tempo stays until it is set. 0 = done */
    void *c;
};
enum { MXE_OFF, MXE_LISTEN, MXE_GO, MXE_LEVEL };         /* as ECHO_ */
#define MX_DEAF 64                               /* level: with less than a quarter nobody hears it */
#define MX_GONE 16                               /* and this is down */
#define MX_MUTE_US 3000000                       /* for so long: that song is out. A cut on the crossfader is shorter, and a quiet place in the music is no fader */
enum { MXM_FADER = 1, MXM_LOW = 4, MXM_BEATS = 16, MXM_TONE = 64 };      /* mine, << deck: what the hand has in this mix; TONE: HI and MID */
enum { MXN_NONE, MXN_OLD, MXN_NEW };             /* waits: the hand has the old song's fader, and it is up; the new song's is down */
struct mx_run {
    /* to read */
    uint8_t st, cur, problem, touch, touched, gone_why, held, blend, locked;       /* cur: the deck with the old song; blend: the hand took over in the middle of a mix */
    struct mx_plan plan; uint8_t planned;
    int32_t secs, whole_secs;                    /* until the mix; when it was planned */
    float x, swap_x; int32_t swap_bars, end_bars;        /* in the mix: 0..1; bars to go */
    struct mx_lock lock;
    unsigned mixes, changes, ends, gave_up;      /* since switched on */
    uint8_t mine, waits;                         /* MXM_, MXN_ */
    uint8_t change;                              /* MXC_, for this change: MIX NOW makes it a mix */
    uint8_t theirs;                              /* PICK: the next song is one that somebody loads just now. Nothing is asked for */
    uint8_t mute, beside, dark;                  /* a deck's bit: nobody has heard it for MX_MUTE_US; in YOURS: 1 / 2, that deck runs unheard and was not on yet, so it is the next one when the other one ends; in READY: nothing is heard, it waits for PUSH */
    /* its own */
    int64_t down_t[2]; uint32_t on[2];           /* a deck cannot be heard since then; the song that was heard there last */
    int64_t t0, soon[16], last, tuned, paced; unsigned nsoon;
    int64_t calm; int32_t left; uint8_t lone, wait, first, anew; /* the last touch; in YOURS: the song that played last, how much of it was left; seconds until it goes on, 0 = not yet. first: there is no old song */
    uint8_t asked, tries, fails, called, quiet, bent, ordered, still, swapped; unsigned ran; int64_t here; uint32_t rec[2], done; int32_t ppm;
    float v0[2], b0[2]; struct mx_hand hand;
    float v[2], b[2], keep; int lev0[2], low0[2], lev[2], low[2]; int64_t mixed, fell[2];       /* in a mix: ours now; how much the old song is held up; the faders and LOW at its begin and at the last look; when a fader went down last */
    float mid[2], high[2]; int mid0[2], high0[2]; uint8_t due;       /* [0] the old song: ours now; the knobs at its begin, by deck; FADE: the new one has not started yet */
    int64_t seen, seen_t, seen_us;               /* the old song's beat when it was read last, when that was, and how long a beat was */
    int64_t tail; uint8_t tail_of; int tail0, tail_lev;  /* until when an echo sounds, on which deck; its fader when it began, and at the last look */
    int32_t sent, away; uint32_t away_of; int64_t away_bar;    /* a song that is brought to its own tempo in steps: so far from it, which one, when the last step was */
    uint8_t waited, nosync, hurry, handed, paced_own, passed;    /* mix_door.h: bars that the blend has waited for the beats; the player's SYNC did not hold them; it is finished sooner; READY: a hand has set TEMPO for the next song; that has its own tempo already, for its start at the end; a place went by because nobody would have heard it */
    int64_t apart;                               /* when the beats were together last */
    int64_t after; uint32_t after_of, now_of; int32_t pos_ms;    /* WAIT: not before that beat of that song; MIX NOW: for that song; where the new one stood when it was planned */
};
#define MX_LEAD_US 6000                          /* from the call to the first sound: as src/mods/launch */
int mx_step(struct mx_run *m, const struct mx_look *l, const struct mx_port *p);       /* us until it wants to look again */
#endif
