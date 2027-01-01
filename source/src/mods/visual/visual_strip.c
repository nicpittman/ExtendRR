/* visual_strip.c -- ExtendRR: the visualiser, both tracks along the bottom of the picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Deck 1 above deck 2, on one playhead and one time scale: beats that line up on the screen line up in the room, to half a column. The
 * waveform is the track's own, whatever the EQ does; a deck whose faders are down is dim. Marks: beats, the first of a bar
 * longer, and the cue points: hot cues in their own colour, with a flag. A deck that stands still is shown four times as
 * wide, so the first beat can be found and the cue set; when it plays both are on one scale again. On the right the time left and the BPM.
 * MASTER or SYNC stands at the left, on what has been played, and the master's BPM is amber as in CDJ View (SYNC in VJ View could not be seen).
 * A loop stands behind its deck's waveform, orange as on the decks, with its length in words. A deck that loads says LOADING.
 * The last 30 s: amber while the deck stands, red while it plays, and then number and time flash as in CDJ View.
 */
#include "visual_int.h"
#include "../keep/keep_sign.h"

#define X0   34                           /* the waveforms: X0 .. X0 + SW */
#define SW   556
#define HALF 13                           /* rows of a waveform above and below its middle */
#define TIME 704                          /* the time left ends here, the BPM has its own column behind it */
#define HEAD 200                          /* the playhead's column in them */
#define ZOOM 144179                       /* waveform entries per column x 65536 at 0 % pitch: 2.2, so that +16 % still ends inside struct sig's window */

static uint16_t to565(px_t c) { return (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu)); }
static void bar(uint16_t *px, int x, int mid, int half, uint16_t c) { for (int y = mid - half; y <= mid + half; y++) px[y * VIS_W + x] = c; }

#define MASTER RGB(255, 184, 40)             /* and its T_MASTER */
#define LOOP RGB(255, 144, 24)               /* CDJ View's T_LOOP */
static void field(uint16_t *px, int x0, int x1, int y0, int y1, uint16_t c) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) px[y * VIS_W + x] = c; }
static void disk_fill(void *px, int x, int y, int w, int h, uint16_t c) { field(px, x, x + w, y, y + h, c); }
/* The column of a place in the song, in tenths of a sample (441 = 1 ms): so far from the playhead, to the nearest one. Not over whole entries or from the
 * song's beginning: each deck was rounded at its own places then, and beats that are together stood up to two columns apart */
