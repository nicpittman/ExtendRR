/* mix_hand.c -- ExtendRR: AUTOMIX, a hand takes over. See mix_hand.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "mix_hand.h"

#define LOW_WAY  64                      /* so far up with LOW, and the bass is back */
#define LOW_MOVE 3                       /* less is the knob's own noise */
#define FILL_MS  700                     /* the other song comes up in no less than this, however fast the fader was */

static int all_one(const struct mx_hand *h) { return h->vol[0] >= 1 && h->vol[1] >= 1 && h->bass[0] >= 1 && h->bass[1] >= 1; }
static void up(float *v, float to, float most)
{
    if (to > 1) to = 1;
    if (to > *v) *v = to - *v > most ? *v + most : to;
}
void mx_hand_take(struct mx_hand *h, const float vol[2], const float bass[2], const int level[2], const int low[2])
{
    memset(h, 0, sizeof *h);
    for (int d = 0; d < 2; d++) {
        h->vol[d] = h->v0[d] = vol[d]; h->bass[d] = h->b0[d] = bass[d];
        h->level0[d] = level[d]; h->low0[d] = low[d];
    }
}
int mx_hand_step(struct mx_hand *h, const int level[2], const int low[2], const int plays[2], int ms)
{
    float most = (float)ms / FILL_MS;
    for (int d = 0; d < 2; d++) {
        int o = !d;
        if (!plays[d] || level[d] <= 0) { h->vol[d] = h->bass[d] = h->v0[d] = h->b0[d] = 1; h->out[d] = 1; }         /* nothing of it is heard */
        else if (level[d] < h->level0[d]) { float x = 1 - (float)level[d] / (float)h->level0[d]; if (x > h->out[d]) h->out[d] = x; }
        else if (h->level0[d] < 256) up(&h->vol[d], h->v0[d] + (1 - h->v0[d]) * (float)(level[d] - h->level0[d]) / (float)(256 - h->level0[d]), most);
        up(&h->vol[o], h->v0[o] + (1 - h->v0[o]) * h->out[d], most);
        up(&h->bass[o], h->b0[o] + (1 - h->b0[o]) * h->out[d], most);
        if (low[d] < h->low0[d]) h->low0[d] = low[d];
        else if (low[d] > h->low0[d] + LOW_MOVE) up(&h->bass[d], h->b0[d] + (1 - h->b0[d]) * (float)(low[d] - h->low0[d]) / LOW_WAY, 1);
    }
    return all_one(h);
}
int mx_hand_home(struct mx_hand *h, int ms, int whole_ms)
{
    float by = (float)ms / (float)whole_ms;
    for (int d = 0; d < 2; d++) { up(&h->vol[d], 1, by); up(&h->bass[d], 1, by); }
    return all_one(h);
}
