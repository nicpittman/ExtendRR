/* splash_draw.c -- ExtendRR: one picture of the start animation (splash_draw.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * spd_frame works out each of the 800 columns: how high it stands, which column of the picture it shows, how much it is a bar and how
 * much a letter. The pixels are splash_rows.c's.
 */
#include <string.h>
#include "splash_draw.h"

int spd_open_at(int kind) { return kind == SPD_BACK ? SPD_BACK_OPEN : SPD_OPEN; }
int spd_end_at(int kind) { return kind == SPD_BACK ? SPD_BACK_END : kind == SPD_EXPLODE ? SPD_EXPLODE_END : kind == SPD_PAGE ? SPD_PAGE_END : SPD_END; }

static void line_of(int hh, int32_t *pos, int32_t *stp)      /* a column stands hh (1/16 pixels) up and down from the axis: the whole height of the picture is in that */
{
    *stp = SPD_AXIS * 65536 / hh * 16;
    *pos = SPD_AXIS * 65536 + (*stp <= 65536 + 1024 ? 32768 : *stp / 4);      /* two lines for each row: at a quarter and at three */
}

/* Edge k of n: no two of them reach into each other */
static void closed(spd *s, int x, int n)
{
    spd_edge *e = s->part[x];
    for (int k = 0; k < n; k++) {
        const int up = k ? e[k].at - e[k - 1].at : 999, down = k < n - 1 ? e[k + 1].at - e[k].at : 999, room = up < down ? up : down;
        if (e[k].soft > room) e[k].soft = (uint8_t)(room > 0 ? room : 0);
    }
    s->n[x] = (uint8_t)n; s->top[x] = (int16_t)(SPD_AXIS + ((e[0].at - e[0].soft / 2) >> 4)); s->bot[x] = (int16_t)(SPD_AXIS + ((e[n - 1].at + e[n - 1].soft / 2 + 15) >> 4));
}
static void whole(spd *s, int x, int h)          /* all of the column, from -h to h */
{
    s->part[x][0] = (spd_edge){ (int16_t)-h, 16, 32 }; s->part[x][1] = (spd_edge){ (int16_t)h, 16, 0 };
    s->n[x] = 2; s->high[x] = (int16_t)h; s->top[x] = (int16_t)(SPD_AXIS + (-h >> 4)); s->bot[x] = (int16_t)(SPD_AXIS + ((h - 1) >> 4));
}
static int squeezed(int hh) { return hh * 1024 / (SPD_AXIS * 16) < 820; }

