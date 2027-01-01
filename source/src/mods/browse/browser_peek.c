/* browser_peek.c -- ExtendRR: the song list in two halves: on the right, what is inside the row under the cursor (list_inside = on | off).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As on the player's own list: the playlists on the left, and the songs of the selected one on the right before it is opened. PUSH goes in, and what
 * was right is then the list. A folder shows its playlists, a category its artists, genres or lists. Everything comes from the library in memory,
 * nothing is read from the stick. While the knob spins the right half waits until the cursor rests. Menu thread.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "browse_int.h"
#include "browse_more.h"
#include "browser_in.h"
#include "browser_peek.h"
#include "letters.h"
#include "mine.h"
#include "places.h"

#define REST_MS 120                              /* a turn after a longer pause is answered at once */
static brw_peek P;
static struct { unsigned list, gen; int cur, seen, due, up; long moved; } g;

/* one more line; 0 = the page is full */
static int line(int icon, const char *name, const char *end)
{
    if (P.n >= BRW_ROWS) return 0;
    brw_peekrow *r = &P.row[P.n++];
    r->icon = (uint8_t)icon; snprintf(r->name, sizeof r->name, "%s", name); snprintf(r->end, sizeof r->end, "%s", end);
    return 1;
}
static int line_u8(int icon, const char *u8, const char *none, const char *end)
{
    char t[sizeof P.row[0].name];
    if (u8[0]) brw_font_text(t, sizeof t, u8, strlen(u8)); else snprintf(t, sizeof t, "%s", none);
    return line(icon, t, end);
}
static const char *number(uint32_t n) { static char t[12]; snprintf(t, sizeof t, "%u", (unsigned)n); return t; }

static void songs(const struct lib *l, const uint32_t *t, uint32_t n)
{
    char k[6];
    P.kind = PEEK_SONGS;
    for (uint32_t i = 0; i < n; i++) { xrr_keys_text(l->pool + l->t[t[i]].key, k, sizeof k); if (!line_u8(UI_I_NOTE, l->pool + l->t[t[i]].title, "Unknown song", k)) return; }
}
/* songs that were written down: THIS SESSION and the DJ's own playlists */
static void played(int n, const struct xrr_played *(*of)(int))
{
    char k[6];
    P.kind = PEEK_SONGS;
    for (int i = 0; i < n; i++) { const struct xrr_played *p = of(i); xrr_keys_text(p->key, k, sizeof k); if (!line_u8(UI_I_NOTE, p->title, "Unknown song", k)) return; }
}
/* what stands in a category, or in one of its folders */
static void lists(const struct lib *l, int cat, uint32_t parent)
{
    P.kind = PEEK_LISTS;
    if (cat == C_PLAYLIST) {
        for (uint32_t i = 0; i < l->np; i++) {
            const struct pls *p = &l->pl[i];
            if (p->parent == parent && !line_u8(p->folder ? UI_I_FOLDER : UI_I_LIST, l->pool + p->name, "", !p->folder ? number(p->cnt) : p->counted ? number(p->songs) : "")) return;
        }
    } else if (cat == C_ARTIST) {
        for (uint32_t i = 0; i < l->na; i++) if (!line_u8(UI_I_PERSON, l->pool + l->art[i].name, "(no artist)", number(l->art[i].cnt))) return;
    } else if (cat == C_HIST) {
        const struct grp *h; const uint32_t *t; const uint32_t n = brw_hist_lists(l, &h, &t); char no[24];
        if (brw_hist_count() >= 0) line(UI_I_CLOCK, "THIS SESSION", number((uint32_t)brw_hist_count()));
        for (uint32_t i = 0; i < n; i++) { snprintf(no, sizeof no, "LIST %u", (unsigned)h[i].gid); if (!line_u8(UI_I_CLOCK, brw_hist_name(l, &h[i]), no, number(h[i].cnt))) return; }
    } else {
        const struct brw_group *gr; const uint32_t n = brw_groups(l, cat, &gr); char nm[64];
        for (uint32_t i = 0; i < n; i++) { brw_group_name(l, cat, &gr[i], nm, sizeof nm); if (!line(UI_I_LIST, nm, number(gr[i].cnt))) return; }
    }
}
static void fill(const brw_now *b, const struct item *it, const struct lib *l)
{
    struct brw_place v = *b->v; uint32_t n = 0; const uint32_t *t;
    P.kind = PEEK_NONE; P.n = 0; if (!++P.seq) P.seq = 1;
    if (v.lvl == L_LIST && v.cat == C_MY) { played(brw_my_here(it->key), brw_my_at); return; }
    if (v.lvl == L_LIST && v.cat == C_HIST && it->key == HIST_NOW) { played(brw_hist_count(), brw_hist); return; }
    if (!l) return;
    if (v.lvl == L_CAT) {
        v.cat = (int)it->key; v.ctx = 0; v.nfold = 0;
        const struct grp *h; const uint32_t *ht;
        if (v.cat == C_HIST && !brw_hist_lists(l, &h, &ht)) { played(brw_hist_count(), brw_hist); return; }        /* none on the stick: it opens THIS SESSION */
        if (v.cat == C_PLAYLIST || v.cat == C_ARTIST || v.cat == C_HIST || brw_place_by(v.cat)) { lists(l, v.cat, 0); return; }
        if (v.cat != C_TRACK && v.cat != C_STEMS) return;        /* SEARCH and BEST MATCHES are made when they are opened */
    } else {
        if (it->type == I_FOLDER) { lists(l, C_PLAYLIST, it->key); return; }
        v.ctx = it->key; snprintf(v.ctxname, sizeof v.ctxname, "%s", b->text + it->name);
    }
    v.lvl = L_TRK; v.chips = 0;
    uint32_t *own = brw_songs_at(l, &v, &t, &n);
    songs(l, t, n); free(own);
}

