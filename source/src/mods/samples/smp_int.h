/* smp_int.h -- ExtendRR: what the files of the sample pad share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   samples.c    the module: keys, whose the pads are, what each pad does     (key thread, poll thread, its own small thread)
 *   smp_voice.h  the eight voices                                             (sound thread)
 *   smp_load.c   the folder SAMPLES into memory                               (a thread that ends when it is done)
 *   smp_beat.c   how long until the next beat                                 (key thread)
 *   smp_led.c    the lights of the pads and the pad mode buttons              (the player's LED thread)
 *   smp_sign.c   the sign on the screen                                       (menu thread)
 *   smp_panel.c  the same, large: all eight, over the decks                   (menu thread)
 *   smp_page.c   More > Sample pad                                            (menu thread)
 *   smp_over.c   what came after it on the same pads: Deck 3                   (its own small thread)
 */
#ifndef XRR_SMP_INT_H
#define XRR_SMP_INT_H
#include <stddef.h>
#include <stdint.h>
#include "samples.h"
#include "smp_voice.h"

/* ---- smp_load.c ----
 * A pad's words are written before its st says so, and never changed after that: read st first (smp_st), then the rest. */
enum { SMP_NONE, SMP_NAMED, SMP_GOOD, SMP_BAD };           /* no file; a file, not read yet; it can be played; it cannot */
#define SMP_NAME 24
struct smp_pad { int st; char name[SMP_NAME]; uint32_t ms; const char *why; };      /* why: a few words, for SMP_BAD */
extern struct smp_pad smp_pad[SMP_PADS];                   /* 0..3 deck 1, 4..7 deck 2 */
static inline int smp_st(int p) { return __atomic_load_n(&smp_pad[p].st, __ATOMIC_ACQUIRE); }
#define SMP_MOST_LEFT 12
extern char smp_left[SMP_MOST_LEFT][SMP_NAME];             /* files there was no pad for, the first of them */
extern int  smp_n_left;                                    /* how many there are, by __atomic_ */
enum { SMP_NOT_READ, SMP_NO_STICK, SMP_NO_FOLDER, SMP_NO_FILE, SMP_READING, SMP_READ };
int  smp_folder(void);                                     /* one of these. Any thread */
int  smp_load_start(void);                                 /* poll thread: read it now, in the background. 0 = begun or not needed any more */
const char *smp_deck_loads(void);                          /* a deck is loading a song right now: its name for the log; NULL = none */

/* ---- samples.c ---- */
enum { SMP_ONE_SHOT, SMP_HOLD, SMP_BEAT, SMP_MODES };
extern const char *const SMP_MODE_NAME[SMP_MODES];         /* as in ExtendRR.txt */
enum { SMP_KEY_HOTCUE, SMP_KEY_SLIP, SMP_KEY_JUMP, SMP_KEYS };
extern const char *const SMP_KEY_NAME[SMP_KEYS];
extern const int SMP_VOLUME[]; enum { SMP_VOLUMES = 5 };
void smp_sound(int p, const int16_t *pcm, uint32_t frames, int ch);      /* the loader: pad p can play this from now on. It keeps the memory */
int  smp_mode(int p);                                      /* what pad p does: SMP_ONE_SHOT .. */
int  smp_key(void);                                        /* which button opens it when held */
int  smp_volume(void);                                     /* percent */
int  smp_load_ends(void);                                  /* a newly loaded song ends it */
int  smp_on(void);                                         /* the module is on and in */
int  smp_refused(void);
unsigned smp_sounding(void);                               /* as smp_run says it */
int  smp_no_beat(int d);                                   /* deck d's last BEAT pad found no beat to wait for, a moment ago */

/* ---- smp_beat.c ---- frames until the next beat of the master deck, or of the other one that plays; -1 = no beat anywhere */
int32_t smp_next_beat(void);

/* ---- smp_panel.c ---- */
void smp_panel_in(void);                                   /* once: TRACK MARK is told */
void smp_panel_opens(int d);                               /* deck d's pads are samples in a moment */
int  smp_panel_back(void);                                 /* key thread, BACK alone goes down: 1 = it was for the panel */
int  smp_marks(void);                                      /* the page that is not there sounds: bit 0 SAMPLES, bit 1 CATCH */
int  smp_panel_wanted(void);                               /* 1 = the large one, 0 = the sign */
const char *smp_panel_says(void);                          /* what the sign says for a moment after it was made small, or NULL */
const rrp_view *smp_panel_view(void);                      /* menu thread, as the next one */
int  smp_panel_is(const rrp_view *v);

/* ---- smp_over.c ---- */
enum { SMP_OVER_DECK3 = 1, SMP_OVER_GROOVE = 2 };
int  smp_over(int d);                                      /* who has this side's pads and came after us, 0 = nobody. Any thread */
void smp_over_look(int opened, int there);                 /* the small thread: a bit for each side, just opened; open at all */

/* ---- smp_led.c ---- */
void smp_led_poll(void);                                   /* poll thread, while the module is in */
#endif
