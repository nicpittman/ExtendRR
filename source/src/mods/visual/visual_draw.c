/* visual_draw.c -- ExtendRR: the visualiser, which scene shows and how one becomes the next.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On AUTO the music chooses. A drop brings a new scene at once; a part without lows gets one of the quiet
 * scenes; otherwise a scene stays for about 64 beats and changes on a count of 16. When nothing
 * has played for 1.2 s the night sky comes, whatever scene was asked for (AURORA is that sky, so it stays).
 *
 * A change is one picture dissolving into the other: the last picture of the old scene is kept and
 * gives way from the middle outwards. Only one scene is ever drawn, so a change costs little.
 */
#include "visual_int.h"
#include "../../core/xrr_span.h"

_Static_assert(sizeof(struct vis_priv) <= VIS_PRIV_BYTES, "vis_canvas.priv is too small");

static const char *const NAME[] = { "auto", "aurora", "lasers", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring",
    "wormhole", "vortex", "prism", "nebula", "ripple", "hyper", "hive", "julia", "crystal", "lizard", "party", "idle", "clip" };
const char *vis_scene_name(int scene) { return scene >= 0 && scene <= VIS_CLIP ? NAME[scene] : "?"; }
const char *vis_scene_title(int scene) { return scene == VIS_JULIA ? "fractal" : vis_scene_name(scene); }      /* the word in the file is older, and stays */

void vis_reset(struct vis_canvas *c) { memset(c, 0, sizeof *c); }

/* ------------------------------ which scene ---------------------------------- */
static void change(struct vis_priv *p, int scene, float len)
{
    if (scene == p->scene) return;
    if (p->l.only) { vis_lite_paint(p, p->fb[p->cur]); p->l.only = 0; }      /* it was on the screen only; FREEZE may want it, and its scene is forgotten below */
    memcpy(p->old, p->fb[p->cur], sizeof p->old);
    p->l.scene = 0;
    p->old_scene = p->scene; p->scene = scene; p->since = 0; p->fade = 0; p->fade_len = len; p->fade_kind = vis_rnd(p) % 3;
    p->variant = (int)(vis_rnd(p) % 16);
}
static int one_of(struct vis_priv *p, const uint8_t *list, int n)               /* not the one that shows, nor the one before it */
{
    int i = (int)(vis_rnd(p) % (unsigned)n);
    for (int k = 0; k < n; k++, i = (i + 1) % n) if (list[i] != p->scene && list[i] != p->old_scene) break;
    if (p->tight) for (int k = 0; k < n && (!vis_is_lite(list[i]) || list[i] == p->scene); k++) i = (i + 1) % n;       /* time is short */
    return list[i];
}
static int in_list(const uint8_t *l, int scene, int n) { while (n-- > 0) if (l[n] == scene) return 1; return 0; }
static int on_count(const struct mus *m, int beats)                             /* did a count of so many beats start just now? */
{
    const struct sig *g = &m->d[m->lead];
    return g->beat_no < 0 || (g->beat_no % beats == 0 && g->beat < 0.5f);
}
static void choose(const struct vis_state *s, struct vis_priv *p)
{
    static const uint8_t LOUD[] = { VIS_TUNNEL, VIS_VORTEX, VIS_PRISM, VIS_HYPER, VIS_WORMHOLE, VIS_LASERS, VIS_HIVE, VIS_KALEIDO, VIS_CRYSTAL, VIS_TERRAIN, VIS_SWARM, VIS_PULSAR, VIS_JULIA, VIS_RING };
    static const uint8_t CALM[] = { VIS_NEBULA, VIS_RIPPLE, VIS_AURORA, VIS_JULIA, VIS_PULSAR, VIS_RING, VIS_TERRAIN };
    enum { LIVELY = 11, LOUDS = sizeof LOUD, QUIET = 4, CALMS = sizeof CALM };
    #define PICK(l, n) one_of(p, l, n)      /* n: the first ones are the liveliest, or the calmest */
    const struct mus *m = &p->m; const struct sig *g = &m->d[m->lead];
    int asked = (s->scene > VIS_AUTO && s->scene < VIS_SCENES) || s->scene == VIS_CLIP ? s->scene : VIS_AUTO, drop = 0, on = 0;
    for (int d = 0; d < 2; d++) if (m->d[d].drop_s < 0.12f && m->d[d].w > 0.5f && p->since > 6) drop = 1;
    for (int i = 0; i < vis_decks(s); i++) if (s->deck[i].have & VIS_PLAY && s->deck[i].playing) on = 1;
    p->since += m->dt;
    p->silent = on && m->w > 0.02f ? 0 : p->silent + m->dt;
    if (!p->scene) { p->scene = asked ? asked : m->w > 0 || s->deck[0].playing || s->deck[1].playing ? VIS_TERRAIN : VIS_IDLE; p->variant = (int)(vis_rnd(p) % 16); return; }
    if (s->shout && !p->back && p->scene != VIS_LIZARD) { p->back = p->scene; p->back_variant = p->variant; p->back_since = p->since; change(p, VIS_LIZARD, 0.12f); }
    if (p->back && !s->shout) { change(p, p->back, 0.12f); p->variant = p->back_variant; p->since = p->back_since; p->back = 0; }
    if (p->back) return;
    if (asked == VIS_AURORA || asked == VIS_CLIP) { change(p, asked, 0.7f); return; }
    if (p->silent > 1.2f) {                                  /* the picture has begun to darken; a short stop does not count */
        change(p, VIS_IDLE, 2.5f); return;
    }
    if (asked) { if (asked != p->scene && m->w > 0.02f) change(p, asked, 0.7f); return; }
    if (m->w <= 0.02f) return;
    float beats = p->since * m->bps; int calm = g->real && g->level < 0.42f;
    if (p->scene == VIS_IDLE) change(p, calm ? PICK(CALM, CALMS) : PICK(LOUD, LOUDS), 1.6f);
    else if (drop) change(p, PICK(LOUD, LIVELY), 0.45f);
    else if (calm && beats > 28 && !in_list(CALM, p->scene, CALMS - 1) && g->build < 0.35f && on_count(m, 4)) change(p, PICK(CALM, QUIET), 2.2f);
    else if (beats > 64 && g->build < 0.05f && on_count(m, 16)) change(p, calm ? PICK(CALM, CALMS) : PICK(LOUD, LOUDS), 1.4f);
    #undef PICK
}

