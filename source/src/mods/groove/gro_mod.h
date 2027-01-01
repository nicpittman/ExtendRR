/* gro_mod.h -- ExtendRR: the groovebox, inside: the part that knows the player. gro_int.h is the part that does not.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Threads. Keys: the player's key thread, claims, only sets words here. Own thread (cpu1, every 10 ms): looks at the decks, makes
 * the chords, sees to the half second, draws. Sound: gro_out.c, reads words. Poll thread: the setting, patches.
 */
#ifndef XRR_GRO_MOD_H
#define XRR_GRO_MOD_H
#include "../../core/xrr.h"
#include "../../platform/panel.h"
#include "gro_int.h"

#define GRO_GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define GRO_SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_SEQ_CST)

/* platform/panels.c. In a build without it the panel is over the deck that is not followed */
int  xrr_panel_add(const struct xrr_panel *p) __attribute__((weak));
void xrr_panel_from(int deck) __attribute__((weak));
const char *xrr_panel_hint(int up) __attribute__((weak));

/* what the DJ set, words that any thread may read */
enum { GRO_F_VOLUME, GRO_F_ENERGY, GRO_F_RHYTHM, GRO_F_KIT, GRO_F_SYNTH, GRO_F_CHORDS, GRO_F_KEY, GRO_F_SONG, GRO_F_OUT, GRO_F_BEAT, GRO_FIELDS };      /* nine in a row, and BEAT at the top right */
enum { GRO_B_MASTER, GRO_B_DECK1, GRO_B_DECK2, GRO_BEATS };     /* whose beat, tempo and key: the MASTER's while that plays, else the deck's that plays; or always this one's */
enum { GRO_STOP = -1, GRO_FADER = 2 };    /* OUT: it goes out; on a deck's fader (room: GRO_FADER + 0 deck 1, + 1 deck 2) */
struct gro_dj {
    int runs;                             /* the groove is there; 0 = nothing sounds, no key is ours */
    int leave;                            /* going out */
    int pads[2];                          /* these four pads are ours */
    int panel;                            /* 1 = the panel with the fields, the knob is ours; 0 = one line */
    int parts, energy, rhythm, volume, kit, key, room;          /* key -1 = AUTO; room 1 = the room hears it, GRO_FADER.. = on that deck's channel */
    int beat;                             /* GRO_B_... */
    int synth;                            /* the sound of the chord pads: GRO_AUTO or GRO_Y_... The setting groove_synth goes along (groove.c) */
    int follow; unsigned which;           /* along with the song: GRO_FOLLOW_...; which chords the pads have (gro_int.h) */
    int field, pick;                      /* the marked field; OUT: what is chosen and not yet pushed: 1 the room, 0 the headphones, GRO_STOP, GRO_FADER: the free deck's */
    unsigned hits, stabs, held;           /* to the sound thread, see gro_ask */
    unsigned turn;                        /* goes up with every key of ours: draw again */
};
extern struct gro_dj gro_dj;

/* ---- gro_room.c: the decks. Own thread ---- */
struct gro_room {
    int deck, free;                       /* followed: 0, 1; -1 = none plays. free: the other one while it does not play, else -1 */
    int grid, key, key_auto;              /* it has a beat grid; the key for the chords (-1 none); the song's own */
    int bpm_x100, mt; int32_t pitch;      /* of the chords, x 65536 */
    int secs, reads; struct gro_where at; /* how many sections the song has; they are still being read; where in them it is */
};
int  gro_room_known(void);                /* the player's functions are the known ones */
void gro_room_look(struct gro_room *r, unsigned n);           /* n: a count, not everything every time */

