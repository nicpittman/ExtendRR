/* splash_take.c -- ExtendRR: what the start animation has to know before it starts: the screen as a waveform, and the name.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The waveform is the screen's own: each bar is as high as its four columns shine, against what is around them, in the two colours
 * that are most there. So two songs give their kicks, a list gives its lines, and an empty deck still has a shape.
 */
#include <string.h>
#include "splash_draw.h"
#include "../../ui/ui.h"

const uint8_t sp_dither[8][8] = { { 0, 32, 8, 40, 2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 }, { 12, 44, 4, 36, 14, 46, 6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
                                  { 3, 35, 11, 43, 1, 33, 9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 }, { 15, 47, 7, 39, 13, 45, 5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 } };

uint16_t sp_ink(int c, int y)
{
    if (c < MARK_RR - 4) return 0xffff;
    int k = sp_in((y - MARK_TOP) * 1024 / MARK_CAP, 0, 1024);
    return sp_rgb(sp_lerp(79, 46, k) * 16, sp_lerp(195, 155, k) * 16, 255 * 16, c, y);
}

static int most(uint16_t c) { int r = c >> 11, g = (c >> 5 & 63) / 2, b = c & 31, m = r > g ? r : g; return b > m ? b : m; }
static int least(uint16_t c) { int r = c >> 11, g = (c >> 5 & 63) / 2, b = c & 31, m = r < g ? r : g; return b < m ? b : m; }
static uint16_t lifted(const int32_t *s)         /* the same colour, as bright as it gets */
{
    int r = s[0], g = s[1], b = s[2], m = r > g / 2 ? r : g / 2;
    if (b > m) m = b;
    return !m ? 0 : (uint16_t)(r * 30 / m << 11 | g * 30 / m << 5 | b * 30 / m);
}

/* Each bar's sums: [cool, warm, neither] of red, green, blue and how many pixels */
static void look(spd *s, int *tall, int i)
{
    for (int j = 0; j < SPD_H; j++) for (int x = i * 4; x < i * 4 + 4; x++) {
        const uint16_t c = s->from[j * SPD_W + x];
        if (!c) continue;
        const int m = most(c), R = c >> 11, G = c >> 5 & 63, B = c & 31;
        if (m < 18) continue;
        const int q = m - least(c) < 9 ? 2 : B > R ? 0 : 1;
        int32_t *to = s->sums[i][q]; to[0] += R; to[1] += G; to[2] += B; to[3]++;
        tall[i] += q == 2 ? 1 : 4;               /* colour is music, grey is text */
    }
}
static void take(spd *s)
{
    int32_t (*sum)[3][4] = s->sums;
    static int tall[SPD_BARS];
    memset(sum, 0, sizeof s->sums); memset(tall, 0, sizeof tall);
    int lo = 1 << 30, hi = 0;
    for (int i = 0; i < SPD_BARS; i++) { look(s, tall, i); if (tall[i] < lo) lo = tall[i]; if (tall[i] > hi) hi = tall[i]; }
    for (int i = 0; i < SPD_BARS; i++) {
        int32_t c[3][4] = { { 0 } };             /* its colours with those of its neighbours: they change softly along the line */
        for (int k = i - 9; k <= i + 9; k++) if (k >= 0 && k < SPD_BARS) for (int q = 0; q < 3; q++) for (int p = 0; p < 4; p++) c[q][p] += sum[k][q][p];
        int one = 0, two;
        for (int q = 1; q < 3; q++) if (c[q][3] > c[one][3]) one = q;
        two = one == 0;
        for (int q = 0; q < 3; q++) if (q != one && c[q][3] > c[two][3]) two = q;
        s->out[i] = c[one][3] ? lifted(c[one]) : UI_LINE;
        s->core[i] = c[two][3] * 8 > c[one][3] ? lifted(c[two]) : sp_mix(0xffff, s->out[i], 16);
        int l = 1 << 30, h = 0;                  /* against what is around it, so that every part of the screen has its peaks */
        for (int k = i - 12; k <= i + 12; k++) if (k >= 0 && k < SPD_BARS) { if (tall[k] < l) l = tall[k]; if (tall[k] > h) h = tall[k]; }
        const int own = h > l ? (tall[i] - l) * 1024 / (h - l) : 0, all = (tall[i] - lo) * 1024 / (hi - lo + 1), e = i < SPD_BARS / 2 ? i : SPD_BARS - 1 - i;
        int v = (own * 7 + all * 3) / 10;
        v = v * (512 + v / 2) / 1024;
        s->amp[i] = (int16_t)(5 + v * (e > 40 ? 104 : 26 + sp_smooth(e * 1024 / 40) * 78 / 1024) / 1024);      /* thin at both ends */
    }
}

static void unpack(uint8_t m[MARK_H][MARK_W])
{
    const uint8_t *r = splash_mark_runs;
    for (int j = 0; j < MARK_H; j++) for (int i = 0; i < MARK_W; ) {
        int n = *r >> 4, v = *r++ & 15;
        if (n == 15) n += *r++;
        while (n-- && i < MARK_W) m[j][i++] = (uint8_t)v;
    }
}
/* Each column of the name as its edges: where the ink changes, to how much, and over how many pixels: one at a level line, many where a
 * letter is steep. A stretch that stays at one level is an even part, also when a letter's side goes through the pixels from top to bottom */
static void edges(spd *s, int c)
{
    int n = 0, j = 0, was = 0, from = 0;             /* from: the first row after the last even part */
    while (j <= MARK_H && n < SPD_EDGES) {
        const int v = j < MARK_H ? s->mark[j][c] : 0; int e = j + 1, sum = v;
        while (e < MARK_H && s->mark[e][c] >= v - 1 && s->mark[e][c] <= v + 1 && (v || !s->mark[e][c]) && (v < 15 || s->mark[e][c] == 15)) sum += s->mark[e++][c];
        const int peak = (!j || v > s->mark[j - 1][c]) && (e >= MARK_H || v > s->mark[e][c]);      /* thinner than a pixel is high: still a part */
        const int dip = j && e < MARK_H && v < s->mark[j - 1][c] && v < s->mark[e][c];
        if (j < MARK_H && !(v == 0 || v == 15 || e - j >= 6 || (peak && v > 3) || (dip && v < 12))) { j++; continue; }
        const int level = j < MARK_H ? (sum + (e - j) / 2) / (e - j) : 0;
        if (level != was) {
            int part = 0; for (int i = from; i < j; i++) part += sp_in((s->mark[i][c] - was) * 16 / (level - was), 0, 16);
            const int soft = j - from < 2 ? 16 : (j - from) * 16 + 12;      /* the ink of a slant begins and ends inside a pixel */
            s->edge[c][n++] = (spd_edge){ (int16_t)((SPD_MY + j - SPD_AXIS) * 16 - part), (uint8_t)(soft > 240 ? 240 : soft), (uint8_t)(level * 32 / 15) };
        }
        was = level; from = j = e;
    }
    if (n) s->edge[c][n - 1].ink = 0;
    s->nedge[c] = (uint8_t)(n > 1 ? n : 0);
}
void spd_begin(spd *s, int kind)
{
    if (kind != SPD_EXPLODE && kind != SPD_LOAD && kind != SPD_PAGE) take(s);
    if (kind != SPD_BACK) unpack(s->mark);
    if (kind == SPD_EXPLODE) { spd_places(s); spd_look(s, s->from, 0, SPD_H); spd_pick(s, s->from); }
    else if (kind == SPD_PAGE) spd_page_begin(s);
    else if (kind != SPD_BACK) for (int c = 0; c < MARK_W; c++) edges(s, c);
    for (int x = 0; x < SPD_W; x++) { const int d = x < SPD_W / 2 ? SPD_W / 2 - x : x - SPD_W / 2; s->late[x] = (uint8_t)(d * d * SPD_LATE / (SPD_W * SPD_W / 4)); }
    for (int x = 0; x < SPD_W; x += 4) { const int e = x < SPD_W / 2 ? x : SPD_W - 4 - x; s->fall[x / 4] = (int16_t)(e > 300 ? 1024 : sp_smooth(e * 1024 / 300)); }
    for (int y = 0; y < SPD_H; y++) for (int c = 0; c < 8; c++) s->ink[y][c] = sp_ink(MARK_W - 8 + c, sp_in(y - SPD_MY, 0, MARK_H));
    for (int d = 0; d < 32; d++) for (int l = 0; l < 132; l++) s->cold[d][l] = sp_dithered(l * 4 * 900 >> 10, l * 4 * 1500 >> 10, l * 4 * 2300 >> 10, d * 2);
    for (int i = 0; i <= SPD_HALO; i++) s->away[i] = (uint16_t)((SPD_HALO - i) * (SPD_HALO - i) * 65535 / (SPD_HALO * SPD_HALO));
    for (int i = 1; i < 256; i++) s->per[i] = (uint16_t)(65535 / i);
    for (int r = 0; r < 8; r++) for (int i = 0; i < 8; i++) for (int k = 0; k < 256; k++) { const int q = k * 4; s->shine[r][i >> 2][k][i & 3] = sp_dithered(q * 200 >> 10, q * 520 >> 10, q * 1000 >> 10, sp_dither[r][i] >> 1 << 1); }
    for (int r = 0; r < 8; r++) for (int o = 0; o < 2; o++) for (int k = 1, n = s->steps[r][o][0] = 0; k < 256; k++) {
        n += memcmp(&s->shine[r][o][k], &s->shine[r][o][k - 1], sizeof(sp_four)) != 0;
        s->steps[r][o][k] = (uint8_t)n;
    }
    s->kind = kind; s->dims = s->dark = 0; s->now = s->seen_; s->was = s->seen_ + 1; memset(s->seen_, 0, sizeof s->seen_); s->now->hi = SPD_H;      /* what is on the plane now: the picture, all of it */
    s->now->phase = kind == SPD_EXPLODE || kind == SPD_PAGE ? SPD_FOLDED : -1; s->now->head = kind == SPD_PAGE ? spd_page_head(0) : 0;
    if (kind == SPD_LOAD) { s->now->phase = SPD_FOLDED; s->now->lo = s->now->hi = SPD_AXIS; spd_own_wave(s); }      /* there it is dark */
    memset(s->now->eighth, 8, sizeof s->now->eighth);
}

void spd_dims(spd *s) { s->dims = 1; s->now->phase = SPD_DARKENS; s->now->lo = 0; s->now->hi = SPD_H; }

void spd_name(uint16_t *px, int w, int h, int x, int y, int div, uint16_t bg)
{
    const uint8_t *r = splash_mark_runs;
    static uint16_t ink[MARK_W];                 /* one row of the small one: the sum of div x div pixels */
    if (div < 1 || div > 4) return;
    memset(ink, 0, sizeof ink);
    for (int j = 0; j < MARK_H; j++) {
        for (int i = 0; i < MARK_W; ) { int n = *r >> 4, v = *r++ & 15; if (n == 15) n += *r++; while (n-- && i < MARK_W) ink[i++ / div] += (uint16_t)v; }
        if (j % div < div - 1) continue;
        const int row = y + j / div;
        for (int i = 0; i < MARK_W / div; i++) {
            const unsigned a = (unsigned)ink[i] * 32u / (unsigned)(15 * div * div);
            if (a && row >= 0 && row < h && x + i >= 0 && x + i < w) px[row * w + x + i] = sp_mix(sp_ink(i * div, j), bg, a);
        }
        memset(ink, 0, sizeof ink);
    }
}
