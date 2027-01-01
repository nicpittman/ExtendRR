/* dt_player.h -- ExtendRR, deck test: the player and the DJ. What a deck still needs, what broke a part, the screens.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DT_PLAYER_H
#define XRR_DT_PLAYER_H
#include <stdint.h>

enum { DT_READY, DT_SILENT, DT_NO_TEMPO, DT_SLOW, DT_SHORT };             /* a real deck: ready, does not play, Master Tempo off, tempo under 5 %, its song ends too soon */
struct dt_side { int state, playing, loaded, sync; int32_t left_ms, rate; uint32_t song; char say[56]; };          /* sync: its SYNC is on, then the player sets its tempo; rate: % x 100; say: how it is, "ready, 3:12 left" or "MASTER TEMPO is off", and never what to do */
void dt_side(int d, int32_t need_ms, int tempo, struct dt_side *o);       /* need_ms: so long the song has to last; tempo 0: the tempo does not matter */
#define DT_TEMPO_X100 500                /* the hard case is 6 %; a slider that is not quite there is good enough */

int  dt_files_there(char path[2][512]);  /* 0 = one of the songs that played is gone: the stick was pulled */
int  dt_warning(void);                   /* the player says something */
int  dt_covered(void);                   /* that, or the DJ is in a list: nothing of ours over it, and the keys are the player's */

/* the screens. The DJ's own settings are kept at the first change and put back by dt_scene_back */
void dt_scene(int what);                 /* enum dt_case */
void dt_scene_back(void);
int  dt_scene_holds(int what);           /* 0 = somebody changed the screen, or it did not come up */
void dt_scene_bench(int any);            /* only the emulator says 1: it has none of the screens, any will do */
int  dt_rests(void);                     /* 1 = this build can rest the hidden stock screen */

/* what the DJ does. The key thread notes it, before anybody else has the key, and never takes one */
void dt_keys_install(void);
unsigned dt_key_seen(void);              /* a button of a deck was pressed since the last call: its number, else 0 */
int  dt_turns(void);                     /* clicks of the BROWSE knob in a list since the last call */
int  dt_fader(int d);                    /* a deck's channel fader, 0 to 1000; -1 = cannot tell */
int  dt_fx_state(void);                  /* bits: 1 a Beat FX is on, 2 a COLOR knob is away from the middle, 4 a COLOR FX button is on; -1 = cannot tell */

struct dt_controls;
void dt_controls_watch(struct dt_controls *c);        /* its keys go there from now on; NULL = no longer */
void dt_controls_lock(void); void dt_controls_unlock(void);
/* how the switch of that move stands: 1 as asked, 0 not, -1 cannot tell. engine: 0 .. 1000 or -1; raw: the player's own number, for the log */
int  dt_switch(int control, int32_t *engine, int32_t *raw);
#endif
