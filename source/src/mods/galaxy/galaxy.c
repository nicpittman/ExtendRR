/* galaxy.c -- ExtendRR: GALAXY in the song list (galaxy.h): the chosen song, the view and the keys. Menu thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The maps are made elsewhere (galaxy_work.c), and what they show is said elsewhere (../browse/browser_sky.c). Here: which song is chosen. The best one is, until somebody moves, and again when another song
 * plays and nobody has moved for a while. The view stands still as long as the chosen song is well inside it, so the eye keeps its place; when
 * it moves it takes GLIDE_MS.
 */
#include <stdlib.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../browse/letters.h"
#include "../keys/keys.h"
#include "../setlist/history.h"
#include "galaxy.h"
#include "galaxy_in.h"

#define GLIDE_MS 180
#define DECKS_MS 250
#define HAND_MS  10000                           /* moved by hand no longer ago than this: another song that plays does not take the chosen one away */
#define TRAIL    32
#define FIRST_MS 3000                            /* rows: the line for the first time was on the screen for so long: it was seen */
_Static_assert(GAL_FOOT == GV_Y + GV_H, "galaxy.h says where the map ends");

static struct {
    struct gal_shown is;                         /* what is shown; is.s.set is counted once here */
    int by, colour, level, set, tab;             /* level: a place in GAL_Z; set: by was chosen once; tab: by of the rows */
    int kids[2];                                 /* the groups are FOLDERS, of a stick and of a folder, where there are any; else by */
    struct gal_who sel, want, twin; uint32_t plays; int touched, walked; long hand;        /* the chosen song, id 0 = none; the one to choose as soon as there is a map; the chosen one on the other stick; what played when it was chosen; by hand, and when. walked: another one than it was opened with */
    int at, best, next[4];                       /* its place in gal.order; the last one BEAT < > went to; the songs beside it, -1 = none */
    struct { struct gal_who from, to; int way; } trail[TRAIL]; int trails;         /* the last steps: the way back is the way there */
    unsigned nr; const gal_world *w; gal_back *b; int state;
    gal_cam cam, from, to; long since;           /* since: the view began to move, 0 = it rests */
    fm_deck deck[FM_DECKS]; int decks; long decks_at; uint32_t read;
    int soft;                                    /* S.want is only where the list was: with rows and a song that plays its best next song goes before it */
    long first;                                  /* rows: the line for the first time ever is shown since, 0 = no */
    gal_spin spin; struct { int ups; int32_t at; struct gal_who sel; } line;       /* how quickly the knob turns; line(), as long as sel is the chosen song */
} S = { .at = -1, .kids = { 0, 1 }, .tab = GAL_FOLDERS };

static int look_wanted(void)                     /* GAL_ROWS .., -1 = off */
{
    char v[16];
    return !xrr_cfg("galaxy", v, sizeof v) ? -1 : !strcmp(v, "on") ? GAL_ROWS : !strcmp(v, "stars") ? GAL_STARS : !strcmp(v, "islands") ? GAL_ISLANDS : !strcmp(v, "names") ? GAL_TITLES : -1;
}
int xrr_gal_there(void) { return look_wanted() >= 0; }
int xrr_gal_rows(void) { return look_wanted() == GAL_ROWS; }
static int by_now(void) { return xrr_gal_rows() ? S.tab : S.is.folders && S.kids[S.is.s.what == GS_FOLDER] ? GAL_FOLDERS : S.by; }

