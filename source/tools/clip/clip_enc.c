/* clip_enc.c -- ExtendRR tools: makes the pictures of a film for VJ View (src/mods/clip/clip_file.h says how they look).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For each picture: where did it move to (against the last one as the player shows it), which blocks can stay or move as they are, a box
 * of 256 cells and one of 256 tiles made from the others (k-means, from the last picture's boxes on), and for each block the way that
 * costs least: error + price x bits. The price goes up and down so that the film stays near the size that was asked for.
 */
#include "clip_enc.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define W CLIP_W
#define H CLIP_H
#define BW (W / 8)
#define BH (H / 8)
#define CW 2                              /* weight of an error in colour, per cell of four pixels; brightness has 1 for each of its four */
typedef struct { uint8_t p[3][W * H]; } planes;               /* brightness, blue, red, all of them full size */

struct clip_enc {
    planes src, old;                      /* old: as the player has it */
    struct clip_dec d;
    uint32_t target, n, since;            /* pictures so far; since the last key */
    float price, spent;                   /* spent: bytes over the target so far, eased */
    double psnr;
    int ncell, ntile;
    float cell[256][6], tile[256][24];
    uint8_t cq[256][6], tq[256][4], tp[256][3][16];          /* as they go into the file; a tile's pixels */
    float cv[W * H / 4][6], tv[BW * BH * 5][24];              /* what the boxes are made from */
    int cu[W * H / 4], tu[BW * BH * 5];
    uint8_t small[2][60 * 100];
};

static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static float lesser(float a, float b) { return a < b ? a : b; }

/* ---------------------------------- k-means ---------------------------------- */
#define DIM_MOST 24
#define LEARN 6000                        /* cells, or a quarter as many tiles */
static void nearest(const float *v, int n, int dim, const float (*box)[DIM_MOST], int k, int *use, float *err)
{
    static float col[DIM_MOST][256];                          /* turned round: 256 at a time is one loop the compiler can widen */
    for (int j = 0; j < dim; j++) for (int c = 0; c < 256; c++) col[j][c] = c < k ? box[c][j] : 1e6f;
    for (int i = 0; i < n; i++, v += dim) {
        float s[256]; memset(s, 0, sizeof s);
        for (int j = 0; j < dim; j++) { const float *q = col[j]; float x = v[j]; for (int c = 0; c < 256; c++) { float t = q[c] - x; s[c] += t * t; } }
        int b = 0; for (int c = 1; c < k; c++) if (s[c] < s[b]) b = c;
        use[i] = b; if (err) err[i] = s[b];
    }
}
static int kmeans(const float *v, int n, int dim, float (*box)[DIM_MOST], int have, int want, int rounds)
{
    static float err[W * H / 4]; static int use[W * H / 4]; static double sum[256][DIM_MOST]; static int cnt[256]; static float worst[256];
    if (want > n) want = n;
    if (want < 1) return 0;
    if (have > want) have = want;
    static float some[LEARN * 6];                             /* a box is learnt from a part of them: the same to the eye, and in half the time */
    int most = LEARN * 6 / dim, step = n / most + 1;
    if (step > 1) { int m = 0; for (int i = 0; i < n; i += step) memcpy(some + m++ * dim, v + i * dim, (size_t)dim * sizeof *v); v = some; n = m; if (want > n) want = n; }
    if (!have) { memset(box[0], 0, sizeof box[0]); for (int i = 0; i < n; i++) for (int j = 0; j < dim; j++) box[0][j] += v[i * dim + j] / (float)n; have = 1; }
    for (int r = 0; r < rounds || have < want; r++) {
        nearest(v, n, dim, (const float (*)[DIM_MOST])box, have, use, err);
        memset(sum, 0, sizeof sum); memset(cnt, 0, sizeof cnt); memset(worst, 0, sizeof worst);
        for (int i = 0; i < n; i++) { cnt[use[i]]++; worst[use[i]] += err[i]; for (int j = 0; j < dim; j++) sum[use[i]][j] += v[i * dim + j]; }
        for (int c = 0; c < have; c++) if (cnt[c]) for (int j = 0; j < dim; j++) box[c][j] = (float)(sum[c][j] / cnt[c]);
        /* empty places, and new ones: a half of where the error is largest */
        int empty = 0, now = have, room = have * 2 < want ? have * 2 : want;
        for (int c = 0; c < room; c++) {
            if (c < now && cnt[c]) continue;
            int b = 0; for (int i = 1; i < now; i++) if (worst[i] > worst[b]) b = i;
            if (!(worst[b] > 0) || cnt[b] < 2) { if (c >= now) { room = c; break; } continue; }
            float far = -1; int at = 0;                       /* its member that is worst off starts the new one */
            for (int i = 0; i < n; i++) if (use[i] == b && err[i] > far) { far = err[i]; at = i; }
            for (int j = 0; j < dim; j++) box[c][j] = (box[b][j] + 3 * v[at * dim + j]) / 4;
            err[at] = 0; worst[b] *= 0.5f; cnt[b] /= 2; empty = 1; if (c >= now) { cnt[c] = 0; }
        }
        if (room == have && have < want) { want = have; if (r >= rounds) break; }
        have = room > have ? room : have; (void)empty;
    }
    return have;
}

