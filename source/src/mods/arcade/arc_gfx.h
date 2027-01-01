/* arc_gfx.h -- ExtendRR: RR Arcade, everything a game may draw with.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Places and sizes are in units of a 400 x 240 screen, as floats, whatever is behind them: 0,0 is the top
 * left, 400,240 the bottom right. A game with full = 1 is drawn at 800 x 480 (one unit = 2 pixels, so 0.5
 * is one pixel); with full = 0 at 400 x 240, doubled smoothly at the end, its text still sharp. Prefer
 * full = 1: flat shapes cost little.
 * Everything is clipped, and any number is safe, NaN and huge ones too: then nothing is drawn.
 * Colours are 0xRRGGBB. alpha: 0 (nothing) .. 255 (solid). Turns: 0 = up, 0.25 = right, 1 = once round.
 * Every picture is drawn whole; nothing is kept from the last one but the sprites.
 */
#ifndef XRR_ARC_GFX_H
#define XRR_ARC_GFX_H
#include "arcade.h"

typedef uint32_t arc_rgb;
#define ARC_RGB(r, g, b) ((arc_rgb)(r) << 16 | (arc_rgb)(g) << 8 | (arc_rgb)(b))
#define ARC_DECK1 0x28e6ffu               /* the two players, everywhere: cyan and pink */
#define ARC_DECK2 0xff2e94u
#define ARC_VIOLET 0x7c54ffu
#define ARC_GOLD  0xffce40u               /* well done */
#define ARC_MINT  0xaaf0d2u
#define ARC_INK   0xf0f6ffu               /* what you read; smaller things in ARC_SOFT */
#define ARC_SOFT  0xaab6d6u
#define ARC_NIGHT 0x05060bu               /* the ground: top, bottom. Almost black */
#define ARC_DUSK  0x04050au

/* ---- the ground and flat shapes ---- */
void arc_ground(struct arc_canvas *c, arc_rgb top, arc_rgb bottom);       /* the whole screen, without steps. First in every picture */
void arc_rect(struct arc_canvas *c, float x, float y, float w, float h, arc_rgb col, int alpha);         /* on whole pixels */
void arc_round(struct arc_canvas *c, float x, float y, float w, float h, float r, arc_rgb col, int alpha);
void arc_disc(struct arc_canvas *c, float x, float y, float r, arc_rgb col, int alpha);
void arc_oval(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int alpha);
void arc_rim(struct arc_canvas *c, float x, float y, float rx, float ry, float h, arc_rgb col, int alpha);      /* the side of a raised oval, h high: draw it first, the oval at the same place on top */
void arc_ring(struct arc_canvas *c, float x, float y, float r, float width, arc_rgb col, int alpha);     /* r: the middle of the line */
void arc_hoop(struct arc_canvas *c, float x, float y, float rx, float ry, float width, arc_rgb col, int alpha);     /* an oval one: circles that lie on a track */
void arc_arc(struct arc_canvas *c, float x, float y, float r, float width, float from, float to, arc_rgb col, int alpha);    /* clockwise, in turns */
void arc_line(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, arc_rgb col, int alpha);
void arc_beam(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, arc_rgb col, int alpha);      /* the same for thin lines behind everything: a fifth of the time, plain ends */
void arc_strip(struct arc_canvas *c, float x0, float x1, float y0, float x2, float x3, float y1, arc_rgb col, int alpha);      /* from x0 .. x1 at y0 to x2 .. x3 at y1: tracks */
#define ARC_POLY_MAX 128                  /* corners */
void arc_poly(struct arc_canvas *c, const float *xy, int n, arc_rgb col, int alpha);                     /* x, y, x, y ... ; closes itself */
/* a band along n points (2 .. 60), w0 wide at the first and w1 at the last: held notes, trails, fish, roads */
void arc_ribbon(struct arc_canvas *c, const float *xy, int n, float w0, float w1, arc_rgb col, int alpha);

/* ---- light and depth ---- */
void arc_card(struct arc_canvas *c, float x, float y, float w, float h, float r, arc_rgb top, arc_rgb bottom, int alpha);    /* arc_round from one colour to another */
void arc_glow(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int strength);      /* soft light, added */
void arc_shadow(struct arc_canvas *c, float x, float y, float rx, float ry, arc_rgb col, int alpha);       /* the same shape, mixed in: shadows, haze */
/* a sharp line with a thin light around it. reach: how far that goes to each side, 2 .. 6 looks right */
void arc_neon(struct arc_canvas *c, float x0, float y0, float x1, float y1, float width, float reach, arc_rgb col, int alpha);

/* ---- sprites: painted once, then only copied ----
 * paint() draws into a clear w x h picture with everything above, 0,0 its top left. key: any number that
 * says which one this is; the same key gives the same picture until the next game starts. NULL = no room
 * left (ARC_SPRITE_ROOM pixels in all: a full = 1 sprite of 20 x 20 units has 1600) or too many: draw it
 * another way, or not. No arc_text in a sprite with full = 0. */