/* ---------------------------------- the song -------------------------------- */
static int live(void) { if (S.w && !gal_touch()) { S.w = NULL; S.b = NULL; S.nr = 0; S.at = -1; } return S.w != NULL; }
static int chosen(void) { return S.w && S.at >= 0 && (uint32_t)S.at < S.w->g.orders ? (int)S.w->g.order[S.at] : -1; }
static int is(struct gal_who a, struct gal_who b) { return a.id == b.id && a.src == b.src; }
static int find(struct gal_who a) { return a.id ? gal_find(&S.w->g, a.src, a.id) : -1; }
static struct gal_who who(int i) { const gal_song *s = &S.w->g.song[i]; return (struct gal_who){ s->src, s->id }; }
static int place(int i) { const gal *g = &S.w->g; for (uint32_t k = 0; i >= 0 && k < g->orders; k++) if (g->order[k] == (uint32_t)i) return (int)k; return -1; }
static int rows(void) { return S.w && S.w->q.look == GAL_ROWS; }            /* that is what there is now */
static int ups(int way) { return way >= GAL_UP; }
static int32_t line(int way)                     /* the knob goes on in line with where it began: up and down this far from the left, else this far from the top */
{
    const gal_song *s = &S.w->g.song[chosen()];
    return S.line.ups == ups(way) + 1 && is(S.line.sel, S.sel) ? S.line.at : !ups(way) ? s->y : rows() ? gb_x(&S.w->rows, &S.w->g, chosen()) : s->x;
}
static int beside(int way)                       /* the song one click on, -1 = none */
{
    const gal *g = &S.w->g; const int at = chosen(); if (at < 0) return -1;
    if (S.trails) {                              /* turned back: the same song as before */
        const int k = S.trails - 1, i = S.trail[k].way == (way ^ 1) && is(S.trail[k].to, S.sel) ? find(S.trail[k].from) : -1;
        if (i >= 0 && i != g->me) return i;      /* also one that is dust from here: it was the chosen one */
    }
    const int d = way & 1 ? 1 : -1, to = !rows() ? gal_go(g, S.level, at, way) : ups(way) ? gb_row(&S.w->rows, g, at, d, line(way)) : gb_step(&S.w->rows, g, at, d);
    return to == at ? -1 : to;
}
static int far_on(int way, int gear)             /* the knob is spun: how far that is grows with every click. -1 = there is none */
{
    static const uint8_t NAMES[GAL_GEARS + 1] = { 1, 2, 3, 4, 6, 8, 12 }, LINES[GAL_GEARS + 1] = { 1, 2, 2, 3, 3, 4, 4 }; static const int16_t PIXELS[GAL_GEARS + 1] = { 0, 60, 90, 140, 200, 280, 400 };
    const gal *g = &S.w->g; const gal_board *b = &S.w->rows; const int at = chosen(), d = way & 1 ? 1 : -1; if (at < 0) return -1;
    const int to = !rows() ? gal_far(g, S.level, at, way, PIXELS[gear], line(way)) : ups(way) ? gb_row(b, g, at, d * LINES[gear], line(way)) : gb_step(b, g, at, d * NAMES[gear]);
    return to == at ? -1 : to;
}
static void aim(void)                            /* the view for the chosen song, and what is beside it there */
{
    if (rows()) return;
    gal_cam c = S.to; gal_see(&c, &S.w->g, S.level, chosen());
    if (!S.cam.z) { S.cam = S.to = c; S.since = 0; }         /* just opened: there is no view yet to come from */
    else if (memcmp(&c, &S.to, sizeof c)) { S.from = S.cam; S.to = c; S.since = xrr_now_ms(); }
    for (int k = 0; k < 4; k++) S.next[k] = beside(k);
}
static void choose(int at)                       /* a place in the order; -1 = none */
{
    const int i = at < 0 ? -1 : (int)S.w->g.order[at];
    S.at = at;
    if (i < 0) S.sel.id = 0; else if (find(S.sel) != i) S.sel = who(i);      /* a song of both sticks stays the one of that stick where it was chosen */
    if (i >= 0) { const gal *g = &S.w->g; const uint32_t also = g->twin ? g->twin[i] : 0; const struct gal_who me = who(i); S.twin = is(me, S.sel) ? (struct gal_who){ (uint8_t)(5 - me.src), also } : me; }
}
static int glide(long now)                       /* 1 = the view has moved */
{
    if (!S.since) return 0;
    const long t = now - S.since;
    if (t >= GLIDE_MS) { S.cam = S.to; S.since = 0; return 1; }
    const int f = (int)(t * 256 / GLIDE_MS), s = f * f * (768 - 2 * f) / 65536;
    S.cam.x = S.from.x + (S.to.x - S.from.x) * s / 256; S.cam.y = S.from.y + (S.to.y - S.from.y) * s / 256; S.cam.z = S.from.z + (S.to.z - S.from.z) * s / 256;
    gal_cam_hold(&S.cam);
    return 1;
}
uint32_t xrr_gal_song(int *src) { *src = S.sel.src; return live() ? S.sel.id : 0; }
void xrr_gal_choose(int src, uint32_t id) { S.want = (struct gal_who){ (uint8_t)src, id }; S.soft = 1; }
int xrr_gal_walked(void) { return S.walked; }
int xrr_gal_group(struct gal_into *o)
{
    if (!live() || S.at < 0) return 0;
    const gal *g = &S.w->g; const gal_song *s = &g->song[chosen()]; const gal_kid *k = s->kid ? &g->kid[s->kid - 1] : NULL;
    if (!k) return 0;
    memset(o, 0, sizeof *o); o->src = S.sel.src;
    if (S.is.s.src) { o->id = k->id; o->folder = k->folder; snprintf(o->name, sizeof o->name, "%s", gal_text(g, k->name)); }
    else snprintf(o->name, sizeof o->name, "USB%d", o->src - 1);         /* below both sticks: the one that the song is loaded from */
    return S.w->q.by == GAL_FOLDERS ? 2 : 1;
}

