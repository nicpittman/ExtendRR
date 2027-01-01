/* visual_party.c -- ExtendRR: the visualiser, scene PARTY: the laser show of LASERS, seen from the back of the floor.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The crowd that was in LASERS until test14 has a picture of its own, for whoever wants it: AUTO never takes it. It nods on the beat, and at
 * a drop, and only there, some put a hand up. It stands on the strip and hides the stage's edge.
 *
 * The crowd is drawn once, when the scene starts, into b.full[1], which the show leaves free; after that each guest is only moved up and
 * down. Everything behind it is visual_lasers.c.
 */
#include "visual_int.h"

#define TALL  60                          /* rows of a crowd's picture */
#define HEAD  34                          /* where a head's middle is in it */
#define FLOOR 5                           /* l->a[]: where they stand */
#define PEOPLE(p, row, up) ((p)->l.b.full[1] + ((row) * 2 + (up)) * TALL * LW)
_Static_assert(4 * TALL * LW <= sizeof((struct lite *)0)->b.full[1], "both rows, with and without hands");

static void spot(uint8_t *o, float x, float y, float r, int in, int rim)      /* a disc with a light upper edge; 0 = nothing there */
{
    for (int j = imax((int)(y - r - 1), 0); j <= imin((int)(y + r + 1), TALL - 1); j++)
        for (int i = imax((int)(x - r - 1), 0); i <= imin((int)(x + r + 1), LW - 1); i++) {
            float dx = (float)i - x, dy = (float)j - y, d = vis_sqrt(dx * dx + dy * dy); uint8_t *q = o + j * LW + i;
            if (d > r) continue;
            int l = in + (int)((float)rim * f01(d - r + 2) * f01(0.55f - dy / r)); *q = (uint8_t)imax(l, d > r - 1.6f ? *q : 0);
        }
}
static void people(struct vis_priv *p)
{
    for (int row = 0; row < 2; row++) {
        const float wide = row ? 24 : 19;
        for (int i = 0; (float)i * wide < LW + wide; i++) {
            const uint32_t h = vis_hash((uint32_t)(i + 40 * row + p->variant * 100) + 300); const float size = (row ? 8.6f : 6.4f) + (float)(h & 3) * 0.5f, x = ((float)i + 0.5f) * wide + (float)(h >> 2 & 3) - 1.5f, neck = size * 0.8f;
            const int hands = (int)(h >> 13 & 7);              /* one in two has a hand to put up, one in eight both */
            for (int up = 0; up < 2; up++) {
                uint8_t *o = PEOPLE(p, row, up);
                for (int y = HEAD + (int)neck; y < TALL; y++) {      /* shoulders */
                    const float half = fclamp(size * 0.45f + (float)(y - HEAD - (int)neck) * 1.7f, 0, wide * 0.56f); const int l = (int)(x - half), r = (int)(x + half);
                    for (int k = imax(l, 0); k <= imin(r, LW - 1); k++) o[y * LW + k] = (uint8_t)(2 + (imin(k - l, r - k) < 2 && half < wide * 0.55f ? 70 : 0));
                }
                for (int k = -1; up && k <= 1; k += 2) if (hands == 0 || (hands < 5 && (hands & 1) == (k > 0))) for (float j = 0; j < 23; j += 1.0f) spot(o, x + (float)k * (size + 0.4f + j * 0.05f), (float)HEAD + 8 - j * 1.1f, row ? 2.3f : 1.8f, 2, j > 21 ? 150 : 40);
                spot(o, x, HEAD, size, 2, 170);
            }
            for (int k = imax((int)((float)i * wide), 0); k < imin((int)((float)(i + 1) * wide), LW); k++) p->l.s.crowd.man[row][k] = (uint8_t)(1 + (h >> 6 & 127));
        }
    }
}
void vis_party_start(struct vis_priv *p) { vis_lasers_start(p); people(p); }

void vis_party_step(struct vis_priv *p, const struct feel *f)
{
    struct lite *l = &p->l; const float w = p->m.w, nod = w * (f->beat < 0.25f ? f->beat * 4 : 1 - (f->beat - 0.25f) / 0.75f);
    vis_lasers_step(p, f);
    l->a[FLOOR] = (float)(LH - p->lift / 2);
    for (int row = 0; row < 2; row++)
        for (int x = 0; x < LW; x++) {
            const float mine = (float)l->s.crowd.man[row][x] / 128; const int hands = w * f->drop > 0.12f + 0.4f * mine;
            l->s.crowd.up[row][x] = (uint8_t)((int)((2.5f + 3 * mine) * nod * (0.4f + 0.6f * f->level) + 1.5f + 1.5f * fsin(p, f->t * 0.2f + mine)) | hands << 7);
        }
    for (int i = 0; i < 256; i++) l->s.crowd.rim[i] = (uint8_t)(i < 3 ? 6 : (float)i * (0.16f + 0.4f * f->level + 0.35f * f->kick) * w);
}
void vis_party_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h)
{
    const struct lite *l = &p->l; const int floor = (int)l->a[FLOOR], warm = p->m.share[1] > p->m.share[0];
    vis_lasers_row(p, y, v, h);
    if (y >= floor) memset(v, 0, LW);
    for (int row = 0; row < 2; row++) {
        const int top = floor - (row ? 16 : 32) - HEAD; if (y < top - 12) continue;
        for (int x = 0; x < LW; x++) {
            const int up = l->s.crowd.up[row][x], j = y - top + (up & 127); if (j < 0) continue;
            const int c = PEOPLE(p, row, up >> 7)[imin(j, TALL - 1) * LW + x]; if (!c) continue;
            v[x] = (uint8_t)(l->s.crowd.rim[c] >> !row); h[x] = warm ? 255 : 0;           /* lit by the heads of the deck that is louder */
        }
    }
}
