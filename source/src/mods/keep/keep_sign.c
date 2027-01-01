/* keep_sign.c -- ExtendRR: what the screens show and say about the songs in memory (keep.h). The copies themselves: keep_core.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   rescue_says = clear       a small disk beside each song, and a few plain words when its stick goes and when it is in again
 *                 sign only   the disk alone
 *                 silent      neither
 * In all three a deck says it when its song cannot play to its end: then the DJ has to do something.
 *
 * Deck 3 and 4 have their songs in memory anyway (../decks). They get the same disk and the same words; the copying is not ours.
 *
 * With all mods off (rescue_stock) only the sign on the player's own PLAY screen is left: both decks' disks, in the free strip
 * between the two waveforms, and nothing at all while no song is in memory.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/display.h"
#include "../../platform/media.h"
#include "../../platform/stockui.h"
#include "../../ui/disk.h"
#include "../../ui/ui.h"
#include "../decks/xd_look.h"
#include "../../ask/warn.h"
#include "keep.h"
#include "keep_core.h"
#include "keep_rescue.h"
#include "keep_sign.h"
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#pragma weak xrr_browse_track
#pragma weak rrp_media_state
#pragma weak xrr_page_open
#pragma weak xrr_cdjview_shows_any
int xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap);      /* ../browse/browse.h */
int xrr_page_open(void);
int xrr_cdjview_shows_any(void);

static int g_talks = KEEP_SAYS_CLEAR;
int xrr_keep_talks(void) { return GET(g_talks); }

/* ---- Deck 3 and 4 ---- */
enum { X_NONE, X_IN, X_OUT };                    /* its stick: never seen, in, out */
static struct { int stick, part; uint32_t gen; } g_x[2];
static int extra(int x, struct xd_info *o)       /* 1 = it has a song, or a part of one */
{
    return x >= 0 && x < 2 && x < xd_count() && !xd_get(x, o) && o->state != XD_EMPTY && o->state != XD_FAILED && o->loaded;
}
static int extra_sign(int x)
{
    struct xd_info o; if (!xrr_keep_runs() || !extra(x, &o)) return 0;
    int out = GET(g_x[x].stick) == X_OUT, part = (int)(o.loaded / 10);
    return o.loaded >= 1000 ? out ? KEEP_SIGN_OUT : KEEP_SIGN_ALL : out ? KEEP_SIGN_LEFT : part < 1 ? 1 : part;
}
static int extra_secs(const struct xd_info *o)   /* a part of it is here: so many seconds from where it plays, about */
{
    int64_t end = (int64_t)o->len * o->loaded / 1000; int32_t at = o->pos < 0 ? 0 : o->pos;
    return !o->len ? -2 : end > at ? (int)((end - at) / 44100) : 0;
}
static void extra_look(int x)
{
    struct xd_info o; char t[32], port[2] = "1", more[63];
    if (!extra(x, &o) || (o.kind != 2 && o.kind != 3)) { if (GET(g_x[x].stick)) { xrr_warn_done(x ? "keep 4" : "keep 3"); SET(g_x[x].stick, X_NONE); } return; }
    if (g_x[x].gen != o.gen) { g_x[x].gen = o.gen; SET(g_x[x].stick, X_NONE); xrr_warn_done(x ? "keep 4" : "keep 3"); }
    int in = rrp_media_state && rrp_media_state(o.kind) != RRP_STICK_NONE, was = GET(g_x[x].stick);
    if (in) { if (was == X_OUT) xrr_warn_done(x ? "keep 4" : "keep 3"); SET(g_x[x].stick, X_IN); return; }
    if (was != X_IN) return;                     /* out already, or nobody has ever seen it in */
    SET(g_x[x].stick, X_OUT); port[0] = (char)('0' + o.kind - 1);
    int whole = o.loaded >= 1000, secs = extra_secs(&o);
    xrr_log("KEEP deck %d: USB%s is out, %u of 1000 of its song in memory", x + 3, port, (unsigned)o.loaded);
    if (whole && GET(g_talks) != KEEP_SAYS_CLEAR) return;
    if (whole) { snprintf(t, sizeof t, "USB %s IS OUT", port); snprintf(more, sizeof more, "The song is in memory and plays on."); }
    else { if (secs >= 0) snprintf(t, sizeof t, "%d:%02d LEFT, THEN IT STOPS", secs / 60, secs % 60); else snprintf(t, sizeof t, "IT STOPS SOON"); snprintf(more, sizeof more, "USB %s is out, only a part is in memory. LOAD another song", port); }
    const struct xrr_warn w = { x ? "keep 4" : "keep 3", whole ? XRR_WARN_INFO : XRR_WARN_ATTENTION, x + 3, t, more, whole ? 10000 : 20000 }; xrr_warn_say(&w);
}