/* ---------------------------------- the keys -------------------------------- */
static void moved(int walked) { S.touched = 1; S.walked |= walked; S.hand = xrr_now_ms(); }
static int step(int way, int gear)
{
    const int to = gear ? far_on(way, gear) : beside(way), at = to < 0 ? -1 : place(to); if (at < 0) return 0;
    const struct gal_who was = S.sel; const int32_t on = line(way); const int back = S.trails && S.trail[S.trails - 1].way == (way ^ 1) && is(S.trail[S.trails - 1].to, was);
    choose(at); S.line.ups = ups(way) + 1; S.line.at = on; S.line.sel = S.sel;
    if (gear) S.trails = 0;                      /* it went too far: a click back is a small one from here, not all the way */
    else if (back && is(S.trail[S.trails - 1].from, S.sel)) S.trails--;
    else {
        if (S.trails == TRAIL) memmove(S.trail, S.trail + 1, (size_t)--S.trails * sizeof *S.trail);
        S.trail[S.trails].from = was; S.trail[S.trails].to = S.sel; S.trail[S.trails++].way = way;
    }
    aim();
    return 1;
}
int xrr_gal_updown(void) { char v[24]; return xrr_cfg("galaxy_knob", v, sizeof v) && !strcmp(v, "up and down"); }
int xrr_gal_turn(int d, int shift)               /* down on the screen is to the right on the knob, as in a list */
{
    if (!live() || S.at < 0 || !d) return 0;
    const int way = !shift == !xrr_gal_updown() ? d < 0 ? GAL_LEFT : GAL_RIGHT : d < 0 ? GAL_UP : GAL_DOWN;
    const int any = step(way, gal_spin_gear(&S.spin, xrr_now_ms(), d, way));
    moved(any);
    return any;
}
int xrr_gal_best(int d)
{
    if (!live() || S.at < 0 || !d) return 0;
    const int orders = (int)S.w->g.orders, was = S.at; int at = S.best;
    if (at < 0 || at >= orders) at = 0;
    else if (at == S.at) at += d;                /* else: the knob went elsewhere, back to where BEAT was */
    S.best = at < 0 ? 0 : at >= orders ? orders - 1 : at; S.trails = 0;
    choose(S.best); aim(); moved(S.at != was);
    return S.at != was;
}
int xrr_gal_near(int d)
{
    if (!live() || rows()) return 0;
    const int most = S.w->g.levels - 1, was = S.level;
    S.level = S.level + d < 0 ? 0 : S.level + d > most ? most : S.level + d;
    if (S.level == was) return 0;
    moved(0); aim();
    return 1;
}
void xrr_gal_next(int colour)                    /* as they stand on the screen: FOLDERS, where there are any, before the others */
{
    if (colour) { S.colour = (S.colour + 1) % GAL_COLOURS; return; }
    S.trails = 0;
    if (xrr_gal_rows()) { const int k = xrr_gal_lit(); S.tab = k < 0 ? gal_tab_by[0] : k == GAL_TABS - 1 ? GAL_SOUND : gal_tab_by[k + 1]; return; }        /* the four from the left, then SOUND, which has no button */
    int *const kids = &S.kids[S.is.s.what == GS_FOLDER]; const int was = by_now();
    if (was == GAL_FOLDERS) { *kids = 0; S.by = 0; }
    else if (was == GAL_FOLDERS - 1 && S.is.folders) *kids = 1;
    else S.by = (S.by + 1) % GAL_FOLDERS;
}
const char *xrr_gal_says(int colour) { const int k = colour || !xrr_gal_rows() ? -1 : xrr_gal_lit(); return colour ? gal_colour_name[S.colour] : k >= 0 ? gal_tab_name[k] : gal_by_name[by_now()]; }

