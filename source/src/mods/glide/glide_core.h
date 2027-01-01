/* glide_core.h -- ExtendRR: tempo glide, the sums (no player addresses, no clock: tested on a computer).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A tempo is a slider value here, -1..1, as the player takes it: tempo = value x range, rounded to its steps.
 * While the tempo is not where the slider stands (RUN, HOLD), the slider's own events are kept from the player,
 * until it is moved to, or past, the tempo that plays: from there on it is the slider's again.
 */
#ifndef GLIDE_CORE_H
#define GLIDE_CORE_H
#define GL_MOVE 0.012f                    /* the slider moved: more than it wavers by itself */
#define GL_NEAR 0.006f                    /* the slider is there */
enum { GL_FREE, GL_RUN, GL_HOLD };
enum { GL_PASS, GL_TAKE, GL_STOP, GL_CATCH };      /* a slider event: the player's; kept; kept and the glide ends; the player's again */
struct glide {
    int   state, home, len, step_no;      /* home: to the track's own BPM, else back to the slider; len in ms */
    long  t0;
    float s, from, to, hand, was;         /* the value set; the slider: now, and when it began */
};
float gl_value(float s, int range, int step, int *no);                 /* the middle of the player's step: rounding cannot miss it */
void  gl_go(struct glide *g, long now, float s, float to, int len, int home);
int   gl_tick(struct glide *g, long now, int range, int step);         /* 0 nothing new, 1 set g->s, 2 set it: arrived */
int   gl_slider(struct glide *g, float v);
#endif
