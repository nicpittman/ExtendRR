/* glide_core.c -- ExtendRR: tempo glide, the sums. See glide_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "glide_core.h"
static float mag(float v) { return v < 0 ? -v : v; }

float gl_value(float s, int range, int step, int *no)
{
    float steps = s * (float)(range * 100) / (float)step;
    int k = (int)(steps < 0 ? steps - 0.5f : steps + 0.5f), most = range * 100 / step;
    if (k > most) k = most;
    if (k < -most) k = -most;
    if (no) *no = k;
    float v = k ? ((float)k + (k < 0 ? -0.5f : 0.5f)) * (float)step / (float)(range * 100) : 0.0f;
    return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}
void gl_go(struct glide *g, long now, float s, float to, int len, int home)
{
    g->state = GL_RUN; g->home = home; g->len = len > 0 ? len : 1; g->t0 = now; g->step_no = 1 << 30;
    g->s = g->from = s; g->to = to; g->was = g->hand;
}
int gl_tick(struct glide *g, long now, int range, int step)
{
    int no;
    if (g->state != GL_RUN) return 0;
    if (now - g->t0 >= g->len) {
        g->s = g->to; g->state = mag(g->hand - g->to) < GL_NEAR ? GL_FREE : GL_HOLD; g->was = g->hand;
        return 2;
    }
    float v = gl_value(g->from + (g->to - g->from) * (float)(now - g->t0) / (float)g->len, range, step, &no);
    if (no == g->step_no) return 0;
    g->step_no = no; g->s = v;
    return 1;
}
int gl_slider(struct glide *g, float v)
{
    float was = g->hand;
    g->hand = v;
    if (g->state == GL_FREE) return GL_PASS;
    if (mag(v - g->was) <= GL_MOVE) return GL_TAKE;                /* only its noise */
    int ended = g->state == GL_RUN;
    g->state = GL_HOLD;
    if (mag(v - g->s) > GL_NEAR && (was - g->s) * (v - g->s) > 0) return ended ? GL_STOP : GL_TAKE;
    g->state = GL_FREE;
    return GL_CATCH;
}