void xrr_gal_look(void)                          /* the rows, or the stars; the same groups, and the song stays chosen */
{
    const int by = by_now(), to_rows = !xrr_gal_rows(); if (xrr_cfg_set("galaxy", to_rows ? "on" : "stars")) return;
    if (to_rows) S.tab = by;
    else { S.set = 1; S.kids[S.is.s.what == GS_FOLDER] = by == GAL_FOLDERS; if (by != GAL_FOLDERS) S.by = by; }
    S.level = 0; S.cam.z = S.to.z = 0; S.since = 0; S.trails = 0; moved(0);
}
const char *xrr_gal_look_says(void) { static const char *const IS[] = { [GAL_ISLANDS] = "islands", [GAL_TITLES] = "names", [GAL_STARS] = "stars", [GAL_ROWS] = "rows" }; const int k = look_wanted(); return IS[k < 0 ? GAL_ROWS : k]; }

/* ----------------------------------- rows ----------------------------------- */
int xrr_gal_lit(void) { for (int k = 0; k < GAL_TABS; k++) if (xrr_gal_rows() && gal_tab_by[k] == S.tab) return k; return -1; }
int xrr_gal_tab(int k)
{
    if (!xrr_gal_rows() || k < 0 || k >= GAL_TABS || S.tab == gal_tab_by[k]) return 0;
    S.tab = gal_tab_by[k]; S.trails = 0; moved(0);
    return 1;
}
static int kid_row(const gal_song *s)            /* the row is a folder, a playlist or a stick that can be looked up again: xrr_gal_group */
{
    return S.w->q.by == GAL_FOLDERS && S.is.s.what != GS_SONGS && s->kid && !S.w->rows.steps;
}
static int closer(char *o, size_t cap)           /* xrr_gal_closer without the songs: what they are called */
{
    if (!live() || !rows() || S.at < 0 || S.w->rows.all) return 0;
    const gal_song *s = &S.w->g.song[chosen()]; const gal_board *b = &S.w->rows; struct gal_into in;
    if (kid_row(s) && xrr_gal_group(&in)) { snprintf(o, cap, "%s", in.name); return 1; }
    if (b->lane[s->y].n >= S.w->g.n) return 0;   /* that would be the same songs */
    snprintf(o, cap, "%s%s", b->lane[s->y].name, b->steps && strcmp(b->lane[s->y].name, "no BPM") ? " BPM" : "");
    return 2;
}
int xrr_gal_closer(struct gal_set **set, char *name, size_t cap)
{
    const int r = closer(name, cap); *set = NULL;
    if (r != 2) return r;
    const gal *g = &S.w->g; const int y = g->song[chosen()].y; uint32_t n = 0; struct gal_who *of = malloc((g->n + 1) * sizeof *of);
    if (!of) return 0;
    for (uint32_t i = 0; i < g->n; i++) if (g->song[i].y == y) of[n++] = who((int)i);
    *set = xrr_gal_set(of, n); free(of);
    return *set ? 2 : 0;
}
uint32_t *xrr_gal_list(uint32_t *n, char *name, size_t cap)
{
    *n = 0;
    uint32_t *id = live() && S.at >= 0 ? malloc(S.w->g.orders * sizeof *id) : NULL;
    if (!id) return NULL;
    const gal *g = &S.w->g;
    const int group = S.level ? g->song[chosen()].isle : -1;                 /* from near: the songs of its group. From the whole map: all of them */
    for (uint32_t k = 0; k < g->orders; k++) {
        const uint32_t i = g->order[((uint32_t)S.at + k) % g->orders]; const gal_song *s = &g->song[i]; const uint32_t is = s->src == S.sel.src ? s->id : g->twin ? g->twin[i] : 0;       /* Radio goes on on the stick that the loaded song is from */
        if (is && (group < 0 || s->isle == group)) id[(*n)++] = is;
    }
    snprintf(name, cap, "%s", group < 0 ? "SONG MAP" : g->isle[group].name);
    return id;
}

