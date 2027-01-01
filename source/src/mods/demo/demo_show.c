/* demo_show.c -- ExtendRR: demo mode, one picture after the other (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every scene is drawn by the thing it shows: CDJ View's, VJ View's and the FX page's own renderers and the games themselves,
 * from a state that only this file has. What it shows is what the player shows, but no setting has to be changed for it.
 * One canvas at a time; the picture from before stays in out, and the new one is wiped over it.
 */
#include <stdlib.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../beatx/fx_page.h"
#include "../../ask/settings.h"
#include "../../ask/tree.h"
#include "../../ask/visual_draw.h"
#include "demo_int.h"

#define WIPE_MS 380
#define BAR_MS 4200                       /* so long the words stand over a picture */
#define SLIDE_MS 260
#define FX_W FX_PAGE_W
#define FX_H FX_PAGE_H
void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES]);      /* visual.c */

struct cdj_room { struct cdjv_canvas c; uint16_t page[FX_W * FX_H]; };
enum { NONE, CDJ, VJ, GAME, ART, CARD };
static int room_of(int kind) { return kind == DM_CDJ || kind == DM_FX ? CDJ : kind == DM_VJ ? VJ : kind == DM_GAME ? GAME : kind == DM_CARD ? CARD : ART; }
static size_t bytes_of(int room)
{
    return room == CDJ ? sizeof(struct cdj_room) : room == VJ ? sizeof(struct vis_canvas) : room == GAME ? dm_game_bytes() : room == CARD ? DM_W * DM_H * 2 : dm_art_bytes();
}
static const struct dm_scene *scene(const struct dm_show *d) { return &DM_SCENE[d->at]; }
static const char *name_of(const struct dm_scene *c) { return c->name ? c->name : tree_title(c->what); }

static void come(struct dm_show *d, long now) { d->since = now; d->began = 0; d->row = -1; if (scene(d)->bar) { d->bar = scene(d)->bar; d->music = now; } }
void dm_show_start(struct dm_show *d, long now)
{
    memset(d, 0, sizeof *d);
    dm_song_make(&d->song); d->bar = 8; d->music = now; come(d, now);
}
void dm_show_end(struct dm_show *d) { free(d->room); d->room = NULL; d->kind = NONE; }
void dm_show_go(struct dm_show *d, int by, long now)
{
    int step = by < 0 ? -1 : 1;
    for (int n = by * step % DM_SCENES; n > 0; n--) for (int k = 0; k < DM_SCENES; k++) { d->at = (d->at + step + DM_SCENES) % DM_SCENES; if (dm_scene_ms(d->at)) break; }
    come(d, now);
}

/* ---- the scenes ---- */
static int plays(const struct cdjv_deck *k) { return (k->have & (CDJV_PLAY | CDJV_POS)) == (CDJV_PLAY | CDJV_POS) && k->playing; }
static void songs(struct dm_show *d, const struct cdjv_state *real, long now)
{
    int mine = !plays(&real->deck[0]) && !plays(&real->deck[1]);
    if (mine) dm_song_at(&d->song, &d->s, (uint32_t)(now - d->music), d->bar); else d->s = *real;
    d->mine = mine;
}
static uint16_t *cdj(struct dm_show *d, uint32_t ms)
{
    const struct dm_scene *c = scene(d); struct cdj_room *r = d->room; struct cdjv_state *s = &d->s; int zoom = 1;
    if (c->how & DM_ZOOMS) zoom = ms < 2500 ? 1 : ms < 5000 ? 0 : 2;
    s->layout = c->what; s->extra = c->extra; s->show = 0; s->zoom_q8 = (uint16_t)(320 << zoom); s->bar_px = 0; s->playhead_q8 = 84;
    s->readout[0] = 0; s->have &= ~(uint32_t)(CDJV_SET | CDJV_REC); memset(&s->quick, 0, sizeof s->quick);
    for (int k = 0; k < 2; k++) {
        s->deck[k].hide = c->how & DM_EARS ? 1 : 0;
        if (c->how & DM_FADES && d->mine) { int up = (int)(ms % 4400) * 256 / 1500; up = up > 256 ? ms % 4400 > 2900 ? 256 - ((int)(ms % 4400) - 2900) * 256 / 1500 : 256 : up; s->deck[k].level = (uint16_t)(k ? 256 - up : up); }
    }
    cdjv_draw(s, &r->c);
    return r->c.px;
}
/* the page as somebody would use it: the cursor goes from effect to effect, takes one, plays it */
static void fx(struct dm_show *d, uint32_t ms)
{
    static const struct { uint16_t from; uint8_t cur, tile, on, beat, level; } STEP[] = {
        { 0, 0, 1, 0, 3, 40 }, { 700, 1, 1, 0, 3, 40 }, { 1300, 1, 1, 1, 3, 62 }, { 3000, 2, 1, 1, 3, 62 }, { 3300, 3, 1, 1, 3, 62 }, { 3700, 9, 1, 1, 3, 62 }, { 4100, 8, 1, 1, 3, 62 },
        { 4500, 7, 1, 1, 3, 62 }, { 5200, 7, 7, 1, 0, 80 }, { 6600, 7, 7, 1, 1, 80 }, { 8000, 7, 7, 1, 2, 90 }, { 9400, 8, 7, 1, 2, 90 }, { 9700, 9, 7, 1, 2, 90 }, { 10000, 10, 7, 1, 2, 90 }, { 10600, 10, 10, 1, 7, 70 } };
    struct cdj_room *r = d->room; struct fx_show v; int k = 0;
    while (k + 1 < (int)(sizeof STEP / sizeof *STEP) && ms >= STEP[k + 1].from) k++;
    memset(&v, 0, sizeof v);
    int ours = FX_TILE[STEP[k].tile].ours;
    v.cur = STEP[k].cur; v.tile = (int8_t)STEP[k].tile; v.on = STEP[k].on; v.grid = 1; v.ch = FXC_DECK1; v.level = STEP[k].level; v.beat = (int8_t)STEP[k].beat; v.speed = FX_SPEED_FIRST;
    v.picks = ours >= 0 ? (int8_t)FX_LIST[ours].picks : 0; if (v.picks > 1 && v.beat >= v.picks) v.beat = (int8_t)(v.picks - 1);
    v.bpm_x10 = (uint16_t)(d->s.deck[0].have & CDJV_BPM ? (d->s.deck[0].bpm_x100 + 5) / 10 : 1240); snprintf(v.value, sizeof v.value, "1/2");
    fx_draw_page(&v, r->page);
    for (int y = 0; y < FX_H - DM_FOOT; y++) memcpy(d->out + (DM_H - FX_H + y) * DM_W + 2, r->page + y * FX_W, FX_W * 2);
}
static uint16_t *vj(struct dm_show *d, uint32_t ms, long now)
{
    static struct vis_state v; static struct vis_cue cue[2][VIS_MAX_CUES]; struct vis_canvas *c = d->room;
    xrr_visual_take(&d->s, &v, cue);
    v.now_ms = (uint32_t)now; v.seed = 1224; v.scene = scene(d)->what; v.no_text = v.scene != VIS_RING;      /* a title would stand behind our own words */
    if (scene(d)->how & DM_PADS && ms > 1000) { static const uint8_t PAD[] = { VIS_FX_MIRROR, VIS_FX_COLOUR, VIS_FX_FREEZE, VIS_FX_BURST }; uint32_t k = (ms - 1000) / 1900; if (k < 4 && (ms - 1000) % 1900 < 1300) v.fx = PAD[k]; }
    vis_draw(&v, c);
    return c->px;
}
static uint16_t *card(struct dm_show *d, uint32_t ms)
{
    const struct dm_scene *c = scene(d); int n = dm_card_rows(c->what), row = (int)(ms / (c->s * 100u));
    if (row >= n) row = n - 1;
    dm_card(d->room, c->what, row, c->says, &d->s, d->row < 0);      /* only what changed is drawn: the row, a second gone */
    d->row = row;
    return d->room;
}