/* ------------------------------ errors and moves ------------------------------ */
static uint32_t sse(const uint8_t *a, const uint8_t *b, int n)      /* n x n of a full plane each */
{
    uint32_t s = 0;
    for (int y = 0; y < n; y++, a += W, b += W) for (int x = 0; x < n; x++) { int t = a[x] - b[x]; s += (uint32_t)(t * t); }
    return s;
}
static uint32_t sse84(const uint8_t *a, const uint8_t *b)              /* the upper half of an 8 x 8 */
{
    uint32_t s = 0;
    for (int y = 0; y < 4; y++, a += W, b += W) for (int x = 0; x < 8; x++) { int t = a[x] - b[x]; s += (uint32_t)(t * t); }
    return s;
}
static float differ(const struct clip_enc *e, int x, int y, int fx, int fy, int n)
{
    fx = clamp(fx, 0, W - n); fy = clamp(fy, 0, H - n);
    const uint8_t *a = e->src.p[0] + y * W + x, *b = e->old.p[0] + fy * W + fx;
    return (float)sse(a, b, n) + CW / 4.0f * (float)(sse(e->src.p[1] + y * W + x, e->old.p[1] + fy * W + fx, n) + sse(e->src.p[2] + y * W + x, e->old.p[2] + fy * W + fx, n));
}
static void shrink(const uint8_t *p, uint8_t *o)
{
    for (int y = 0; y < 60; y++) for (int x = 0; x < 100; x++) { int s = 8; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) s += p[(y * 4 + j) * W + x * 4 + i]; o[y * 100 + x] = (uint8_t)(s / 16); }
}
static void whole_move(struct clip_enc *e, int *mx, int *my)                    /* of the camera: at a quarter of the size, then exactly */
{
    uint32_t best = UINT32_MAX; int bx = 0, by = 0;
    shrink(e->src.p[0], e->small[0]); shrink(e->old.p[0], e->small[1]);
    for (int dy = -10; dy <= 10; dy++) for (int dx = -12; dx <= 12; dx++) {
        uint32_t s = (uint32_t)(abs(dx) + abs(dy)) * 40;
        for (int y = 12; y < 48; y++) for (int x = 14; x < 86; x++) s += (uint32_t)abs(e->small[0][y * 100 + x] - e->small[1][(y + dy) * 100 + x + dx]);
        if (s < best) { best = s; bx = dx * 4; by = dy * 4; }
    }
    best = UINT32_MAX; int cx = bx, cy = by;
    for (int dy = cy - 3; dy <= cy + 3; dy++) for (int dx = cx - 3; dx <= cx + 3; dx++) {
        uint32_t s = 0;
        for (int y = 48; y < H - 48; y += 3) for (int x = 56; x < W - 56; x += 3) s += (uint32_t)abs(e->src.p[0][y * W + x] - e->old.p[0][(y + dy) * W + x + dx]);
        if (s < best) { best = s; bx = dx; by = dy; }
    }
    *mx = bx; *my = by;
}
static float move(const struct clip_enc *e, int x, int y, int n, int mx, int my, int *code)
{
    uint32_t best = UINT32_MAX; int at = 0x88;
    for (int j = -8; j < 8; j++) for (int i = -8; i < 8; i++) {
        int fx = x + mx + i, fy = y + my + j;
        if (fx < 0 || fy < 0 || fx > W - n || fy > H - n) continue;
        uint32_t s = 0; const uint8_t *a = e->src.p[0] + y * W + x, *b = e->old.p[0] + fy * W + fx;
        for (int r = 0; r < n && s < best; r += 4, a += 4 * W, b += 4 * W) s += n == 8 ? sse84(a, b) : sse(a, b, 4);
        if (s < best) { best = s; at = (i + 8) << 4 | (j + 8); }
    }
    *code = at;
    return differ(e, x, y, x + mx + (at >> 4) - 8, y + my + (at & 15) - 8, n);
}

