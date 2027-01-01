/* splash_points.c -- ExtendRR: EXPLODE, the start animation's other way: the screen comes apart into points, the points are the name, and
 * the name comes apart into the next screen (splash_draw.h, SPD_EXPLODE).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A point is 2 x 2 pixels, bright ones of the picture, in its own colour. Each has a place in the name, and a way there that bends. There are
 * as many as the name has room for. Left goes to left, so the crowd moves as one. Where a picture has been left it goes dark, eight columns
 * at a time: four pixels in one step (GCC's vectors: NEON on the player). Where no point was or is, and nothing gets darker, nothing is done.
 * Between them the name stands as in the other animation, and with its light.
 */
#include <string.h>
#include "splash_draw.h"

#define CELLS_X (SPD_W / 2)
#define FLY   1000                               /* a point's way, ms */
#define LAST  430                                /* the last column sets off so much later than the first */
#define SPREAD 140                               /* and those of one place not all at once */
#define GONE  380                                /* a column of the picture goes dark */
#define LANDS 470                                /* the next picture comes so much after the name's first points have left */
#define HASTE 86                                 /* of 64: out of the name it goes quicker than into it */
#define THERE 214                                /* of 256: so far on its way a point is not to be told from its place */
#define PICKED 34                                /* of 63: bright */

typedef sp_eight eight;

static unsigned dice(unsigned *r, unsigned n) { *r = *r * 1103515245u + 12345u; return ((*r >> 16) * n) >> 16; }

/* Which cells of rows y .. y + h - 1 (even both) are bright: a bit for each, column by column */
void spd_look(spd *s, const uint16_t *pic, int y, int h)
{
    spd_points *p = &s->pts;
    for (int j = y & ~1; j < y + h; j += 2) {
        const uint16_t *l = pic + j * SPD_W; const uint32_t bit = 1u << (j / 2 & 31); const int word = j / 2 >> 5;
        for (int x = 0; x < CELLS_X; x++) {
            const uint16_t c = l[x * 2];
            const int on = (c >> 11) > PICKED / 2 || (c >> 5 & 63) > PICKED || (c & 31) > PICKED / 2;
            if (on) p->bright[x][word] |= bit; else p->bright[x][word] &= ~bit;
        }
    }
}
/* A place in the picture for each place in the name, in the same order */
void spd_pick(spd *s, const uint16_t *pic)
{
    spd_points *p = &s->pts; int all = 0; unsigned r = 7;
    for (int x = 0; x < CELLS_X; x++) { p->upto[x] = all; for (int w = 0; w < 8; w++) all += __builtin_popcount(p->bright[x][w]); }
    p->upto[CELLS_X] = all;
    int x = 0;
    const int64_t each = p->n ? ((int64_t)all << 16) / p->n : 0;
    for (int i = 0; i < p->n; i++) {
        spd_point *q = &p->at[i];
        int px = SPD_W / 2 + (int)dice(&r, 240) - 120, py = SPD_AXIS + (int)dice(&r, 80) - 40;      /* a black screen: they come from the middle */
        if (all) {
            const int k = sp_in((int)(i * each >> 16) + (int)dice(&r, 9) - 4, 0, all - 1);
            while (x > 0 && p->upto[x] > k) x--;
            while (p->upto[x + 1] <= k) x++;
            int left = k - p->upto[x], w = 0, c;
            while (left >= (c = __builtin_popcount(p->bright[x][w]))) { left -= c; w++; }
            uint32_t v = p->bright[x][w]; while (left--) v &= v - 1;
            px = x * 2; py = (w * 32 + __builtin_ctz(v)) * 2;
        }
        q->x = (int16_t)px; q->y = (int16_t)py; q->c = all ? pic[py * SPD_W + px] : 0x8410;
        q->dx = (int16_t)(q->u - px); q->dy = (int16_t)(q->v - py);
        q->bend = (int16_t)((int)dice(&r, 120) - 60); q->late = (int16_t)((q->u - SPD_MX) * LAST / MARK_W + (int)dice(&r, SPREAD));
    }
    p->ready++;
}
/* The places in the name: its cells that are full of ink, column by column. s->mark is there */
void spd_places(spd *s)
{
    spd_points *p = &s->pts; int n = 0;
    for (int c = 0; c + 1 < MARK_W; c += 2) for (int j = 0; j + 1 < MARK_H && n < SPD_POINTS; j += 2)
        if (s->mark[j][c] + s->mark[j][c + 1] + s->mark[j + 1][c] + s->mark[j + 1][c + 1] >= 30) { p->at[n].u = (int16_t)(SPD_MX + c); p->at[n].v = (int16_t)(SPD_MY + j); p->at[n].ink = sp_ink(c, j); n++; }
    p->n = n; p->ready = 0;
    for (int e = 0, i = 0; e <= MARK_W / 8; e++) { while (i < n && p->at[i].u - SPD_MX < e * 8) i++; p->from[e] = (int16_t)i; }
    memset(p->bright, 0, sizeof p->bright);      /* 16 of a column's bits have no row: they are never looked at, and must not count */
    static const int16_t SIN[17] = { 0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200, 0 };
    for (int i = 0; i <= 256; i++) {
        const int e = sp_quint(i * 4), k = e >> 6;
        p->way[i] = (int16_t)e; p->tint[i] = (uint8_t)(sp_smooth(sp_part(e, 400, 1000)) >> 5);
        p->side[i] = (int16_t)(k >= 16 ? 0 : SIN[k] + ((SIN[k + 1] - SIN[k]) * (e & 63) >> 6));
    }
}

