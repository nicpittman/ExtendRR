/* kart_look.h -- ExtendRR: RR Arcade, RACERR: how cars and things look.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_KART_LOOK_H
#define XRR_KART_LOOK_H
#include "arc_gfx.h"

struct ka_shot { int32_t at; int16_t w, h, x, y; };       /* a layer of the car: kart_car_px.c, made by tools/gen_kart_car.py */
extern const struct ka_shot ka_shots[8];
#define KA_PAINTS 10                      /* the six cars, then the colours only a player can choose: ka_coat() in kart.h */
extern const uint16_t ka_paint[2][KA_PAINTS][64];
extern const uint8_t ka_car_px[];

extern const uint32_t ka_colour[KA_PAINTS];
enum { KL_BRAKE = 1, KL_BOOST = 2, KL_SMOOTH = 4 };                 /* smooth: mixed from four pixels, for the one car that is always in view */
/* who: for its number; coat: its colours. x, y: the road under its middle; s: units a metre; lean -1 .. 1, to the right is more; turn: of a spin, 1 = once round; how: KL_ */
void ka_look(struct arc_canvas *c, int who, int coat, float x, float y, float s, float lean, float turn, int how);
void ka_sky(struct arc_canvas *c, float left, float w, float horizon, int32_t head, float beat, float bass, float glow, arc_rgb edge, arc_rgb line);
void ka_flame(struct arc_canvas *c, float x, float y, float s, float f, float beat);
void ka_smoke(struct arc_canvas *c, float x, float y, float s, int side, float beat);
char *ka_clock(char *o, int32_t ms);      /* "1:23.4"; returns the end */
void ka_record(struct arc_canvas *c, float x, float y, float s, float beat, arc_rgb col, int alpha);
void ka_item(struct arc_canvas *c, int item, float x, float y, float r, float beat);
/* kart_hud_draw.c */
struct ka_game;
void ka_tempo(struct arc_canvas *c, const struct ka_game *g, int p, float x0, float beat);
void ka_map(struct arc_canvas *c, const struct ka_game *g, float x, float y, float w, float h, arc_rgb edge);
void ka_line(struct arc_canvas *c, const struct ka_game *g, arc_rgb edge, const arc_rgb *part);
void ka_coat_row(struct arc_canvas *c, const struct ka_game *g, int p, float x, float y);
#endif
