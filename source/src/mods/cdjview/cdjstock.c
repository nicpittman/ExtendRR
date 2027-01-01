/* cdjstock.c -- ExtendRR: CDJ View's copy of the waveform as the player draws it (Waveform: STOCK), see cdjstock.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player keeps a height and a finished colour for each entry of a song's scrolling waveform. BLUE or RGB (UTILITY, SHORTCUT, the
 * stick's own settings) is in the colour already, so there is no rule of ours here and nothing to follow but the entries.
 *
 * The poll thread copies them: the player fills them in parts after a load and may give the memory back at the next one, so all is
 * read through rrp_peek and what is on the screen is always a copy. All of it is looked at once a second while a song is new, later a
 * few places, which go through the song: the DJ has changed the colour, or it is another song. The view's thread holds the copies for
 * the length of one picture. The poll thread never waits for it (it is what notices when the view hangs): next time, then.
 */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "../../abi/rr108.h"
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../platform/stocktext.h"
#include "cdjstock.h"

#define LOOK_MS  1000
#define NEW_MS   30000                     /* so long after a change all entries are looked at */
#define MOST     200000                    /* 22 minutes */
#define PIECE    256                       /* entries in one look */
#define PLACES   12

struct copy { uint32_t count, some; uint8_t e[]; };            /* some: entries with a height. 3 bytes each: height, colour RGB565 high, low */
struct whole { uint8_t there, e[WV_WHOLE_N * 6]; };
static struct side { uint32_t id; uint8_t stale, old[WV_WHOLE_N * 6]; struct whole w; struct copy *c; uint32_t gen, from, count, at; long looked, changed; uint8_t told; } g_side[2];       /* w, c, gen: under g_m. id, stale, old: song_watch() */
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
static int g_held;                         /* the view's thread has g_m */

static int words(const uint32_t (*w)[2], unsigned n, const char *instead)      /* 1 = as we know them, -1 */
{
    uint32_t v;
    for (unsigned i = 0; i < n; i++) if (rrp_peek_word(w[i][0], &v) || v != w[i][1]) { if (instead) xrr_log("CDJVIEW_STOCKWAVE_REFUSED the word at 0x%x is not stock: %s", (unsigned)w[i][0], instead); return -1; }
    return 1;
}
static int known(void)      { static const uint32_t W[][2] = WV_ENTRY_CODE; static int ok; if (!ok) ok = words(W, sizeof W / sizeof *W, "blue by our own rule"); return ok > 0; }
static int whole_known(int wanted)                             /* not wanted: nothing in the log */
{
    static const uint32_t W[][2] = WV_WHOLE_CODE; static int ok, said;
    if (!ok || (ok < 0 && wanted && !said)) { ok = words(W, sizeof W / sizeof *W, wanted ? "the whole song from the waveform" : NULL); said |= wanted; }
    return ok > 0;
}
static int where(int d, uint32_t *from, uint32_t *count)       /* the player's entries of that deck. 0 = there are some */
{
    uint32_t a, o;
    if (rrp_peek_word(WV_ST + (uint32_t)d * 32 + 4, &a) || !a || rrp_peek_word(a, &o) || !o) return -1;
    if (rrp_peek_word(o, count) || !*count || *count > MOST || rrp_peek_word(o + WV_ENTRIES, from) || !*from) return -1;
    return 0;
}
static int piece(uint32_t from, uint32_t i, uint32_t n, uint8_t *out)       /* the height the player draws: 0 as 1, more than 52 as 52. Returns how many are not 0, -1 = not to be read */
{
    uint8_t raw[PIECE * 8]; int some = 0;
    if (rrp_peek(from + i * 8, raw, n * 8)) return -1;
    for (uint32_t k = 0; k < n; k++, out += 3) { const uint8_t *r = raw + k * 8; some += r[0] != 0; out[0] = r[0] > WV_TOP ? WV_TOP : r[0]; out[1] = r[5]; out[2] = r[4]; }
    return some;
}
static struct copy *read_all(uint32_t from, uint32_t count)
{
    struct copy *c = malloc(sizeof *c + (size_t)count * 3);
    if (!c) return NULL;
    c->count = count; c->some = 0;
    for (uint32_t i = 0; i < count; i += PIECE) {
        int n = piece(from, i, count - i < PIECE ? count - i : PIECE, c->e + i * 3);
        if (n < 0) { free(c); return NULL; }
        c->some += (uint32_t)n;
    }
    return c;
}
static int put(struct side *s, struct copy *c)                 /* 0 = the view has them now. c: NULL = none */
{
    if (pthread_mutex_trylock(&g_m)) { free(c); return -1; }
    struct copy *old = s->c;
    s->c = c; s->gen++;
    pthread_mutex_unlock(&g_m);
    free(old);
    return 0;
}
static int same(const struct side *s)                          /* a few places, others every time */
{
    uint8_t e[PIECE * 3]; uint32_t n = s->count < 32 ? s->count : 32, step = s->count / PLACES + 1;
    for (uint32_t i = s->at % step; i + n <= s->count; i += step) if (piece(s->from, i, n, e) < 0 || memcmp(e, s->c->e + i * 3, n * 3)) return 0;
    return 1;
}
static unsigned drawn(unsigned h) { h = h * 4 / 5; return h > WV_WHOLE_TOP ? WV_WHOLE_TOP : h; }
/* The player fills its whole song only when it draws its own PLAY screen. After a load from a list it still holds the song before, until
 * then: what is in there when another song comes is remembered, and counts as nothing for as long as it stays the same. Also while nobody wants it */
