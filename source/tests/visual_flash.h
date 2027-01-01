/* visual_flash.h -- counts flashes in a run of 800 x 480 RGB565 pictures. Shares no code with the visualiser.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * After WCAG 2.x "three flashes or below threshold": a flash is a pair of opposing changes in relative
 * luminance of 10 % of white or more, where the darker state is below 80 %. Counted three ways:
 *   whole   the mean of the whole screen
 *   area    960 blocks of 20 x 20 pixels, each on its own: the share of the screen whose blocks
 *           flashed more than three times within the last second, whether together or not (stricter
 *           than WCAG, which only counts what flashes at the same time)
 *   red     the mean of the whole screen in saturated red: R / (R + G + B) >= 0.8, change over 20 of 320
 */
#ifndef VISUAL_FLASH_H
#define VISUAL_FLASH_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#define FL_BLOCKS 960
#define FL_KEEP   64
struct fl_one { float turn; int dir, n; float at[FL_KEEP]; };          /* turn: the last extreme; at: times of changes */
struct flashes { struct fl_one whole, red, block[FL_BLOCKS]; int most, most_red; float most_area; double sum; int pictures; };

static float fl_lin[64], fl_lin5[32];
static void fl_start(struct flashes *f)
{
    memset(f, 0, sizeof *f);
    for (int i = 0; i < 64; i++) { double v = i / 63.0; fl_lin[i] = (float)(v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4)); }
    for (int i = 0; i < 32; i++) { double v = i / 31.0; fl_lin5[i] = (float)(v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4)); }
}
/* a new value; -> flashes (pairs of changes) that ended or began within the last second */
static int fl_step(struct fl_one *o, float v, float t, float least, float dark)
{
    if (!o->dir) {                                             /* before the first change: turn = where it started */
        if (o->n == 0 && o->at[0] == 0) { o->turn = v; o->at[0] = -100; }
        if (v - o->turn >= least && o->turn < dark) { o->dir = 1; goto change; }
        if (o->turn - v >= least && v < dark) { o->dir = -1; goto change; }
        return 0;
    }
    if (o->dir > 0) { if (v > o->turn) o->turn = v; else if (o->turn - v >= least && v < dark) { o->dir = -1; goto change; } }
    else { if (v < o->turn) o->turn = v; else if (v - o->turn >= least && o->turn < dark) { o->dir = 1; goto change; } }
    goto count;
change:
    o->turn = v; o->at[o->n++ % FL_KEEP] = t;
count:;
    int c = 0;
    for (int i = 0; i < o->n && i < FL_KEEP; i++) if (t - o->at[i] < 1.0f && t >= o->at[i]) c++;
    return c / 2;
}
static void fl_picture(struct flashes *f, const uint16_t *px, float t)
{
    double all = 0, red = 0; int over = 0;
    for (int b = 0; b < FL_BLOCKS; b++) {
        float sum = 0;
        for (int y = 0; y < 20; y++) {
            const uint16_t *q = px + (b / 40 * 20 + y) * 800 + b % 40 * 20;
            for (int x = 0; x < 20; x++) {
                float r = fl_lin5[q[x] >> 11], g = fl_lin[q[x] >> 5 & 63], bl = fl_lin5[q[x] & 31];
                sum += 0.2126f * r + 0.7152f * g + 0.0722f * bl;
                if (r > 0.8f * (r + g + bl)) red += (r - g - bl > 0 ? r - g - bl : 0) * 320;
            }
        }
        all += sum;
        if (fl_step(&f->block[b], sum / 400, t, 0.10f, 0.80f) > 3) over++;
    }
    int n = fl_step(&f->whole, (float)(all / 384000), t, 0.10f, 0.80f), r = fl_step(&f->red, (float)(red / 384000), t, 20, 1e9f);
    if (n > f->most) f->most = n;
    if (r > f->most_red) f->most_red = r;
    if ((float)over / FL_BLOCKS > f->most_area) f->most_area = (float)over / FL_BLOCKS;
    f->sum += all / 384000; f->pictures++;
}
#endif