static int64_t col(const struct vis_deck *d, int64_t at, int32_t zoom) { double x = (double)(at - (int64_t)d->pos_smp * 10) * 65536.0 / (10.0 * VIS_SMP_PER_ENTRY * zoom) + 0.5; int64_t c = (int64_t)x; return HEAD + c - ((double)c > x); }
/* its columns in the lane, a .. b, cut off where the lane ends. 0 = nothing of it; else 1, + 2 where it begins is seen, + 4 where it ends */
static int loop_at(const struct vis_deck *d, int32_t zoom, int *a, int *b)
{
    if (!(d->have & VIS_LOOP) || !(d->have & VIS_POS) || d->loop_out <= d->loop_in) return 0;
    int64_t in = col(d, (int64_t)d->loop_in * 10, zoom), out = col(d, (int64_t)d->loop_out * 10, zoom);
    if (out < 0 || in > SW) return 0;
    *a = in < 0 ? 0 : (int)in; *b = out > SW ? SW : (int)out;
    return 1 | (in >= 0) << 1 | (out <= SW) << 2;
}
/* our own grid, in CDJ View's blue, and whose it is with its tempo; ? = we are not sure */
static void own_grid(const struct vis_deck *d, uint16_t *px, int mid, int32_t zoom, unsigned light)
{
    const px_t blue = px_mul(RGB(88, 176, 208), d->own_sure ? light : light * 5 / 9); const uint16_t c = to565(blue);
    const double left = (double)d->pos_smp / 44.1 - (double)HEAD * zoom / 65536 * 20 / 3; char t[16] = "OURS", *q = t + 4;
    double i = (left - d->own_first) / d->own_beat; i = i < 0 ? 0 : (double)(int64_t)i;
    for (int n = 0; n < 200; n++, i++) {
        const double ms = d->own_first + i * d->own_beat; const int64_t x = col(d, (int64_t)(ms * 441), zoom); const int one = d->own_one >= 0 && !(((int64_t)i - d->own_one) & 3);
        if (x >= SW || ms >= d->own_end) break;
        if (x >= 0) for (int y = 0; y < (one ? 5 : 3); y++) px[(mid - HALF - 1 + y) * VIS_W + X0 + x] = px[(mid + HALF + 1 - y) * VIS_W + X0 + x] = c;
    }
    const uint32_t v = (uint32_t)(600000 / d->own_beat + .5);
    if (!d->own_sure) *q++ = '?';
    *q++ = ' '; q = vis_num(q, v / 10); *q++ = '.'; *q++ = (char)('0' + v % 10); *q = 0;
    const int w = vis_text_w(t, 1) + 6;                                      /* small: the waveform ahead is what the DJ looks at */
    field(px, X0 + SW - w, X0 + SW, mid - 6, mid + 7, 0); vis_write(px, X0 + SW - w + 3, mid - 4, t, 1, blue, 256);
}
static void lane(const struct vis_deck *d, struct vis_priv *p, int i, uint16_t *px, int mid)
{
    const struct sig *g = vis_sig(p, i); const struct track *k = &p->track[i];
    unsigned light = d->have & VIS_LEVEL ? 144 + (unsigned)imin((int)(d->level & 0xffff), 256) * 112 / 256 : 256;          /* silent: darker, and still in its colour */
    char t[16] = { (char)('1' + i), 0 }, *q = t;
    px_t ink = px_mul(px_mix(g->main, 0xffffff, 60), light);
    int32_t pitch = d->have & VIS_PITCH ? iclamp(d->pitch_x100, -9000, 20000) : 0, zoom = (int32_t)((float)(ZOOM + (int32_t)((int64_t)ZOOM * pitch / 10000)) / (1 + 3 * fsmooth(p->near[i])));
    int64_t first = d->have & VIS_POS ? ((int64_t)d->pos_smp << 16) / VIS_SMP_PER_ENTRY / zoom - HEAD : 0;
    uint32_t left = d->have & VIS_LEFT ? d->left_ms : ~0u;
    int end = left < 30000, plays = d->have & VIS_PLAY && d->playing, lit = end && plays && left / (left < 15000 ? 250 : 500) & 1;
    if (lit) for (int y = mid - 14; y < mid + 14; y++) for (int x = 4; x < TIME + 6; x++) if (x < X0 - 6 || x >= TIME - 84) px[y * VIS_W + x] = to565(RGB(208, 20, 24));
    vis_write(px, 10, mid - 10, t, 3, lit ? 0xffffff : ink, 256);
    for (int x = 0; x < SW; x++) px[mid * VIS_W + X0 + x] = to565(px_mul(g->main, light / 3));
    if (d->have & VIS_LOADS) { vis_write(px, X0 + HEAD + 12, mid - 10, "LOADING", 3, 0xffffff, 256); return; }
    int la = 0, lb = 0, loop = loop_at(d, zoom, &la, &lb); uint16_t edge = to565(px_mul(LOOP, imax((int)light, 200)));
    if (loop) { field(px, X0 + la, X0 + lb, mid - HALF, mid + HALF + 1, to565(px_mul(LOOP, 60))); field(px, X0 + la, X0 + lb, mid, mid + 1, to565(px_mul(g->main, light / 3))); }
    if (g->real) {
        uint16_t c[2][3];
        for (int s = 0; s < 2; s++) { unsigned f = s ? light : light * 5 / 9; c[s][0] = to565(px_mul(g->main, f * 3 / 4)); c[s][1] = to565(px_mul(g->hot, f)); c[s][2] = to565(px_mul(0xffffff, f)); }
        for (int x = 0; x < SW; x++) {
            int64_t e = (first + x) * zoom >> 16, end = (first + x + 1) * zoom >> 16; int top[3] = { 0, 0, 0 };
            if (end <= e) end = e + 1;                        /* close up an entry is wider than a column */
            for (; e < end && e < (int64_t)k->count; e++) if (e >= 0) for (int b = 0; b < 3; b++) top[b] = imax(top[b], k->norm[b][d->bands[e * 3 + b]]);
            const uint16_t *w = c[x >= HEAD];
            if (top[0] > 8) bar(px, X0 + x, mid, top[0] * HALF / 255, w[0]);
            if (top[1] > 24) bar(px, X0 + x, mid, top[1] * (HALF * 9 / 13) / 255, w[1]);
            if (top[2] > 40) bar(px, X0 + x, mid, top[2] * (HALF * 5 / 13) / 255, w[2]);
        }
    }
    for (int b = 0; b < g->nbeat; b++) {
        int near = d->nbeats < 32768, one = near && d->beats[g->beat_at[b].no].in_bar == 1;
        int64_t x = near ? col(d, (int64_t)d->beats[g->beat_at[b].no].ms * 441, zoom) : HEAD + (int64_t)g->beat_at[b].at * 65536 / zoom;
        if (x < 0 || x >= SW) continue;
        uint16_t c = to565(px_mul(0xffffff, one ? light : light / 2));
        for (int y = 0; y < (one ? 5 : 3); y++) px[(mid - HALF - 1 + y) * VIS_W + X0 + x] = px[(mid + HALF + 1 - y) * VIS_W + X0 + x] = c;
    }
    if (d->own_beat > 100 && d->own_beat < 3000 && d->own_first >= 0 && d->own_first < 1e8 && d->have & VIS_POS && !(d->have & VIS_GRID)) own_grid(d, px, mid, zoom, light);
    for (uint32_t j = 0; d->have & VIS_CUES && d->have & VIS_POS && j < d->ncues && j < VIS_MAX_CUES; j++) {
        const struct vis_cue *u = &d->cues[j]; int64_t x = col(d, (int64_t)u->smp * 10, zoom);
        if (x < 0 || x >= SW - (u->hot == VIS_CUE_PLAN ? 8 : 6)) continue;
        uint16_t c = to565(px_mul(RGB(u->rgb[0], u->rgb[1], u->rgb[2]), imax((int)light, 150))), *o = px + X0 + x;
        if (u->hot == VIS_CUE_PLAN) {                         /* Automix's: a dashed line and a hollow flag, dark beside it */
            for (int y = -HALF; y <= HALF; y++) for (int w = -(x > 0); w < 8; w++) if (w < 3 || y < 8 - HALF) o[(mid + y) * VIS_W + w] = w == 0 ? (y + HALF) % 6 < 4 || y < 7 - HALF ? c : 0 : w > 0 && w < 7 && y < 7 - HALF && (w == 6 || y == -HALF || y == 6 - HALF) ? c : 0;
            continue;
        }
        for (int y = mid - HALF; y <= mid + HALF; y++) o[y * VIS_W] = c;
        for (int y = 0; y < 6; y++) for (int w = 0; w < (u->hot ? 6 : 6 - y); w++) o[(mid - HALF + y) * VIS_W + w] = c;
    }
    int says = X0 + 4;                                        /* the words on what has been played, one after the other; they end before the playhead */
    if (d->have & (VIS_MASTER | VIS_SYNC)) {                  /* the master follows nobody: its SYNC says nothing */
        const int m = (d->have & VIS_MASTER) != 0; const char *n = m ? "MASTER" : "SYNC"; const int w = vis_text_w(n, 2) + 10;
        field(px, says, says + w, mid - 10, mid + 11, to565(px_mul(m ? MASTER : 0xffffff, imax((int)light, 200)))); vis_write(px, says + 5, mid - 7, n, 2, 0, 256);
        says += w + 4;
    }
    if (loop) {
        char n[sizeof d->loop_name + 1]; int w, l = 0; while (l < (int)sizeof d->loop_name && d->loop_name[l] >= ' ' && d->loop_name[l] <= 'Z') { n[l] = d->loop_name[l]; l++; }
        n[l] = 0; w = vis_text_w(n, 2) + 10;
        field(px, X0 + la, X0 + lb, mid - HALF, mid - HALF + 2, edge);
        if (loop & 2) field(px, X0 + la, X0 + imin(la + 2, SW), mid - HALF, mid + HALF + 1, edge);
        if (loop & 4) field(px, X0 + imax(lb - 2, 0), X0 + lb, mid - HALF, mid + HALF + 1, edge);
        if (w < 11 || w > 150 || says + w > X0 + HEAD - 2) w = 0;
        field(px, says, says + w, mid - 10, mid + 11, edge); if (w) vis_write(px, says + 5, mid - 7, n, 2, 0, 256);
    }
    if (xrr_keep_sign && xrr_keep_sign(i)) ks_disk(px, disk_fill, X0 + SW + 7, mid - UI_DISK / 2, xrr_keep_sign(i), 0xffff, 0x528a, 0xfdc5, 0xd0a3);      /* its song is in memory (../keep) */
    if (d->have & VIS_LEFT) {
        uint32_t s = left / 1000;
        *q++ = '-'; q = vis_num(q, s / 60 > 999 ? 999 : s / 60); *q++ = ':'; *q++ = (char)('0' + s % 60 / 10); *q++ = (char)('0' + s % 10); *q = 0;
        vis_write(px, TIME - vis_text_w(t, 3), mid - 10, t, 3, lit || !end ? px_mul(0xffffff, lit ? 256 : light) : plays ? RGB(255, 72, 64) : RGB(255, 184, 40), 256);
    }
    if (d->have & VIS_BPM && d->bpm_x100 >= 1000 && d->bpm_x100 < 100000) {
        uint32_t v = (d->bpm_x100 + 5) / 10;
        q = vis_num(t, v / 10); *q++ = '.'; *q++ = (char)('0' + v % 10); *q = 0;
        vis_write(px, VIS_W - 8 - vis_text_w(t, 3), mid - 10, t, 3, d->have & VIS_MASTER ? px_mul(MASTER, imax((int)light, 200)) : ink, 256);
    }
}

void vis_strip(const struct vis_state *s, struct vis_priv *p, uint16_t *px)
{
    const int low = VIS_H - (s->foot < 60 ? s->foot : 60), n = vis_decks(s), top = low - VIS_STRIP_OF(n);
    for (uint32_t *q = (uint32_t *)(void *)(px + top * VIS_W), *end = (uint32_t *)(void *)(px + low * VIS_W); q < end; q++) *q = *q >> 3 & 0x18e318e3u;     /* an eighth of the picture */
    for (int i = 0; i < n; i++) lane(&s->deck[i], p, i, px, top + 17 + i * VIS_LANE_H);
    for (int y = top + 2; y < low - 2; y++) px[y * VIS_W + X0 + HEAD] = 0xffff;
}
