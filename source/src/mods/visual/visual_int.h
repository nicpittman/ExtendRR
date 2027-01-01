/* visual_int.h -- ExtendRR: the visualiser, shared by the renderer's own files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One picture, in order: music (visual_music.c) -> a scene draws 400 x 240 in 24-bit colour
 * (visual_<scene>.c) -> glow, flash limit, doubling to 800 x 480 RGB565 (visual_post.c). The
 * scene is chosen, and changed, in visual_draw.c.
 */
#ifndef VISUAL_INT_H
#define VISUAL_INT_H
#include <stddef.h>
#include <string.h>
#include "../../ask/visual_draw.h"
#include "visual_lite.h"
#include "vis_text.h"
#if defined(__ARM_NEON) && defined(__arm__) && !defined(VIS_PLAIN)
#define VIS_NEON
#include <arm_neon.h>
#include <arm_acle.h>
#endif

#define LW 400                            /* the scenes' picture */
#define LH 240
#define GW 100                            /* the glow's: a quarter of that */
#define GH 60

/* ---------------------------------- pixels ----------------------------------
 * 0x00RRGGBB. Sums stop at 255 per channel. */
static inline px_t px_add(px_t a, px_t b)
{
#ifdef VIS_NEON
    return (px_t)__uqadd8(a, b);
#else
    px_t s = (a & 0x7f7f7f7fu) + (b & 0x7f7f7f7fu), t = (a ^ b) & 0x80808080u, sum = s ^ t;
    px_t over = ((a & b) | ((a | b) & ~sum)) & 0x80808080u;
    return sum | ((over << 1) - (over >> 7));
#endif
}
static inline px_t px_mul(px_t a, unsigned f)              /* f 0 .. 256 */
{
    return (((a & 0xff00ffu) * f >> 8) & 0xff00ffu) | (((a & 0xff00u) * f >> 8) & 0xff00u);
}
static inline px_t px_mix(px_t a, px_t b, unsigned f)      /* f 0 .. 256: share of b */
{
    return ((((a & 0xff00ffu) * (256 - f) + (b & 0xff00ffu) * f) >> 8) & 0xff00ffu) |
           ((((a & 0xff00u) * (256 - f) + (b & 0xff00u) * f) >> 8) & 0xff00u);
}
static inline px_t px_max(px_t a, px_t b) { return px_add(~px_add(~a, b) & 0xffffffu, b); }       /* per channel: a - b, not below 0, + b */
static inline px_t px_avg(px_t a, px_t b) { return (a & b) + (((a ^ b) & 0xfefefefeu) >> 1); }

/* ---------------------------------- numbers --------------------------------- */
static inline float fclamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float f01(float v) { return fclamp(v, 0.0f, 1.0f); }
static inline float flerp(float a, float b, float f) { return a + (b - a) * f; }
static inline float fsmooth(float v) { v = f01(v); return v * v * (3.0f - 2.0f * v); }
static inline float ffrac(float v) { v -= (float)(int)v; return v < 0 ? v + 1.0f : v; }     /* |v| < 2^31 */
static inline uint32_t vis_hash(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ v >> 16; }
float vis_sqrt(float v);
float vis_atan2(float y, float x);        /* in turns, 0 .. 1 */
px_t  vis_hsv(float turns, float s, float v);

/* ---------------------------------- the music ------------------------------- */
#define BACK  512                         /* waveform entries kept behind and ahead of the play position */
#define AHEAD 1024
#define NWIN  (BACK + AHEAD)
#define NHIT  40
#define NBEAT 40
#define NBLOCK 2048
#define NDROP 32
#define EPS   150.0f                      /* entries a second */