#define ARC_SPRITE_ROOM (50 * 1024)
#define ARC_SPRITES 96
struct arc_sprite;
typedef void (*arc_paint_fn)(struct arc_canvas *c, int arg);
const struct arc_sprite *arc_sprite(struct arc_canvas *c, uint32_t key, float w, float h, arc_paint_fn paint, int arg);
enum { ARC_FLIP = 1, ARC_WHITE = 2 };     /* mirrored left to right; all white (just hit) */
void arc_put(struct arc_canvas *c, const struct arc_sprite *s, float x, float y, int alpha, int how);      /* x, y: where its middle goes. s may be NULL */
void arc_put_zoom(struct arc_canvas *c, const struct arc_sprite *s, float x, float y, float zoom, int alpha, int how);      /* smooth, 0.1 .. 8; about three times the cost per pixel */

/* Somebody else's picture: w x h pixels of a palette's numbers, each two pixels wide, and h rows made `high` pixels high. Its left upper corner
 * at x, y. Only for full = 1, not in a sprite, and only when all of it is on the screen; else nothing is drawn. One in a picture, and nothing may be
 * drawn on it by the game: with a far canvas it comes last */
void arc_film(struct arc_canvas *c, float x, float y, const uint8_t *px, int w, int h, const uint16_t pal[256], int high);

/* A second place for whole pictures, 800 x 480, which is only written (the graphics chip's: display.h, rrp_fb1_far); NULL = none. Before arc_canvas_begin, for that picture.
 * A picture with a film in it goes there, unless something lies over it: then, and without a film, it is in px as ever. The pages (arc_shell_draw) see to that:
 * arc_film_waits: there is one, and it is in neither place yet. arc_film_out puts it into far (1) or into px (0). arc_canvas_went: 1 = the picture is in far */
void arc_canvas_far(struct arc_canvas *c, uint16_t *far);
int  arc_film_waits(const struct arc_canvas *c);
void arc_film_out(struct arc_canvas *c, int far);
uint16_t arc_film_at(const struct arc_canvas *c, int x, int y);      /* the pixel of the finished picture, while one waits */
int  arc_canvas_went(const struct arc_canvas *c);

/* ---- text ----
 * Sizes are the height of the capitals in screen pixels (two to a unit). x: left end, middle or right end;
 * y: the middle of the capitals. t: UTF-8, letters without their marks. Returns the width in units. */
enum { ARC_T11, ARC_T16, ARC_T22, ARC_T44, ARC_T66 };     /* the last two are arc_word's lettering */
enum { ARC_LEFT, ARC_MID, ARC_RIGHT };
float arc_text(struct arc_canvas *c, float x, float y, int size, int align, const char *t, arc_rgb col, int alpha);
float arc_text_w(int size, const char *t);
void  arc_fit(struct arc_canvas *c, float x, float y, int size, int align, const char *t, float w, arc_rgb col);      /* cut to w units, never in the middle of a letter */
/* Scores and big words: our angular lettering, h units high, any size. Capitals (small letters count as such),
 * digits and . , % + - ! ? : ' /. slant: 0 upright, 0.12 leaning. y: the middle, as above. */
float arc_word(struct arc_canvas *c, float x, float y, float h, int align, const char *t, arc_rgb col, int alpha, float slant);
float arc_word_w(float h, const char *t);
char *arc_num(char *out, long v);         /* "182 400", 16 characters at most; returns the end, so more can follow */
char *arc_cat(char *out, const char *t);

/* ---- where may be drawn: for split screens. Every picture starts with all of it ---- */
void arc_clip(struct arc_canvas *c, float x, float y, float w, float h);
void arc_unclip(struct arc_canvas *c);

/* ---- numbers. No C library mathematics anywhere in a game ---- */
float arc_sqrt(float v);                  /* 0 for v <= 0 */
float arc_sin(float turns);               /* a sine: 0 at 0, 1 at 0.25 */
float arc_cos(float turns);
uint32_t arc_rand(uint32_t *state);       /* 32 random bits; the state is the game's own, any start */
uint32_t arc_hash(uint32_t v);
arc_rgb arc_mix(arc_rgb a, arc_rgb b, float f);      /* f 0 .. 1: share of b */
static inline float arc_clamp(float v, float lo, float hi) { return v > lo ? v < hi ? v : hi : lo; }      /* NaN gives lo */
static inline float arc_lerp(float a, float b, float f) { return a + (b - a) * f; }
static inline float arc_ease(float f) { f = arc_clamp(f, 0, 1); return f * f * (3 - 2 * f); }             /* slow, fast, slow */

/* ---- for arcade.c, the preview and the tests only ---- */
#define ARC_PX_W 800
#define ARC_PX_H 480
size_t arc_canvas_bytes(void);
uint16_t *arc_canvas_px(struct arc_canvas *c);       /* ARC_PX_W x ARC_PX_H, RGB565 */
void arc_canvas_clear(struct arc_canvas *c);         /* a new game: no sprites. Memory from calloc needs it too */
void arc_canvas_begin(struct arc_canvas *c, int full);
void arc_canvas_end(struct arc_canvas *c);           /* the pixels are ready */
#endif
