/* deckfoot.c -- ExtendRR: under our song list, in place of the stock strip there: the song of each deck, its key and BPM, the
 * time left, ON AIR, whether it plays, its fader (channel and cross fader together) as the red bar of CDJ View, and the whole song as a small waveform with the place where it is. Setting list_foot = extendrr | stock.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What the decks do comes from the menu's line (menu/deckline.c), for deck 3 from ask/dc_line.h, the rest from the stick's library, the
 * waveform from its small one (preview.c). Setting foot_wave = colour (as rekordbox drew it, from the stick) | stock (the player's blue) | white.
 * A deck whose headphones CUE is on has a small headphones sign beside its artist (foot_phones = on | off).
 * As many columns as there are decks: 2, 3 with Deck 3 on, room for 4. A song on its way says LOADING in
 * the picture after the press. Menu thread. Drawn only where something changed: each column when its deck does, about twice a second while it plays.
 * The small waveform is read once and kept while its deck has that song, also when the stick goes out. A library that comes back may refresh the
 * words and the waveform; a new song on the deck starts a new one.
 */
#include "../../platform/bpm.h"
#include "browse_int.h"
#include "../../platform/decks.h"
#include "../../platform/songfile.h"
#include "brw_look.h"
#include "../../ask/full.h"
#include "../../ui/theme.h"
#include "../../ui/deckcolor.h"
#include "../../ask/dc_line.h"
#include "../../ask/dc_sign.h"
#include "../keep/decksong.h"
#include "preview.h"
#include "deckfoot.h"

#define COL_AT(d) ((d) * FM_W / g_n)             /* a deck's column begins here */
#define IN     10                                /* from the edge of its column */
#define WAVE_W (FM_W / g_n - 2 * IN)
#define WAVE_Y (BRW_H + 62)
#define WAVE_H 56
#define LOOK_MS 200
#define ON_AIR  6                                /* these two as in the menu's line (menu/deckline.c) */
#define SOON_S  30

struct foot { fm_deck k; char artist[64], key[8]; int at, strip, loads, hand, vol, phones; };      /* vol: rows of the fader's bar; at: the place in the waveform, -1 = not known; hand: the deck in hand, while Deck 3 is on: 1 this one, 2 another; compared as bytes */
static struct foot g_now[DECKS_MOST], g_drawn[DECKS_MOST]; static int g_n = 2;          /* so many decks */
static struct { uint32_t of[4]; char artist[64], key[8]; unsigned wave; int strip, rgb, tries; uint8_t col[PREVIEW_W], tint[PREVIEW_W][3]; } g_song[DECKS_MOST];
enum { W_NONE, W_COLOUR, W_STOCK, W_WHITE };      /* struct foot, strip */
static int g_fresh = 1; static long g_last; static unsigned g_way;          /* what loads, or did not */

int brw_foot_on(void) { char v[16]; return !(xrr_cfg("list_foot", v, sizeof v) && !strcmp(v, "stock")); }
void brw_foot_fresh(void) { g_fresh = 1; g_last = 0; }
/* The list closes: nothing is read any more. What is here already stays, because the stick may be out when the list opens again */
void brw_foot_gone(void) { for (int d = 0; d < DECKS_MOST; d++) { preview_drop(PREVIEW_DECK1 + d); if (!g_song[d].strip || !g_song[d].rgb) memset(&g_song[d], 0, sizeof g_song[d]); } }