static void song_watch(int d)
{
    struct side *s = &g_side[d]; uint32_t state, id; int kind;
    if (rrp_deck_rec(d, &state, &kind, &id) || id == s->id) return;
    s->id = id; s->stale = whole_known(0) && !rrp_peek(WV_WHOLE + (uint32_t)d * WV_WHOLE_STRIDE, s->old, sizeof s->old);
}
static void whole_look(int d)                                  /* 1.8 KB in one read */
{
    uint8_t raw[WV_WHOLE_N * 6]; struct whole w; unsigned rgb = 0, some = 0;
    if (!whole_known(1) || rrp_peek(WV_WHOLE + (uint32_t)d * WV_WHOLE_STRIDE, raw, sizeof raw)) return;
    memset(&w, 0, sizeof w);
    for (int i = 0; i < WV_WHOLE_N * 6; i += 6) { rgb |= raw[i] | raw[i + 1] | raw[i + 2] | raw[i + 3]; some |= raw[i + 4] & 63; }
    for (int i = 0; i < WV_WHOLE_N * 6 && some; i += 6) {
        unsigned h = raw[i + 4] | (unsigned)raw[i + 5] << 8, out = drawn(h & 63), in = drawn(h >> 6 & 63), white = h >> 12 & 7;
        unsigned c0 = rgb ? raw[i] | (unsigned)raw[i + 1] << 8 : rrp_stock_blue[STX_BLUE_OUTER][white], c1 = rgb ? raw[i + 2] | (unsigned)raw[i + 3] << 8 : rrp_stock_blue[STX_BLUE_INNER][white];
        if (!out) out = 1;
        w.e[i] = (uint8_t)out; w.e[i + 1] = (uint8_t)(in < out ? in : out); w.e[i + 2] = (uint8_t)(c0 >> 8); w.e[i + 3] = (uint8_t)c0; w.e[i + 4] = (uint8_t)(c1 >> 8); w.e[i + 5] = (uint8_t)c1;
    }
    struct side *s = &g_side[d];
    if (s->stale && memcmp(raw, s->old, sizeof raw)) s->stale = 0;
    w.there = some != 0 && !s->stale;
    if (!memcmp(&w, &s->w, sizeof w) || pthread_mutex_trylock(&g_m)) return;
    s->w = w; s->gen++;
    pthread_mutex_unlock(&g_m);
}
static void tell(int d, const struct copy *c)
{
    const uint16_t *BLUE = rrp_stock_blue[STX_BLUE_LANE]; uint32_t blue = 0;
    for (uint32_t i = 0; i < c->count; i++) { uint16_t v = (uint16_t)(c->e[i * 3 + 1] << 8 | c->e[i * 3 + 2]); for (int k = 0; k < 8; k++) if (v == BLUE[k]) { blue++; break; } }
    xrr_log("CDJVIEW_STOCKWAVE deck=%d %u entries, %u not 0, %s", d + 1, c->count, c->some, blue > c->count / 10 * 9 ? "blue" : "colours");
}
static void look(int d, long now)
{
    struct side *s = &g_side[d]; uint32_t from, count;
    if (where(d, &from, &count)) { if (s->c && !put(s, NULL)) s->count = 0; return; }
    if (from != s->from || count != s->count) { s->from = from; s->count = count; s->changed = now; s->told = 0; }
    s->at += 37;
    if (s->c && s->c->count == count && now - s->changed >= NEW_MS) { if (same(s)) return; s->changed = now; }
    struct copy *c = read_all(from, count);
    if (c && !c->some) { free(c); c = NULL; }                  /* nothing there yet: blue by our own rule until it is */
    if (!c && !s->c) return;
    if (c && s->c && s->c->count == count && !memcmp(c->e, s->c->e, (size_t)count * 3)) {
        if (!s->told) { s->told = 1; tell(d, c); }
        free(c); return;
    }
    if (!put(s, c)) s->changed = now;
}
void cdjv_stock_tick(long now, int want)
{
    for (int d = 0; d < 2; d++) {
        struct side *s = &g_side[d];
        song_watch(d);
        if (!want) { if (s->c && !put(s, NULL)) s->count = 0; s->looked = 0; continue; }
        if (s->looked && now - s->looked < LOOK_MS) continue;
        s->looked = now | 1;
        if (known()) { look(d, now); whole_look(d); }
    }
}
const uint8_t *cdjv_stock_hold(int d, uint32_t *count, uint32_t *gen)
{
    if (!g_held) { pthread_mutex_lock(&g_m); g_held = 1; }
    const struct copy *c = g_side[d].c;
    *gen = g_side[d].gen; *count = c ? c->count : 0;
    return c ? c->e : NULL;
}
const uint8_t *cdjv_stock_whole(int d) { return g_side[d].c && g_side[d].w.there ? g_side[d].w.e : NULL; }
void cdjv_stock_done(void) { if (g_held) { g_held = 0; pthread_mutex_unlock(&g_m); } }