/* The screen, folded: a sheet that bends to a valley, then bars, then letters once the playhead is by */
static int folded(spd *s, int t, int beat)
{
    const int back = s->kind == SPD_BACK, load = s->kind == SPD_LOAD, gath = back ? 0 : load ? 1024 : sp_quint(sp_part(t, 460, 1120)), width = sp_lerp(SPD_W * 16, MARK_W * 16, gath), left = (SPD_W * 16 - width) / 2;
    const int gap = back ? 0 : load ? 1024 : sp_smooth(sp_part(t, 420, 760)), pulse = beat * sp_smooth(sp_part(t, 500, 900)) / 1024, step = SPD_BARS * 1024 * 16 / width;
    const int64_t per_bar = ((int64_t)SPD_BARS * 1024 << 20) / width + 1, per_col = ((int64_t)MARK_W << 20) / width + 1, per_x = ((int64_t)SPD_W << 20) / width + 1;      /* one division a picture, not one a column: this processor has none */
    int high = 0;
    struct { int16_t h, bar; uint8_t wave, name; } at[SPD_LATE + 1];             /* what goes by how late a column is: many are as late as others */
    for (int st = 0; st <= SPD_LATE; st++) {
        if (load) { at[st].h = 0; at[st].bar = 1024; at[st].wave = 32; at[st].name = 0; continue; }
        if (back) { at[st].h = (int16_t)sp_lerp(SPD_AXIS * 16, 12, sp_quint(sp_part(t, st / 2, st / 2 + 480))); at[st].bar = 0; at[st].wave = 0; at[st].name = (uint8_t)(sp_smooth(sp_part(t, st / 2 + 300, st / 2 + 480)) * 32 >> 10); continue; }
        at[st].h = (int16_t)sp_lerp(SPD_AXIS * 16, 64 * 16, sp_quint(sp_part(t, st, st + 620))); at[st].bar = (int16_t)sp_quint(sp_part(t, st + 330, st + 790));
        at[st].wave = (uint8_t)(sp_smooth(sp_part(t, st + 380, st + 620)) * 32 >> 10); at[st].name = 0;
    }
    for (int x = 0; x < SPD_W; x++) {
        const int u = x * 16 - left;
        s->is[x] = s->over[x] = SPD_NOTHING;
        if (u < 0 || u >= width) continue;
        const int q = (int)(u * per_bar >> 20), i = sp_in(q >> 10, 0, SPD_BARS - 1), f = q & 1023, c = sp_in((int)((u + width / (2 * MARK_W)) * per_col >> 20), 0, MARK_W - 1);
        const int form = s->head < 0 ? 0 : sp_out(sp_part(s->head - c * 16, 4 * 16, 60 * 16));      /* 1024 = it is a piece of the name */
        int k = 16;
        if (gap && form < 1024) {                /* the gaps between the bars */
            const int duty = sp_lerp(sp_lerp(1024, 600, gap), 1024, form), hi = f + step < duty ? f + step : duty;
            k = hi > f ? (hi - f) * 16 / step : 0;
            if (f + step > 1024) { const int over = f + step - 1024; k += (over < duty ? over : duty) * 16 / step; }
            if (k <= 0) continue;
            if (k > 16) k = 16;
        }
        const int st = s->late[x];               /* the middle first */
        int h = at[st].h, n = 2;
        if (at[st].bar) h = sp_lerp(h, s->amp[i] * (16 + (pulse >> 6)), at[st].bar);
        if (load) {                              /* it draws itself, from the left: the playhead follows */
            const int from = SPD_DARK + i * 27 / 10;
            h = h * sp_out(sp_part(t, from, from + 340)) >> 10;
            if (h < 12) k = k * h / 12;
            if (!k) continue;
        }
        if (h < 12) h = 12;
        int all = h;
        if (!form) { whole(s, x, h); if (h > high) high = h; }
        else {
            spd_edge *e = s->part[x]; const spd_edge *to = s->edge[c];
            n = s->nedge[c];
            if (!n) { whole(s, x, sp_lerp(h, 0, form)); n = 2; }
            else {                               /* the bar is cut where the letter has its gaps, and each piece goes to its place */
                int inked = 0, done = 0; for (int i = 0; i < n; i++) inked += to[i].ink > 0;
                for (int i = 0; i < n; i++) {
                    e[i] = (spd_edge){ (int16_t)sp_lerp(-h + 2 * h * done / inked, to[i].at, form), (uint8_t)sp_lerp(16, to[i].soft, form), to[i].ink };
                    done += to[i].ink > 0;
                }
                closed(s, x, n);
            }
            const int up = -s->part[x][0].at + 8, down = s->part[x][n - 1].at + 8, hh = up > down ? up : down;
            if (hh > high) high = hh;
            if (hh > all) all = hh;
        }
        s->cov[x] = (uint8_t)k; s->bar[x] = (int16_t)i; s->col[x] = (int16_t)c; s->sx[x] = (int16_t)sp_in((int)(u * per_x >> 20), 0, SPD_W - 1);
        const int wave = at[st].wave, name = back ? at[st].name : form * 32 >> 10;      /* back: the line has the name's two colours */
        const uint8_t pic = squeezed(all) ? SPD_PIC2 : SPD_PIC, ink = c < MARK_RR - 4 ? SPD_WHITE : SPD_BLUE;
        if (wave < 32 && name < 32) line_of(all, &s->pos[x], &s->stp[x]);
        if (wave && name < 32) { const int q2 = h / 4; s->wstep[x] = 32 * 16 * 256 / (q2 / 2 + 16); s->wk[x] = 16 * 256 + q2 * s->wstep[x] / 16; }      /* its middle in one colour, its ends in the other */
        s->ip[x] = SPD_AXIS * 65536; s->istep[x] = 65536;
        if (name == 32) s->is[x] = ink;
        else if (name) { s->is[x] = wave == 32 ? SPD_WAVE : pic; s->over[x] = ink; s->ow[x] = (uint8_t)name; }
        else if (wave == 32) s->is[x] = SPD_WAVE;
        else { s->is[x] = pic; s->over[x] = wave ? SPD_WAVE : SPD_NOTHING; s->ow[x] = (uint8_t)wave; }
    }
    return high;
}