struct track {                            /* the look at a whole track, once per load */
    uint32_t valid, gen, count;
    uint32_t block;                       /* entries per block, 75 = half a second */
    uint32_t nblock, ndrop;
    uint8_t  norm[3][256];                /* band value -> 0..255, by the track's own loud parts */
    uint8_t  low[NBLOCK], all[NBLOCK];    /* mean per block, 0..255 */
    struct { uint32_t at; uint16_t quiet; uint8_t power, pad; } drop[NDROP];     /* at: entry; quiet: blocks without lows before it */
};
struct sig {                              /* what a scene may use, 0..1 where nothing else is said */
    float w;                              /* how much this deck counts now; eased, 0 = not at all */
    float low, mid, high;                 /* the bands now: up at once, down in about 0.25 s */
    float kick, snap;                     /* a hit in the lows / highs just now, gone in about 0.3 s */
    float level;                          /* how full this part of the track is, over about 3 s */
    float build;                          /* rises before a drop */
    float drop;                           /* 1 at a drop, gone 6 s later */
    float drop_s;                         /* seconds since the last drop; large = none */
    float beat, bar;                      /* place in the beat, in a group of four beats */
    float bps;                            /* beats a second */
    int32_t beat_no;                      /* -1 = no grid */
    int32_t at;                           /* the window's middle: absolute entry */
    int32_t moved;                        /* entries played since the last picture, 0 after a jump */
    float frac;                           /* and the part of an entry past it */
    int   real;                           /* 1 = from the waveform, 0 = made up from the beats */
    uint8_t win[3][NWIN];                 /* low, mid, high; [BACK] = now */
    int nhit; struct { int16_t at; uint8_t power, pad; } hit[NHIT];       /* hits in the lows, entries from now, oldest first */
    int nbeat; struct { int16_t at; int16_t no; } beat_at[NBEAT];         /* grid beats, entries from now */
    px_t deep, main, hot, pale;           /* this deck's colours, dark to light */
    px_t accent;                          /* violet, between the two decks' families */
    float hue;
};
struct mus {                              /* both decks together */
    struct sig d[2];
    float w;                              /* the louder deck's w */
    float share[2];                       /* of the picture; sum 1 while anything plays */
    float low, mid, high, kick, snap, level, build, drop, bps;
    int lead;                             /* the deck that decides */
    float t, dt;                          /* seconds since the start, and since the last picture (0.1 at most) */
};

/* ----------------------------------- state ---------------------------------- */
#define MESH_W 26                         /* the feedback's mesh, one node every 16 pixels */
#define MESH_H 16
#define POLAR_H 144                       /* more than half the height: RING's middle is above the screen's */
#define NSTAR 160
#define SIN_N 1024
struct vis_priv {
    uint32_t started, last_ms, seed, rng;
    float t;
    struct track track[VIS_DECKS];        /* by deck */
    struct mus m;
    int8_t voice[2], next[2]; uint8_t fresh[2];          /* visual_voices.c: whose m.d[0], m.d[1] are; fresh: it has just changed hands */
    struct sig rest[VIS_DECKS - 2];       /* the decks without a voice: beats and colours for the strip, and what they add */
    float ease[2], eq[2][3]; uint32_t text_gen[VIS_DECKS]; float text_at[VIS_DECKS]; uint8_t text_on[VIS_DECKS];
    /* the choice of scene (visual_draw.c) */
    int title; float title_light;        /* the deck whose title shows, and how much (visual_text.c) */
    int back, back_variant; float back_since;                             /* the picture from before the Lizard button, 0 = none */
    int scene, old_scene, variant; float since, fade, fade_len, silent; uint32_t fade_kind;
    /* moving parts of the scenes: sums of speed over time */
    float turn, travel, spin, flow, sway, swell, dance;
    float ring_at[2];                     /* visual_tunnel.c: when the last bright polygon left */
    /* flash limit (visual_post.c) */
    struct { float low, rise_t[3]; int rises, rising; } lim;
    int cur;                              /* fb[cur] = the picture as the scene left it */
    int16_t sin_q14[SIN_N + 1];
    uint8_t ready;
    uint16_t polar[POLAR_H][LW / 2][2];   /* one quarter: distance from the middle x 64, angle 0..16383 */
    px_t fb[2][LW * LH], old[LW * LH];
    const px_t *pic;                      /* what visual_post.c puts on the screen: fb[cur], or that with an effect on it */
    px_t burst[LW * LH]; uint8_t bursting, fx, fx_seen; float fx_t;       /* visual_fx.c: on the picture now; asked for since the last change, and when that was */
    float near[VIS_DECKS];                   /* 1 = that deck stands still: its part of the strip is four times as wide */
    int lift;                             /* rows of the screen the strip takes from the bottom */
    int up;                               /* rows of the picture left out above and below: vis_state.under */
    px_t glow[GW * GH], glow2[GW * GH], small[GW * GH];
    uint16_t light[GW * GH];
    uint32_t row[4][LW + 4];
    float halo;                           /* how much glow visual_post.c adds, 0..1: the light scenes have none, a change goes from one to the other */
    uint8_t tight;
    struct lite l;
};