/* ---- the picture ---- */
int dm_show_row(const struct dm_show *d) { return scene(d)->kind == DM_CARD && d->row >= 0 ? dm_card_at(scene(d)->what, d->row) : -1; }

int dm_show_draw(struct dm_show *d, const struct cdjv_state *real, long now)
{
    static const char *const PUSH[] = { "open the menu", "use it", "open it", "use it", "play", "go there", "open the menu" };
    d->now = now;
    for (int tries = 0; tries < 2 * DM_SCENES; tries++) {
        uint32_t all = dm_scene_ms(d->at), ms = (uint32_t)(now - d->since); uint16_t *px = NULL;
        if (!all || ms >= all) { dm_show_go(d, 1, now); continue; }
        int kind = scene(d)->kind, room = room_of(kind), same = d->kind == room;
        if (!same) { dm_show_end(d); if (!(d->room = calloc(1, bytes_of(room)))) { dm_show_go(d, 1, now); continue; } d->kind = room; }
        songs(d, real, now);
        switch (kind) {
        case DM_CDJ: case DM_FX: px = cdj(d, ms); break;
        case DM_VJ: px = vj(d, ms, now); break;
        case DM_GAME: px = dm_game(d->room, scene(d)->what, !d->began, &d->s, now); break;
        case DM_CARD: px = card(d, ms); break;
        default: px = dm_art(d->room, kind == DM_END, ms, &d->s);
        }
        if (!px) { dm_show_go(d, 1, now); continue; }
        if (!d->began) { d->began = 1; d->total++; }
        int edge = kind == DM_VJ && same && ms < WIPE_MS ? DM_W : ms >= WIPE_MS ? DM_W : (int)(ms * DM_W / WIPE_MS), top = DM_H - DM_FOOT;      /* one of VJ View's pictures fades into the next by itself */
        if (edge >= DM_W) memcpy(d->out, px, DM_W * (size_t)top * 2);
        else for (int y = 0; y < top; y++) { memcpy(d->out + y * DM_W, px + y * DM_W, (size_t)edge * 2); for (int x = edge; x < edge + 4 && x < DM_W; x++) d->out[y * DM_W + x] = 0x055e; }
        if (kind == DM_FX && edge >= DM_W) fx(d, ms - WIPE_MS);
        if (scene(d)->says[0] && kind != DM_CARD && edge >= DM_W && ms < WIPE_MS + BAR_MS) {
            int in = (int)(ms - WIPE_MS), end = WIPE_MS + BAR_MS - (int)ms, up = in < SLIDE_MS ? in * DM_BAR / SLIDE_MS : end < SLIDE_MS ? end * DM_BAR / SLIDE_MS : DM_BAR;
            if (kind == DM_FX) { if (up == DM_BAR) dm_bar(d->out, 0, name_of(scene(d)), scene(d)->says); }      /* its page lies below */
            else dm_bar(d->out, top - up, name_of(scene(d)), scene(d)->says);
        }
        dm_foot(d->out, d->at + 1, DM_SCENES, name_of(scene(d)), PUSH[kind], (int)(ms * 1000 / all));
        return 0;
    }
    return -1;
}