/* ---- each deck's sign ---- */
static int sign_of(int d)                        /* as if `clear` */
{
    if (d == 2 || d == 3) return extra_sign(d - 2);
    if ((unsigned)d > 1) return 0;
    struct kp_song *k = kp_of(d, 0); int st = xrr_keep_state(d); uint32_t all = k ? GET(k->pieces) : 0, held = k ? GET(k->held) : 0;
    if (st == KEEP_ALONE) return k && (GET(k->seen) > 0 || GET(k->back) > 0) ? KEEP_SIGN_BACK : (all && held == all) || kr_to_end(d) ? KEEP_SIGN_OUT : KEEP_SIGN_LEFT;
    if (xrr_keep_bare(d)) return KEEP_SIGN_BARE;
    if (st == KEEP_NOT || !all || !held) return 0;
    if (held == all && !GET(k->check)) return KEEP_SIGN_ALL;
    int part = (int)((uint64_t)held * 100 / all); return part < 1 ? 1 : part > 99 ? 99 : part;
}
int xrr_keep_sign(int d) { int s = sign_of(d); return GET(g_talks) || s == KEEP_SIGN_LEFT ? s : 0; }

/* ---- for the page and the list ---- */
#define TITLES 95
static struct { int kind; uint32_t id; int found; char t[TITLES + 1]; } g_title[2];      /* the poll thread's, asked while the stick is in: later nobody knows it any more */
static pthread_mutex_t g_title_mx = PTHREAD_MUTEX_INITIALIZER;
static void titles(void)
{
    static char title[160], artist[160];
    for (int d = 0; d < 2; d++) {
        uint32_t state, id; int kind;
        if (rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED || (g_title[d].found && g_title[d].kind == kind && g_title[d].id == id)) continue;
        int found = xrr_browse_track && !xrr_browse_track(kind, id, title, artist, sizeof title);
        pthread_mutex_lock(&g_title_mx);
        g_title[d].kind = kind; g_title[d].id = id; g_title[d].found = found;
        snprintf(g_title[d].t, sizeof g_title[d].t, "%.*s", TITLES, found ? title : "");
        pthread_mutex_unlock(&g_title_mx);
    }
}
#define MB(pieces) (((int)(pieces) + 8) / 16)
int xrr_kept(int d, struct xrr_kept *o)
{
    memset(o, 0, sizeof *o); o->why = ""; o->secs = -2;
    if (d == 2 || d == 3) {
        struct xd_info x; if (!extra(d - 2, &x)) return 0;
        o->kind = x.kind; o->id = x.id; o->sign = extra_sign(d - 2); o->percent = (int)(x.loaded / 10); o->secs = x.loaded >= 1000 ? -1 : extra_secs(&x);
        if (x.loaded < 1000) o->why = o->sign == KEEP_SIGN_LEFT ? "its stick went first" : "it is read now";
        o->len = (int)(x.len / 44100); snprintf(o->title, sizeof o->title, "%s", x.title); return 1;
    }
    struct kp_song *k = (unsigned)d < 2 ? kp_of(d, 0) : NULL; uint32_t state, id; int kind, st = (unsigned)d < 2 ? xrr_keep_state(d) : KEEP_NOT;
    if ((unsigned)d > 1 || (!k && st == KEEP_NOT && (rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED))) return 0;
    pthread_mutex_lock(&g_title_mx); o->kind = g_title[d].kind; o->id = g_title[d].id; snprintf(o->title, sizeof o->title, "%s", g_title[d].t); pthread_mutex_unlock(&g_title_mx);
    if (k && GET(k->kind)) o->kind = GET(k->kind);
    o->sign = sign_of(d);
    if (k) {
        uint32_t all = GET(k->pieces), held = GET(k->held), cap = GET(k->cap); const char *bare = xrr_keep_bare(d);
        o->percent = all ? (int)((uint64_t)held * 100 / all) : 0; o->of = all && MB(all) < 1 ? 1 : MB(all); o->mb = held == all ? o->of : MB(held);
        if (all && held < all) o->why = bare ? bare : st == KEEP_ALONE ? GET(k->back) > 0 ? "the rest comes from the stick" : "its stick went first" : cap < all ? "no more memory free for it" : "it is being copied";
        else if (GET(k->check)) o->why = "loaded again: compared with the stick";
    }
    struct rrp_transport t; uint32_t seen; if (!rrp_deck_transport(d, &t, &seen) && t.total_ms > 0) o->len = t.total_ms / 1000;
    const char *none = k ? NULL : xrr_keep_bare(d); if (none) o->why = none;
    o->secs = st == KEEP_ALONE ? xrr_keep_left(d) : st == KEEP_ALL ? -1 : xrr_keep_part(d) >= 0 ? xrr_keep_part(d) : -2;
    return 1;
}
int xrr_keep_mb(void) { return MB(kp_held()); }
int xrr_keep_free(void) { int m = xd_mem_left_mb(); return m < 0 ? 0 : m; }
int xrr_keep_most(void) { return MB(KP_STORE); }

