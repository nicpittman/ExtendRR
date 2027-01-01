/* automix_song.c -- ExtendRR: AUTOMIX and RADIO choose the next song: UP NEXT, then what fits.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The library, the list of a LOAD and the choice are in src/mods/radio; only what is asked for differs. Radio: what its page
 * says. Automix: the list the song came from goes on in its own order, else BEST MATCHES (automix_next = list / matches).
 * For both a song has to be near enough in tempo for a mix, if there is one.
 */
#include "../browse/library.h"
#include "../browse/upnext.h"
#include "../keys/keys.h"
#include "../radio/radio.h"
#include "../radio/radio_songs.h"
#include "../../platform/media.h"
#include "auto_way.h"
#include "automix_int.h"

#pragma weak xrr_upnext_first                    /* a build without UP NEXT */
#pragma weak xrr_upnext_take
#pragma weak rrp_media_state

static pick_lib g_songs; static unsigned g_gen;
static int g_for = -1, g_src;                    /* the stick that was asked for, and the one they are of */
static pick_past g_past;
static int g_radio; static pick_want g_chose;    /* who chooses, and what the last song was chosen by */
static uint32_t *g_own, g_owns; static int g_own_kind; static char g_own_name[64];       /* the list the song came from */

void am_by(int radio) { g_radio = radio; }
static void offer(void) { radio_offer(&g_songs, g_owns > 1 && g_own_kind == g_src ? g_own_name : NULL); }          /* Radio's page: what there is, and it reads its settings by that */
/* What the copy has not: a song's name without its version, its length and its colour. A few hundred at a time, as radio_lib.c does */
static void more(int kind)
{
    for (uint32_t i = 0, go = 1; go && i < g_songs.n; usleep(50)) {
        pthread_mutex_lock(&g_lib_mx);
        const struct lib *l = brw_lib_of(kind); go = l && g_lib_gen == g_gen && l->n >= g_songs.n;
        for (uint32_t to = i + 256; go && i < to && i < g_songs.n; i++) { const struct trk *t = &l->t[i]; pick_more(&g_songs, i, l->pool + t->title, l->pool + t->artist, t->secs, t->color); }
        pthread_mutex_unlock(&g_lib_mx);
    }
    pick_same(&g_songs);
}
static void after(void)                          /* the stick's HISTORY lists: what was played around the song that is on, on other evenings */
{
    const int now = pick_find(&g_songs, g_past.last[0]);
    g_songs.afters = 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = now >= 0 && g_lib_gen == g_gen ? brw_lib_of(g_src) : NULL;
    for (uint32_t i = 0; l && i < l->nh; i++) {
        const uint32_t *e = l->hist_trk + l->hist[i].first, n = l->hist[i].cnt;
        for (uint32_t k = 0; k < n; k++) if (e[k] == (uint32_t)now) { if (k + 1 < n) pick_after(&g_songs, e[k + 1], 20); if (k + 2 < n) pick_after(&g_songs, e[k + 2], 8); if (k) pick_after(&g_songs, e[k - 1], 8); }
    }
    pthread_mutex_unlock(&g_lib_mx);
}
int am_songs(int kind)
{
    unsigned gen = __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE); int at = kind == 3 ? 3 : 2;
    if (g_for == kind && g_gen == gen) return g_songs.n > 0;
    pick_free(&g_songs);
    g_for = kind;
    if (!radio_lib_read(&g_songs, at, &g_gen) && !radio_lib_read(&g_songs, at = 5 - at, &g_gen)) return 0;
    if (at != g_src) { memset(g_past.last, 0, sizeof g_past.last); g_past.home = g_past.seed = g_past.since = 0; g_src = at; }
    if (g_own_kind == g_src) pick_own(&g_songs, g_own, g_owns);
    more(at);
    pick_again(&g_songs, &g_past);
    offer();
    return 1;
}
void am_songs_free(void)
{
    pick_free(&g_songs); g_for = -1;
    free(g_own); g_own = NULL; g_owns = 0; g_own_kind = 0;
}
static void wish(pick_want *w, int reach)
{
    char v[12];
    memset(w, 0, sizeof *w);                     /* compared as a whole */
    if (g_radio) radio_want(w);
    else {
        w->play = !(xrr_cfg("automix_next", v, sizeof v) && !strcmp(v, "matches")) && g_owns > 1 && g_own_kind == g_src ? PLAY_LIST : PLAY_VIBE;
        w->order = w->play == PLAY_LIST ? ORDER_ROW : ORDER_STEADY; w->key = KEY_MOVE; w->songs = SONGS_ALL;
    }
    w->stays = reach >= 5000 || auto_change() != MXC_MIX;            /* automix.c do_home(): the slider goes home only after a mix of its own, and not with WIDE */
    w->reach = reach < 1 || reach > MX_APART / 100 ? MX_APART / 100 : reach;
}
void am_plays(int deck, int kind, uint32_t id, int reach, int by_hand)
{
    pick_want w; uint32_t *l, n; char name[64];
    if (!g_past.rnd) g_past.rnd = (uint32_t)xrr_now_ms() | 1;
    if (!am_songs(kind)) return;
    radio_lib_past(&g_songs, g_src, &g_past);
    if (by_hand && (n = xrr_radio_list(deck, kind, id, &l, name)) > 0) {
        free(g_own); g_own = l; g_owns = n; g_own_kind = kind; snprintf(g_own_name, sizeof g_own_name, "%s", name);
        if (kind == g_src) pick_own(&g_songs, g_own, g_owns);
        offer();
    }
    wish(&w, reach);
    if (kind == g_src) pick_plays(&g_songs, &g_past, &w, id, by_hand);
}
/* Music that DJs change over quickly. Only a hint, and only for how long: what the two songs' phrases and keys say goes first (mix_core.c: length) */
static const char *const SHORT_MIXES[] = { "HIP HOP", "R&B", "POP", "ROCK", "LATIN", "DRUM & BASS", "DUBSTEP", "REGGAE & DUB", "DISCO & FUNK" };
static int brief(int genre)
{
    for (unsigned i = 0; genre > 0 && genre <= g_songs.genres && i < sizeof SHORT_MIXES / sizeof *SHORT_MIXES; i++) if (!strcmp(g_songs.genre[genre - 1], SHORT_MIXES[i])) return 1;
    return 0;
}
void am_name(int kind, uint32_t id, struct am_song *s)
{
    static const char *const LETTER = "AB"; char artist[64], k8[8]; int k = kind == g_src ? pick_find(&g_songs, id) : -1, key = k < 0 ? -1 : g_songs.song[k].key;
    s->kind = kind; s->id = id;
    s->bpm = k < 0 ? 0 : g_songs.song[k].bpm; s->keyn = key >= 0 && key < 24 ? key + 1 : 0; s->brief = k >= 0 && brief(g_songs.song[k].genre);
    radio_lib_names(kind, id, s->title, artist, sizeof s->title);
    s->key[0] = 0;
    if (key >= 0 && key < 24) { snprintf(k8, sizeof k8, "%d%c", key / 2 + 1, LETTER[key & 1]); xrr_keys_text(k8, s->key, sizeof s->key); }        /* in the notation of the menu */
}
static int gone(int kind) { return rrp_media_state && rrp_media_state(kind) == RRP_STICK_NONE; }       /* pulled out, and its list is still there for a moment */
int am_next(struct am_song *s, int reach, uint32_t heard)
{
    static const char *const VIBE[] = { "close", "lists", "genre", "all" }, *const KEY[] = { "same", "relative", "up", "down", "boost", "unknown", "clash" };
    upnext_song u; pick_want w; pick_choice c;
    memset(s, 0, sizeof *s);
    if (g_for >= 0 && !am_songs(g_for)) return 0;                    /* what is there now, not what was there when it was looked at last */
    if (xrr_upnext_first && xrr_upnext_first(&u)) { if (gone(u.kind)) return -1; am_name(u.kind, u.id, s); s->wish = u.nr; snprintf(s->why, sizeof s->why, "Up Next"); }
    else {
        if (gone(g_src)) return -1;
        wish(&w, reach); w.heard = heard; g_chose = w;
        after();
        if (!pick_next(&g_songs, &g_past, &w, &c)) return 0;
        am_name(g_src, c.id, s); snprintf(s->why, sizeof s->why, "%s", w.play == PLAY_LIST && c.given_up < RULE_PLACE ? "from the list" : c.why ? c.why : "");
        xrr_log("AUTOMIX choice: vibe %s, fit %u + %u + %u + %u, heard %u, tempo %s%d.%02d %%, key %s, history %d, given up: %s", VIBE[c.vibe], c.fit[0], c.fit[1], c.fit[2], c.fit[3], (unsigned)heard, c.tempo < 0 ? "-" : "+", abs(c.tempo) / 100, abs(c.tempo) % 100, KEY[c.key], g_songs.afters, pick_rule(c.given_up));
    }
    xrr_log("AUTOMIX next: USB%d id %u, %s", s->kind - 1, (unsigned)s->id, s->why);
    return 1;
}
int am_stale(const struct am_song *s)
{
    upnext_song u; pick_want w;
    if (!s->id || s->wish || s->hand) return 0;
    if (xrr_upnext_first && xrr_upnext_first(&u)) return 1;
    wish(&w, 0); w.reach = g_chose.reach; w.heard = g_chose.heard; w.stays = g_chose.stays;
    return memcmp(&w, &g_chose, sizeof w) != 0;
}
void am_not(const struct am_song *s)
{
    int k = s->kind == g_src ? pick_find(&g_songs, s->id) : -1;
    if (s->wish && xrr_upnext_take) xrr_upnext_take(s->wish);
    if (k >= 0) pick_heard(&g_songs, &g_past, g_songs.song[k].what);
}