/* ---------------------------------- a picture ---------------------------------- */
static void to_planes(const uint8_t *rgb, int stride, int bytes, planes *o)
{
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const uint8_t *q = rgb + y * stride + x * bytes; float r = q[0], g = q[1], b = q[2], l = 0.299f * r + 0.587f * g + 0.114f * b;
        o->p[0][y * W + x] = (uint8_t)clamp((int)(l + 0.5f), 0, 255);
        o->p[1][y * W + x] = (uint8_t)clamp((int)((b - l) * 0.564f + 128.5f), 0, 255); o->p[2][y * W + x] = (uint8_t)clamp((int)((r - l) * 0.713f + 128.5f), 0, 255);
    }
}
static void cell_of(const struct clip_enc *e, int x, int y, int step, float *v)      /* step 1: 2 x 2 pixels; 2: 4 x 4, averaged */
{
    float b = 0, r = 0;
    for (int k = 0; k < 4; k++) {
        float l = 0;
        for (int j = 0; j < step; j++) for (int i = 0; i < step; i++) {
            int at = (y + k / 2 * step + j) * W + x + k % 2 * step + i;
            l += e->src.p[0][at]; b += e->src.p[1][at]; r += e->src.p[2][at];
        }
        v[k] = l / (float)(step * step);
    }
    v[4] = b / (float)(4 * step * step) * 1.41421356f; v[5] = r / (float)(4 * step * step) * 1.41421356f;       /* sqrt(CW) */
}
static float tile_err(const struct clip_enc *e, int x, int y, int step, int t)      /* step 1: as 4 x 4; 2: as 8 x 8 */
{
    float s = 0, c = 0;
    for (int j = 0; j < 4 * step; j++) for (int i = 0; i < 4 * step; i++) {
        int at = (y + j) * W + x + i, q = j / step * 4 + i / step; float d;
        d = (float)(e->src.p[0][at] - e->tp[t][0][q]); s += d * d;
        d = (float)(e->src.p[1][at] - e->tp[t][1][q]); c += d * d; d = (float)(e->src.p[2][at] - e->tp[t][2][q]); c += d * d;
    }
    return s + c * CW / 4.0f;
}
static void put_cell(planes *o, int x, int y, const uint8_t *c)
{
    for (int k = 0; k < 4; k++) { int at = (y + k / 2) * W + x + k % 2; o->p[0][at] = c[k]; o->p[1][at] = c[4]; o->p[2][at] = c[5]; }
}
struct out { uint8_t *p; uint8_t *word; int left; };
static void code(struct out *o, unsigned c)
{
    if (!o->left) { o->word = o->p; o->p[0] = o->p[1] = 0; o->p += 2; o->left = 8; }
    o->left--;
    o->word[o->left >= 4] |= (uint8_t)(c << 2 * (o->left & 3));
}

