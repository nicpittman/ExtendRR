/* splash_draw.h -- ExtendRR: the pictures of the start animation, and nothing else: no screen, no clock, no thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One idea, there and back: what the screen shows folds onto its middle line and is a waveform; a playhead runs through it, and what it
 * has played is the name; then the letters extend to the whole height of the screen, and the next screen is in them. That is TRANSFORM.
 * EXPLODE goes the same way with points (splash_points.c), LOAD draws a waveform out of the dark (splash_wave.c), and PAGE TURN has a beam
 * of light in place of all that (splash_page.c). The name in the middle is the same one in all of them.
 *
 * One piece of memory (struct spd, 1 MB, 1.3 MB with the points, and one strip of 75 KB; no more is taken), whole numbers only. A picture is made ready with
 * spd_frame and drawn in strips with spd_rows, straight for the plane: there is no second screen in memory. Columns, not pixels, know
 * what they are. And only what is another one than in the last picture is drawn and copied, four pixels at a time (splash_marks.c).
 * splash_take.c looks at the screen and unpacks the name, splash_draw.c works out the columns of a picture, splash_rows.c its pixels.
 */
#ifndef XRR_SPLASH_DRAW_H
#define XRR_SPLASH_DRAW_H
#include <stddef.h>
#include <stdint.h>
#include "splash_mark.h"

#define SPD_W 800
#define SPD_H 480
#define SPD_AXIS 240
#define SPD_STRIP 48                     /* rows at a time */
#define SPD_MX ((SPD_W - MARK_W) / 2)
#define SPD_MY 190                       /* the mark's picture; its capitals are in the middle of the screen */
#define SPD_WORDS 158                    /* WELCOME TO */
#define SPD_BARS 200                     /* the waveform: 4 pixels each on the screen, 3 in the mark */
/* Its own time, in ms: what happens when. splash.c stretches it, so that the name is there and opens on a beat */
#define SPD_HEAD 930                     /* the playhead sets off */
#define SPD_LOCK 1690                    /* it is through: the name is there */
#define SPD_OPEN 2450                    /* the name extends */
#define SPD_END  3400                    /* the next screen, pixel by pixel */
/* SPD_BACK: folded to a line of light, and the next screen out of it */
#define SPD_BACK_OPEN 600
#define SPD_BACK_END  1400
#define SPD_EXPLODE_END 3550             /* the points need longer to be the next screen */
#define SPD_PAGE_END 3700                /* and so does the second beam */
#define SPD_DARK 240                     /* SPD_LOAD: the screen has gone dark, and a waveform begins */
enum { SPD_NAME, SPD_SHORT, SPD_BACK, SPD_EXPLODE, SPD_LOAD, SPD_PAGE, SPD_KINDS };      /* all of it; without WELCOME TO; only there and back; the other way, with points; out of the dark, not out of the screen; with a beam */

