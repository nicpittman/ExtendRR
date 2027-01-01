/* dt_controls.h -- ExtendRR, deck test: which controls could be deck 3's own? One move at a time. Numbers in, numbers out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The cross fader and the knobs of MIC and AUX are free while nobody uses a microphone. For each this says, from the real player:
 * does it arrive, over what range (0 .. 1023), and how steadily does it stand (what it still says while nobody touches it).
 * The switches first: with the fader curve at THRU, MIC OFF and AUX OFF none of these moves is heard. Nothing is kept from the
 * player and nothing is changed: it only listens.
 */
#ifndef XRR_DT_CONTROLS_H
#define XRR_DT_CONTROLS_H
#include <stdint.h>

enum dt_control { DT_K_THRU, DT_K_CROSS, DT_K_MIC, DT_K_MICLOW, DT_K_MICHI, DT_K_AUXOFF, DT_K_AUX, DT_CONTROLS };
extern const struct dt_control_is { const char *name, *ask, *how; unsigned key; uint8_t is_switch; } DT_CONTROL[DT_CONTROLS];

enum { DT_KS_WAITS, DT_KS_MOVES, DT_KS_STILL, DT_KS_DONE, DT_KS_SKIPPED, DT_KS_SILENT };              /* SILENT: nothing ever came */
struct dt_move {
    uint8_t  state;
    int32_t  now, least, most;           /* what the panel sent, 0 .. 1023; -1 = nothing yet */
    int32_t  engine_least, engine_most;  /* what the sound engine has for it, 0 .. 1000; -1 = not asked */
    uint32_t events, odd;                /* odd: values outside 0 .. 1023 */
    int32_t  still_least, still_most; uint32_t still_events;         /* while nobody touches it: the jitter */
};
struct dt_controls { struct dt_move m[DT_CONTROLS]; int at; long since, moved; };          /* at: DT_CONTROLS = all are done */

#define DT_K_ENDS    24                  /* so near to 0 and 1023 counts as the end */
#define DT_K_REST_MS 500                 /* so long nothing big came: the hand is off */
#define DT_K_STILL_MS 2000               /* then so long is looked how steadily it stands */
#define DT_K_WAIT_MS 25000               /* nobody moved it, or it does not arrive */
#define DT_K_HAND    12                  /* a step larger than this is a hand, not jitter */

void dt_controls_begin(struct dt_controls *c, long now);
/* a key of the player, any of them. v: where it stands (op 5), or the word of a switch */
void dt_controls_key(struct dt_controls *c, unsigned id, int32_t v, long now);
/* off: the switch of this move stands as asked: 1 yes, 0 no, -1 cannot tell; engine: 0 .. 1000 or -1. 1 = something changed on the screen */
int  dt_controls_tick(struct dt_controls *c, int off, int32_t engine, long now);
void dt_controls_skip(struct dt_controls *c, int done, long now);    /* BACK: this move is left out; done 1 = PUSH, "it stands there already" */
int32_t dt_jitter(const struct dt_move *m);                          /* how far it wandered while nobody touched it; -1 = not measured */
/* "arrives, 0 to 1023, steady to 1" */
void dt_control_says(char *out, unsigned cap, const struct dt_controls *c, int i);
#endif
