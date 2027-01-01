/* visual_lite.h -- ExtendRR: the visualiser, the light way to a picture.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The older scenes paint 400 x 240 pixels of 24 bits, which are then read and written up to five times before they are
 * on the screen: about 3 MB a picture, and memory is slow on the player. A light scene says two bytes for each of the
 * 400 x 240 places, row by row into the processor's own small memory: how much light (0 .. 255), and which of the two
 * colour families (0 .. 255). Eight ramps of 256 colours, made new for every picture, turn that into 16 bits, softly
 * enlarged straight onto the screen's picture. The flash limit darkens the ramps, so it costs nothing per pixel.
 *
 * A scene is three functions: `start` once when it comes on, `step` for every picture (it moves things, draws into its
 * own small fields and sets the ramps), `row` for one row of the result. visual_lite.c does the rest. While one
 * picture dissolves into another or a pad is held the same rows go the old way, for that moment only.
 */
#ifndef VISUAL_LITE_H
#define VISUAL_LITE_H
#include <stdint.h>

struct vis_priv; struct vis_canvas; struct vis_state;

#define HW 200                            /* half the width and height: soft things are worked out there */
#define HH 120
#define QW 100                            /* the colour families of a feedback picture */
#define QH 60
#define NOISE 128                         /* a smooth random tile, 128 x 128, that repeats without a seam */
#define HUES 8

struct feel {                             /* the music as the light scenes take it: 0..1, both decks together */
    float low, mid, high, kick, snap, level, build, drop;
    struct { float low, mid, high, kick, snap, level, w; } d[2];           /* and each deck; w: how much it counts */
    float beat, bar, bps, dt, t;          /* the leading deck's beat; seconds */
    float both;                           /* 0 = one deck, 1 = both alike */
    float drop_s;                         /* seconds since the last drop */
    int no;                               /* beats since the start of the track; without a grid: of our own clock */
    int tick;                             /* 1 = a new beat began with this picture */
};

#define PULSES 44
#define SPOTS 220
struct lite {
    union {                               /* a scene's own fields */
        uint8_t full[3][400 * 240];
        uint8_t half[12][HW * HH];
        int16_t wave[4][HW * HH];
    } b;
    uint8_t hue[2][QW * QH];              /* feedback scenes: colour family, carried along with the light */
    uint8_t noise[NOISE * NOISE], tile[NOISE * NOISE];
    uint32_t tone[HUES][256];             /* the ramps of this picture, 0x00RRGGBB */
    uint16_t pal[2 * HUES * 256];         /* the same as RGB565, for even and odd places (dither) */
    struct feel f;
    int scene, front, ready, only;        /* only: the last picture went the short way, p->fb is not it */
    int last_no;
    float age;                            /* seconds since the scene came on */
    float a[16];                          /* a scene's own numbers: 0 at its start */
    uint8_t line[4][256];                 /* ... and tables */
    union {
        struct { uint8_t h[PULSES][QW * 2]; uint8_t deck[PULSES], power[PULSES]; float at; int head; } pulsar;
        struct { float x, y, z; uint8_t light, deck, pad[2]; } spot[SPOTS];
        struct { uint8_t man[2][400], up[2][400], rim[256]; } crowd;
        struct { uint16_t deep[1024], wall[1024]; uint8_t ring[1024]; int16_t bx[257], by[257]; float inv[1024]; int turn, wind; } tube;
    } s;
};

int  vis_is_lite(int scene);
void vis_lite_step(const struct vis_state *s, struct vis_priv *p);     /* the scene moves on; nothing is on a picture yet */
void vis_lite_paint(struct vis_priv *p, uint32_t *to);                 /* as 400 x 240 pixels of 24 bits: the old way */
void vis_lite_post(struct vis_canvas *c, struct vis_priv *p);          /* straight onto the screen's picture: the short way */

/* ---- for the scenes ---- */
struct stop { uint8_t at, tone, light; };                              /* tone: T_ below, light: of 255 */
enum { T_BLACK, T_DEEP, T_MAIN, T_HOT, T_PALE, T_WHITE, T_ACCENT };
void vis_ramps(struct vis_priv *p, const struct stop *s, int n, int decks);         /* decks: 1 = family 0 is deck 1 and 255 is deck 2, always */
void vis_ramp(struct vis_priv *p, int k, const struct stop *s, int n, const uint32_t c[7]);        /* ramp k alone, out of any seven tones */
float vis_drift(const struct vis_priv *p, unsigned which);             /* -1 .. 1, another value every 32 beats, reached softly */
int  vis_noise(const struct vis_priv *p, unsigned x, unsigned y);
/* new hits in a deck's lows since the last picture: the strongest one's power 0..255, 0 = none */
int  vis_hit(const struct vis_priv *p, int deck);

void vis_feed_row(const struct lite *l, int y, uint8_t *v, uint8_t *h);              /* row y of b.full and hue, as they are */

/* loops over many pixels, plain C and NEON (visual_lite_px.c) */
void vis_up_row(const uint8_t *half, int y, int w, int h, uint8_t *o);              /* row y of a picture of twice the size; o: w * 2 + 16 */
void vis_up_row16(const uint16_t *half, int y, uint16_t *o);                          /* the same for 200 x 120 numbers of 16 bits that go round: 65535 is beside 0 */
void vis_turn8(const uint16_t *turn, uint8_t *o);                                    /* 400 angles -> 0 .. 255 .. 0 once around */
void vis_warp8(const uint8_t *from, uint8_t *to, int w, int h, int shift, float (*node)[2], unsigned keep, unsigned less);
void vis_line8(uint8_t *to, int w, int h, float x0, float y0, float x1, float y1, float width, unsigned light);
void vis_blob8(uint8_t *to, int w, int h, float x, float y, float r, unsigned light);
void vis_dark8(uint8_t *to, int w, int h, float x, float y, float r, unsigned keep);      /* a soft round shadow: keep of 256 is left in its middle */
void vis_fade8(uint8_t *to, int n, unsigned keep, unsigned less);                    /* n: a multiple of 16 */
void vis_poly8(uint8_t *to, uint8_t *hue, const float (*pt)[2], int n, unsigned light, int family);      /* filled, convex, 400 x 240; hue NULL = left alone */
void vis_codes(const uint8_t *v, const uint8_t *h, int y, uint16_t *code);          /* 400 places of the ramps */
void vis_look_up(const uint16_t *code, const uint16_t *pal, uint16_t *o);
void vis_dim565(uint16_t *row, unsigned gain, int y);
void vis_twice(const uint16_t *a, const uint16_t *b, int half, uint16_t *o);        /* 401 in, 800 out */

#define VIS_LITE_SCENE(name) void name##_start(struct vis_priv *p); void name##_step(struct vis_priv *p, const struct feel *f); void name##_row(struct vis_priv *p, int y, uint8_t *v, uint8_t *h);
VIS_LITE_SCENE(vis_wormhole) VIS_LITE_SCENE(vis_vortex) VIS_LITE_SCENE(vis_prism)
VIS_LITE_SCENE(vis_nebula) VIS_LITE_SCENE(vis_ripple) VIS_LITE_SCENE(vis_pulsar) VIS_LITE_SCENE(vis_hyper)
VIS_LITE_SCENE(vis_hive) VIS_LITE_SCENE(vis_julia) VIS_LITE_SCENE(vis_crystal) VIS_LITE_SCENE(vis_lasers)
VIS_LITE_SCENE(vis_party)
#endif