enum { SPD_FOLDED, SPD_NAMED, SPD_OPENS, SPD_DONE, SPD_DARKENS };      /* phase */
enum { SPD_NOTHING, SPD_PIC, SPD_PIC2, SPD_WAVE, SPD_WHITE, SPD_BLUE };      /* what a column is. PIC2: squeezed, so two lines of the picture count for a row. From WHITE on: the name */
#define SPD_LIGHT 66                     /* ms: the light changes 15 times a second, which is enough for something that comes and goes softly */
#define SPD_GLOW 70                      /* rows of light above and below the axis */
#define SPD_HALO 46                      /* columns of it beside the playhead */
#define SPD_TALL 130                     /* the playhead, from the axis */
#define SPD_EDGES 10
#define SPD_LATE 200
typedef struct { int16_t at; uint8_t soft, ink; } spd_edge;       /* a column from top to bottom: at (1/16 pixels from the axis) there is ink from now on, 0..32. soft: over how much of the way, 1/16 pixels: a slant is long */
/* Pixels side by side, in one step (GCC's vectors: NEON on the player) */
typedef uint16_t sp_four __attribute__((vector_size(8), aligned(2), may_alias));
typedef uint16_t sp_eight __attribute__((vector_size(16), aligned(2), may_alias));
typedef int16_t sp_signed __attribute__((vector_size(16)));
#define SPD_MARKS 7                      /* words of a row: a bit for every four pixels */
typedef struct {                         /* what a picture was made of, as far as the next one asks */
    int phase, light, glint, words, head, headk, lo, hi, dark;
    uint32_t col[SPD_W / 4]; int16_t top[SPD_W / 4], bot[SPD_W / 4];      /* the columns, four by four: all that they are in one number, and their rows */
    uint8_t eighth[8][SPD_W / 8], inked[MARK_W / 8];                      /* EXPLODE: how much of the picture there is, in each of eight rows, and of the name */
    uint32_t dots[SPD_H][SPD_MARKS];
} spd_seen;
#define SPD_POINTS 7200
#define SPD_BIN 48                       /* rows: the points of a strip are found together */
typedef struct { int16_t x, y, u, v, dx, dy; uint16_t c, ink; int16_t bend, late; } spd_point;      /* from there, in that colour, to here in the name, which is so far; how its way bends, and when it leaves */
typedef struct {                         /* splash_points.c */
    spd_point at[SPD_POINTS]; int n, ready;
    uint32_t bright[SPD_W / 2][8]; int upto[SPD_W / 2 + 1];      /* the bright cells of a picture, and how many are left of a column */
    int16_t way[257], side[257]; uint8_t tint[257];              /* how far it is, how far aside, how much of the name's colour it has */
    uint32_t px[SPD_POINTS]; uint16_t col[SPD_POINTS];           /* the picture that is made ready: where they are, and their colour */
    int16_t from[MARK_W / 8 + 1];                                /* the first point of each eight columns of the name */
    int16_t next[SPD_POINTS], over[SPD_POINTS], first[SPD_H / SPD_BIN], cross[SPD_H / SPD_BIN];      /* lists: those of 48 rows, and those that reach into the next 48 */
} spd_points;
#define SPD_BEHIND 220                   /* columns of light behind the beam's middle, and before it */
#define SPD_BEFORE 56
typedef struct { uint16_t beam[8][8][SPD_BEHIND + SPD_BEFORE]; } spd_page;      /* splash_page.c: a row of it on black, for each place in the dither */
typedef struct {
    uint16_t from[SPD_W * SPD_H];                /* what the screen showed. Once the name is there it is free: the next screen, if nobody has it */
    uint16_t out[SPD_BARS], core[SPD_BARS];      /* the two colours of each bar, and how high it goes */
    int16_t  amp[SPD_BARS];
    int32_t  sums[SPD_BARS][3][4];               /* splash_take.c's */
    uint8_t  mark[MARK_H][MARK_W];               /* how much ink, 0..15 */
    spd_edge edge[MARK_W][SPD_EDGES]; uint8_t nedge[MARK_W];      /* each column of it as edges, the last one to no ink */
    uint16_t per[256];                           /* 65536 / n: this processor can not divide */
    uint16_t ink[SPD_H][8];                      /* the blue of the RR at each row of the screen, with its dither */
    sp_four shine[8][2][256];                    /* the light along the axis, four pixels at a time: row, an even four or an odd one, strength */
    uint8_t  steps[8][2][256];                   /* how often four pixels of a row have changed up to that strength: an even four, an odd one */
    uint16_t cold[32][132], away[SPD_HALO + 1];  /* the light beside the playhead: dither, strength; and how much of it so far away, 65536 = all */
    uint8_t  late[SPD_W];                        /* so many ms after the middle a column begins, 0..SPD_LATE */
    int16_t  fall[SPD_W / 4];                    /* how much of it is left at every fourth column, 0..1024 */
    /* the picture that spd_frame made ready */
    int dims, dark;                              /* SPD_LOAD, dims: until SPD_DARK `to` is what the plane shows, and goes dark; dark 0..8: how far it is */
    int kind, t, phase, light, words, head, headk, glint, lo, hi;      /* lo..hi: the rows with something on them */
    spd_seen seen_[2], *now, *was;               /* this one, and the one on the plane */
    uint32_t news[SPD_H][SPD_MARKS], shows[SPD_MARKS];           /* what is new in it; and where the next screen is seen */
    uint8_t shade[SPD_W / 8], seen;                              /* EXPLODE: how much of the picture is there in each eight columns, 0..32 */
    const uint16_t *to;
    int32_t pos[SPD_W], stp[SPD_W];              /* which line of the picture is at the axis, and how far to the next row's, 16 bits after the point */
    int32_t ip[SPD_W], istep[SPD_W], wk[SPD_W], wstep[SPD_W];      /* the same for ink; and for the waveform's two colours (8 bits) */
    int16_t top[SPD_W], bot[SPD_W], high[SPD_W], col[SPD_W], sx[SPD_W], bar[SPD_W];      /* top, bot: its rows on the screen; high: 1/16 pixels up and down */
    spd_edge part[SPD_W][SPD_EDGES];
    uint8_t is[SPD_W], over[SPD_W], ow[SPD_W], cov[SPD_W], n[SPD_W];      /* over: what lies over it, ow 0..32 how much; cov 0..16: how much of the pixel's width it has */
    union { spd_points pts; spd_page page; };    /* the last: only those two have it, SPD_SIZE */
} spd;

