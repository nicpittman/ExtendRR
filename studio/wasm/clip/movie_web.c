/* movie_web.c -- ExtendRR Studio: long films (NAME.rrmovie) in the clip page's WASM (clip.wasm), beside clip_web.c. The code that makes
 * them is source/tools/clip/movie_enc.c, the code that looks at them the player's own (source/src/mods/movies/movie_file.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A film is never whole in here: it comes and goes piece by piece, two seconds each, and the page keeps the pieces.
 */
#include <stdlib.h>
#include <string.h>
#include "../../../source/tools/clip/movie_enc.h"
#define OUT(name) __attribute__((export_name(#name))) name
uint8_t *file_at(void), *rgba_at(void); int16_t *pcm_at(void); char *text_at(void); void web_show(const uint32_t *px);      /* clip_web.c */

static struct movie_pics *g_pics; static struct movie_make *g_make;
static const uint8_t *g_piece, *g_out; static uint32_t g_bytes;
static uint8_t g_head[MOVIE_HEAD]; static uint8_t *g_list; static struct movie_file g_m; static struct clip_dec g_d;

uint8_t *OUT(film_head_at)(void) { return g_head; }           /* the first 96 bytes, in and out */
const uint8_t *OUT(film_at)(void) { return g_out; }           /* what film_piece and film_end made */
int OUT(film_begin)(int target, int rate_x100, int ch)
{
    movie_pics_free(g_pics); movie_make_free(g_make); g_piece = NULL;
    g_pics = movie_pics_new((uint32_t)target, (uint32_t)rate_x100); g_make = movie_make_new((uint32_t)rate_x100, ch);
    return g_pics && g_make ? 0 : -1;
}
/* the picture at rgba_at(); 1 = that piece is full: film_wants and film_piece now. As the player will show it, it is at rgba_at() then */
int OUT(film_picture)(void) { int full = movie_pics_add(g_pics, rgba_at(), CLIP_W * 4, 4); web_show(movie_pics_shown(g_pics)); return full; }
/* the piece ends here; -> how many frames of sound belong to it, for pcm_at(). -1 = there are no pictures in it */
int OUT(film_wants)(void) { g_bytes = movie_pics_piece(g_pics, &g_piece); return g_bytes ? (int)movie_make_wants(g_make, g_piece) : -1; }
int OUT(film_piece)(void) { return (int)movie_make_piece(g_make, g_piece, g_bytes, pcm_at(), &g_out); }      /* -> bytes at film_at(), 0 = over 4 GB */
int OUT(film_end)(void) { return (int)movie_make_end(g_make, text_at(), g_head, &g_out); }                  /* name at text_at(); -> bytes at film_at(), and the head */
double OUT(film_quality)(void) { return movie_pics_psnr(g_pics); }

/* ---- a finished one: its head at film_head_at(), its list and its pieces at file_at(). The reason is at text_at() ---- */
static int said(const char *bad) { if (bad) { strncpy(text_at(), bad, 95); text_at()[95] = 0; } return bad ? -1 : 0; }
int OUT(film_look)(double size) { return said(size < MOVIE_HEAD || size > 4294967295.0 ? "it can not be a film: its size" : movie_head(&g_m, g_head, (uint64_t)size)); }
int OUT(film_look_list)(void)
{
    uint32_t n = movie_list_bytes(&g_m);
    free(g_list); if (!(g_list = malloc(n))) return said("no memory for its list");
    memcpy(g_list, file_at(), n); clip_dec_reset(&g_d); memcpy(text_at(), g_m.name, sizeof g_m.name);
    return said(movie_list(&g_m, g_head, g_list));
}
double OUT(film_from)(int i) { return movie_piece_from(&g_m, (uint32_t)i); }      /* where piece i begins in the file; i = pieces: where the last one ends */
int OUT(film_look_piece)(int i, int n)
{
    struct clip_file c; const char *bad = movie_piece(&g_m, (uint32_t)i, file_at(), (uint32_t)n, &c);
    g_d.shown = -1;
    for (uint32_t k = 0; !bad && k < c.pictures; k++) if (clip_decode(&g_d, &c, k)) bad = "a picture is broken";
    if (!bad) web_show(g_d.pic[g_d.cur]);
    return said(bad);
}
double OUT(film_what)(int what) { return what == 0 ? g_m.pictures : what == 1 ? g_m.rate_x100 : what == 2 ? g_m.ch : what == 3 ? g_m.frames : what == 4 ? g_m.pieces : what == 5 ? g_m.list : g_m.most; }