/* what the library knows of the song on deck d. The small waveform is the deck's, so it stays when the library goes */
static void song(int d, int kind, uint32_t id)
{
    int keys;
    xrr_keys_info(&keys);
    const uint32_t of[4] = { (uint32_t)kind, id, (uint32_t)keys, __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE) };
    const int same = !memcmp(g_song[d].of, of, 2 * sizeof(uint32_t));       /* the song on the deck, not its words or the library */
    if (!same) {
        memset(&g_song[d], 0, sizeof g_song[d]);
        memcpy(g_song[d].of, of, 2 * sizeof(uint32_t));
    }
    if (!same || g_song[d].of[2] != of[2] || g_song[d].of[3] != of[3]) {
        g_song[d].of[2] = of[2]; g_song[d].of[3] = of[3];
        pthread_mutex_lock(&g_lib_mx);
        const struct lib *l = id && (kind == 2 || kind == 3) ? brw_lib_of(kind) : NULL;
        const int ti = l ? brw_lib_find(l, id) : -1;
        if (ti >= 0) {
            const struct trk *t = &l->t[ti];
            g_song[d].artist[0] = g_song[d].key[0] = 0;
            brw_font_text(g_song[d].artist, sizeof g_song[d].artist, l->pool + t->artist, strlen(l->pool + t->artist));
            if (t->keyn) xrr_keys_text(l->pool + t->key, g_song[d].key, sizeof g_song[d].key);
            const unsigned wave = preview_ask(PREVIEW_DECK1 + d, l->dir, l->pool + t->anlz);
            if (wave != g_song[d].wave) {                       /* another song in this place: the old picture is not its own */
                if (g_song[d].wave) preview_drop(PREVIEW_DECK1 + d);
                g_song[d].wave = wave; g_song[d].strip = g_song[d].rgb = g_song[d].tries = 0;
            }
        }
        pthread_mutex_unlock(&g_lib_mx);
        if (!g_song[d].wave) preview_drop(PREVIEW_DECK1 + d);
    }
    if (g_song[d].wave && !g_song[d].strip) g_song[d].strip = preview_get(PREVIEW_DECK1 + d, g_song[d].wave, g_song[d].col);
    if (g_song[d].strip && !g_song[d].rgb) g_song[d].rgb = preview_rgb(PREVIEW_DECK1 + d, g_song[d].wave, g_song[d].tint) ? 1 : g_song[d].tries++ < 10 ? 0 : -1;
}
/* a song without colours on the stick (an old export) has the player's blue */
static int look_of(int d) { char v[16]; return !g_song[d].strip ? W_NONE : !xrr_cfg("foot_wave", v, sizeof v) || !strcmp(v, "colour") ? g_song[d].rgb > 0 ? W_COLOUR : W_STOCK : !strcmp(v, "white") ? W_WHITE : W_STOCK; }
static uint16_t tone(int d, int p, int look)
{
    if (look == W_COLOUR) { const uint8_t *t = g_song[d].tint[p]; return UI_RGB(t[0], t[1], t[2]); }
    const int w = g_song[d].col[p] >> 5;          /* the player draws loud highs whiter */
    return look == W_WHITE ? UI_WHITE : UI_RGB(24 + w * 33, 104 + w * 21, 255);
}

static int place(int elapsed, int total) { const long long e = elapsed < 0 ? 0 : elapsed > total ? total : elapsed; return (int)(e * (WAVE_W - 1) / total); }
#define BAR_Y   (BRW_H + 8)
#define BAR_H   (FM_H - BAR_Y - 6)
#define BAR_W   4
static int bar_of(int level) { return level <= 0 ? 0 : level >= 256 ? BAR_H : 1 + level * (BAR_H - 1) / 256; }
/* the player's own two; k: what the menu's line says of it */
static void real(int d, struct foot *f, int was)
{
    uint32_t st = 0, id = 0, seen; int kind = 0, gone = 0; struct rrp_transport tr;
    f->loads = rrp_loads_now(d, &kind, &id) == RRP_LOADS;
    if (f->loads) song(d, kind, id);
    else if (!deck_song_now(d, &st, &kind, &id, &gone)) song(d, kind, rrp_deck_bare(st) ? 0 : id);          /* empty, unloaded. Not read: it is just being changed, as before */
    struct rrp_mix mix; f->vol = rrp_deck_mix(d, &mix) ? 0 : bar_of(mix.level);
    if (!f->k.loaded || f->loads) return;
    f->phones = rrp_deck_phones(d) == 1;
    if (gone) { int at, total; if (xrr_keep_clock && xrr_keep_clock(d, &at, &total)) f->at = place(at, total); return; }
    const int rc = rrp_deck_transport(d, &tr, &seen);
    if (!rc && tr.total_ms > 0) f->at = place(tr.elapsed_ms, tr.total_ms); else if (rc == RRP_TR_MOVING) f->at = was;
}
/* deck 3, and one day 4 */
static void extra(int d, struct foot *f)
{
    struct xdeck x; fm_deck *k = &f->k;
    if (!xdeck_now(d, &x) || !(x.loaded || x.loads)) { song(d, 0, 0); return; }
    song(d, x.kind, x.id); f->loads = x.loads; f->vol = bar_of(x.level); k->loaded = 1; snprintf(k->title, sizeof k->title, "%.*s", (int)sizeof k->title - 1, x.title); k->air = x.playing && x.level >= ON_AIR;
    k->flac = (uint8_t)(x.file_type == RRP_FILE_FLAC && xrr_cfg_on("cdjview_file", 0));
    if (x.loads) return;
    const int s = x.total_ms > x.elapsed_ms ? (x.total_ms - x.elapsed_ms) / 1000 : 0;
    k->playing = x.playing; f->phones = x.phones; k->soon = k->playing && s < SOON_S;
    if (x.total_ms > 0) { f->at = place(x.elapsed_ms, x.total_ms); snprintf(k->left, sizeof k->left, "-%d:%02d", s / 60 % 1000, s % 60); }
    if (x.bpm_x100 >= 100 && x.bpm_x100 < 100000) snprintf(k->bpm, sizeof k->bpm, BPM1_F, BPM1(x.bpm_x100));
}
unsigned brw_foot_air(void)
{
    unsigned bits = 0; struct xdeck x;
    for (int d = 0; d < 2; d++) {
        struct rrp_mix mix; uint32_t st = 0, id = 0; int kind = 0, gone;
        if (!deck_song_now(d, &st, &kind, &id, &gone) && st == RRP_DECK_LOADED && !rrp_deck_mix(d, &mix)
            && mix.level >= ON_AIR && (gone && xrr_keep_plays ? xrr_keep_plays(d) : rrp_deck_may_play(d))) bits |= 1u << d;
    }
    for (int d = 2; d < decks_now(); d++) if (xdeck_now(d, &x) && x.loaded && x.playing && x.level >= ON_AIR) bits |= 1u << d;
    return bits;
}
/* a load began, ended or failed, on any deck: that is not kept waiting for the next look */
static int news(void)
{
    unsigned way = (unsigned)decks_now() << 16 | (unsigned)deck_hand_now() << 12; struct xdeck x;
    for (int d = 0; d < 2; d++) way |= (unsigned)rrp_loads_now(d, NULL, NULL) << 2 * d;
    for (int d = 2; d < decks_now(); d++) way |= (unsigned)(xdeck_now(d, &x) && x.loads) << 2 * d;
    const int is = way != g_way; g_way = way; return is;
}
int brw_foot_tick(long now)
{
    fm_deck k[2]; const int new_ = news();
    if (!new_ && g_last && now - g_last < LOOK_MS) return g_fresh;
    g_last = now;
    const int n = decks_now(), hand = deck_hand_now(), phones = xrr_cfg_on("foot_phones", 1); if (n != g_n) { g_n = n; g_fresh = 1; }
    for (int d = 0; d < 2; d++) k[d] = g_now[d].k;
    deckline_read(k, now);
    for (int d = 0; d < DECKS_MOST; d++) {
        struct foot *f = &g_now[d]; const int was = f->at;
        memset(f, 0, sizeof *f); f->at = -1;
        if (d >= n) continue;
        f->hand = !hand ? 0 : hand == d + 1 ? 1 : 2;
        if (d < 2) { f->k = k[d]; real(d, f, was); } else extra(d, f);
        if (!f->k.loaded) continue;
        memcpy(f->artist, g_song[d].artist, sizeof f->artist); memcpy(f->key, g_song[d].key, sizeof f->key); f->strip = f->loads ? W_NONE : look_of(d); if (!phones) f->phones = 0;
    }
    return g_fresh || memcmp(g_now, g_drawn, sizeof g_now) != 0;
}