/* ------------------------------- the change --------------------------------- */
static void dissolve(struct vis_priv *p, px_t *fb)
{
    if (p->fade_len <= 0) return;
    p->fade += p->m.dt / p->fade_len;
    if (p->fade >= 1) { p->fade_len = 0; return; }
    int at = (int)(fsmooth(p->fade) * 640);                   /* the edge runs from the middle to past the corners, 256 wide */
    for (int y = 0; y < LH; y++) {
        const uint16_t (*q)[2] = (const uint16_t (*)[2])p->polar[y >= LH / 2 ? y - LH / 2 : LH / 2 - 1 - y];
        for (int x = 0; x < LW; x += 4) {                     /* the edge is soft: four pixels can share a place in it */
            const uint16_t *r = q[x >= LW / 2 ? x - LW / 2 : LW / 2 - 1 - x]; int far = r[0] * 384 / (234 * 64);
            if (p->fade_kind == 1) far = 384 - far;           /* from the edges inwards */
            else if (p->fade_kind == 2) far += isin(p, r[1] * 8u) >> 8;
            int w = at - far;
            if (w >= 256) continue;
            px_t *o = &fb[y * LW + x]; const px_t *old = &p->old[y * LW + x];
            for (int k = 0; k < 4; k++) o[k] = w <= 0 ? old[k] : px_mix(old[k], o[k], (unsigned)w);
        }
    }
}

/* The rows that get nothing written on them once the picture is enlarged. What is written, below, and where: titles and strip at the bottom
 * (visual_text.c vis_titles, visual_strip.c); hint, alarms and rate along the top; the dial and the clip's words in the middle: then none */
static void free_rows(const struct vis_state *s, const struct vis_priv *p, struct vis_canvas *c)
{
    enum { TITLE = 16 + 34 + 7 * 6 + 2 };
    const int alarms = VIS_ALARM_H * ((s->deck[0].alarm != NULL) + (s->deck[1].alarm != NULL)), top = imax(alarms, s->hint ? 34 : s->rate ? 30 : 0);
    const int low = VIS_H - p->lift - (p->title >= 0 && p->title_light > 0 ? TITLE : 0), up = 2 * (LH - 2 * p->up);
    c->far_from = (top + 29) / 30 * 30; c->far_to = imin(low, up) / 30 * 30;
    if (c->far_to - c->far_from < VIS_H * 3 / 8 || (p->scene == VIS_RING && !s->no_text) || (p->scene == VIS_CLIP && s->clip_says)) c->far_from = c->far_to = 0;      /* small ones do not pay */
}