/* ------------------------------- open, tick, draw --------------------------- */
static void fresh(void) { S.first = 0; S.cam.z = S.to.z = 0; S.since = 0; S.nr = 0; S.w = NULL; S.at = -1; S.sel.id = 0; S.trails = 0; S.decks_at = 0; }
static void shows(const struct gal_shown *what)
{
    struct gal_set *const was = S.is.s.set;
    if (!gal_same(&what->s, &S.is.s)) S.level = 0;           /* else as near as it was left */
    S.is = *what; if (S.is.s.set) __atomic_add_fetch(&S.is.s.set->refs, 1, __ATOMIC_ACQ_REL);
    xrr_gal_set_drop(was);
}
void xrr_gal_open(const struct gal_shown *what)
{
    if (what) shows(what);
    S.level = 0;
    fresh(); S.touched = S.walked = 0; S.want.id = 0; S.best = 0;
    if (!S.set) { S.set = 1; S.by = GAL_GENRE; if (look_wanted() == GAL_TITLES) { S.by = GAL_SOUND; S.kids[1] = 0; } }         /* names: the titles first, in a folder too */
    gal_letters = brw_font_text; gal_key_words = xrr_keys_text;
}
void xrr_gal_show(const struct gal_shown *what)
{
    const struct gal_who stays = S.sel.id ? S.sel : S.want;
    if (!gal_same(&what->s, &S.is.s)) { shows(what); fresh(); S.want = stays; S.best = 0; } else shows(what);     /* the same songs, another name or another level above */
}
int xrr_gal_tick(long now, const struct brw_ref *plays, int covered)
{
    gal_quest q; int news = 0; const int was = S.state; const struct gal_who sel = S.sel;
    memset(&q, 0, sizeof q);
    q.of = S.is.s; q.by = by_now(); q.colour = S.colour; q.look = look_wanted(); q.plays = *plays; q.heard = xrr_history_gen();
    if (q.look < 0) q.look = GAL_STARS;          /* switched off just now, with the map open */
    if (q.look == GAL_TITLES && q.by != GAL_SOUND) q.look = GAL_ISLANDS;
    S.state = gal_ask(&q, &S.b, &S.w);
    if (S.w && !gal_same(&S.w->q.of, &S.is.s)) S.w = NULL;
    if (!S.w) { S.nr = 0; S.at = -1; S.sel.id = 0; }
    else if (S.w->nr != S.nr) {                  /* another map, or another light on it */
        const gal *g = &S.w->g; const uint32_t me = g->has ? S.w->q.plays.id + (uint32_t)S.w->q.plays.kind * 0x40000000u : 0;
        const int other = me != S.plays && now - S.hand > HAND_MS; S.nr = S.w->nr; S.plays = me;
        if (S.soft && rows() && g->has) S.want.id = 0;
        S.soft = 0;
        if (S.want.id) { S.sel = S.want; S.want.id = 0; moved(0); }
        else if (other) { S.touched = 0; S.best = 0; }
        int at = place(find(S.sel)); if (at < 0) at = place(find(S.twin));                   /* its stick is out, and the other one has it too */
        choose(at >= 0 && S.touched ? at : g->orders ? 0 : -1);
        if (S.level >= g->levels) S.level = g->levels - 1;
        if (S.b) S.b->ok = 0;
        aim(); news = 1;
    }
    if (now - S.decks_at >= DECKS_MS) {
        if (S.w && S.w->read < S.w->of && gal_read() != S.read) { S.read = gal_read(); news = 1; }        /* the count goes on between two maps */
        fm_deck d[FM_DECKS]; memcpy(d, S.deck, sizeof d); const int n = deckline_all(d, now);
        if (n != S.decks || memcmp(d, S.deck, sizeof d)) { memcpy(S.deck, d, sizeof d); S.decks = n; news = 1; }
        S.decks_at = now;
    }
    if (rows() && !S.first && gal_once_new()) { S.first = now ? now : 1; news = 1; }
    if (S.first && now - S.first > FIRST_MS && gal_once_new()) gal_once_said();          /* it stays there until the map is left */
    if (glide(now) || was != S.state) news = 1;
    return !is(S.sel, sel) ? 2 : news;
}
void xrr_gal_draw(uint16_t *px, const char *msg, int kind, struct gal_ask_box box, int listen)
{
    static const gal none = { .me = -1 }; static char push[GAL_PART + 8], back[GAL_PART + 8]; const char *const WAIT[] = { [GW_WAIT] = "Making the map", [GW_READY] = "Making the map", [GW_NONE] = "No rekordbox library on a stick", [GW_ROOM] = "Not enough memory for the map just now", [GW_EMPTY] = S.is.none };
    const gal_world *w = live() && S.b && rows() == xrr_gal_rows() ? S.w : NULL;       /* else the look was changed just now: the map there is shows the one from before */
    const int bad = S.state == GW_NONE || S.state == GW_ROOM || S.state == GW_EMPTY;
    gal_view v = { .g = w ? &w->g : &none, .l = w ? &w->land : NULL, .sp = w && w->q.look == GAL_STARS ? &w->space : NULL, .bd = w && rows() ? &w->rows : NULL, .rows = xrr_gal_rows(), .level = S.level, .sel = w ? chosen() : -1, .nth = S.at + 1, .colour = S.colour, .names = w && w->q.look == GAL_TITLES, .cam = S.cam, .moves = S.since != 0,
                   .deck = w && w->g.has ? w->q.plays.deck : -1, .route = w ? w->route : NULL, .routes = w ? w->routes : 0, .read = !w ? 0 : w->read < w->of && S.read > w->read && S.read <= w->of ? S.read : w->read, .of = w ? w->of : 0, .tab = by_now(), .folders = S.is.folders, .wait = !w || bad ? WAIT[bad ? S.state : GW_WAIT] : NULL, .how = S.state == GW_EMPTY ? S.is.how : "", .part = (const char (*)[GAL_PART])S.is.part, .parts = S.is.parts, .up = S.is.up, .into = w && w->q.by == GAL_FOLDERS && chosen() >= 0 && w->g.song[chosen()].kid,
                   .load = box.on, .loads = box.n, .hear = box.hear, .off = box.off, .listen = listen, .msg = msg, .msgkind = kind, .decks = S.deck, .ndecks = S.decks, .updown = xrr_gal_updown() };
    memcpy(v.next, S.next, sizeof v.next);
    if (v.rows) {
        char t[GAL_PART]; const int near = closer(t, sizeof t);
        if (near) snprintf(push, sizeof push, "only %s", t); else snprintf(push, sizeof push, "load it");
        if (S.is.wider[0]) snprintf(back, sizeof back, "%s%s", strncmp(S.is.wider, "USB", 3) ? "" : "all of ", S.is.wider); else snprintf(back, sizeof back, "the list");
        v.push = v.sel < 0 || box.on ? NULL : push; v.back = box.on ? NULL : back; v.first = S.first != 0 && !v.wait;
    }
    if (w) v.colour = w->q.colour;
    gal_draw(px, &v, S.b);
}