/* Where they all are at t, and in which strip */
static void fly(spd *s, int t, int away)         /* away: from the name to the picture */
{
    spd_points *p = &s->pts; uint32_t (*dots)[SPD_MARKS] = s->now->dots; const uint8_t *shade = s->shade;
    memset(p->first, 0xff, sizeof p->first); memset(p->cross, 0xff, sizeof p->cross);
    for (int e = 0; e < MARK_W / 8; e++) {       /* eight columns of the name at a time: often they are all at rest */
        const int at = e * 8 * LAST / MARK_W, inked = s->now->inked[e] == 32;
        if (inked && (away ? t < at : (t - at - LAST * 8 / MARK_W - SPREAD) * (256 * 1024 / FLY) >> 10 >= THERE)) continue;
        for (int i = p->from[e], end = p->from[e + 1]; i < end; i++) {
            const spd_point *q = &p->at[i];
            int k = (t - q->late) * (256 * 1024 / FLY) >> 10;
            if (k < 0) k = 0; else if (k > 256) k = 256;
            if (away) { if (k >= THERE ? shade[q->x >> 3] == 32 : !k && inked) continue; k = 256 - k; }      /* it is where the picture is, or where the name is */
            else if (k >= THERE ? inked : !k && shade[q->x >> 3] == 32) continue;
            const int f = p->way[k], x = q->x + (q->dx * f >> 10), y = q->y + (q->dy * f >> 10) + (q->bend * p->side[k] >> 10);
            if ((unsigned)y > SPD_H - 2) continue;
            const int b = y * 1366 >> 16;        /* y / SPD_BIN */
            p->px[i] = (uint32_t)(y * SPD_W + x); p->col[i] = p->tint[k] ? sp_mix(q->ink, q->c, p->tint[k]) : q->c;
            p->next[i] = p->first[b]; p->first[b] = (int16_t)i;
            if (y - b * SPD_BIN == SPD_BIN - 1) { p->over[i] = p->cross[b]; p->cross[b] = (int16_t)i; }
            uint32_t *m = dots[y] + (x >> 7); const uint32_t bit = 1u << (x >> 2 & 31);
            m[0] |= bit; m[SPD_MARKS] |= bit;
            if ((x & 3) == 3) { m = dots[y] + ((x + 1) >> 7); const uint32_t more = 1u << ((x + 1) >> 2 & 31); m[0] |= more; m[SPD_MARKS] |= more; }
        }
    }
    for (int b = 0; b < SPD_H / SPD_BIN; b++) if (p->first[b] >= 0) { if (s->lo > b * SPD_BIN) s->lo = b * SPD_BIN; s->hi = (b + 1) * SPD_BIN + 1 < SPD_H ? (b + 1) * SPD_BIN + 1 : SPD_H; }
}
/* How much of each eight columns is there, 0..32 */
void spd_explode(spd *s, int t)
{
    const int open = t >= SPD_OPEN, from = (t - SPD_OPEN) * HASTE >> 6;
    int any = 0;
    s->lo = SPD_H; s->hi = 0; s->seen = 0;
    for (int i = 0; i < SPD_W / 8; i++) {
        const int at = i * (LAST * 8) / SPD_W;
        s->shade[i] = (uint8_t)(open ? sp_smooth(sp_part(from - LANDS, at, at + GONE)) >> 5 : 32 - (sp_smooth(sp_part(t, at, at + GONE)) >> 5));
        s->seen |= s->shade[i];
    }
    for (int i = 0; i < MARK_W / 8; i++) {       /* the letters themselves, once most of their points are there */
        const int at = i * (8 * LAST) / MARK_W;
        s->now->inked[i] = (uint8_t)(open ? 32 - (sp_smooth(sp_part(from, at, at + 200)) >> 5) : sp_smooth(sp_part(t, at + FLY - 60, at + FLY + SPREAD + 60)) >> 5);
        any |= s->now->inked[i];
    }
    static const uint8_t RAG[8] = { 0, 5, 2, 7, 1, 4, 3, 6 };
    for (int r = 0; r < 8; r++) for (int i = 0; i < SPD_W / 8; i++) s->now->eighth[r][i] = (uint8_t)((s->shade[i] * 8 + RAG[r] * 4) >> 5);      /* the rows change at other moments, so that no edge shows */
    fly(s, open ? from : t, open);
    if (s->seen) { s->lo = 0; s->hi = SPD_H; }
    if (any) { if (s->lo > SPD_MY) s->lo = SPD_MY; if (s->hi < SPD_MY + MARK_H) s->hi = SPD_MY + MARK_H; }
}