const brw_peek *brw_peek_of(const brw_now *b, unsigned gen, long now)
{
    const int c = b->v->cur;
    g.up = b->n > 0 && c >= 0 && c < b->n && !b->info && !b->pan && (b->v->lvl == L_CAT || (b->v->lvl == L_LIST && b->v->cat != C_FIND)) && xrr_cfg_on("list_inside", 0);
    if (!g.up) { g.list = 0; g.due = 0; return NULL; }
    if (g.list == b->list && g.gen == gen) {     /* the same list: only the cursor can be elsewhere */
        const long quiet = now - g.moved;
        if (g.seen != c) { g.seen = c; g.moved = now; }
        g.due = g.cur != c && quiet < REST_MS;
        if (g.cur == c || g.due) return &P;
    } else { g.seen = c; g.moved = now; g.due = 0; }
    pthread_mutex_lock(&g_lib_mx);
    fill(b, &b->it[c], g_lib_gen == gen ? brw_lib_of(b->v->src) : NULL);
    pthread_mutex_unlock(&g_lib_mx);
    g.list = b->list; g.gen = gen; g.cur = c;
    return &P;
}
int brw_peek_tick(long now) { return g.up && g.due && now - g.moved >= REST_MS; }

void brw_peek_draw(const ui_surface *s, int x, int y, int row_y, int row_h, const brw_peek *p)
{
    static const char *const EMPTY[] = { "PUSH to open", "Empty", "Empty" };
    const int end = s->w - UI_PAD;
    ui_fill(s, x, y, s->w - x, s->h - y, UI_BLACK); ui_fill(s, x, y, 2, s->h - y, UI_LINE);
    if (!p->n) { ui_text(s, x + 2 * UI_PAD, row_y + (row_h - UI_M.cap) / 2, &UI_M, EMPTY[p->kind], UI_GREY, UI_BLACK); return; }
    ui_text(s, x + 42, y + 5, &UI_S, p->kind == PEEK_SONGS ? "SONGS" : "INSIDE", UI_GREY, UI_BLACK);
    ui_text_right(s, end, y + 5, &UI_S, p->kind == PEEK_SONGS ? "KEY" : "SONGS", UI_GREY, UI_BLACK);
    ui_fill(s, x + 2, row_y - 1, s->w - x - 2, 1, UI_LINE);
    for (int i = 0; i < p->n; i++) {
        const brw_peekrow *r = &p->row[i]; const int top = row_y + i * row_h, h = row_h - 1, ty = top + (h - UI_M.cap) / 2;
        const int from = r->end[0] ? ui_text_right(s, end, ty, &UI_M, r->end, UI_GREY, UI_BLACK) : end;
        ui_icon(s, x + UI_PAD, top + (h - ui_icon_h((ui_icon_id)r->icon)) / 2, (ui_icon_id)r->icon, UI_DIM);
        ui_text_fit(s, x + 42, ty, from - UI_PAD - (x + 42), &UI_M, r->name, UI_GREY, UI_BLACK);
    }
}
