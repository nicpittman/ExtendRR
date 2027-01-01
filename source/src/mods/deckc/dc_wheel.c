/* dc_wheel.c -- ExtendRR, deck C: the jog wheel with VINYL on. See dc_wheel.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "dc_wheel.h"
#include "../colorfx/cfx_dsp.h"          /* cfx_exp2, cfx_log2: no C library */

#define REST       0.06f                 /* the player's own limit for a wheel that stands */
#define HAND_TIMES 1.25f                 /* thrown, and faster than this times + this much more: a hand gave it a push. As in jogadjust.c */
#define HAND_MORE  0.1f
#define QUIET_MS   100                   /* a wheel that turns says so every 2 ms, 49 at the longest (a player's log). Nothing for so long: it stands */

static float size(float v) { return v < 0 ? -v : v; }
static void lead(struct dc_wheel_do *o, float v, int ms) { *o = (struct dc_wheel_do){ 1, 1, v, ms }; }
static void over(struct dc_wheel *w, int ms, struct dc_wheel_do *o) { w->st = DC_WL_OFF; *o = (struct dc_wheel_do){ 1, 0, 0, ms }; }

static void hold(struct dc_wheel *w, int ms, struct dc_wheel_do *o) { w->st = DC_WL_HAND; w->turned = 0; w->v = 0; lead(o, 0, ms); }
/* the speed the song gets of a wheel that was thrown and has this one now */
static float shape(const struct dc_wheel *w, int x, float a)
{
    float r = x ? w->to * cfx_exp2(cfx_exp2((float)x * -0.2f) * cfx_log2(a / w->from)) : a;
    return r < w->to ? r : w->to;
}
static void thrown(struct dc_wheel *w, const struct dc_wheel_in *i, float v, struct dc_wheel_do *o)
{
    float a = size(v), was = size(w->v);
    if ((v < 0) != (w->v < 0) || a > was * HAND_TIMES + HAND_MORE) w->from = w->to = a;           /* pushed on, or turned round: a new throw */
    w->v = v;
    if (a < REST) { over(w, i->start_ms, o); return; }
    a = shape(w, i->adjust, a);
    if (v > 0 ? a <= i->song : a < REST) over(w, i->start_ms, o); else lead(o, v < 0 ? -a : a, 0);
}
void dc_wheel_touch(struct dc_wheel *w, const struct dc_wheel_in *i, int down, struct dc_wheel_do *o)
{
    memset(o, 0, sizeof *o);
    w->down = down;
    if (down) { if (i->plays && i->vinyl) { hold(w, i->stop_ms, o); w->at = i->ms; } return; }
    if (w->st != DC_WL_HAND) return;
    if (!i->plays) { w->st = DC_WL_OFF; return; }
    if (i->ms - w->at > QUIET_MS || size(w->v) < REST) { over(w, i->start_ms, o); return; }
    w->st = DC_WL_FREE; w->from = w->to = size(w->v);
    thrown(w, i, w->v, o);
}
int dc_wheel_turn(struct dc_wheel *w, const struct dc_wheel_in *i, float v, struct dc_wheel_do *o)
{
    memset(o, 0, sizeof *o);
    if (w->st == DC_WL_OFF || !i->plays) return 0;
    w->at = i->ms;
    if (w->st == DC_WL_FREE) { thrown(w, i, v, o); return 1; }
    if (size(v) >= REST) w->turned = 1;          /* until then the song is still slowing down */
    w->v = v;
    if (w->turned) lead(o, size(v) < REST ? 0 : v, 0);
    return 1;
}
void dc_wheel_look(struct dc_wheel *w, const struct dc_wheel_in *i, struct dc_wheel_do *o)
{
    memset(o, 0, sizeof *o);
    if (!i->plays) { w->st = DC_WL_OFF; return; }                /* PLAY, CUE: the engine has let go of it by itself */
    if (w->st == DC_WL_OFF) { if (w->down && i->vinyl) { hold(w, 0, o); w->at = i->ms; } return; }        /* PLAY was pressed with a hand on it: it waits for that */
    if (!i->vinyl) { over(w, 0, o); return; }
    if (i->ms - w->at <= QUIET_MS) return;
    if (w->st == DC_WL_FREE) over(w, i->start_ms, o);
    else if (size(w->v) >= REST) { w->v = 0; lead(o, 0, 0); }
}
float dc_wheel_nudge(float v)
{
    float a = (size(v) - 0.5f) * 0.08f;
    a = a < 0 ? 0 : a > 0.42f ? 0.42f : a;
    return v < 0 ? -a : a;
}
