/* dt_controls.c -- ExtendRR, deck test: one move of a control at a time. See dt_controls.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "../../platform/input.h"
#include "dt_controls.h"

const struct dt_control_is DT_CONTROL[DT_CONTROLS] = {
    [DT_K_THRU]   = { "CURVE SWITCH", "Set CROSSFADER CURVE to THRU", "The next moves are not heard then.", RRP_KEY_XFCURVE, 1 },
    [DT_K_CROSS]  = { "CROSSFADER", "Move the CROSSFADER", "All the way left, then right. Let go.", RRP_KEY_CROSSFADER, 0 },
    [DT_K_MIC]    = { "MIC SWITCH", "Switch MIC off", "The next moves are not heard then.", RRP_KEY_MICSW, 1 },
    [DT_K_MICLOW] = { "MIC EQ LOW", "Turn MIC EQ LOW", "All the way left, then right. Let go.", RRP_KEY_MICLOW, 0 },
    [DT_K_MICHI]  = { "MIC EQ HI", "Turn MIC EQ HI", "All the way left, then right. Let go.", RRP_KEY_MICHI, 0 },
    [DT_K_AUXOFF] = { "AUX SWITCH", "Switch AUX off", "The next moves are not heard then.", RRP_KEY_AUXSW, 1 },
    [DT_K_AUX]    = { "AUX KNOB", "Turn AUX LEVEL", "All the way left, then right. Let go.", RRP_KEY_AUXLV, 0 },
};

static void next_move(struct dt_controls *c, int i, long now) { c->at = i; c->since = c->moved = now; }
void dt_controls_begin(struct dt_controls *c, long now)
{
    memset(c, 0, sizeof *c);
    for (int i = 0; i < DT_CONTROLS; i++) { struct dt_move *m = &c->m[i]; m->now = m->least = m->most = m->engine_least = m->engine_most = m->still_least = m->still_most = -1; }
    next_move(c, 0, now);
}
static void still_again(struct dt_move *m) { m->still_least = m->still_most = m->now; m->still_events = 0; }
void dt_controls_key(struct dt_controls *c, unsigned id, int32_t v, long now)
{
    if (c->at >= DT_CONTROLS || !DT_CONTROL[c->at].key || id != DT_CONTROL[c->at].key) return;
    struct dt_move *m = &c->m[c->at];
    m->events++;
    if (!DT_CONTROL[c->at].is_switch && (v < 0 || v > 1023)) { m->odd++; return; }
    int32_t by = m->now < 0 ? DT_K_HAND + 1 : v - m->now;
    m->now = v;
    if (m->least < 0 || v < m->least) m->least = v;
    if (v > m->most) m->most = v;
    if (m->state == DT_KS_STILL) {               /* a small step now and then is jitter; a big one, or away from where it stood, is the hand again */
        if (by <= DT_K_HAND && by >= -DT_K_HAND && v - m->still_least <= 2 * DT_K_HAND && m->still_most - v <= 2 * DT_K_HAND) {
            m->still_events++;
            if (v < m->still_least) m->still_least = v;
            if (v > m->still_most) m->still_most = v;
            return;
        }
        m->state = DT_KS_MOVES; c->moved = now;
        return;
    }
    if (m->state == DT_KS_WAITS) m->state = DT_KS_MOVES;
    if (by > 2 || by < -2) c->moved = now;       /* a slow hand counts too */
}
int dt_controls_tick(struct dt_controls *c, int off, int32_t engine, long now)
{
    if (c->at >= DT_CONTROLS) return 0;
    struct dt_move *m = &c->m[c->at]; int was = m->state, sw = DT_CONTROL[c->at].is_switch;
    if (engine >= 0) { if (m->engine_least < 0 || engine < m->engine_least) m->engine_least = engine; if (engine > m->engine_most) m->engine_most = engine; }
    if (sw) {
        if (off == 1 || (off < 0 && m->events && now - c->moved >= DT_K_REST_MS)) m->state = DT_KS_DONE;
    } else {
        int ends = m->least >= 0 && m->least <= DT_K_ENDS && m->most >= 1023 - DT_K_ENDS;
        if (m->state == DT_KS_MOVES && ends && now - c->moved >= DT_K_REST_MS) { m->state = DT_KS_STILL; still_again(m); c->moved = now; }
        else if (m->state == DT_KS_STILL && now - c->moved >= DT_K_STILL_MS) m->state = DT_KS_DONE;
    }
    if (m->state != DT_KS_DONE && now - c->since >= DT_K_WAIT_MS) m->state = m->events ? DT_KS_DONE : DT_KS_SILENT;
    if (m->state >= DT_KS_DONE) { next_move(c, c->at + 1, now); return 1; }
    return m->state != was;
}
void dt_controls_skip(struct dt_controls *c, int done, long now)
{
    if (c->at >= DT_CONTROLS) return;
    c->m[c->at].state = done && DT_CONTROL[c->at].is_switch ? DT_KS_DONE : DT_KS_SKIPPED;
    next_move(c, c->at + 1, now);
}
int32_t dt_jitter(const struct dt_move *m) { return m->still_least < 0 ? -1 : m->still_most - m->still_least; }
void dt_control_says(char *o, unsigned cap, const struct dt_controls *c, int i)
{
    const struct dt_move *m = &c->m[i]; int32_t j = dt_jitter(m);
    if (i > c->at || (i == c->at && m->state < DT_KS_DONE)) snprintf(o, cap, "not tested");
    else if (m->state == DT_KS_SKIPPED) snprintf(o, cap, "skipped");
    else if (DT_CONTROL[i].is_switch) snprintf(o, cap, m->state == DT_KS_SILENT ? "WRONG POSITION" : m->events ? "works" : "in position");
    else if (!m->events) snprintf(o, cap, "NO SIGNAL");
    else if (m->least < 0) snprintf(o, cap, "SIGNAL WITHOUT A VALUE");
    else if (j < 0) snprintf(o, cap, "%d to %d only", (int)m->least, (int)m->most);
    else snprintf(o, cap, j ? "%d to %d, varies by %d" : "%d to %d, steady", (int)m->least, (int)m->most, (int)j);
}