/* The letters extend: each column of the name stretched to the whole height, and the next screen in it, squeezed as much */
static int opens(spd *s, int t)
{
    const int back = s->kind == SPD_BACK, wide = back ? SPD_W * 16 : sp_lerp(MARK_W * 16, SPD_W * 16, sp_quint(sp_part(t, 0, 760))), left = (SPD_W * 16 - wide) / 2;
    const int64_t per_col = ((int64_t)MARK_W << 20) / wide + 1, per_x = ((int64_t)SPD_W << 20) / wide + 1;
    int high = 0;
    struct { int16_t h; uint8_t next; int by, istep, pos, stp; } at[SPD_LATE + 1];
    for (int l = 0; l <= SPD_LATE; l++) {        /* the edges first: it opens towards the middle */
        const int st = (SPD_LATE - l) / (back ? 2 : 1), p = sp_part(t, st, st + (back ? 700 : 750)), h = sp_lerp(back ? 12 : MARK_H / 2 * 16, SPD_AXIS * 16, sp_quint(p));
        at[l].h = (int16_t)h; at[l].next = (uint8_t)(sp_smooth(sp_part(p, back ? 60 : 340, back ? 460 : 740)) * 32 >> 10);
        at[l].by = h * 4096 / (MARK_H / 2 * 16); at[l].istep = back ? 0 : 65536 * 256 / (at[l].by >> 4); line_of(h, &at[l].pos, &at[l].stp);
    }
    for (int x = 0; x < SPD_W; x++) {
        const int q = x * 16 + 8 - left, l = s->late[x];
        s->is[x] = s->over[x] = SPD_NOTHING;
        if (q < 0 || q >= wide) continue;
        const int c = sp_in((int)(q * per_col >> 20), 0, MARK_W - 1), h = at[l].h, next = at[l].next, by = at[l].by;
        if (h > high) high = h;
        s->cov[x] = 16; s->col[x] = (int16_t)c; s->sx[x] = (int16_t)sp_in((int)(q * per_x >> 20), 0, SPD_W - 1);
        s->bar[x] = 0;
        const uint8_t pic = squeezed(h) ? SPD_PIC2 : SPD_PIC;
        if (next) { s->pos[x] = at[l].pos; s->stp[x] = at[l].stp; }
        whole(s, x, h);
        if (next == 32) { s->is[x] = pic; continue; }
        if (!back) {
            const int n = s->nedge[c];
            for (int i = 0; i < n; i++) {
                const spd_edge e = s->edge[c][i]; const int soft = 16 + ((e.soft - 16) * by >> 12);      /* a slant gets longer, a level edge stays sharp */
                s->part[x][i] = (spd_edge){ (int16_t)(e.at * by >> 12), (uint8_t)(soft > 240 ? 240 : soft), e.ink };
            }
            if (n) closed(s, x, n);
            s->n[x] = (uint8_t)n; s->top[x] = (int16_t)(SPD_AXIS + (-h >> 4)); s->bot[x] = (int16_t)(SPD_AXIS + ((h - 1) >> 4));
        }
        s->is[x] = c < MARK_RR - 4 ? SPD_WHITE : SPD_BLUE;
        s->istep[x] = at[l].istep; s->ip[x] = SPD_AXIS * 65536;      /* the ink of the row it was */
        if (next) { s->over[x] = SPD_PIC; s->ow[x] = (uint8_t)next; }      /* one line is enough for what shines through */
    }
    return high;
}