static float quarter[BH][BW][4]; static int choice[BH][BW], how[BH][BW], part[BH][BW][4], phow[BH][BW][4];
uint32_t clip_enc_picture(struct clip_enc *e, const uint8_t *rgb, int stride, int bytes, uint8_t *out, int *is_key)
{
    static planes now; static float box[256][DIM_MOST]; static float stay8[BH][BW], stay4[BH][BW][4], move8[BH][BW], move4[BH][BW][4]; static int m8[BH][BW], m4[BH][BW][4];
    static float cost[W * H / 4], tcost[BW * BH * 5]; static int use[W * H / 4], tuse[BW * BH * 5], where[BH * 2][BW * 2];
    int key = !e->n || e->since + 1 >= CLIP_KEYS, mx = 0, my = 0; float price = e->price;
    to_planes(rgb, stride, bytes, &e->src);
    if (!key) {
        uint32_t same = 0; for (int i = 0; i < W * H; i++) same |= (uint32_t)(e->src.p[0][i] ^ e->old.p[0][i]);
        if (!same) { e->n++; e->since++; *is_key = 0; out[0] = CLIP_SAME; return 1; }
        whole_move(e, &mx, &my);
        int gone = 0;
        for (int by = 0; by < BH; by++) for (int bx = 0; bx < BW; bx++) {
            int x = bx * 8, y = by * 8;
            stay8[by][bx] = 0;
            for (int k = 0; k < 4; k++) { int xx = x + k % 2 * 4, yy = y + k / 2 * 4; stay8[by][bx] += stay4[by][bx][k] = differ(e, xx, yy, xx, yy, 4); }
            move8[by][bx] = move(e, x, y, 8, mx, my, &m8[by][bx]);
            for (int k = 0; k < 4; k++) move4[by][bx][k] = stay4[by][bx][k] < 2 * price ? 1e9f : move(e, x + k % 2 * 4, y + k / 2 * 4, 4, mx, my, &m4[by][bx][k]);
            gone += move8[by][bx] > 64 * 600 && stay8[by][bx] > 64 * 600;
        }
        if (gone > BW * BH * 4 / 10) key = 1;                 /* a cut: a key picture costs nothing more here */
    }
    if (key) for (int by = 0; by < BH; by++) for (int bx = 0; bx < BW; bx++) { stay8[by][bx] = move8[by][bx] = 1e9f; for (int k = 0; k < 4; k++) stay4[by][bx][k] = move4[by][bx][k] = 1e9f; }

    /* the box of cells, from what will not do as it is */
    int nc = 0, nt = 0;
    for (int by = 0; by < BH; by++) for (int bx = 0; bx < BW; bx++) for (int k = 0; k < 4; k++) {
        float best = lesser(lesser(stay4[by][bx][k], move4[by][bx][k] + 8 * price), lesser(stay8[by][bx], move8[by][bx]) / 4);
        where[by * 2 + k / 2][bx * 2 + k % 2] = -1;
        if (best < 14 * price) continue;
        where[by * 2 + k / 2][bx * 2 + k % 2] = nc;
        for (int c = 0; c < 4; c++) { int x = bx * 8 + k % 2 * 4 + c % 2 * 2, y = by * 8 + k / 2 * 4 + c / 2 * 2; cell_of(e, x, y, 1, e->cv[nc++]); }
    }
    int want = nc / 6 < 8 ? 8 : nc / 6 > 256 ? 256 : nc / 6;
    memset(box, 0, sizeof box);
    for (int i = 0; i < e->ncell; i++) memcpy(box[i], e->cell[i], sizeof e->cell[i]);
    int cells = kmeans(&e->cv[0][0], nc, 6, box, key ? 0 : e->ncell, want, key ? 6 : 3);
    for (int i = 0; i < cells; i++) {
        for (int j = 0; j < 4; j++) e->cq[i][j] = (uint8_t)clamp((int)(box[i][j] + 0.5f), 0, 255);
        for (int j = 4; j < 6; j++) e->cq[i][j] = (uint8_t)clamp((int)(box[i][j] / 1.41421356f + 0.5f), 0, 255);
        for (int j = 0; j < 6; j++) e->cell[i][j] = box[i][j] = (float)e->cq[i][j] * (j < 4 ? 1 : 1.41421356f);
    }
    e->ncell = cells;
    if (cells) nearest(&e->cv[0][0], nc, 6, (const float (*)[DIM_MOST])box, cells, use, cost);

    /* the box of tiles: 4 x 4, and 8 x 8 at half its size */
    static int t4[BH * 2][BW * 2], t8[BH][BW];
    for (int by = 0; by < BH && cells; by++) for (int bx = 0; bx < BW; bx++) {
        int any = 0;
        for (int k = 0; k < 4; k++) {
            int j = by * 2 + k / 2, i = bx * 2 + k % 2;
            t4[j][i] = -1;
            if (where[j][i] < 0) continue;
            any++; t4[j][i] = nt;
            for (int c = 0; c < 4; c++) memcpy(&e->tv[nt][c * 6], e->cv[where[j][i] + c], sizeof e->cv[0]);
            nt++;
        }
        t8[by][bx] = -1;
        if (any < 3) continue;
        t8[by][bx] = nt;
        for (int c = 0; c < 4; c++) cell_of(e, bx * 8 + c % 2 * 4, by * 8 + c / 2 * 4, 2, &e->tv[nt][c * 6]);
        nt++;
    }
    want = nt / 5 < 4 ? 4 : nt / 5 > 256 ? 256 : nt / 5;
    memset(box, 0, sizeof box); memcpy(box, e->tile, sizeof e->tile);
    int tiles = cells ? kmeans(&e->tv[0][0], nt, 24, box, key ? 0 : e->ntile, want, key ? 5 : 3) : 0;
    if (tiles) {
        static float parts[1024][6], perr[1024]; static int puse[1024]; static float cbox[256][DIM_MOST];
        for (int i = 0; i < tiles; i++) for (int c = 0; c < 4; c++) memcpy(parts[4 * i + c], &box[i][c * 6], sizeof parts[0]);
        memset(cbox, 0, sizeof cbox); for (int i = 0; i < cells; i++) memcpy(cbox[i], e->cell[i], sizeof e->cell[i]);
        nearest(&parts[0][0], 4 * tiles, 6, (const float (*)[DIM_MOST])cbox, cells, puse, perr);
        for (int i = 0; i < tiles; i++) for (int c = 0; c < 4; c++) {
            const uint8_t *q = e->cq[e->tq[i][c] = (uint8_t)puse[4 * i + c]];
            memcpy(&box[i][c * 6], e->cell[e->tq[i][c]], sizeof e->cell[0]);
            for (int k = 0; k < 4; k++) { int at = c / 2 * 8 + c % 2 * 2 + k / 2 * 4 + k % 2; e->tp[i][0][at] = q[k]; e->tp[i][1][at] = q[4]; e->tp[i][2][at] = q[5]; }
        }
        memcpy(e->tile, box, sizeof e->tile);
        nearest(&e->tv[0][0], nt, 24, (const float (*)[DIM_MOST])box, tiles, tuse, tcost);
    }
    e->ntile = tiles;

    /* the way for each block */
    int used = 0;
    for (int by = 0; by < BH; by++) for (int bx = 0; bx < BW; bx++) {
        int x = bx * 8, y = by * 8; float sum = 2 * price;
        for (int k = 0; k < 4; k++) {
            int j = by * 2 + k / 2, i = bx * 2 + k % 2; float best = stay4[by][bx][k] + 2 * price, c = move4[by][bx][k] + 10 * price; int what = CLIP_STAY;
            if (c < best) { best = c; what = CLIP_MOVE; phow[by][bx][k] = m4[by][bx][k]; }
            if (tiles && t4[j][i] >= 0) { c = tcost[t4[j][i]] + 10 * price; if (c < best) { best = c; what = CLIP_TILE; phow[by][bx][k] = tuse[t4[j][i]]; } }
            if (cells && where[j][i] >= 0) { int w = where[j][i]; c = 34 * price; for (int q = 0; q < 4; q++) c += cost[w + q]; if (c < best) { best = c; what = CLIP_SPLIT; phow[by][bx][k] = w; } }
            part[by][bx][k] = what; sum += quarter[by][bx][k] = best;
        }
        float best = stay8[by][bx] + 2 * price, c = move8[by][bx] + 10 * price; int what = CLIP_STAY;
        if (c < best) { best = c; what = CLIP_MOVE; how[by][bx] = m8[by][bx]; }
        if (tiles && t8[by][bx] >= 0) { int t = tuse[t8[by][bx]]; c = tile_err(e, x, y, 2, t) + 10 * price; if (c < best) { best = c; what = CLIP_TILE; how[by][bx] = t; } }
        if (sum < best) what = CLIP_SPLIT;
        choice[by][bx] = what; used |= what == CLIP_TILE || what == CLIP_SPLIT;
    }

    /* and all of it into the file */
    struct out o = { out + 1, NULL, 0 };
    out[0] = (uint8_t)(key ? CLIP_KEY : 0);
    if (used && cells) { out[0] |= CLIP_CELLS; *o.p++ = (uint8_t)(cells - 1); memcpy(o.p, e->cq, (size_t)cells * 6); o.p += cells * 6; }
    if (used && tiles) { out[0] |= CLIP_TILES; *o.p++ = (uint8_t)(tiles - 1); memcpy(o.p, e->tq, (size_t)tiles * 4); o.p += tiles * 4; }
    *o.p++ = (uint8_t)(int8_t)mx; *o.p++ = (uint8_t)(int8_t)my;
    now = e->old;
    #define TAKE(n, m) do { int fx = clamp(xx + mx + ((m) >> 4) - 8, 0, W - n), fy = clamp(yy + my + ((m) & 15) - 8, 0, H - n); \
        for (int pl = 0; pl < 3; pl++) for (int r = 0; r < n; r++) memcpy(now.p[pl] + (yy + r) * W + xx, e->old.p[pl] + (fy + r) * W + fx, n); } while (0)
    for (int by = 0; by < BH; by++) for (int bx = 0; bx < BW; bx++) {
        int xx = bx * 8, yy = by * 8;
        code(&o, (unsigned)choice[by][bx]);
        if (choice[by][bx] == CLIP_MOVE) { *o.p++ = (uint8_t)how[by][bx]; TAKE(8, how[by][bx]); }
        if (choice[by][bx] == CLIP_TILE) {
            int t = how[by][bx]; *o.p++ = (uint8_t)t;
            for (int pl = 0; pl < 3; pl++) for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) now.p[pl][(yy + j) * W + xx + i] = e->tp[t][pl][j / 2 * 4 + i / 2];
        }
        if (choice[by][bx] != CLIP_SPLIT) continue;
        for (int k = 0; k < 4; k++) {
            int what = part[by][bx][k], h = phow[by][bx][k]; xx = bx * 8 + k % 2 * 4; yy = by * 8 + k / 2 * 4;
            code(&o, (unsigned)what);
            if (what == CLIP_MOVE) { *o.p++ = (uint8_t)h; TAKE(4, h); }
            if (what == CLIP_TILE) { *o.p++ = (uint8_t)h; for (int pl = 0; pl < 3; pl++) for (int j = 0; j < 4; j++) memcpy(now.p[pl] + (yy + j) * W + xx, e->tp[h][pl] + 4 * j, 4); }
            if (what == CLIP_SPLIT) for (int c = 0; c < 4; c++) { *o.p++ = (uint8_t)use[h + c]; put_cell(&now, xx + c % 2 * 2, yy + c / 2 * 2, e->cq[use[h + c]]); }
        }
    }
    uint32_t n = (uint32_t)(o.p - out);
    e->old = now;
    clip_decode_bytes(&e->d, out, n);                         /* what the player makes of it */
    double err = 0; const uint32_t *px = e->d.pic[e->d.cur];
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const uint8_t *q = rgb + y * stride + x * bytes; uint32_t c = px[y * W + x]; int r = (int)(c >> 16 & 255) - q[0], g = (int)(c >> 8 & 255) - q[1], b = (int)(c & 255) - q[2];
        err += r * r + g * g + b * b;
    }
    e->psnr = err > 0 ? 10 * log10(255.0 * 255 * 3 * W * H / err) : 99;
    e->n++; e->since = key ? 0 : e->since + 1; *is_key = key;
    /* the price: a second or so to make up for what was too much */
    e->spent = e->spent * 0.985f + (float)n - (float)e->target;
    if (e->spent < -8.0f * (float)e->target) e->spent = -8.0f * (float)e->target;
    e->price = clamp((int)(e->price * expf(e->spent / (float)e->target * 0.02f + ((float)n / (float)e->target - 1) * (key ? 0 : 0.05f)) * 16 + 0.5f), 6 * 16, 400 * 16) / 16.0f;
    return n;
}
struct clip_enc *clip_enc_new(uint32_t target)
{
    struct clip_enc *e = calloc(1, sizeof *e);
    if (e) { e->target = target ? target : 8000; e->price = 30; clip_dec_reset(&e->d); }
    return e;
}
void clip_enc_free(struct clip_enc *e) { free(e); }
double clip_enc_psnr(const struct clip_enc *e) { return e->psnr; }
const struct clip_dec *clip_enc_shown(const struct clip_enc *e) { return &e->d; }