#define SPD_SIZE(KIND) (offsetof(spd, pts) + ((KIND) == SPD_EXPLODE ? sizeof(spd_points) : (KIND) == SPD_PAGE ? sizeof(spd_page) : 0))      /* the memory that one needs */
void spd_begin(spd *s, int kind);                /* s->from is filled (not for SPD_LOAD): look at it, and unpack the name */
/* splash_wave.c, for SPD_LOAD after spd_begin: a song's waveform, low, mid and high of n moments; without it there is one of our own. 0 = it is that song's now */
int  spd_song(spd *s, const uint8_t *bands, int n);
void spd_own_wave(spd *s);
void spd_dims(spd *s);                           /* and a view of ours is on the plane: it goes dark first. `to` is needed for that too, until SPD_DARK */
/* splash_page.c */
void spd_page_begin(spd *s);
int  spd_page_head(int t);                       /* where the beam's middle is on the last row */
void spd_page_marks(spd *s);
void spd_page_shows(const spd *s, int y, uint32_t *m);
void spd_page_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS]);
/* splash_points.c. A picture is looked at in strips, all of it, and then its points are picked: the first when it begins, `to` before the first picture that opens */
void spd_look(spd *s, const uint16_t *pic, int y, int h);
void spd_pick(spd *s, const uint16_t *pic);
void spd_places(spd *s);
void spd_explode(spd *s, int t);
void spd_point_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS]);
void spd_marks(spd *s, int *y, int *h);          /* splash_marks.c */
int  spd_open_at(int kind);                      /* from this moment on `to` has to be there */
int  spd_end_at(int kind);
/* The picture at t (splash_draw.c). beat 0..255: how strong the beat is now, for the bars; lit: the same for the light, which
 * need not follow each time (SPD_LIGHT). to: 800 x 480, only needed from spd_open_at on. Then rows *y .. *y + *h - 1
 * are to be asked for, all others are as they were; *h 0 = nothing is new */
void spd_frame(spd *s, int t, int beat, int lit, const uint16_t *to, int *y, int *h);
/* splash_rows.c. px: 800 x h. m: a bit for every four pixels, when it comes: what of `to` is another one than when they were last drawn; when it goes:
 * what is to be copied. All the rest of px is not the picture */
void spd_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS]);
/* The name alone, for a card or a head line: at x, y of a surface w wide and h high, of the size 1/div (1, 2, 3 or 4), on bg */
void spd_name(uint16_t *px, int w, int h, int x, int y, int div, uint16_t bg);

/* ---- small sums ---- */
static inline uint16_t sp_mix(uint16_t f, uint16_t b, unsigned a)      /* a 0..32 of f */
{
    uint32_t x = (f | (uint32_t)f << 16) & 0x07e0f81fu, y = (b | (uint32_t)b << 16) & 0x07e0f81fu;
    x = ((x * a + y * (32 - a)) >> 5) & 0x07e0f81fu;
    return (uint16_t)(x | x >> 16);
}
/* The same for eight pixels, each with an a of its own */
static inline __attribute__((always_inline)) sp_eight sp_mix8(sp_eight f, sp_eight b, sp_eight a)
{
    const sp_eight n = 32 - a;
    return ((((f >> 11) * a + (b >> 11) * n) >> 5) << 11) | ((((f >> 5 & 63) * a + (b >> 5 & 63) * n) >> 5) << 5) | (((f & 31) * a + (b & 31) * n) >> 5);
}
static inline int sp_in(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline int sp_part(int t, int a, int b) { return t <= a ? 0 : t >= b ? 1024 : (t - a) * 1024 / (b - a); }
static inline int sp_smooth(int p) { return (int)((int64_t)p * p * (3072 - 2 * p) >> 20); }              /* slow in, slow out */
static inline int sp_quint(int p) { int64_t x = p; return (int)((x * x * x / 1024 * ((6 * x * x / 1024) - 15 * x + 10240)) >> 20); }      /* slower still at both ends */
static inline int sp_out(int p) { int64_t q = 1024 - p; return 1024 - (int)(q * q * q >> 20); }          /* quick, then slow */
static inline int sp_lerp(int a, int b, int p) { return a + (int)((int64_t)(b - a) * p >> 10); }
/* 12 bits a colour to 5, 6, 5, with a pattern of 8 x 8 in place of steps */
extern const uint8_t sp_dither[8][8];
static inline uint16_t sp_dithered(int r, int g, int b, int d)
{
    const int R = (r + (d << 1)) >> 7, G = (g + d) >> 6, B = (b + (d << 1)) >> 7;
    return (uint16_t)((R > 31 ? 31 : R) << 11 | (G > 63 ? 63 : G) << 5 | (B > 31 ? 31 : B));
}
static inline uint16_t sp_rgb(int r, int g, int b, int x, int y) { return sp_dithered(r, g, b, sp_dither[y & 7][x & 7]); }
static inline int sp_glow(int light, int y)      /* the light along the axis in a row, 0..1024 */
{
    const int v = SPD_GLOW - (y < SPD_AXIS ? SPD_AXIS - y : y - SPD_AXIS), f = v <= 0 ? 0 : v * v * v / 335 * light >> 10;
    return f <= 6 ? 0 : f;
}
uint16_t sp_ink(int c, int y);                   /* the name's colour at a column and row of its picture: white, and blue for the RR */
#endif