/* ---- pixels ---- */
/* The picture, as much as there is of it, else the light or black: eight pixels have the same, and mostly change together */
static void under_row(const spd *s, const uint16_t *pic, int y, uint16_t *o, const uint32_t *m)
{
    const uint8_t *much = s->now->eighth[y & 7]; const int f = sp_glow(s->light, y);
    const sp_four (*t)[256] = s->shine[y & 7];
    for (int w = 0; w < SPD_MARKS; w++, much += 16, o += 128, pic += 128) for (uint32_t b = (m[w] | m[w] >> 1) & 0x55555555; b; b &= b - 1) {
        const int i = __builtin_ctz(b), k = much[i >> 1]; eight *p = (eight *)(void *)(o + i * 4);
        if (k == 8) { *p = *(const eight *)(const void *)(pic + i * 4); continue; }
        if (!k) {
            if (!f) { *p = (eight){ 0 }; continue; }
            sp_four *l = (sp_four *)(void *)p; const int16_t *fall = s->fall + w * 32 + i;
            l[0] = t[0][f * fall[0] >> 12]; l[1] = t[1][f * fall[1] >> 12]; continue;
        }
        const eight v = *(const eight *)(const void *)(pic + i * 4), h = (v >> 1) & 0x7bef, q = (v >> 2) & 0x39e7, e = (v >> 3) & 0x18e3;
        switch (k) {
        case 1: *p = e; break;
        case 2: *p = q; break;
        case 3: *p = q + e; break;
        case 4: *p = h; break;
        case 5: *p = h + e; break;
        case 6: *p = h + q; break;
        default: *p = v - e;
        }
    }
}
static void name_over(const spd *s, int y, uint16_t *o, const uint32_t *m)
{
    const int j = y - SPD_MY;
    if (j < 0 || j >= MARK_H) return;
    o += SPD_MX;
    const uint8_t *in = s->mark[j]; const eight white = (eight){ 0 } + 0xffff, blue = *(const eight *)(const void *)s->ink[y];
    for (int i = 0; i * 8 < MARK_W; i++) {
        const unsigned a = s->now->inked[i] * 547u >> 5; const int g = SPD_MX / 4 + i * 2;
        if (!a || !(m[g >> 5] >> (g & 31) & 1 || m[(g + 1) >> 5] >> ((g + 1) & 31) & 1)) continue;
        const uint8_t *k = in + i * 8; uint32_t l, r; memcpy(&l, k, 4); memcpy(&r, k + 4, 4);
        if (!(l | r)) continue;                  /* no ink here */
        eight *p = (eight *)(void *)(o + i * 8); const eight w = (eight){ k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7] } * (uint16_t)a >> 8;      /* 547: all of 15 is 32 of 32, as when it stands */
        if (i == (MARK_RR - 4) / 8) { eight f = blue; for (int c = 0; c < ((MARK_RR - 4) & 7); c++) f[c] = 0xffff; *p = sp_mix8(f, *p, w); }
        else *p = sp_mix8(i * 8 < MARK_RR - 4 ? white : blue, *p, w);
    }
}
typedef uint32_t __attribute__((may_alias, aligned(2))) two;
static void dots(const spd *s, const int16_t *next, int i, int y, int h, uint16_t *px)
{
    const spd_points *p = &s->pts; const uint32_t base = (uint32_t)y * SPD_W, end = (uint32_t)h * SPD_W;
    for (; i >= 0; i = next[i]) {                /* a row above or below the strip is a number far too large */
        const uint32_t at = p->px[i] - base, low = at + SPD_W, c = p->col[i] * 0x10001u;
        if (at < end) *(two *)(px + at) = c;
        if (low < end) *(two *)(px + low) = c;
    }
}
void spd_point_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS])
{
    const uint16_t *pic = s->phase == SPD_OPENS ? s->to : s->from;
    if (!pic) return;                            /* nothing is next: splash.c ends it */
    for (int j = 0; j < h; j++) under_row(s, pic + (y + j) * SPD_W, y + j, px + j * SPD_W, m[j]);
    for (int j = 0; j < h; j++) name_over(s, y + j, px + j * SPD_W, m[j]);
    if (y && y % SPD_BIN == 0) dots(s, s->pts.over, s->pts.cross[y / SPD_BIN - 1], y, h, px);
    for (int b = y / SPD_BIN; b <= (y + h - 1) / SPD_BIN; b++) dots(s, s->pts.next, s->pts.first[b], y, h, px);
}