/* ---------------------------------- the rest ---------------------------------- */
static void u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }
void clip_enc_key(struct clip_enc *e) { e->since = CLIP_KEYS; }
uint32_t clip_enc_sound(const int16_t *s, uint32_t frames, int ch, uint8_t *out) { int step[2] = { 0, 0 }; return clip_enc_sound_on(s, frames, ch, out, step); }
uint32_t clip_enc_sound_on(const int16_t *s, uint32_t frames, int ch, uint8_t *out, int step[2])
{
    int32_t v[2] = { 0, 0 }; int end[2] = { step[0], step[1] }; uint8_t *o = out;
    for (uint32_t at = 0; at < frames; at += CLIP_BLOCK) {
        for (int c = 0; c < ch; c++) { int32_t f = s[at * (uint32_t)ch + (uint32_t)c]; v[c] = f; o[0] = (uint8_t)f; o[1] = (uint8_t)(f >> 8); o[2] = (uint8_t)step[c]; o[3] = 0; o += 4; }
        memset(o, 0, (size_t)(ch * CLIP_BLOCK / 2));
        for (uint32_t k = 0; k < CLIP_BLOCK; k++) for (int c = 0; c < ch; c++) {
            uint32_t i = at + k; int32_t want = i < frames ? s[i * (uint32_t)ch + (uint32_t)c] : 0; int g = clip_adpcm_code(v[c], step[c], want);
            clip_adpcm_step(&v[c], &step[c], g);
            if (i + 1 == frames) end[c] = step[c];              /* as it is here, not after the rest of the block, which is silent */
            if (ch == 2) o[k] |= (uint8_t)(g << (c ? 4 : 0)); else o[k / 2] |= (uint8_t)(g << (k & 1 ? 4 : 0));
        }
        o += ch * CLIP_BLOCK / 2;
    }
    step[0] = end[0]; step[1] = end[1];
    return (uint32_t)(o - out);
}
void clip_enc_head(uint8_t *h, uint32_t size, uint32_t pictures, uint32_t rate_x100, int ch, uint32_t frames, uint32_t sound_at, const char *name)
{
    memset(h, 0, CLIP_HEAD); memcpy(h, "RRCLIP1\n", 8);
    u32(h + 8, size); h[16] = (uint8_t)W; h[17] = W >> 8; h[18] = H; h[19] = H >> 8;
    u32(h + 20, pictures); h[24] = (uint8_t)rate_x100; h[25] = (uint8_t)(rate_x100 >> 8); h[26] = (uint8_t)ch;
    u32(h + 28, frames); u32(h + 32, sound_at);
    size_t n = strlen(name); if (n > 23) { n = 23; while (n && ((uint8_t)name[n] & 0xc0) == 0x80) n--; }
    memcpy(h + 40, name, n);
}
uint32_t clip_enc_file(uint8_t *o, uint32_t *at, uint32_t n, uint32_t rate, const int16_t *pcm, uint32_t frames, int ch, const char *name)
{
    uint32_t len = at[n], base = CLIP_HEAD + 4 * (n + 1), most = (uint32_t)((uint64_t)n * 100 * CLIP_RATE / rate);
    if (frames > most) frames = most;                          /* no longer than the pictures */
    if (!frames) ch = 0;
    uint32_t size = base + len + clip_sound_bytes(frames, ch);
    if (size > CLIP_MOST) return 0;
    memmove(o + base, o + CLIP_ENC_AT, len);
    for (uint32_t i = 0; i <= n; i++) u32(o + CLIP_HEAD + 4 * i, at[i] + base);
    if (frames) clip_enc_sound(pcm, frames, ch, o + base + len);
    clip_enc_head(o, size, n, rate, ch, frames, frames ? base + len : 0, name);
    u32(o + 12, clip_crc(0, o + 16, size - 16));
    return size;
}
