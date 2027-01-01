/* sleep_pic.c -- ExtendRR: the picture before the screen goes black. See sleep_pic.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * VJ View's own renderer. AURORA, northern lights over a lake, needs nothing that plays and ten pictures a second. The others need music to
 * move to: they get the demo's made-up songs, which are only shown, never heard, and twenty pictures a second. Nothing else has work to do then.
 * 3 MB while it is up, none before or after. No key is taken: sleep.c hears each touch, ends it, and the key does its job.
 */
#include "../../core/xrr.h"
#include "../cdjview/cdjview.h"
#include "../demo/demo_song.h"
#include "../../ask/menu.h"
#include "../../ask/visual_draw.h"
#include "sleep_pic.h"

void xrr_visual_take(const struct cdjv_state *s, struct vis_state *v, struct vis_cue cue[2][VIS_MAX_CUES]);      /* visual.c */
#define CALM_MS  100
#define MOVE_MS  50
#define FROM_BAR 8
static struct room { struct vis_canvas c; struct dm_song song; } *g_r;         /* CDJ View's thread */
static long g_last, g_first; static int g_new, g_scene;
static int g_want = VIS_AURORA;                  /* atomic */
static int g_asked;                              /* atomic */

static uint16_t *pic_open(void)
{
    g_last = g_first = 0; g_scene = __atomic_load_n(&g_want, __ATOMIC_ACQUIRE); g_r = calloc(1, sizeof *g_r);
    if (!g_r) { __atomic_store_n(&g_asked, 0, __ATOMIC_RELEASE); return NULL; }
    if (g_scene != VIS_AURORA) dm_song_make(&g_r->song);
    return g_r->c.px;
}
static void pic_close(void) { __atomic_store_n(&g_asked, 0, __ATOMIC_RELEASE); free(g_r); g_r = NULL; }
static const char *pic_fell(void) { __atomic_store_n(&g_asked, 0, __ATOMIC_RELEASE); g_r = NULL; return "THE SCREEN SAVER"; }
static void pic_draw(const struct cdjv_state *s, long now)
{
    static struct vis_state v; static struct vis_cue cue[2][VIS_MAX_CUES]; static struct cdjv_state made;
    (void)s; g_new = !g_last || now - g_last >= (g_scene == VIS_AURORA ? CALM_MS : MOVE_MS);
    if (!g_new) return;
    if (!g_last) g_first = now;
    g_last = now;
    if (g_scene == VIS_AURORA) memset(&v, 0, sizeof v);
    else { dm_song_at(&g_r->song, &made, (uint32_t)(now - g_first), FROM_BAR); xrr_visual_take(&made, &v, cue); }
    v.now_ms = (uint32_t)now; v.seed = 2026; v.scene = (uint8_t)g_scene; v.no_text = 1;
    vis_draw(&v, &g_r->c);
}
static uint32_t pic_rows(void) { return g_new ? ~0u : 0; }
static const struct cdjv_guest GUEST = { .name = "screen saver", .open = pic_open, .draw = pic_draw, .close = pic_close, .fell = pic_fell, .rows = pic_rows, .over = 1 };

int sleep_pic_asked(void) { return __atomic_load_n(&g_asked, __ATOMIC_ACQUIRE); }
int sleep_pic_shows(void) { return sleep_pic_asked() && xrr_cdjview_shows(&GUEST); }
int sleep_pic_end(void)
{
    if (!__atomic_exchange_n(&g_asked, 0, __ATOMIC_ACQ_REL)) return 0;
    xrr_cdjview_lend(NULL);
    return 1;
}
static int picture(const char *name)             /* CLIP is a film from the stick: not this one's */
{
    for (int i = VIS_AUTO; i < VIS_SCENES; i++) if (i != VIS_IDLE && (i != VIS_LIZARD || xrr_cfg_on("vj_lizard", 0)) && !strcmp(name, vis_scene_name(i))) return i;
    return VIS_AURORA;
}
int sleep_pic_start(const char *name)
{
    if (xrr_cdjview_lent()) return -1;            /* a game or a film */
    __atomic_store_n(&g_want, picture(name), __ATOMIC_RELEASE); __atomic_store_n(&g_asked, 1, __ATOMIC_RELEASE);
    if (xrr_cdjview_lend(&GUEST)) { __atomic_store_n(&g_asked, 0, __ATOMIC_RELEASE); return -1; }
    if (!sleep_pic_asked()) xrr_cdjview_lend(NULL);        /* a touch came in between */
    return 0;
}