void spd_frame(spd *s, int t, int beat, int lit, const uint16_t *to, int *y, int *h)
{
    const int back = s->kind == SPD_BACK, open = spd_open_at(s->kind);
    int high = 0;
    spd_seen *was = s->now; s->now = s->was; s->was = was;
    if (s->kind == SPD_EXPLODE) { memset(s->now->dots, 0, sizeof s->now->dots); memcpy(s->now->eighth, was->eighth, sizeof was->eighth); memcpy(s->now->inked, was->inked, sizeof was->inked); }
    s->t = t; s->to = to; s->head = -1; s->headk = s->glint = s->words = 0;
    const int at = t - t % SPD_LIGHT;
    s->light = (sp_smooth(back ? sp_part(at, 300, 560) : sp_part(at, 500, 1200)) * (1024 - sp_smooth(sp_part(at, open, open + 500))) >> 10) * (820 + lit * 200 / 255) >> 13 << 3;
    if (s->kind == SPD_PAGE) s->light = 0;       /* its light is the beam */
    if (s->kind != SPD_SHORT && !back) s->words = sp_smooth(sp_part(t, 1560, 1860)) * (1024 - sp_smooth(sp_part(t, open - 200, open))) >> 15;      /* 0..32 */
    if (t >= spd_end_at(s->kind)) s->phase = SPD_DONE;
    else if (s->kind == SPD_LOAD && s->dims && t < SPD_DARK) { s->phase = SPD_DARKENS; s->dark = t * 8 / SPD_DARK; s->words = s->light = 0; high = SPD_AXIS * 16; }
    else if (s->kind == SPD_PAGE && (t >= open || t < SPD_LOCK)) { s->phase = t >= open ? SPD_OPENS : SPD_FOLDED; s->head = spd_page_head(t); high = SPD_AXIS * 16; }
    else if (s->kind == SPD_EXPLODE && (t >= open || t < SPD_LOCK + 60)) {
        s->phase = t >= open ? SPD_OPENS : SPD_FOLDED;
        if (t >= open && s->pts.ready < 2 && to) { spd_look(s, to, 0, SPD_H); spd_pick(s, to); }
        spd_explode(s, t);
        high = (SPD_AXIS - s->lo > s->hi - SPD_AXIS ? SPD_AXIS - s->lo : s->hi - SPD_AXIS) * 16;
    }
    else if (t >= open) { s->phase = SPD_OPENS; high = opens(s, t - open); }
    else if (back || (t < SPD_LOCK + 60 && s->kind != SPD_PAGE)) {
        s->phase = SPD_FOLDED;
        if (!back && t >= SPD_HEAD) s->head = sp_lerp(-24 * 16, (MARK_W + 62) * 16, sp_smooth(sp_part(t, SPD_HEAD, SPD_LOCK)));
        if (!back) s->headk = sp_smooth(sp_part(t, SPD_HEAD - 200, SPD_HEAD + 60)) * (1024 - sp_smooth(sp_part(t, SPD_LOCK - 140, SPD_LOCK + 60))) >> 10;
        high = folded(s, t, beat);
        if (s->headk && high < SPD_TALL * 16) high = SPD_TALL * 16;
        if (s->head < 0) s->head = -24 * 16;
    } else {
        s->phase = SPD_NAMED;
        const int p = sp_part(t, 1900, 2420);
        s->glint = p <= 0 || p >= 1024 ? 0 : sp_lerp(MARK_RR - 60, MARK_W + 100, p);      /* it comes and goes beside the two R: no need to begin softly */
        high = MARK_H / 2 * 16;
    }
    if (s->light && high < SPD_GLOW * 16) high = SPD_GLOW * 16;
    s->lo = SPD_AXIS - high / 16 - 1; s->hi = SPD_AXIS + high / 16 + 1;
    if (s->words && s->lo > SPD_WORDS - 2) s->lo = SPD_WORDS - 2;
    if (s->phase == SPD_DONE || s->lo < 0) s->lo = 0;
    if (s->phase == SPD_DONE || s->hi > SPD_H) s->hi = SPD_H;
    spd_marks(s, y, h);
}
