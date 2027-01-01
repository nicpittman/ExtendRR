/* dc_teach.c -- ExtendRR, deck 3: the rule of "Show me how" (dc_teach.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "dc_core.h"
#include "dc_eq.h"
#include "dc_sync.h"
#include "dc_teach.h"

void teach_begin(struct teach_run *r, long ms) { memset(r, 0, sizeof *r); r->on = 1; r->since = ms; }
/* what is missing for this step; -1 = it is done */
static int missing(int step, const struct teach_in *in)
{
    int plays = in->x == DC_X_PLAYS && !in->coming;
    if (step > TEACH_LOAD && in->x < DC_X_STANDS) return in->x == DC_X_LOADS ? TW_LOADS : TW_NOT_PLAYING;
    if (step > TEACH_PLAY && step < TEACH_BACK && !plays) return in->coming ? TW_BAR : TW_NOT_PLAYING;
    if (in->one == 1 && step >= TEACH_FADER && step < TEACH_BACK && in->side < 0) return TW_SIDE;          /* FADER 1 and LOW 1 are deck 3's with the hands on it */
    if ((step == TEACH_HEAR || step == TEACH_TIME) && !in->cue) return TW_CUE;
    switch (step) {
    case TEACH_LOAD:  return in->x >= DC_X_STANDS ? -1 : in->x == DC_X_LOADS ? TW_LOADS : in->x == DC_X_FAILED ? TW_FAILED : TW_YOU;
    case TEACH_PLAY:  return plays ? -1 : in->coming ? TW_BAR : TW_YOU;
    case TEACH_HEAR:  return in->mixing <= 700 && in->level >= 50 ? -1 : in->level < 50 && in->mixing <= 700 ? TW_SILENT : TW_YOU;
    case TEACH_TIME:  return in->time == DC_T_AHEAD ? TW_EARLY : in->time == DC_T_BEHIND ? TW_LATE : TW_LISTEN;          /* teach_step() waits until it has been heard */
    case TEACH_FADER: if (in->one == 2 && in->picks == -1) return TW_MIC; return in->xf == DC_XF_NOT_THRU ? TW_THRU : in->xf == DC_XF_OPEN && in->pct >= 50 ? -1 : in->one && in->xf == DC_XF_LOCKED ? in->one == 2 ? TW_LEFT : TW_DOWN : TW_YOU;
    case TEACH_BASS:  return in->one == 2 && in->picks < 0 ? in->picks == -2 ? -1 : TW_MIC : in->one ? TW_YOU : in->picks == -2 || in->low >= -10 ? -1 : in->picks < 0 ? TW_MIC : in->picks & DC_EQ_LOW ? TW_LEFT : TW_YOU;         /* somebody else has the knobs: nothing to learn here */
    case TEACH_OUT:   return in->xf == DC_XF_NOT_THRU ? TW_THRU : !in->pct ? -1 : TW_YOU;
    default:          return in->side < 0 ? -1 : TW_YOU;
    }
}
int teach_step(struct teach_run *r, const struct teach_in *in)
{
    struct teach *t = &r->t; int m;
    if (!r->on) return 0;
    if (in->side >= 0) t->side = (uint8_t)in->side;
    t->one = in->one;
    if (in->over && !t->done && t->step != TEACH_LOAD) r->since = in->ms;          /* nobody reads it now */
    if (!t->done) {
        m = missing(t->step, in);
        if (in->one && t->step == TEACH_BASS && m == TW_YOU) { if (in->low <= -90) r->low = 1; m = !r->low ? TW_LEFT : in->low >= -10 ? -1 : TW_YOU; }          /* it has its bass, as every deck: off, and on again */
        if (t->step == TEACH_TIME) { if (m != TW_LISTEN || in->over || !r->in) r->in = in->ms; else if (in->ms - r->in >= TEACH_TIME_MS) m = -1; }
        t->wait = (uint8_t)(m < 0 ? TW_YOU : m);
        if (m < 0 && in->ms - r->since >= TEACH_READ_MS) { t->done = 1; r->ok = in->ms; }
        return 0;
    }
    if (in->ms - r->ok < TEACH_DONE_MS || in->over) return 0;
    if (t->step + 1 >= TEACH_STEPS) { r->on = 0; return 1; }
    t->step++; t->done = 0; t->wait = TW_YOU; r->since = in->ms; r->in = 0; r->low = 0;
    return 0;
}