/* -------------------------------- a picture ---------------------------------- */
int vis_draw(const struct vis_state *s, struct vis_canvas *c)
{
    struct vis_priv *p = vis_p(c); long span = xrr_span_in();
    if (!p->ready) { vis_tables(p); p->ready = 1; p->seed = s->seed; p->rng = vis_hash(s->seed + 1); }
    vis_music(s, p);
    choose(s, p);
    p->lift = (s->strip ? VIS_STRIP_OF(vis_decks(s)) : 0) + s->foot; p->tight = s->tight; p->up = (s->under < 400 ? s->under : 400) / 4;
    for (int d = 0; d < vis_decks(s); d++) p->near[d] = fclamp(p->near[d] + (s->deck[d].have & VIS_PLAY && !s->deck[d].playing ? p->m.dt : -p->m.dt) / 0.35f, 0, 1);
    unsigned fx = vis_fx_now(p, s->fx);
    int hold = fx & VIS_FX_FREEZE && p->pic, lite = vis_is_lite(p->scene), plain = lite && !fx && !(p->fade_len > 0);
    p->halo = flerp(vis_is_lite(p->old_scene) && p->fade_len > 0 ? 0 : p->fade_len > 0 ? 1 : !lite, !lite, p->fade_len > 0 ? fsmooth(p->fade) : 1);
    if (lite) {                                            /* one of the light ones (visual_lite.h) */
        if (!hold) vis_lite_step(s, p);
        if (!plain && (!hold || p->l.only)) { p->cur ^= 1; vis_lite_paint(p, p->fb[p->cur]); p->l.only = 0; if (!hold) dissolve(p, p->fb[p->cur]); }
    } else if (!hold) {                                    /* frozen: the last picture stays, the music goes on */
        const px_t *from = p->fb[p->cur]; px_t *to = p->fb[p->cur ^ 1];
        switch (p->scene) {
        case VIS_TUNNEL:  vis_tunnel(p, from, to); break;
        case VIS_TERRAIN: vis_terrain(p, to); break;
        case VIS_SWARM:   vis_swarm(p, from, to); break;
        case VIS_RING:    vis_ring(p, to); break;
        case VIS_KALEIDO: vis_kaleido(p, to); break;
        case VIS_AURORA:  vis_aurora(p, to); break;
        case VIS_LIZARD:  vis_lizard(p, to); break;
        case VIS_CLIP:    if (s->clip) { memcpy(to, s->clip, sizeof p->fb[0]); break; }      /* else the sky */ __attribute__((fallthrough));
        default:          vis_idle(p, to); break;
        }
        p->cur ^= 1;
        dissolve(p, to); p->l.only = 0;
    }
    if (!plain) vis_effects(p, fx);
    vis_title_choose(s, p);
    if (c->far) free_rows(s, p, c); else c->far_from = c->far_to = 0;
    xrr_span_out(SP_VSCENE, span);
    if (plain) { span = xrr_span_in(); vis_lite_post(c, p); xrr_span_out(SP_VGROW, span); } else vis_post(c, p);
    span = xrr_span_in();
    if (p->scene == VIS_RING && !(fx & ~VIS_FX_COLOUR)) vis_dial_text(s, p, c->px, VIS_W / 2, (RING_Y - p->up) * 2);
    vis_titles(s, p, c->px);
    if (s->strip) vis_strip(s, p, c->px);
    if (p->scene == VIS_CLIP && !s->clip && s->clip_says) vis_write(c->px, (VIS_W - vis_text_w(s->clip_says, 3)) / 2, 200, s->clip_says, 3, RGB(255, 255, 255), 256);
    for (int y = VIS_H - (s->foot < 60 ? s->foot : 60); y < VIS_H; y++) { uint16_t *o = c->px + y * VIS_W; o[0] = o[1] = o[VIS_W - 2] = o[VIS_W - 1] = 0; }      /* that other line is a little narrower than the screen */
    if (s->hint) vis_hint(s, c->px);
    if (s->rate) vis_rate(s, c->px);
    vis_alarm(s, c->px);
    xrr_span_out(SP_VWORDS, span);
    c->scene = (uint8_t)p->scene; c->fading = p->fade_len > 0;
    return p->scene;
}