void ks_poll(void)
{
    char v[16] = "";
    SET(g_talks, !xrr_cfg("rescue_says", v, sizeof v) ? KEEP_SAYS_CLEAR : !strcmp(v, "silent") ? KEEP_SAYS_SILENT : !strcmp(v, "sign only") || !strcmp(v, "sign") ? KEEP_SAYS_SIGN : KEEP_SAYS_CLEAR);
    if (!xrr_keep_runs()) { SET(g_x[0].stick, X_NONE); SET(g_x[1].stick, X_NONE); return; }
    titles();
    for (int x = 0; x < 2; x++) extra_look(x);
}

/* ---- on the player's own PLAY screen ---- */
#define SIGN_W 74
#define SIGN_H 18
#define SIGN_MS 200
static uint16_t g_px[SIGN_W * SIGN_H];
static int g_now[2];
static void fill_ui(void *s, int x, int y, int w, int h, uint16_t c) { ui_fill(s, x, y, w, h, c); }
static void draw_stock(void)
{
    ui_surface s = { g_px, SIGN_W, SIGN_H }; int x = 4;
    ui_fill(&s, 0, 0, SIGN_W, SIGN_H, UI_BLACK);
    for (int d = 0; d < 2; d++, x = SIGN_W / 2 + 4) {
        if (!g_now[d]) continue;
        int w = ui_text(&s, x, (SIGN_H - UI_S.cap + 1) / 2, &UI_S, d ? "2" : "1", UI_GREY, UI_BLACK); (void)w;
        ks_disk(&s, fill_ui, x + 12, (SIGN_H - UI_DISK) / 2, g_now[d], UI_WHITE, UI_LINE, UI_AMBER, UI_RED);
    }
}
static const rrp_view STOCK = { SIGN_W, SIGN_H, 132 + 536 - SIGN_W, 142, 255, g_px, draw_stock, "song rescue sign", 1 };
const rrp_view *xrr_keep_stock_sign(int *changed)
{
    static long looked; static const rrp_view *at; long now = xrr_now_ms(); int sign[2];
    *changed = 0;
    if (now - looked < SIGN_MS) return at;
    looked = now;
    for (int d = 0; d < 2; d++) sign[d] = xrr_keep_sign(d);
    if (sign[0] != g_now[0] || sign[1] != g_now[1]) { g_now[0] = sign[0]; g_now[1] = sign[1]; *changed = 1; }
    at = (sign[0] || sign[1]) && !(xrr_page_open && xrr_page_open()) && !(xrr_cdjview_shows_any && xrr_cdjview_shows_any()) && rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere()
         && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1) ? &STOCK : NULL;
    return at;
}