static inline struct vis_priv *vis_p(struct vis_canvas *c) { return (struct vis_priv *)(void *)c->priv; }
static inline int   isin(const struct vis_priv *p, unsigned a) { return p->sin_q14[(a & 0xffffu) >> 6]; }          /* a: 65536 = a turn; Q14 */
static inline float fsin(const struct vis_priv *p, float turns)
{
    float x = ffrac(turns) * (float)SIN_N; int i = (int)x & (SIN_N - 1);
    return ((float)p->sin_q14[i] + (float)(p->sin_q14[i + 1] - p->sin_q14[i]) * (x - (float)(int)x)) * (1.0f / 16384.0f);
}
static inline float fcos(const struct vis_priv *p, float turns) { return fsin(p, turns + 0.25f); }
static inline uint32_t vis_rnd(struct vis_priv *p) { p->rng = p->rng * 1664525u + 1013904223u; return p->rng >> 8; }

void vis_tables(struct vis_priv *p);
void vis_music(const struct vis_state *s, struct vis_priv *p);
int  vis_decks(const struct vis_state *s);                                       /* these five: visual_voices.c */
float vis_loud(const struct vis_deck *d);
int  vis_voice_of(const struct vis_priv *p, int deck);                           /* 0, 1; -1 = it has none */
struct sig *vis_sig(struct vis_priv *p, int deck);
void vis_voices(const struct vis_state *s, struct vis_priv *p);

/* ---------------------------------- drawing --------------------------------- */
void vis_fade(px_t *fb, unsigned keep, unsigned less);                          /* these five: visual_pixels.c says what they do */
void vis_warp(const px_t *from, px_t *to, float (*node)[2], unsigned keep_rb, unsigned keep_g);     /* node: MESH_W x MESH_H source places, pixels */
void vis_shrink(const px_t *fb, px_t *out, uint16_t *light);
void vis_add_glow(const px_t *q, const px_t *g, unsigned gain, px_t *o);
void vis_put_row(const px_t *a, const px_t *b, int half, const uint8_t *dither, uint16_t *o);
void vis_line(px_t *fb, float x0, float y0, float x1, float y1, float width, px_t c);
void vis_blob(px_t *fb, float x, float y, float r, px_t c);                    /* soft round light */
void vis_disc(px_t *fb, float x, float y, float r, px_t c, unsigned cover);    /* flat, soft edge; cover 0..256 */
void vis_title_choose(const struct vis_state *s, struct vis_priv *p);
void vis_titles(const struct vis_state *s, struct vis_priv *p, uint16_t *px);      /* these two: on the finished picture */
void vis_hint(const struct vis_state *s, uint16_t *px);
void vis_rate(const struct vis_state *s, uint16_t *px);
void vis_alarm(const struct vis_state *s, uint16_t *px);
void vis_dial_text(const struct vis_state *s, struct vis_priv *p, uint16_t *px, int x, int y);
int  vis_fold(char *out, size_t cap, const char *utf8);    /* UTF-8 -> what the font has; 0 = nothing of it */
char *vis_num(char *p, uint32_t v);
struct vis_font { uint8_t first, last, cap; const uint8_t *w; const uint16_t *at; const int8_t (*box)[4]; const uint8_t *ink; };       /* box: x, y from the top of the capitals, w, h */
#define VIS_CELLS 9
extern const struct vis_font vis_inter[VIS_CELLS];         /* visual_inter.c, by cell */
void vis_strip(const struct vis_state *s, struct vis_priv *p, uint16_t *px);
unsigned vis_fx_now(struct vis_priv *p, unsigned asked);
void vis_effects(struct vis_priv *p, unsigned fx);

void vis_tunnel(struct vis_priv *p, const px_t *from, px_t *to);
void vis_terrain(struct vis_priv *p, px_t *to);
void vis_swarm(struct vis_priv *p, const px_t *from, px_t *to);
#define RING_Y 100                        /* the dial's middle, of LH */
void vis_ring(struct vis_priv *p, px_t *to);
void vis_kaleido(struct vis_priv *p, px_t *to);
void vis_aurora(struct vis_priv *p, px_t *to);
void vis_lizard(struct vis_priv *p, px_t *to);
void vis_idle(struct vis_priv *p, px_t *to);

static inline uint16_t *vis_to(struct vis_canvas *c, int row) { return (row >= c->far_from && row < c->far_to ? c->far : c->px) + row * VIS_W; }      /* where this row of the enlarged picture goes */
void vis_post(struct vis_canvas *c, struct vis_priv *p);
float vis_hold_down(struct vis_priv *p, float now);        /* the flash limit: how bright a picture of this brightness may be */

#endif