/* ---- gro_out.c: the sound thread ---- */
struct gro_place { struct gro_line line; uint32_t engine; int deck; };        /* where the song is: engine 0 = nowhere */
struct gro_now {
    int step, bar, live, runs, over, room;                    /* step 0..31 or -1; room: 0..100, how far it is in the mix */
    int open;                                                 /* on a deck's fader, and that is not closed */
    int most, may, chord; unsigned count;                     /* the song asks for: ENERGY at most, these parts, 1 + the pad of a chord by itself; bars so far */
};
struct gro_cost { unsigned blocks, mean_us, longest_us; int stopped; };       /* stopped: it took too long and is silent for good */
int  gro_out_in(void);                    /* the two ways into the sound. 0, -1 = refused. Poll thread */
int  gro_out_away(void);                  /* takes the one into the headphones out again */
int  gro_out_kits(void);                  /* own thread, every look: makes the kits, a sound at a time, the chosen one first. 0 = there is one to play */
void gro_out_free(void);                  /* own thread, at its end: the memory of the kits, if nothing can play any more */
int  gro_out_idle(void);                  /* own thread: the sound thread has made its last block of it */
int  gro_out_sounds(void);                /* sound thread: it plays */
const float *gro_out_block(void);         /* sound thread: this round's block, full scale 1.0 */
void gro_out_place(const struct gro_place *p);
void gro_out_set(const struct gro_set *s);
int  gro_out_set_rings(const struct gro_set *s);              /* own thread: it may still be heard, do not touch it */
int  gro_out_set_ready(void);             /* there are chords: the pads for them are lit */
void gro_out_pitch(int32_t x);
void gro_out_run(int on);
void gro_out_now(struct gro_now *o);
void gro_out_cost(struct gro_cost *c);
extern int gro_limit_us;                  /* mean of a block above which it switches itself off */

/* ---- gro_chan.c: on a deck's channel ---- */
int  gro_chan_in(void);                   /* 0, -1 = refused. Poll thread */
int  gro_chan_away(void);                 /* 0 = the channels are the player's */
int  gro_chan_open(void);                 /* its fader is not closed */
int  gro_chan_cue(void);                  /* its CUE is on: the headphones have it from there */

/* ---- gro_keys.c ---- */
int  gro_keys_in(void);                   /* 0, -1 */
void gro_keys_hold(int usable);           /* own thread: SLIP LOOP for half a second */
void gro_open(int d);                     /* the groove comes, or its panel and pads come back. d: whose button was held, -1 = none */
void gro_close(const char *why);          /* silent at once, every key is the player's */
void gro_key_choose(int by);
void gro_panel_add(void);                 /* once: TRACK MARK and CUE/LOOP CALL know of us */
const char *gro_opener(void);             /* the pad mode button that opens it: "SLIP LOOP" */
int  gro_key_now(void);                   /* groove.c: the key of the chords, -1 = none. Any thread */
int  gro_free_now(void);                  /* groove.c: the deck whose fader is free, -1 = none. Any thread */

/* ---- gro_demo.c: groove = demo. Never in the room ---- */
void gro_demo_want(int on);               /* poll thread */
int  gro_demo_over(void);                 /* poll thread: 1 = it ended, make the setting ON */
void gro_demo_new(void);                  /* own thread, before its first look */
void gro_demo_look(const struct gro_room *r, const struct gro_now *o, int may);         /* own thread, every look. may: it may begin */
const char *gro_demo_text(void);          /* own thread: its line, NULL = no demo */
int  gro_demo_on(void);                   /* it plays. Any thread */

/* ---- gro_led.c, gro_show.c, gro_draw.c ---- */
void gro_led_poll(void);
struct gro_face { struct gro_dj dj; struct gro_room room; struct gro_now now; char say[80]; int said; const char *demo; int comes; };      /* what the screen says; said: say is a message, no line of the groove's; comes: the sound of the chords is still being made */
void gro_face_want(const struct gro_face *f, long now);       /* clock thread: complete snapshot only, no drawing or wait for a frame */
void gro_show_start(void);                     /* start a new run's painter on cpu1; the previous one must have ended */
void gro_show(const struct gro_face *f, long now);             /* painter only */
void gro_show_off(void);
int  gro_panel_mine(void);                /* the panel is what has the knob now */
#define GRO_W  792                        /* the line; the panel is DOCK_W x DOCK_H (../../ui/dock.h) */
#define GRO_LH 22
#define GRO_OVER1_Y 44                    /* CDJ View STACKED: over the waveforms of the deck that does not play, down to its title; as INFO (cdjview_info.c) */
#define GRO_OVER1_H 187
#define GRO_OVER2_Y 237
#define GRO_OVER2_H 175
void gro_draw_panel(uint16_t *px, const struct gro_face *f, int h);      /* h: DOCK_H, GRO_OVER1_H or GRO_OVER2_H */
void gro_draw_line(uint16_t *px, const struct gro_face *f);

/* what the last thing said was, and until when; any thread but the sound thread */
void gro_say(const char *text, long ms);
void gro_unsay(void);                     /* the panel comes: it says the same and more */
#endif