/* the whole song: what was played is dark, a line where it is */
static void wave(const ui_surface *s, int x, int d, const struct foot *f)
{
    const uint16_t c = xrr_deck_color(d);
    ui_fill(s, x, WAVE_Y, WAVE_W, WAVE_H, UI_BLACK);
    if (!f->strip) {                             /* it has none, or not yet: a bar as long as the song, what was played filled */
        ui_fill(s, x, WAVE_Y + WAVE_H / 2 - 4, WAVE_W, 8, UI_LINE);
        if (f->at > 0) ui_fill(s, x, WAVE_Y + WAVE_H / 2 - 4, f->at, 8, c);
    } else for (int p = 0; p < WAVE_W; p++) {
        int tall = 0, a = p * PREVIEW_W / WAVE_W, top = a; const int e = (p + 1) * PREVIEW_W / WAVE_W;
        do { const int v = g_song[d].col[a] & 31; if (v > tall) { tall = v; top = a; } } while (++a < e);
        tall = 1 + tall * (WAVE_H - 5) / 31;
        ui_fill(s, x + p, WAVE_Y + WAVE_H - 2 - tall, 1, tall, p < f->at ? UI_LINE : tone(d, top, f->strip));
    }
    if (f->at >= 0) ui_fill(s, x + (f->at ? f->at - 1 : 0), WAVE_Y, 3, WAVE_H, UI_WHITE);
}
#define AIR_RED UI_RGB(255, 40, 32)              /* the red of CDJ View and the menu (full_draw.c). UI_RED is "refused, failed" */
/* the deck's number. While Deck 3 is on the one in hand is light, as on the decks' own screens */
static void number(const ui_surface *s, int x, int y, int h, int d, int hand)
{
    if (!hand && d < 2) { ui_deck(s, x, y, h, d); return; }
    uint16_t ink; const uint16_t g = xrr_deck_tile(d, hand == 1 ? TILE_PLAYS : TILE_USE, &ink); const char t[2] = { (char)('1' + d), 0 };
    ui_fill(s, x, y, UI_DECK_W, h, g); ui_text(s, x + (UI_DECK_W - ui_text_w(&UI_B, t)) / 2, y + (h - UI_B.cap) / 2, &UI_B, t, ink, g);
}
/* a triangle: it plays; two bars: it stands. Under its number, as high as the artist's line */
static void sign(const ui_surface *s, int x, int y, int plays)
{
    const int h = 14, w = UI_DECK_W < 14 ? UI_DECK_W : 14;
    if (plays) for (int j = 0; j < h; j++) { const int n = 1 + (w - 1) * (j < h / 2 ? j : h - 1 - j) / (h / 2 - 1); ui_fill(s, x, y + j, n, 1, UI_GREEN); }
    else { ui_fill(s, x + 1, y, 4, h, UI_AMBER); ui_fill(s, x + w - 5, y, 4, h, UI_AMBER); }
}
/* time, key and BPM as large as they have room in one row */
static int row_w(const ui_font *b, const struct foot *f) { return ui_text_w(b, f->k.left) + 12 + ui_text_w(b, f->key) + 8 + ui_text_w(b, f->k.bpm); }
static const ui_font *big_of(const struct foot *f)
{
    static const ui_font *const F[] = { &UI_L, &UI_M, &UI_R }; int i = g_n > 3;
    while (i < 2 && row_w(F[i], f) > WAVE_W) i++;
    return F[i];
}
static void column(const ui_surface *s, int d, const struct foot *f)
{
    const fm_deck *k = &f->k; const int x = COL_AT(d), w = COL_AT(d + 1) - x, l = x + IN, y1 = BRW_H + 12, y2 = BRW_H + 38, y3 = WAVE_Y + WAVE_H + 12; int r = x + w - IN;
    const ui_font *big = big_of(f);
    ui_fill(s, x, BRW_H, w, FM_H - BRW_H, UI_BLACK); ui_fill(s, x, BRW_H, w, 2, k->air ? AIR_RED : UI_LINE);
    if (d) ui_fill(s, x, BRW_H + 8, 1, FM_H - BRW_H - 16, UI_LINE);
    ui_fill(s, x + 2, BAR_Y, BAR_W, BAR_H - f->vol, UI_LINE); ui_fill(s, x + 2, BAR_Y + BAR_H - f->vol, BAR_W, f->vol, k->air ? AIR_RED : UI_GREY);          /* red is on air */
    number(s, l, y1 - 4, UI_M.cap + 8, d, f->hand);
    const int t = l + UI_DECK_W + 10;
    if (k->air) { const int a = ui_text_w(&UI_S, "ON AIR") + 10; ui_block(s, r - a, y1 - 2, a, 20, AIR_RED, UI_BLACK); ui_text(s, r - a + 5, y1 - 2 + (20 - UI_S.cap) / 2, &UI_S, "ON AIR", UI_WHITE, AIR_RED); r -= a + 10; }
    if (k->flac) {
        const ui_ink in = { UI_BLACK, UI_WHITE, UI_GREY };
        r = ui_pill(s, r, y1 - 4, UI_M.cap + 8, "[FLAC]", UI_PLAIN, in) - 6;
    }
    ui_text_fit(s, t, y1, r - t, &UI_M, k->msg[0] ? k->msg : k->loaded ? k->title : "No song", k->msg[0] ? k->bad ? UI_RED : UI_AMBER : k->loaded ? UI_WHITE : UI_GREY, UI_BLACK);
    if (!k->loaded) return;
    if (!f->loads) sign(s, l, y2 - 1, k->playing);
    int e = x + w - IN;
    if (f->phones) { e -= ui_icon_w(UI_I_PHONES); ui_icon(s, e, y2 - 1, UI_I_PHONES, UI_GREEN); e -= 8; }
    ui_text_fit(s, t, y2, e - t, &UI_R, f->artist, UI_GREY, UI_BLACK);
    wave(s, l, d, f);
    if (f->loads) { ui_text(s, l, y3, big, "LOADING", UI_AMBER, UI_BLACK); return; }          /* its time and BPM come there */
    ui_text(s, l, y3, big, k->left, k->soon ? UI_RED : k->playing ? UI_WHITE : UI_GREY, UI_BLACK);
    r = ui_text_right(s, x + w - IN, y3, big, k->bpm, UI_WHITE, UI_BLACK) - (g_n > 2 ? 8 : 16);
    if (f->key[0]) ui_text_right(s, r, y3, big, f->key, UI_WHITE, UI_BLACK);      /* green is a key that fits, up in the list */
}
void brw_foot_draw(uint16_t *px)
{
    const ui_surface s = { px, FM_W, FM_H };
    for (int d = 0; d < g_n; d++) if (g_fresh || memcmp(&g_now[d], &g_drawn[d], sizeof g_now[d])) column(&s, d, &g_now[d]);
    memcpy(g_drawn, g_now, sizeof g_drawn);
    g_fresh = 0;
}
